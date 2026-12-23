#include "SampleVoice.h"

#include <cmath>

namespace
{
float readClamped (const float* samples, int index, int numSamples)
{
    return samples[juce::jlimit (0, numSamples - 1, index)];
}

/** Catmull-Rom interpolation between samples[index] and samples[index + 1]. */
float interpolate (const float* samples, int index, float fraction, int numSamples)
{
    const auto y0 = readClamped (samples, index - 1, numSamples);
    const auto y1 = readClamped (samples, index, numSamples);
    const auto y2 = readClamped (samples, index + 1, numSamples);
    const auto y3 = readClamped (samples, index + 2, numSamples);

    const auto c1 = 0.5f * (y2 - y0);
    const auto c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const auto c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

    return ((c3 * fraction + c2) * fraction + c1) * fraction + y1;
}
}

SampleData::SampleData (juce::AudioBuffer<float> sampleData, double sampleRate)
    : data (std::move (sampleData)), sourceSampleRate (sampleRate)
{
}

void SampleSlot::set (SampleData::Ptr newSample)
{
    const juce::SpinLock::ScopedLockType scopedLock (lock);
    std::swap (sample, newSample);
}

SampleData::Ptr SampleSlot::get() const
{
    const juce::SpinLock::ScopedLockType scopedLock (lock);
    return sample;
}

SampleVoice::SampleVoice (const VoiceParameters& parametersToUse, const SampleSlot& slotToPlay)
    : parameters (parametersToUse), slot (slotToPlay)
{
}

void SampleVoice::noteStarted()
{
    sample = slot.get();

    if (sample == nullptr)
    {
        clearCurrentNote();
        return;
    }

    level = getCurrentlyPlayingNote().noteOnVelocity.asUnsignedFloat();
    position = 0.0;

    envelope.setSampleRate (getSampleRate());
    updateEnvelope();
    envelope.noteOn();
}

void SampleVoice::noteStopped (bool allowTailOff)
{
    if (allowTailOff)
        envelope.noteOff();
    else
        finishNote();
}

void SampleVoice::renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples)
{
    if (sample == nullptr)
        return;

    updateEnvelope();

    const auto note = getCurrentlyPlayingNote();
    const auto semitones = (double) note.initialNote
                         + note.totalPitchbendInSemitones
                         - (double) parameters.root->load()
                         + (double) parameters.tune->load()
                         + (double) parameters.fine->load() / 100.0;
    const auto increment = std::pow (2.0, semitones / 12.0) * sample->sourceSampleRate / getSampleRate();

    const auto& data = sample->data;
    const auto sourceLength = data.getNumSamples();
    const auto* sourceLeft = data.getReadPointer (0);
    const auto* sourceRight = data.getReadPointer (data.getNumChannels() > 1 ? 1 : 0);

    auto* outputLeft = output.getWritePointer (0, startSample);
    auto* outputRight = output.getNumChannels() > 1 ? output.getWritePointer (1, startSample) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto index = (int) position;

        if (index >= sourceLength || ! envelope.isActive())
        {
            finishNote();
            break;
        }

        const auto fraction = (float) (position - (double) index);
        const auto gain = envelope.getNextSample() * level;
        const auto left = interpolate (sourceLeft, index, fraction, sourceLength) * gain;
        const auto right = interpolate (sourceRight, index, fraction, sourceLength) * gain;

        if (outputRight != nullptr)
        {
            outputLeft[i] += left;
            outputRight[i] += right;
        }
        else
        {
            outputLeft[i] += 0.5f * (left + right);
        }

        position += increment;
    }
}

void SampleVoice::updateEnvelope()
{
    envelope.setParameters ({ parameters.attack->load(),
                              parameters.decay->load(),
                              parameters.sustain->load(),
                              parameters.release->load() });
}

void SampleVoice::finishNote()
{
    envelope.reset();
    sample = nullptr;
    clearCurrentNote();
}
