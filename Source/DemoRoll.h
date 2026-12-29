#pragma once

#include "DemoPlayer.h"

#include <juce_audio_utils/juce_audio_utils.h>

/** Draws the demo song's upcoming notes falling onto the keys of the keyboard below it: brightly where the
    sampler plays them, and optionally dimmed where the song wrote them. */
class DemoRoll final : public juce::Component
{
public:
    /** The keyboard must span the same horizontal extent as this component. */
    DemoRoll (const DemoPlayer&, const juce::MidiKeyboardComponent&);

    /** Whether to draw the notes as written behind the sampler's notes. */
    void setShowsWrittenNotes (bool shouldShow)     { showsWrittenNotes = shouldShow; }

    void paint (juce::Graphics&) override;

private:
    const DemoPlayer& player;
    const juce::MidiKeyboardComponent& keyboard;
    bool showsWrittenNotes = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DemoRoll)
};
