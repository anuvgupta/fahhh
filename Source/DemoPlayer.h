#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <limits>
#include <vector>

/** One MIDI file flattened to notes timed in seconds, with the first note at zero. */
class DemoSong final : public juce::ReferenceCountedObject
{
public:
    using Ptr = juce::ReferenceCountedObjectPtr<DemoSong>;

    struct Note
    {
        double start = 0.0;
        double end = 0.0;
        int note = 0;
        /** Counts only the tracks that hold notes, so it can pick a colour. */
        int track = 0;
        float velocity = 0.0f;
    };

    struct Event
    {
        double time = 0.0;
        int note = 0;
        float velocity = 0.0f;
        bool isNoteOn = false;
    };

    /** Returns nullptr when the stream isn't a MIDI file or holds no notes. */
    static Ptr read (juce::InputStream&);

    /** Sorted by start time. */
    const std::vector<Note> notes;
    /** Sorted by time, with note-offs ahead of note-ons that share it. */
    const std::vector<Event> events;
    const double lengthSeconds;
    const double longestNoteSeconds;

private:
    DemoSong (std::vector<Note>, std::vector<Event>, double length, double longestNote);
};

/** Plays a DemoSong as two MIDI streams: its notes as written for a piano, and the same notes moved by
    octaves into a narrow range for the sampler, whose sample sounds wrong far from its root. */
class DemoPlayer
{
public:
    /** Playback starts this long before the first note, so the first notes have time to fall. */
    static constexpr double leadInSeconds = 2.5;

    static constexpr float minimumSpeed = 0.25f;
    static constexpr float maximumSpeed = 4.0f;

    /** The sampler's range always holds every pitch class. */
    static constexpr int minimumRangeSemitones = 11;

    void setSong (DemoSong::Ptr newSong);
    DemoSong::Ptr getSong() const;

    void setPlaying (bool shouldPlay)           { playing = shouldPlay; }
    bool isPlaying() const                      { return playing; }
    void rewind()                               { seek (-leadInSeconds); }

    /** Jumps to a time in the song. Notes already sounding at that time stay silent. */
    void seek (double songSeconds)              { seekTarget = songSeconds; }

    /** How fast the song's clock runs against real time; 1 plays the file as written. */
    void setSpeed (float newSpeed)              { speed = juce::jlimit (minimumSpeed, maximumSpeed, newSpeed); }
    float getSpeed() const                      { return speed; }

    /** Sets the notes the sampler's stream is kept between. */
    void setSamplerRange (int lowestNote, int highestNote);
    int getLowestSamplerNote() const            { return lowestSamplerNote; }
    int getHighestSamplerNote() const           { return highestSamplerNote; }

    /** Where the sampler plays a note of the song. */
    int getSamplerNote (int songNote) const;

    /** In the song's own time, whatever the speed. Negative during the lead-in. */
    double getPositionSeconds() const           { return position; }

    void prepare (double newSampleRate);

    /** Adds the song's next notes to both buffers. Call from the audio thread. */
    void process (juce::MidiBuffer& sampler, juce::MidiBuffer& piano, int numSamples);

private:
    /** Counts overlapping notes of one pitch, so the first note-off doesn't cut the others short. */
    class HeldNotes
    {
    public:
        void noteOn (juce::MidiBuffer&, int note, float velocity, int offset);
        void noteOff (juce::MidiBuffer&, int note, int offset);
        void releaseAll (juce::MidiBuffer&);

    private:
        std::array<int, 128> counts {};
    };

    // Every note goes out on the MPE master channel, which also plays in legacy mode.
    static constexpr int midiChannel = 1;

    mutable juce::SpinLock lock;
    DemoSong::Ptr song;
    std::atomic<bool> playing { false };
    /** Not a number when there is no seek to carry out. */
    std::atomic<double> seekTarget { std::numeric_limits<double>::quiet_NaN() };
    std::atomic<float> speed { 1.0f };
    std::atomic<int> lowestSamplerNote { 57 };
    std::atomic<int> highestSamplerNote { 84 };
    std::atomic<double> position { -leadInSeconds };

    // Audio thread only.
    DemoSong::Ptr activeSong;
    size_t nextEvent = 0;
    HeldNotes samplerNotes;
    HeldNotes pianoNotes;
    int activeLowestNote = 0;
    int activeHighestNote = 127;
    double sampleRate = 44100.0;
};
