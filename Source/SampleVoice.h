#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>

/** One loaded sample. */
class SampleData final : public juce::ReferenceCountedObject
{
public:
    using Ptr = juce::ReferenceCountedObjectPtr<SampleData>;

    SampleData (juce::AudioBuffer<float> sampleData, double sampleRate);

    const juce::AudioBuffer<float> data;
    const double sourceSampleRate;
};

/** Holds the sample that new notes play. It can be replaced while the audio thread is running. */
class SampleSlot
{
public:
    void set (SampleData::Ptr newSample);
    SampleData::Ptr get() const;

private:
    mutable juce::SpinLock lock;
    SampleData::Ptr sample;
};

/** Live parameter values shared by every voice. */
struct VoiceParameters
{
    std::atomic<float>* attack = nullptr;
    std::atomic<float>* decay = nullptr;
    std::atomic<float>* sustain = nullptr;
    std::atomic<float>* release = nullptr;
    /** The MIDI note at which the sample sounds unshifted. */
    std::atomic<float>* root = nullptr;
    std::atomic<float>* tune = nullptr;
    std::atomic<float>* fine = nullptr;
};

/** Plays the slot's sample resampled to the held note and its pitch bend, shaped by an ADSR envelope. */
class SampleVoice final : public juce::MPESynthesiserVoice
{
public:
    SampleVoice (const VoiceParameters& parametersToUse, const SampleSlot& slotToPlay);

    void noteStarted() override;
    void noteStopped (bool allowTailOff) override;
    void notePitchbendChanged() override {}
    void notePressureChanged() override {}
    void noteTimbreChanged() override {}
    void noteKeyStateChanged() override {}
    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;
    using juce::MPESynthesiserVoice::renderNextBlock;

private:
    void updateEnvelope();
    void finishNote();

    const VoiceParameters parameters;
    const SampleSlot& slot;
    SampleData::Ptr sample;
    juce::ADSR envelope;
    double position = 0.0;
    float level = 0.0f;
};
