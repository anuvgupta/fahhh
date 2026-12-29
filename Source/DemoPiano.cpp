#include "DemoPiano.h"

namespace
{
constexpr int maxPartials = 12;
constexpr double nyquistMargin = 0.45;
/** How far each partial is stretched above its harmonic, as a piano string's stiffness does. */
constexpr double inharmonicity = 0.0004;
/** The decay time constant of middle C's fundamental. It halves every two octaves up. */
constexpr double middleCDecaySeconds = 1.8;
constexpr double attackSeconds = 0.003;
constexpr double releaseSeconds = 0.09;
constexpr float voiceGain = 0.3f;
constexpr float silence = 1.0e-4f;

struct PianoSound final : public juce::SynthesiserSound
{
    bool appliesToNote (int) override       { return true; }
    bool appliesToChannel (int) override    { return true; }
};

/** Sums decaying sine partials. Each partial is a phasor whose per-sample rotation also shrinks it. */
class PianoVoice final : public juce::SynthesiserVoice
{
public:
    bool canPlaySound (juce::SynthesiserSound* sound) override
    {
        return dynamic_cast<PianoSound*> (sound) != nullptr;
    }

    void startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int) override
    {
        const auto sampleRate = getSampleRate();
        const auto frequency = juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
        const auto decaySeconds = middleCDecaySeconds * std::pow (2.0, (60 - midiNoteNumber) / 24.0);

        numPartials = 0;

        for (int harmonic = 1; harmonic <= maxPartials; ++harmonic)
        {
            const auto partialFrequency = frequency * harmonic * std::sqrt (1.0 + inharmonicity * harmonic * harmonic);

            if (partialFrequency > sampleRate * nyquistMargin)
                break;

            // Higher partials die away sooner, and soft notes have weaker ones.
            const auto shrink = std::exp (-(1.0 + 0.5 * (harmonic - 1)) / (decaySeconds * sampleRate));
            const auto angle = juce::MathConstants<double>::twoPi * partialFrequency / sampleRate;

            auto& partial = partials[(size_t) numPartials++];
            partial.real = std::pow ((float) harmonic, velocity - 2.0f);
            partial.imaginary = 0.0f;
            partial.rotationReal = (float) (shrink * std::cos (angle));
            partial.rotationImaginary = (float) (shrink * std::sin (angle));
        }

        gain = velocity * voiceGain;
        attack = 0.0f;
        attackStep = (float) (1.0 / (attackSeconds * sampleRate));
        release = 1.0f;
        releaseStep = (float) std::exp (-1.0 / (releaseSeconds * sampleRate));
        releasing = false;
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff)
            releasing = true;
        else
            finishNote();
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples) override
    {
        if (numPartials == 0)
            return;

        auto* samples = output.getWritePointer (0, startSample);

        for (int i = 0; i < numSamples; ++i)
        {
            auto sum = 0.0f;

            for (int p = 0; p < numPartials; ++p)
            {
                auto& partial = partials[(size_t) p];
                const auto real = partial.real * partial.rotationReal - partial.imaginary * partial.rotationImaginary;
                partial.imaginary = partial.real * partial.rotationImaginary + partial.imaginary * partial.rotationReal;
                partial.real = real;
                sum += partial.imaginary;
            }

            attack = juce::jmin (1.0f, attack + attackStep);

            if (releasing)
                release *= releaseStep;

            samples[i] += sum * gain * attack * release;
        }

        const auto& fundamental = partials[0];
        const auto fundamentalLevel = std::sqrt (fundamental.real * fundamental.real + fundamental.imaginary * fundamental.imaginary);

        if (fundamentalLevel * release < silence)
            finishNote();
    }

    using juce::SynthesiserVoice::renderNextBlock;

private:
    struct Partial
    {
        float real = 0.0f;
        float imaginary = 0.0f;
        float rotationReal = 0.0f;
        float rotationImaginary = 0.0f;
    };

    void finishNote()
    {
        numPartials = 0;
        clearCurrentNote();
    }

    std::array<Partial, maxPartials> partials;
    int numPartials = 0;
    float gain = 0.0f;
    float attack = 0.0f;
    float attackStep = 0.0f;
    float release = 1.0f;
    float releaseStep = 0.0f;
    bool releasing = false;
};
}

DemoPiano::DemoPiano()
{
    synth.addSound (new PianoSound());

    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new PianoVoice());
}

void DemoPiano::prepare (double sampleRate, int blockSize)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    scratch.setSize (1, blockSize);
    renderedLevel = level;
}

void DemoPiano::render (juce::AudioBuffer<float>& output, const juce::MidiBuffer& midi, int numSamples)
{
    // Only a host that sends more samples than it promised gets here.
    if (numSamples > scratch.getNumSamples())
        scratch.setSize (1, numSamples, false, false, true);

    scratch.clear (0, 0, numSamples);
    synth.renderNextBlock (scratch, midi, 0, numSamples);

    const auto targetLevel = level.load();

    for (int channel = 0; channel < output.getNumChannels(); ++channel)
        output.addFromWithRamp (channel, 0, scratch.getReadPointer (0), numSamples, renderedLevel, targetLevel);

    renderedLevel = targetLevel;
}
