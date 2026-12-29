#include "PeakLimiter.h"

namespace
{
const float ceiling = juce::Decibels::decibelsToGain (-1.0f);
constexpr double recoverySeconds = 0.15;
}

void PeakLimiter::prepare (double sampleRate)
{
    gain = 1.0f;
    recovery = (float) (1.0 - std::exp (-1.0 / (recoverySeconds * sampleRate)));
}

void PeakLimiter::process (juce::AudioBuffer<float>& buffer, int numSamples)
{
    const auto numChannels = buffer.getNumChannels();
    auto* const* channels = buffer.getArrayOfWritePointers();

    for (int i = 0; i < numSamples; ++i)
    {
        auto peak = 0.0f;

        for (int channel = 0; channel < numChannels; ++channel)
            peak = juce::jmax (peak, std::abs (channels[channel][i]));

        const auto neededGain = peak > ceiling ? ceiling / peak : 1.0f;
        gain = neededGain < gain ? neededGain : gain + (neededGain - gain) * recovery;

        for (int channel = 0; channel < numChannels; ++channel)
            channels[channel][i] *= gain;
    }
}
