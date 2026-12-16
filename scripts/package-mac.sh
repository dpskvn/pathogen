#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Packages the macOS plugin build into an installer: dist/Pathogen-<version>-macOS.pkg,
# letting the user pick Audio Unit, VST3 and the standalone app.
#
# Usage: scripts/package-mac.sh <JUCE artefacts dir, e.g. build/plugin/plugin/Pathogen_artefacts/Release>
#
# Unsigned unless MAC_SIGN=1, which signs with the "Developer ID Application" and
# "Developer ID Installer" identities found in the keychain. Notarizes and staples too
# when NOTARY_KEY_PATH (an App Store Connect .p8 key), NOTARY_KEY_ID and NOTARY_ISSUER are set.
set -euo pipefail
cd "$(dirname "$0")/.."
export COPYFILE_DISABLE=1 # no AppleDouble (._*) files where avoidable
ART="$1"
VERSION="$(cat VERSION)"
ID_PREFIX="com.dpaskvan.pathogen"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p dist "$WORK/bundles" "$WORK/pkgs" "$WORK/res"

# kind | bundle | install folder | installer choice title
COMPONENTS=(
    "au|Pathogen.component|/Library/Audio/Plug-Ins/Components|Audio Unit"
    "vst3|Pathogen.vst3|/Library/Audio/Plug-Ins/VST3|VST3"
    "app|Pathogen.app|/Applications|Standalone app"
)
src_of() { case "$1" in au) echo "$ART/AU";; vst3) echo "$ART/VST3";; app) echo "$ART/Standalone";; esac; }

for c in "${COMPONENTS[@]}"; do
    IFS='|' read -r kind bundle _ _ <<<"$c"
    ditto --noextattr --noqtn "$(src_of "$kind")/$bundle" "$WORK/bundles/$bundle"
    archs="$(lipo -archs "$WORK/bundles/$bundle/Contents/MacOS/Pathogen")"
    echo "$bundle: $archs"
done

notarize() { # <file>: submit, wait, fail with the log unless accepted
    local out id status
    out="$(xcrun notarytool submit "$1" --key "$NOTARY_KEY_PATH" --key-id "$NOTARY_KEY_ID" \
        --issuer "$NOTARY_ISSUER" --wait --timeout 1h --output-format json)"
    id="$(plutil -extract id raw - <<<"$out")"
    status="$(plutil -extract status raw - <<<"$out")"
    echo "notarization of $(basename "$1"): $status ($id)"
    if [ "$status" != "Accepted" ]; then
        xcrun notarytool log "$id" --key "$NOTARY_KEY_PATH" --key-id "$NOTARY_KEY_ID" --issuer "$NOTARY_ISSUER"
        exit 1
    fi
}

SIGNED=0
NOTARIZE=0
if [ "${MAC_SIGN:-0}" = 1 ]; then
    # (|| true: with pipefail a missing identity would otherwise end the script before the message below)
    APP_ID="$(security find-identity -v -p codesigning | grep -o '"Developer ID Application: [^"]*"' | head -1 | tr -d '"' || true)"
    INST_ID="$(security find-identity -v | grep -o '"Developer ID Installer: [^"]*"' | head -1 | tr -d '"' || true)"
    echo "signing identities: Developer ID Application $([ -n "$APP_ID" ] && echo found || echo MISSING)," \
        "Developer ID Installer $([ -n "$INST_ID" ] && echo found || echo MISSING)"
    [ -n "$APP_ID" ] || { echo "error: no Developer ID Application identity in the keychain" >&2; exit 1; }
    [ -n "$INST_ID" ] || { echo "error: no Developer ID Installer identity in the keychain" >&2; exit 1; }
    for c in "${COMPONENTS[@]}"; do
        IFS='|' read -r _ bundle _ _ <<<"$c"
        codesign --force --timestamp --options runtime --sign "$APP_ID" "$WORK/bundles/$bundle"
        codesign --verify --strict --verbose=2 "$WORK/bundles/$bundle"
    done
    SIGNED=1
    if [ -n "${NOTARY_KEY_PATH:-}" ] && [ -n "${NOTARY_KEY_ID:-}" ] && [ -n "${NOTARY_ISSUER:-}" ]; then
        NOTARIZE=1
        # Notarize the bundles themselves and staple them, so a DAW that loads the plugin
        # offline still finds the ticket; the installer is notarized separately below.
        (cd "$WORK/bundles" && ditto -c -k --keepParent Pathogen.component au.zip &&
            ditto -c -k --keepParent Pathogen.vst3 vst3.zip && ditto -c -k --keepParent Pathogen.app app.zip &&
            zip -q -0 ../bundles.zip au.zip vst3.zip app.zip && rm au.zip vst3.zip app.zip)
        notarize "$WORK/bundles.zip"
        for c in "${COMPONENTS[@]}"; do
            IFS='|' read -r _ bundle _ _ <<<"$c"
            xcrun stapler staple "$WORK/bundles/$bundle"
        done
    fi
fi

# One component package per bundle, installed in place (never relocated to another copy).
CHOICES="" REFS="" OUTLINE=""
for c in "${COMPONENTS[@]}"; do
    IFS='|' read -r kind bundle dest title <<<"$c"
    root="$WORK/root-$kind"
    mkdir -p "$root$dest"
    ditto --noextattr --noqtn "$WORK/bundles/$bundle" "$root$dest/$bundle"
    xattr -cr "$root"
    pkgbuild --analyze --root "$root" "$WORK/$kind.plist" >/dev/null
    plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$kind.plist"
    pkgbuild --quiet --root "$root" --component-plist "$WORK/$kind.plist" --identifier "$ID_PREFIX.$kind" \
        --version "$VERSION" --install-location / "$WORK/pkgs/pathogen-$kind.pkg"
    OUTLINE+="        <line choice=\"$kind\"/>"$'\n'
    CHOICES+="    <choice id=\"$kind\" title=\"$title\" description=\"Installs $bundle in $dest\"><pkg-ref id=\"$ID_PREFIX.$kind\"/></choice>"$'\n'
    REFS+="    <pkg-ref id=\"$ID_PREFIX.$kind\" version=\"$VERSION\" onConclusion=\"none\">pathogen-$kind.pkg</pkg-ref>"$'\n'
done

cp plugin/LICENSE "$WORK/res/LICENSE.txt"
cat >"$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>Pathogen $VERSION</title>
    <license file="LICENSE.txt"/>
    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_localSystem="true"/>
    <choices-outline>
$OUTLINE    </choices-outline>
$CHOICES$REFS</installer-gui-script>
XML

if [ "$SIGNED" = 1 ]; then
    OUT="dist/Pathogen-$VERSION-macOS.pkg"
    productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" --resources "$WORK/res" \
        --sign "$INST_ID" --timestamp "$OUT"
else
    OUT="dist/Pathogen-$VERSION-macOS-unsigned.pkg"
    productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" --resources "$WORK/res" "$OUT"
fi
if [ "$NOTARIZE" = 1 ]; then
    notarize "$OUT"
    xcrun stapler staple "$OUT"
    spctl --assess --type install --verbose=2 "$OUT"
fi
# AppleDouble entries carry extended attributes (e.g. macOS's protected com.apple.provenance on
# locally built files); Installer turns them back into attributes, so they are only reported.
for p in "$WORK"/pkgs/*.pkg; do
    n="$(pkgutil --payload-files "$p" | grep -c '/\._' || true)"
    [ "$n" = 0 ] || echo "note: $(basename "$p") carries $n AppleDouble attribute entries"
done
echo "Built $OUT (signed: $SIGNED, notarized: $NOTARIZE)"
