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

const juce::Colour background { 0xff15131a };
const juce::Colour panel { 0xff221f2b };
const juce::Colour accent { 0xffff5a36 };
const juce::Colour text { 0xfff4efe6 };
const juce::Colour mutedText { 0xff9a94a6 };
}

FahhhAudioProcessorEditor::FahhhAudioProcessorEditor (FahhhAudioProcessor& processorToEdit)
    : AudioProcessorEditor (processorToEdit),
      audioProcessor (processorToEdit),
      keyboard (processorToEdit.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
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

    keyboard.setAvailableRange (24, 108);
    keyboard.setLowestVisibleKey (36);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accent);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, accent.withAlpha (0.35f));
    addAndMakeVisible (keyboard);

    audioProcessor.sampleChanges.addChangeListener (this);
    showSampleName();

    setSize (editorWidth, editorHeight);
}

FahhhAudioProcessorEditor::~FahhhAudioProcessorEditor()
{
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
    g.fillRoundedRectangle (bounds.withTrimmedBottom (keyboardHeight + margin).reduced (margin, 0).toFloat(), 10.0f);
}

void FahhhAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();

    auto sampleArea = bounds.removeFromTop (headerHeight).reduced (margin).removeFromRight (360);
    auto buttons = sampleArea.removeFromBottom (buttonHeight);
    loadButton.setBounds (buttons.removeFromRight (120));
    buttons.removeFromRight (8);
    defaultButton.setBounds (buttons.removeFromRight (80));
    buttons.removeFromRight (8);
    mpeButton.setBounds (buttons.removeFromRight (70));
    sampleLabel.setBounds (sampleArea);

    keyboard.setBounds (bounds.removeFromBottom (keyboardHeight));
    bounds.removeFromBottom (margin);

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
    loadSample (juce::File (files[0]));
}

void FahhhAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    showSampleName();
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
