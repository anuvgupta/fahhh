#pragma once

#include "DemoRoll.h"
#include "PluginProcessor.h"

class FahhhAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                        public juce::FileDragAndDropTarget,
                                        private juce::ChangeListener,
                                        private juce::Timer
{
public:
    explicit FahhhAudioProcessorEditor (FahhhAudioProcessor&);
    ~FahhhAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void chooseSample();
    void loadSample (const juce::File&);
    void showSampleName();
    void chooseDemoFile();
    void loadDemoFile (const juce::File&);
    void showDemoMode();
    void showDemoProgress();
    void showDemoRange();
    std::array<juce::Component*, 13> getDemoComponents();
    int getHeightBelowKnobs() const;

    FahhhAudioProcessor& audioProcessor;
    juce::LookAndFeel_V4 lookAndFeel;
    juce::Label sampleLabel;
    juce::TextButton loadButton { "Load sample..." };
    juce::TextButton defaultButton { "Default" };
    juce::ToggleButton mpeButton { "MPE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mpeAttachment;
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::array<Knob, 8> knobs;
    juce::MidiKeyboardComponent keyboard;
    juce::ToggleButton demoButton { "Demo" };
    juce::TextButton playButton { "Play" };
    juce::TextButton rewindButton { "Rewind" };
    juce::TextButton loadDemoButton { "Load MIDI..." };
    juce::Label demoLabel;
    juce::Slider seekSlider { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Slider speedSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Slider pianoSlider { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Slider rangeSlider { juce::Slider::TwoValueHorizontal, juce::Slider::NoTextBox };
    juce::Label speedCaption { {}, "SPEED" };
    juce::Label pianoCaption { {}, "PIANO" };
    juce::Label rangeCaption { {}, "RANGE" };
    juce::Label rangeLabel;
    juce::String demoLoadError;
    DemoRoll demoRoll;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FahhhAudioProcessorEditor)
};
