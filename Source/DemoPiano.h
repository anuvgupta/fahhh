#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>

/** A small synthesised piano that plays the demo song's notes as written, underneath the sample. */
class DemoPiano
{
public:
    DemoPiano();

    /** A linear gain from 0, which silences the piano, to 1. */
    void setLevel (float newLevel)              { level = juce::jlimit (0.0f, 1.0f, newLevel); }
    float getLevel() const                      { return level; }

    void prepare (double sampleRate, int blockSize);

    /** Plays the MIDI and adds the result to every channel of the output. Call from the audio thread. */
    void render (juce::AudioBuffer<float>& output, const juce::MidiBuffer&, int numSamples);

private:
    static constexpr int numVoices = 48;

    juce::Synthesiser synth;
    juce::AudioBuffer<float> scratch;
    std::atomic<float> level { 0.5f };
    float renderedLevel = 0.5f;
};
