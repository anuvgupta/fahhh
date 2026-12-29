#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/** Turns the output down for as long as its peaks would pass the ceiling, and leaves it alone otherwise.
    The gain drops within the sample that needs it, so nothing gets past, and recovers gradually. */
class PeakLimiter
{
public:
    void prepare (double sampleRate);

    /** Call from the audio thread. */
    void process (juce::AudioBuffer<float>&, int numSamples);

private:
    float gain = 1.0f;
    float recovery = 0.0f;
};
