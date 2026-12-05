#!/usr/bin/env bash
# Sign, package and (optionally) notarize the macOS plugin bundles.
# Called by .github/workflows/build.yml; can also be run locally on a Mac.
#
# Inputs (environment):
#   ARTEFACTS            dir with VST3/, AU/, Standalone/ from the CMake build
#   OUT                  output dir for the .pkg / .zip
#   VERSION              version string
#   APP_IDENTITY         "Developer ID Application: Name (TEAMID)"  (empty = unsigned)
#   INSTALLER_IDENTITY   "Developer ID Installer: Name (TEAMID)"    (optional)
#   APPLE_ID, APPLE_APP_PASSWORD, APPLE_TEAM_ID   for notarization  (optional)
#   BUNDLES_PRESIGNED    1 = the bundles were already signed (and notarized/stapled) by
#                        scripts/ci-codesign.sh + ci-notarize.sh: leave their signatures alone
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail

: "${ARTEFACTS:?}" "${OUT:?}" "${VERSION:?}"
mkdir -p "$OUT"
STAGE=$(mktemp -d)
VST3="$ARTEFACTS/VST3/Tincture.vst3"
AU="$ARTEFACTS/AU/Tincture.component"
APP="$ARTEFACTS/Standalone/Tincture.app"

sign() {
  codesign --force --timestamp --options runtime --sign "$APP_IDENTITY" "$1"
  codesign --verify --strict --verbose=2 "$1"
}

if [[ "${BUNDLES_PRESIGNED:-}" == "1" ]]; then
  for b in "$VST3" "$AU" "$APP"; do codesign -dv "$b" 2>&1 | grep -E "Authority=|TeamIdentifier" | head -2 || true; done
elif [[ -n "${APP_IDENTITY:-}" ]]; then
  for b in "$VST3" "$AU" "$APP"; do sign "$b"; done
else
  echo "::warning::No signing identity configured - building UNSIGNED bundles."
fi

# Plain zip of the bundles (handy for manual installs)
ditto -c -k --keepParent "$VST3" "$OUT/Tincture-$VERSION-VST3.zip"
ditto -c -k --keepParent "$AU"   "$OUT/Tincture-$VERSION-AU.zip"

# Installer package: VST3 + AU to the system plug-in folders
mkdir -p "$STAGE/vst3" "$STAGE/au"
ditto "$VST3" "$STAGE/vst3/Tincture.vst3"
ditto "$AU"   "$STAGE/au/Tincture.component"
pkgbuild --root "$STAGE/vst3" --identifier org.tincture.drumsynth.vst3 --version "$VERSION" \
         --install-location /Library/Audio/Plug-Ins/VST3 "$STAGE/vst3.pkg"
pkgbuild --root "$STAGE/au" --identifier org.tincture.drumsynth.au --version "$VERSION" \
         --install-location /Library/Audio/Plug-Ins/Components "$STAGE/au.pkg"
cat > "$STAGE/dist.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Tincture $VERSION</title>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <choices-outline>
    <line choice="vst3"/>
    <line choice="au"/>
  </choices-outline>
  <choice id="vst3" title="VST3 plug-in"><pkg-ref id="org.tincture.drumsynth.vst3"/></choice>
  <choice id="au" title="Audio Unit plug-in"><pkg-ref id="org.tincture.drumsynth.au"/></choice>
  <pkg-ref id="org.tincture.drumsynth.vst3">vst3.pkg</pkg-ref>
  <pkg-ref id="org.tincture.drumsynth.au">au.pkg</pkg-ref>
</installer-gui-script>
XML
PKG="$OUT/Tincture-$VERSION-macOS.pkg"
if [[ -n "${INSTALLER_IDENTITY:-}" ]]; then
  productbuild --distribution "$STAGE/dist.xml" --package-path "$STAGE" --sign "$INSTALLER_IDENTITY" --timestamp "$PKG"
else
  productbuild --distribution "$STAGE/dist.xml" --package-path "$STAGE" "$PKG"
fi

# Notarize (needs a signed installer and an app-specific password)
if [[ -n "${APP_IDENTITY:-}" && -n "${INSTALLER_IDENTITY:-}" && -n "${APPLE_ID:-}" && -n "${APPLE_APP_PASSWORD:-}" && -n "${APPLE_TEAM_ID:-}" ]]; then
  xcrun notarytool submit "$PKG" --apple-id "$APPLE_ID" --password "$APPLE_APP_PASSWORD" \
        --team-id "$APPLE_TEAM_ID" --wait
  xcrun stapler staple "$PKG"
  spctl --assess --type install --verbose=2 "$PKG"
else
  echo "::warning::Notarization skipped (needs installer identity and APPLE_ID / APPLE_APP_PASSWORD / APPLE_TEAM_ID)."
fi
rm -rf "$STAGE"
ls -la "$OUT"
