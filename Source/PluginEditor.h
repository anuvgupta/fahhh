#pragma once

#include "PluginProcessor.h"

class FahhhAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                        public juce::FileDragAndDropTarget,
                                        private juce::ChangeListener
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
    void chooseSample();
    void loadSample (const juce::File&);
    void showSampleName();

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FahhhAudioProcessorEditor)
};
