# fahhh

A pitched sampler instrument for macOS, built with JUCE 9. It opens with the FAHHH clip and plays any audio file you load into it. It ships as an Audio Unit, a VST3 and a standalone app.

## Playing it

- 16-voice polyphony. The sample is resampled for each note, so higher notes are shorter.
- Load your own sample with the "Load sample..." button or by dropping an audio file on the window. WAV, AIFF, FLAC, Ogg Vorbis and MP3 are supported, up to 60 seconds. "Default" brings the FAHHH clip back.
- Root sets the note at which the sample plays unshifted. The FAHHH clip sits on B4 (MIDI note 71).
- Other controls: attack, decay, sustain, release, tune (±24 semitones), fine (±100 cents) and gain.
- Pitch bend is ±2 semitones.
- MPE controllers get per-note pitch bend (±48 semitones by default) on channels 2 to 16, with channel 1 as the master channel. The MPE switch turns this off, which makes every channel bend ±2 semitones.
- The on-screen keyboard plays notes with the mouse.

A loaded sample is saved with the project by file path, so the file must stay where it was. If it is missing, the plugin falls back to the default clip.

## Demo mode

The Demo switch opens a piano roll above the keyboard and plays a MIDI file through the plugin, with the notes falling onto the keys they play.

- Load a song with "Load MIDI..." or by dropping a `.mid` file on the window, then press Play. Rewind goes back to the start, and the bar under the buttons jumps to any point in the song.
- The speed slider plays the song from 0.25x to 4x without changing the file. Double-click it to go back to 1x.
- Every track plays the loaded sample, and each track gets its own colour. The keyboard shows its whole range, MIDI notes 24 to 108; notes outside it still sound but aren't drawn.
- Range sets the notes the sample plays between. Notes outside it move in by whole octaves, because a sample sounds wrong far from its root. It starts at MIDI notes 57 to 84 and can't be narrower than an octave.
- Piano sets the level of a built-in synthesised piano that plays the song as written under the sample. While it is up, the roll shows the written notes dimmed behind the sample's notes.
- Playback runs on its own clock, not the host's transport.
- While demo mode is on, a limiter holds the output's peaks 1 dB under full scale, since a dense song would otherwise clip.

The song is saved with the project by file path, like a loaded sample, along with the speed, range and piano level. No song is bundled.

## Building

Requires Xcode, CMake 3.22 or later and Ninja.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

CMake downloads JUCE 9.0.7. To use a local JUCE checkout instead, add `-DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE`.

The build produces universal (arm64 and x86_64) binaries in `build/Fahhh_artefacts/Release/` and copies the AU and VST3 into `~/Library/Audio/Plug-Ins/`. Add `-DFAHHH_INSTALL_PLUGINS=OFF` to skip the copy.

The default clip is embedded in the binary. To embed a different one, add `-DFAHHH_DEFAULT_SAMPLE=/path/to/file.wav`. To embed none, add `-DFAHHH_DEFAULT_SAMPLE=`; the plugin then starts empty.

## Releasing

`scripts/release.sh` builds the plugin, signs it with Developer ID, packages `build/release/Fahhh-<version>.pkg` and notarizes it. The installer puts the AU and VST3 in `/Library/Audio/Plug-Ins/` and the app in `/Applications`, and opens on any Mac without warnings.

It needs "Developer ID Application" and "Developer ID Installer" certificates in the keychain and an App Store Connect API key:

```bash
ASC_KEY_ID=<key id> ASC_ISSUER_ID=<issuer id> ./scripts/release.sh
```

The key file is read from `~/.appstoreconnect/private_keys/AuthKey_<key id>.p8`, or from the path in `ASC_KEY_FILE`.

A plain build is only ad-hoc signed. To use one on another Mac, copy the files into place and clear the quarantine flag once:

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/Fahhh.component ~/Library/Audio/Plug-Ins/VST3/Fahhh.vst3 /Applications/Fahhh.app
```

## Licence

AGPLv3. See [LICENSE](LICENSE).
