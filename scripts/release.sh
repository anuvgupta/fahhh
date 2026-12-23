#!/bin/bash
# Builds, signs and notarizes a macOS installer for Fahhh.
#
# Needs "Developer ID Application" and "Developer ID Installer" certificates in the keychain, and an
# App Store Connect API key: ASC_KEY_ID and ASC_ISSUER_ID in the environment, with the key file at
# ~/.appstoreconnect/private_keys/AuthKey_<ASC_KEY_ID>.p8 (or its path in ASC_KEY_FILE).
# Extra arguments are passed to the CMake configure step.
set -euo pipefail
cd "$(dirname "$0")/.."

: "${ASC_KEY_ID:?set ASC_KEY_ID}" "${ASC_ISSUER_ID:?set ASC_ISSUER_ID}"
key_file=${ASC_KEY_FILE:-$HOME/.appstoreconnect/private_keys/AuthKey_$ASC_KEY_ID.p8}
app_identity=${FAHHH_APP_IDENTITY:-Developer ID Application}
installer_identity=${FAHHH_INSTALLER_IDENTITY:-Developer ID Installer}

build=build/release
artefacts=$build/Fahhh_artefacts/Release
stage=$build/stage
version=$(sed -nE 's/^project\(Fahhh VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
package=$build/Fahhh-$version.pkg

cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DFAHHH_INSTALL_PLUGINS=OFF "$@"
cmake --build "$build"

rm -rf "$stage"
mkdir -p "$stage/Library/Audio/Plug-Ins/Components" "$stage/Library/Audio/Plug-Ins/VST3" "$stage/Applications"
ditto "$artefacts/AU/Fahhh.component" "$stage/Library/Audio/Plug-Ins/Components/Fahhh.component"
ditto "$artefacts/VST3/Fahhh.vst3" "$stage/Library/Audio/Plug-Ins/VST3/Fahhh.vst3"
ditto "$artefacts/Standalone/Fahhh.app" "$stage/Applications/Fahhh.app"

for bundle in "$stage/Library/Audio/Plug-Ins/Components/Fahhh.component" \
              "$stage/Library/Audio/Plug-Ins/VST3/Fahhh.vst3" \
              "$stage/Applications/Fahhh.app"; do
    codesign --force --timestamp --options runtime --sign "$app_identity" "$bundle"
    codesign --verify --strict "$bundle"
done

# Stop the installer from "relocating" the bundles onto copies found elsewhere on the disk.
components=$build/components.plist
pkgbuild --analyze --root "$stage" "$components" > /dev/null
index=0
while /usr/libexec/PlistBuddy -c "Set :$index:BundleIsRelocatable false" "$components" 2> /dev/null; do
    index=$((index + 1))
done

pkgbuild --root "$stage" \
         --component-plist "$components" \
         --install-location / \
         --identifier com.anuvgupta.fahhh.pkg \
         --version "$version" \
         --sign "$installer_identity" \
         --timestamp \
         "$package"

xcrun notarytool submit "$package" --key "$key_file" --key-id "$ASC_KEY_ID" --issuer "$ASC_ISSUER_ID" --wait
xcrun stapler staple "$package"
spctl --assess --type install -vv "$package"

echo "Release installer: $package"
