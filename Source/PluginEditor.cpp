#include "PluginEditor.h"

namespace
{
constexpr std::array<const char*, 8> knobParameterIds { "attack", "decay", "sustain", "release", "root", "tune", "fine", "gain" };

constexpr int editorWidth = 760;
constexpr int editorHeight = 380;
constexpr int headerHeight = 96;
constexpr int keyboardHeight = 96;
constexpr int margin = 16;
constexpr int buttonHeight = 26;
constexpr int demoBarRows = 3;
constexpr int demoBarHeight = 110;
constexpr int demoRollHeight = 340;
constexpr int demoEditorHeight = editorHeight - margin + demoBarHeight + demoRollHeight;
constexpr int demoFramesPerSecond = 60;

constexpr int lowestKey = 24;
constexpr int highestKey = 108;
constexpr int lowestVisibleKey = 36;
constexpr float keyWidth = 16.0f;

int countWhiteKeys()
{
    int count = 0;

    for (int key = lowestKey; key <= highestKey; ++key)
        if (! juce::MidiMessage::isMidiNoteBlack (key))
            ++count;

    return count;
}

bool isMidiFile (const juce::File& file)
{
    return file.hasFileExtension ("mid;midi");
}

juce::String minutesAndSeconds (double seconds)
{
    const auto whole = juce::jmax (0, (int) seconds);
    return juce::String (whole / 60) + ":" + juce::String (whole % 60).paddedLeft ('0', 2);
}

const juce::Colour background { 0xff15131a };
const juce::Colour panel { 0xff221f2b };
const juce::Colour accent { 0xffff5a36 };
const juce::Colour text { 0xfff4efe6 };
const juce::Colour mutedText { 0xff9a94a6 };
}

FahhhAudioProcessorEditor::FahhhAudioProcessorEditor (FahhhAudioProcessor& processorToEdit)
    : AudioProcessorEditor (processorToEdit),
      audioProcessor (processorToEdit),
      keyboard (processorToEdit.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard),
      demoRoll (processorToEdit.demo, keyboard)
{
    lookAndFeel.setColour (juce::Slider::rotarySliderFillColourId, accent);
    lookAndFeel.setColour (juce::Slider::rotarySliderOutlineColourId, panel.brighter (0.15f));
    lookAndFeel.setColour (juce::Slider::thumbColourId, text);
    lookAndFeel.setColour (juce::Slider::textBoxTextColourId, text);
    lookAndFeel.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lookAndFeel.setColour (juce::Label::textColourId, mutedText);
    lookAndFeel.setColour (juce::TextButton::buttonColourId, panel);
    lookAndFeel.setColour (juce::TextButton::textColourOffId, text);
    lookAndFeel.setColour (juce::ToggleButton::textColourId, text);
    lookAndFeel.setColour (juce::ToggleButton::tickColourId, accent);
    lookAndFeel.setColour (juce::ToggleButton::tickDisabledColourId, mutedText);
    setLookAndFeel (&lookAndFeel);

    sampleLabel.setJustificationType (juce::Justification::centredRight);
    sampleLabel.setColour (juce::Label::textColourId, text);
    sampleLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    addAndMakeVisible (sampleLabel);

    loadButton.onClick = [this] { chooseSample(); };
    addAndMakeVisible (loadButton);

    defaultButton.onClick = [this] { audioProcessor.loadDefaultSample(); };
    addChildComponent (defaultButton);
    defaultButton.setVisible (FahhhAudioProcessor::hasDefaultSample());

    mpeButton.setTooltip ("Per-note pitch bend for MPE controllers");
    addAndMakeVisible (mpeButton);
    mpeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.parameters, "mpe", mpeButton);

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& knob = knobs[i];
        const juce::String parameterId (knobParameterIds[i]);

        knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
        addAndMakeVisible (knob.slider);
        knob.attachment = std::make_unique<SliderAttachment> (audioProcessor.parameters, parameterId, knob.slider);

        knob.label.setText (audioProcessor.parameters.getParameter (parameterId)->getName (16).toUpperCase(),
                            juce::dontSendNotification);
        knob.label.setJustificationType (juce::Justification::centred);
        knob.label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        addAndMakeVisible (knob.label);
    }

    keyboard.setAvailableRange (lowestKey, highestKey);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accent);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, accent.withAlpha (0.35f));
    addAndMakeVisible (keyboard);

    demoButton.setTooltip ("Play a MIDI file through the plugin and watch its notes fall");
    demoButton.onClick = [this] { audioProcessor.setDemoMode (demoButton.getToggleState()); };
    addAndMakeVisible (demoButton);

    playButton.onClick = [this] { audioProcessor.demo.setPlaying (! audioProcessor.demo.isPlaying()); };
    rewindButton.onClick = [this] { audioProcessor.demo.rewind(); };
    loadDemoButton.onClick = [this] { chooseDemoFile(); };
    demoLabel.setColour (juce::Label::textColourId, text);
    demoLabel.setFont (juce::FontOptions (14.0f));

    seekSlider.setTooltip ("Position in the song");
    seekSlider.onValueChange = [this] { audioProcessor.demo.seek (seekSlider.getValue()); };

    speedSlider.setRange (DemoPlayer::minimumSpeed, DemoPlayer::maximumSpeed, 0.01);
    speedSlider.setSkewFactorFromMidPoint (1.0);
    speedSlider.setDoubleClickReturnValue (true, 1.0);
    speedSlider.setTextValueSuffix ("x");
    speedSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 18);
    speedSlider.setTooltip ("Playback speed. Double-click to reset.");
    speedSlider.onValueChange = [this] { audioProcessor.demo.setSpeed ((float) speedSlider.getValue()); };

    pianoSlider.setRange (0.0, 1.0, 0.01);
    pianoSlider.setTooltip ("Level of the piano that plays the song as written under the sample");
    pianoSlider.onValueChange = [this]
    {
        audioProcessor.demoPiano.setLevel ((float) pianoSlider.getValue());
        demoRoll.setShowsWrittenNotes (pianoSlider.getValue() > 0.0);
    };

    rangeSlider.setRange (lowestKey, highestKey, 1.0);
    rangeSlider.setTooltip ("The sample plays the song's notes moved by octaves into this range");
    rangeSlider.onValueChange = [this]
    {
        audioProcessor.demo.setSamplerRange (juce::roundToInt (rangeSlider.getMinValue()),
                                             juce::roundToInt (rangeSlider.getMaxValue()));
        showDemoRange();
    };

    for (auto* slider : { &seekSlider, &speedSlider, &pianoSlider, &rangeSlider })
    {
        slider->setColour (juce::Slider::trackColourId, accent);
        slider->setColour (juce::Slider::backgroundColourId, panel.brighter (0.15f));
    }

    for (auto* caption : { &speedCaption, &pianoCaption, &rangeCaption })
        caption->setFont (juce::FontOptions (12.0f, juce::Font::bold));

    rangeLabel.setColour (juce::Label::textColourId, text);
    rangeLabel.setFont (juce::FontOptions (14.0f));

    for (auto* component : getDemoComponents())
        addChildComponent (component);

    audioProcessor.sampleChanges.addChangeListener (this);
    audioProcessor.demoChanges.addChangeListener (this);
    showSampleName();
    showDemoMode();
}

FahhhAudioProcessorEditor::~FahhhAudioProcessorEditor()
{
    audioProcessor.demoChanges.removeChangeListener (this);
    audioProcessor.sampleChanges.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void FahhhAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    auto bounds = getLocalBounds();
    const auto header = bounds.removeFromTop (headerHeight).reduced (margin, 0);

    g.setColour (accent);
    g.setFont (juce::FontOptions (58.0f, juce::Font::bold | juce::Font::italic));
    g.drawText ("FAHHH", header, juce::Justification::centredLeft);

    g.setColour (panel);
    g.fillRoundedRectangle (bounds.withTrimmedBottom (getHeightBelowKnobs()).reduced (margin, 0).toFloat(), 10.0f);
}

void FahhhAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();

    auto sampleArea = bounds.removeFromTop (headerHeight).reduced (margin).removeFromRight (440);
    auto buttons = sampleArea.removeFromBottom (buttonHeight);
    loadButton.setBounds (buttons.removeFromRight (120));
    buttons.removeFromRight (8);
    defaultButton.setBounds (buttons.removeFromRight (80));
    buttons.removeFromRight (8);
    mpeButton.setBounds (buttons.removeFromRight (70));
    buttons.removeFromRight (8);
    demoButton.setBounds (buttons.removeFromRight (74));
    sampleLabel.setBounds (sampleArea);

    auto belowKnobs = bounds.removeFromBottom (getHeightBelowKnobs());
    keyboard.setBounds (belowKnobs.removeFromBottom (keyboardHeight));

    if (audioProcessor.isDemoMode())
    {
        demoRoll.setBounds (belowKnobs.removeFromBottom (demoRollHeight));

        const auto rowGap = (demoBarHeight - buttonHeight * demoBarRows) / (demoBarRows + 1);
        auto demoBar = belowKnobs.reduced (margin, rowGap);

        auto transport = demoBar.removeFromTop (buttonHeight);
        playButton.setBounds (transport.removeFromLeft (80));
        transport.removeFromLeft (8);
        rewindButton.setBounds (transport.removeFromLeft (80));
        transport.removeFromLeft (8);
        loadDemoButton.setBounds (transport.removeFromRight (120));
        transport.removeFromRight (8);
        demoLabel.setBounds (transport);

        auto settings = demoBar.removeFromBottom (buttonHeight);
        speedCaption.setBounds (settings.removeFromLeft (50));
        speedSlider.setBounds (settings.removeFromLeft (180));
        settings.removeFromLeft (margin);
        pianoCaption.setBounds (settings.removeFromLeft (50));
        pianoSlider.setBounds (settings.removeFromLeft (120));
        settings.removeFromLeft (margin);
        rangeCaption.setBounds (settings.removeFromLeft (52));
        rangeLabel.setBounds (settings.removeFromRight (84));
        rangeSlider.setBounds (settings);

        seekSlider.setBounds (demoBar.reduced (0, rowGap));

        // The whole range has to be on screen for the falling notes to land on their keys.
        keyboard.setKeyWidth ((float) keyboard.getWidth() / (float) countWhiteKeys());
        keyboard.setLowestVisibleKey (lowestKey);
    }
    else
    {
        keyboard.setKeyWidth (keyWidth);
        keyboard.setLowestVisibleKey (lowestVisibleKey);
    }

    auto knobArea = bounds.reduced (margin * 2, margin);
    const auto knobWidth = knobArea.getWidth() / (int) knobs.size();

    for (auto& knob : knobs)
    {
        auto cell = knobArea.removeFromLeft (knobWidth);
        knob.label.setBounds (cell.removeFromTop (18));
        knob.slider.setBounds (cell);
    }
}

bool FahhhAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1;
}

void FahhhAudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int)
{
    const juce::File file (files[0]);

    if (isMidiFile (file))
        loadDemoFile (file);
    else
        loadSample (file);
}

void FahhhAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &audioProcessor.demoChanges)
        showDemoMode();
    else
        showSampleName();
}

void FahhhAudioProcessorEditor::timerCallback()
{
    showDemoProgress();
    demoRoll.repaint();
}

void FahhhAudioProcessorEditor::chooseSample()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Load a sample", juce::File(), audioProcessor.getSampleFileWildcard());

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
                              {
                                  if (const auto file = chooser.getResult(); file.existsAsFile())
                                      loadSample (file);
                              });
}

void FahhhAudioProcessorEditor::loadSample (const juce::File& file)
{
    if (! audioProcessor.loadSampleFile (file))
        sampleLabel.setText ("Can't read " + file.getFileName(), juce::dontSendNotification);
}

void FahhhAudioProcessorEditor::showSampleName()
{
    const auto name = audioProcessor.getSampleName();
    sampleLabel.setText (name.isEmpty() ? "No sample loaded" : name, juce::dontSendNotification);
}

void FahhhAudioProcessorEditor::chooseDemoFile()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Load a MIDI file", juce::File(), "*.mid;*.midi");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
                              {
                                  if (const auto file = chooser.getResult(); file.existsAsFile())
                                      loadDemoFile (file);
                              });
}

void FahhhAudioProcessorEditor::loadDemoFile (const juce::File& file)
{
    demoLoadError = audioProcessor.loadDemoFile (file) ? juce::String() : "Can't read " + file.getFileName();
    audioProcessor.setDemoMode (true);
}

void FahhhAudioProcessorEditor::showDemoMode()
{
    const auto demoMode = audioProcessor.isDemoMode();
    demoButton.setToggleState (demoMode, juce::dontSendNotification);

    for (auto* component : getDemoComponents())
        component->setVisible (demoMode);

    speedSlider.setValue (audioProcessor.demo.getSpeed(), juce::dontSendNotification);
    pianoSlider.setValue (audioProcessor.demoPiano.getLevel(), juce::dontSendNotification);
    demoRoll.setShowsWrittenNotes (audioProcessor.demoPiano.getLevel() > 0.0f);
    showDemoRange();
    keyboard.setScrollButtonsVisible (! demoMode);

    if (demoMode)
        startTimerHz (demoFramesPerSecond);
    else
        stopTimer();

    showDemoProgress();
    setSize (editorWidth, demoMode ? demoEditorHeight : editorHeight);
}

void FahhhAudioProcessorEditor::showDemoProgress()
{
    const auto song = audioProcessor.demo.getSong();
    const auto hasSong = song != nullptr;

    playButton.setEnabled (hasSong);
    rewindButton.setEnabled (hasSong);
    seekSlider.setEnabled (hasSong);

    if (hasSong)
    {
        seekSlider.setRange (0.0, song->lengthSeconds);

        // The slider follows the song, except while it is being dragged to a new place.
        if (! seekSlider.isMouseButtonDown())
            seekSlider.setValue (audioProcessor.demo.getPositionSeconds(), juce::dontSendNotification);
    }
    playButton.setButtonText (audioProcessor.demo.isPlaying() ? "Pause" : "Play");

    auto status = demoLoadError;

    if (status.isEmpty())
        status = hasSong ? audioProcessor.getDemoName() + "   "
                               + minutesAndSeconds (audioProcessor.demo.getPositionSeconds()) + " / "
                               + minutesAndSeconds (song->lengthSeconds)
                         : juce::String ("No MIDI file loaded");

    demoLabel.setText (status, juce::dontSendNotification);
}

void FahhhAudioProcessorEditor::showDemoRange()
{
    const auto lowest = audioProcessor.demo.getLowestSamplerNote();
    const auto highest = audioProcessor.demo.getHighestSamplerNote();
    const auto noteName = [this] (int note)
    {
        return juce::MidiMessage::getMidiNoteName (note, true, true, keyboard.getOctaveForMiddleC());
    };

    rangeSlider.setMinAndMaxValues (lowest, highest, juce::dontSendNotification);
    rangeLabel.setText (noteName (lowest) + " to " + noteName (highest), juce::dontSendNotification);
}

std::array<juce::Component*, 13> FahhhAudioProcessorEditor::getDemoComponents()
{
    return { &playButton, &rewindButton, &loadDemoButton, &demoLabel, &seekSlider, &speedCaption, &speedSlider, &pianoCaption,
             &pianoSlider, &rangeCaption, &rangeSlider, &rangeLabel, &demoRoll };
}

int FahhhAudioProcessorEditor::getHeightBelowKnobs() const
{
    return keyboardHeight + (audioProcessor.isDemoMode() ? demoBarHeight + demoRollHeight : margin);
}
