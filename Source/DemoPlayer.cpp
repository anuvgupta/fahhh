#include "DemoPlayer.h"

namespace
{
/** Length given to a note-on that has no note-off. */
constexpr double unmatchedNoteSeconds = 0.25;

int moveIntoRange (int note, int lowest, int highest)
{
    while (note < lowest)
        note += 12;

    while (note > highest)
        note -= 12;

    return note;
}
}

DemoSong::DemoSong (std::vector<Note> songNotes, std::vector<Event> songEvents, double length, double longestNote)
    : notes (std::move (songNotes)),
      events (std::move (songEvents)),
      lengthSeconds (length),
      longestNoteSeconds (longestNote)
{
}

DemoSong::Ptr DemoSong::read (juce::InputStream& stream)
{
    juce::MidiFile file;

    if (! file.readFrom (stream))
        return nullptr;

    file.convertTimestampTicksToSeconds();

    std::vector<Note> notes;
    int tracksWithNotes = 0;

    for (int i = 0; i < file.getNumTracks(); ++i)
    {
        juce::MidiMessageSequence track (*file.getTrack (i));
        track.updateMatchedPairs();
        const auto notesBefore = notes.size();

        for (const auto* event : track)
        {
            const auto& message = event->message;

            if (! message.isNoteOn())
                continue;

            const auto start = message.getTimeStamp();
            const auto end = event->noteOffObject != nullptr ? event->noteOffObject->message.getTimeStamp()
                                                             : start + unmatchedNoteSeconds;

            notes.push_back ({ start, juce::jmax (start, end), message.getNoteNumber(), tracksWithNotes, message.getFloatVelocity() });
        }

        if (notes.size() > notesBefore)
            ++tracksWithNotes;
    }

    if (notes.empty())
        return nullptr;

    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });

    const auto firstStart = notes.front().start;
    double length = 0.0;
    double longestNote = 0.0;
    std::vector<Event> events;
    events.reserve (notes.size() * 2);

    for (auto& note : notes)
    {
        note.start -= firstStart;
        note.end -= firstStart;
        length = juce::jmax (length, note.end);
        longestNote = juce::jmax (longestNote, note.end - note.start);

        events.push_back ({ note.start, note.note, note.velocity, true });
        events.push_back ({ note.end, note.note, 0.0f, false });
    }

    std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
    {
        return a.time < b.time || (juce::exactlyEqual (a.time, b.time) && ! a.isNoteOn && b.isNoteOn);
    });

    return new DemoSong (std::move (notes), std::move (events), length, longestNote);
}

void DemoPlayer::setSong (DemoSong::Ptr newSong)
{
    const juce::SpinLock::ScopedLockType scopedLock (lock);
    song = std::move (newSong);
}

DemoSong::Ptr DemoPlayer::getSong() const
{
    const juce::SpinLock::ScopedLockType scopedLock (lock);
    return song;
}

void DemoPlayer::setSamplerRange (int lowestNote, int highestNote)
{
    const auto lowest = juce::jlimit (0, 127 - minimumRangeSemitones, lowestNote);
    lowestSamplerNote = lowest;
    highestSamplerNote = juce::jlimit (lowest + minimumRangeSemitones, 127, highestNote);
}

int DemoPlayer::getSamplerNote (int songNote) const
{
    return moveIntoRange (songNote, lowestSamplerNote, highestSamplerNote);
}

void DemoPlayer::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
}

void DemoPlayer::process (juce::MidiBuffer& sampler, juce::MidiBuffer& piano, int numSamples)
{
    const auto releaseHeldNotes = [&]
    {
        samplerNotes.releaseAll (sampler);
        pianoNotes.releaseAll (piano);
    };

    {
        const juce::SpinLock::ScopedTryLockType tryLock (lock);

        if (tryLock.isLocked() && activeSong != song)
        {
            activeSong = song;
            rewind();
        }
    }

    if (const auto target = seekTarget.exchange (std::numeric_limits<double>::quiet_NaN()); ! std::isnan (target))
    {
        releaseHeldNotes();
        position = target;
        nextEvent = 0;

        if (activeSong != nullptr)
        {
            const auto& events = activeSong->events;
            const auto next = std::lower_bound (events.begin(), events.end(), target,
                                                [] (const DemoSong::Event& event, double time) { return event.time < time; });
            nextEvent = (size_t) std::distance (events.begin(), next);
        }
    }

    if (activeSong == nullptr || ! playing)
    {
        releaseHeldNotes();
        return;
    }

    // Held sampler notes were placed with the old range, so their note-offs would miss them.
    if (const auto lowest = lowestSamplerNote.load(), highest = highestSamplerNote.load();
        lowest != activeLowestNote || highest != activeHighestNote)
    {
        samplerNotes.releaseAll (sampler);
        activeLowestNote = lowest;
        activeHighestNote = highest;
    }

    const auto blockStart = position.load();
    const auto songSecondsPerSample = (double) speed.load() / sampleRate;
    const auto blockEnd = blockStart + numSamples * songSecondsPerSample;
    const auto& events = activeSong->events;

    for (; nextEvent < events.size() && events[nextEvent].time < blockEnd; ++nextEvent)
    {
        const auto& event = events[nextEvent];
        const auto offset = juce::jlimit (0, numSamples - 1, juce::roundToInt ((event.time - blockStart) / songSecondsPerSample));
        const auto samplerNote = moveIntoRange (event.note, activeLowestNote, activeHighestNote);

        if (event.isNoteOn)
        {
            samplerNotes.noteOn (sampler, samplerNote, event.velocity, offset);
            pianoNotes.noteOn (piano, event.note, event.velocity, offset);
        }
        else
        {
            samplerNotes.noteOff (sampler, samplerNote, offset);
            pianoNotes.noteOff (piano, event.note, offset);
        }
    }

    position = blockEnd;

    if (nextEvent == events.size())
    {
        playing = false;
        rewind();
    }
}

void DemoPlayer::HeldNotes::noteOn (juce::MidiBuffer& midi, int note, float velocity, int offset)
{
    midi.addEvent (juce::MidiMessage::noteOn (midiChannel, note, velocity), offset);
    ++counts[(size_t) note];
}

void DemoPlayer::HeldNotes::noteOff (juce::MidiBuffer& midi, int note, int offset)
{
    auto& count = counts[(size_t) note];

    if (count > 0 && --count == 0)
        midi.addEvent (juce::MidiMessage::noteOff (midiChannel, note), offset);
}

void DemoPlayer::HeldNotes::releaseAll (juce::MidiBuffer& midi)
{
    for (int note = 0; note < 128; ++note)
        if (std::exchange (counts[(size_t) note], 0) > 0)
            midi.addEvent (juce::MidiMessage::noteOff (midiChannel, note), 0);
}
