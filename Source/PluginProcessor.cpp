#include "PluginProcessor.h"

#include "PluginEditor.h"

#if FAHHH_HAS_DEFAULT_SAMPLE
 #include <FahhhData.h>
#endif

namespace
{
const juce::Identifier sampleFileProperty { "sampleFile" };
const juce::Identifier demoFileProperty { "demoFile" };
const juce::Identifier demoModeProperty { "demoMode" };
const juce::Identifier demoSpeedProperty { "demoSpeed" };
const juce::Identifier demoPianoLevelProperty { "demoPianoLevel" };
const juce::Identifier demoLowestNoteProperty { "demoLowestNote" };
const juce::Identifier demoHighestNoteProperty { "demoHighestNote" };

/** The bundled clip's shout is heard as a B, checked by ear against a guitar. */
constexpr float defaultRootNote = 71.0f;

juce::NormalisableRange<float> timeRange (float minimum, float maximum, float centre)
{
    juce::NormalisableRange<float> range (minimum, maximum, 0.001f);
    range.setSkewForCentre (centre);
    return range;
}

std::unique_ptr<juce::AudioParameterFloat> floatParameter (const juce::String& id,
                                                           const juce::String& name,
                                                           juce::NormalisableRange<float> range,
                                                           float defaultValue,
                                                           const juce::String& unit,
                                                           int decimalPlaces)
{
    auto attributes = juce::AudioParameterFloatAttributes()
                          .withLabel (unit)
                          .withStringFromValueFunction ([decimalPlaces] (float value, int)
                                                        {
                                                            return juce::String (value, decimalPlaces);
                                                        });

    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, defaultValue, attributes);
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    return { floatParameter ("attack", "Attack", timeRange (0.0f, 2.0f, 0.2f), 0.0f, "s", 3),
             floatParameter ("decay", "Decay", timeRange (0.005f, 3.0f, 0.4f), 0.3f, "s", 3),
             floatParameter ("sustain", "Sustain", { 0.0f, 1.0f, 0.01f }, 1.0f, {}, 2),
             floatParameter ("release", "Release", timeRange (0.005f, 5.0f, 0.5f), 0.25f, "s", 3),
             std::make_unique<juce::AudioParameterFloat> (
                 juce::ParameterID { "root", 1 },
                 "Root",
                 juce::NormalisableRange<float> { 0.0f, 127.0f, 1.0f },
                 defaultRootNote,
                 juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float value, int)
                 {
                     const auto note = juce::roundToInt (value);
                     return juce::String (note) + " " + juce::MidiMessage::getMidiNoteName (note, true, true, 4);
                 })),
             floatParameter ("tune", "Tune", { -24.0f, 24.0f, 1.0f }, 0.0f, "st", 0),
             floatParameter ("fine", "Fine", { -100.0f, 100.0f, 1.0f }, 0.0f, "ct", 0),
             floatParameter ("gain", "Gain", { -36.0f, 6.0f, 0.1f }, -3.0f, "dB", 1),
             std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "mpe", 1 }, "MPE", true) };
}
}

FahhhAudioProcessor::FahhhAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "Fahhh", createParameterLayout())
{
    gainDecibels = parameters.getRawParameterValue ("gain");
    mpeEnabled = parameters.getRawParameterValue ("mpe");

    const VoiceParameters voiceParameters { parameters.getRawParameterValue ("attack"),
                                            parameters.getRawParameterValue ("decay"),
                                            parameters.getRawParameterValue ("sustain"),
                                            parameters.getRawParameterValue ("release"),
                                            parameters.getRawParameterValue ("root"),
                                            parameters.getRawParameterValue ("tune"),
                                            parameters.getRawParameterValue ("fine") };

    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new SampleVoice (voiceParameters, sampleSlot));

    synth.setVoiceStealingEnabled (true);
    setMpeMode (mpeEnabled->load() > 0.5f);

    formats.registerBasicFormats();
    restoreDefaultSample();
}

bool FahhhAudioProcessor::hasDefaultSample()
{
   #if FAHHH_HAS_DEFAULT_SAMPLE
    return true;
   #else
    return false;
   #endif
}

bool FahhhAudioProcessor::loadSampleFile (const juce::File& file)
{
    return setSample (std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (file)),
                      file.getFileNameWithoutExtension(),
                      file);
}

void FahhhAudioProcessor::loadDefaultSample()
{
    restoreDefaultSample();

    if (auto* root = parameters.getParameter ("root"))
        root->setValueNotifyingHost (root->getDefaultValue());
}

void FahhhAudioProcessor::restoreDefaultSample()
{
   #if FAHHH_HAS_DEFAULT_SAMPLE
    int size = 0;
    const auto* resourceName = FahhhData::namedResourceList[0];
    const auto* data = FahhhData::getNamedResource (resourceName, size);
    const juce::String originalFilename (FahhhData::getNamedResourceOriginalFilename (resourceName));

    auto stream = std::make_unique<juce::MemoryInputStream> (data, (size_t) size, false);
    setSample (std::unique_ptr<juce::AudioFormatReader> (formats.createReaderFor (std::move (stream))),
               originalFilename.upToLastOccurrenceOf (".", false, false),
               {});
   #else
    setSample (nullptr, {}, {});
   #endif
}

bool FahhhAudioProcessor::setSample (std::unique_ptr<juce::AudioFormatReader> reader,
                                     const juce::String& name,
                                     const juce::File& file)
{
    const auto readable = reader != nullptr && reader->lengthInSamples > 0 && reader->numChannels > 0;

    if (! readable && file != juce::File())
        return false;

    SampleData::Ptr sample;

    if (readable)
    {
        const auto length = (int) juce::jmin (reader->lengthInSamples,
                                              (juce::int64) (maxSampleSeconds * reader->sampleRate));
        juce::AudioBuffer<float> data ((int) juce::jmin (reader->numChannels, 2u), length);
        reader->read (&data, 0, length, 0, true, true);
        sample = new SampleData (std::move (data), reader->sampleRate);
    }

    synth.turnOffAllVoices (false);
    sampleSlot.set (std::move (sample));

    {
        const juce::ScopedLock lock (sampleInfoLock);
        sampleName = readable ? name : juce::String();
        sampleFile = file;
    }

    sampleChanges.sendChangeMessage();
    return true;
}

juce::String FahhhAudioProcessor::getSampleName() const
{
    const juce::ScopedLock lock (sampleInfoLock);
    return sampleName;
}

juce::String FahhhAudioProcessor::getSampleFileWildcard() const
{
    return formats.getWildcardForAllFormats();
}

bool FahhhAudioProcessor::loadDemoFile (const juce::File& file)
{
    juce::FileInputStream stream (file);

    if (! stream.openedOk())
        return false;

    auto song = DemoSong::read (stream);

    if (song == nullptr)
        return false;

    demo.setPlaying (false);
    demo.setSong (std::move (song));

    {
        const juce::ScopedLock lock (demoInfoLock);
        demoFile = file;
    }

    demoChanges.sendChangeMessage();
    return true;
}

juce::String FahhhAudioProcessor::getDemoName() const
{
    const juce::ScopedLock lock (demoInfoLock);
    return demoFile.getFileNameWithoutExtension();
}

void FahhhAudioProcessor::setDemoMode (bool shouldBeInDemoMode)
{
    if (! shouldBeInDemoMode)
        demo.setPlaying (false);

    demoMode = shouldBeInDemoMode;
    demoChanges.sendChangeMessage();
}

void FahhhAudioProcessor::setMpeMode (bool shouldUseMpe)
{
    mpeMode = shouldUseMpe;

    if (! shouldUseMpe)
    {
        synth.enableLegacyMode (masterPitchbendRange);
        return;
    }

    // Channel 1 is the master channel, so an ordinary keyboard on channel 1 still plays and bends as usual.
    juce::MPEZoneLayout layout;
    layout.setLowerZone (mpeMemberChannels, mpeNotePitchbendRange, masterPitchbendRange);
    synth.setZoneLayout (layout);
}

void FahhhAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    demo.prepare (sampleRate);
    demoPiano.prepare (sampleRate, samplesPerBlock);
    demoLimiter.prepare (sampleRate);
    keyboardState.reset();

    gain.reset (sampleRate, 0.02);
    gain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainDecibels->load()));
}

bool FahhhAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void FahhhAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const auto numSamples = buffer.getNumSamples();

    if (const auto shouldUseMpe = mpeEnabled->load() > 0.5f; shouldUseMpe != mpeMode)
        setMpeMode (shouldUseMpe);

    buffer.clear();
    demoPianoMidi.clear();
    demo.process (midiMessages, demoPianoMidi, numSamples);
    keyboardState.processNextMidiBuffer (midiMessages, 0, numSamples, true);
    synth.renderNextBlock (buffer, midiMessages, 0, numSamples);
    demoPiano.render (buffer, demoPianoMidi, numSamples);

    gain.setTargetValue (juce::Decibels::decibelsToGain (gainDecibels->load()));
    gain.applyGain (buffer, numSamples);

    // A demo song stacks far more notes than hands can play, and their peaks would clip.
    if (demoMode)
        demoLimiter.process (buffer, numSamples);
}

juce::AudioProcessorEditor* FahhhAudioProcessor::createEditor()
{
    return new FahhhAudioProcessorEditor (*this);
}

void FahhhAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = parameters.copyState();

    {
        const juce::ScopedLock lock (sampleInfoLock);
        state.setProperty (sampleFileProperty, sampleFile.getFullPathName(), nullptr);
    }

    {
        const juce::ScopedLock lock (demoInfoLock);
        state.setProperty (demoFileProperty, demoFile.getFullPathName(), nullptr);
    }

    state.setProperty (demoModeProperty, demoMode.load(), nullptr);
    state.setProperty (demoSpeedProperty, demo.getSpeed(), nullptr);
    state.setProperty (demoPianoLevelProperty, demoPiano.getLevel(), nullptr);
    state.setProperty (demoLowestNoteProperty, demo.getLowestSamplerNote(), nullptr);
    state.setProperty (demoHighestNoteProperty, demo.getHighestSamplerNote(), nullptr);

    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destination);
}

void FahhhAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName (parameters.state.getType()))
        return;

    parameters.replaceState (juce::ValueTree::fromXml (*xml));

    const auto path = parameters.state.getProperty (sampleFileProperty).toString();

    if (path.isEmpty() || ! loadSampleFile (juce::File (path)))
        restoreDefaultSample();

    if (const auto demoPath = parameters.state.getProperty (demoFileProperty).toString(); demoPath.isNotEmpty())
        loadDemoFile (juce::File (demoPath));

    const auto& state = parameters.state;
    demo.setSpeed (state.getProperty (demoSpeedProperty, demo.getSpeed()));
    demoPiano.setLevel (state.getProperty (demoPianoLevelProperty, demoPiano.getLevel()));
    demo.setSamplerRange (state.getProperty (demoLowestNoteProperty, demo.getLowestSamplerNote()),
                          state.getProperty (demoHighestNoteProperty, demo.getHighestSamplerNote()));
    setDemoMode (parameters.state.getProperty (demoModeProperty, false));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FahhhAudioProcessor();
}
