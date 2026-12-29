#include "DemoRoll.h"

namespace
{
const juce::Colour rollBackground { 0xff0e0c12 };
const juce::Colour octaveLine { 0xff221f2b };
const juce::Colour hintText { 0xff9a94a6 };

/** One colour per track, starting with the plugin's accent. */
const std::array<juce::Colour, 5> trackColours { juce::Colour { 0xffff5a36 },
                                                 juce::Colour { 0xffffc145 },
                                                 juce::Colour { 0xff4fc3f7 },
                                                 juce::Colour { 0xffb388ff },
                                                 juce::Colour { 0xff69f0ae } };

constexpr float minimumNoteHeight = 3.0f;
constexpr float noteCornerSize = 2.0f;
constexpr float writtenNoteAlpha = 0.3f;
}

DemoRoll::DemoRoll (const DemoPlayer& playerToShow, const juce::MidiKeyboardComponent& keyboardToAlignWith)
    : player (playerToShow),
      keyboard (keyboardToAlignWith)
{
    setOpaque (true);
    setInterceptsMouseClicks (false, false);
}

void DemoRoll::paint (juce::Graphics& g)
{
    g.fillAll (rollBackground);

    const auto lowestKey = keyboard.getRangeStart();
    const auto highestKey = keyboard.getRangeEnd();
    const auto height = (float) getHeight();

    g.setColour (octaveLine);

    for (int key = lowestKey; key <= highestKey; ++key)
        if (key % 12 == 0)
            g.fillRect (keyboard.getRectangleForKey (key).getX(), 0.0f, 1.0f, height);

    const auto song = player.getSong();

    if (song == nullptr)
    {
        g.setColour (hintText);
        g.setFont (juce::FontOptions (15.0f));
        g.drawText ("Drop a MIDI file here, or use Load MIDI...", getLocalBounds(), juce::Justification::centred);
        return;
    }

    // The bottom edge is now, and the top edge is one lead-in ahead.
    const auto now = player.getPositionSeconds();
    const auto horizon = now + DemoPlayer::leadInSeconds;
    const auto pixelsPerSecond = height / (float) DemoPlayer::leadInSeconds;

    const auto& notes = song->notes;
    const auto firstCandidate = std::lower_bound (notes.begin(), notes.end(), now - song->longestNoteSeconds,
                                                  [] (const DemoSong::Note& note, double time) { return note.start < time; });

    const auto drawNotes = [&] (bool asWritten)
    {
        // Black-key notes go on top, the way the black keys sit on the white ones.
        for (const auto drawBlackKeys : { false, true })
        {
            for (auto note = firstCandidate; note != notes.end() && note->start < horizon; ++note)
            {
                const auto keyNumber = asWritten ? note->note : player.getSamplerNote (note->note);

                if (note->end <= now || keyNumber < lowestKey || keyNumber > highestKey
                    || juce::MidiMessage::isMidiNoteBlack (keyNumber) != drawBlackKeys)
                    continue;

                const auto key = keyboard.getRectangleForKey (keyNumber);
                const auto bottom = juce::jmin (height, height - (float) (note->start - now) * pixelsPerSecond);
                const auto top = juce::jmin (bottom - minimumNoteHeight, height - (float) (note->end - now) * pixelsPerSecond);

                auto colour = trackColours[(size_t) note->track % trackColours.size()];

                if (drawBlackKeys)
                    colour = colour.darker (0.35f);

                if (asWritten)
                    colour = colour.withMultipliedSaturation (0.5f).withAlpha (writtenNoteAlpha);
                else if (note->start <= now)
                    colour = colour.brighter (0.5f);

                g.setColour (colour);
                g.fillRoundedRectangle (key.getX() + 0.5f, top, juce::jmax (1.0f, key.getWidth() - 1.0f), bottom - top, noteCornerSize);
            }
        }
    };

    if (showsWrittenNotes)
        drawNotes (true);

    drawNotes (false);
}
