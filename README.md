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
