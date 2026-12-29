#pragma once

#include "DemoPiano.h"
#include "DemoPlayer.h"
#include "PeakLimiter.h"
#include "SampleVoice.h"

#include <juce_audio_utils/juce_audio_utils.h>

class FahhhAudioProcessor final : public juce::AudioProcessor
{
public:
    FahhhAudioProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                         { return true; }

    const juce::String getName() const override             { return JucePlugin_Name; }
    bool acceptsMidi() const override                       { return true; }
    bool producesMidi() const override                      { return false; }
    bool isMidiEffect() const override                      { return false; }
    double getTailLengthSeconds() const override            { return 0.0; }
    bool supportsMPE() const override                       { return true; }

    int getNumPrograms() override                           { return 1; }
    int getCurrentProgram() override                        { return 0; }
    void setCurrentProgram (int) override                   {}
    const juce::String getProgramName (int) override        { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int sizeInBytes) override;

    /** True when a default sample was embedded at build time. */
    static bool hasDefaultSample();

    /** Replaces the playing sample with an audio file. Returns false if the file can't be read. */
    bool loadSampleFile (const juce::File&);

    /** Replaces the playing sample with the embedded default and resets the root note to match it. */
    void loadDefaultSample();

    /** The name of the loaded sample, or an empty string when there is none. */
    juce::String getSampleName() const;

    juce::String getSampleFileWildcard() const;

    /** Replaces the demo song with a MIDI file and stops playback. Returns false if the file can't be read. */
    bool loadDemoFile (const juce::File&);

    /** The name of the loaded demo song, or an empty string when there is none. */
    juce::String getDemoName() const;

    /** Demo mode shows the piano roll and its transport. Leaving it stops playback. */
    void setDemoMode (bool shouldBeInDemoMode);
    bool isDemoMode() const                                 { return demoMode; }

    juce::AudioProcessorValueTreeState parameters;
    juce::MidiKeyboardState keyboardState;

    /** Notifies listeners on the message thread whenever the loaded sample changes. */
    juce::ChangeBroadcaster sampleChanges;

    DemoPlayer demo;
    DemoPiano demoPiano;

    /** Notifies listeners on the message thread whenever the demo song or demo mode changes. */
    juce::ChangeBroadcaster demoChanges;

private:
    static constexpr int numVoices = 16;
    static constexpr double maxSampleSeconds = 60.0;
    static constexpr int masterPitchbendRange = 2;
    static constexpr int mpeNotePitchbendRange = 48;
    static constexpr int mpeMemberChannels = 15;

    bool setSample (std::unique_ptr<juce::AudioFormatReader>, const juce::String& name, const juce::File& file);
    void restoreDefaultSample();
    void setMpeMode (bool shouldUseMpe);

    juce::AudioFormatManager formats;
    SampleSlot sampleSlot;
    juce::MPESynthesiser synth;
    std::atomic<float>* mpeEnabled = nullptr;
    bool mpeMode = false;
    std::atomic<float>* gainDecibels = nullptr;
    juce::SmoothedValue<float> gain;

    juce::CriticalSection sampleInfoLock;
    juce::String sampleName;
    juce::File sampleFile;

    juce::CriticalSection demoInfoLock;
    juce::File demoFile;
    std::atomic<bool> demoMode { false };
    juce::MidiBuffer demoPianoMidi;
    PeakLimiter demoLimiter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FahhhAudioProcessor)
};
