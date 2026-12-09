#!/bin/bash
# Builds a macOS installer package for ArtFreq (by AnyMeans), one per product the store sells.
#
#   installer/macos/build-pkg.sh <build-dir> <output-dir> [version] [edition]
#
# <edition> (or ARTFREQ_EDITION; default pro) is what the buyer bought:
#   artfreq  <output-dir>/ArtFreq-<version>-macOS.pkg, "ArtFreq": the instrument only.
#   pro      <output-dir>/ArtFreq-Pro-<version>-macOS.pkg, "ArtFreq Pro": the instrument and
#            "ArtFreq FX", the effect (each a choice of its own, both on by default).
# Each is a standard Apple installer with a welcome page, the licence (the EULA and the privacy
# policy), and a conclusion page with the first steps, in the edition's words. Each plug-in goes
# in both formats: the VST3 into /Library/Audio/Plug-Ins/VST3 and the Audio Unit (.component, for
# Logic Pro and GarageBand) into /Library/Audio/Plug-Ins/Components. Then it offers to move the
# downloaded installer to the Trash. Both editions use the same component packages (the same
# identifiers, com.anymeans.artfreq.vst3/.au and com.anymeans.artfreqfx.vst3/.au), so either one
# upgrades what the other installed. The version defaults to the one in CMakeLists.txt
# (project(ArtFreq VERSION x.y.z)); pass "" for it to give an edition only.
#
# <build-dir> is a CMake build folder with a Release build of the ArtFreq target (and, for pro,
# the ArtFreqFX target), i.e. one that contains ArtFreq_artefacts/Release/VST3/ArtFreq.vst3 and
# .../AU/ArtFreq.component (and ArtFreqFX_artefacts/Release/VST3/ArtFreq FX.vst3 and
# .../AU/ArtFreq FX.component). macOS only (pkgbuild, productbuild).
#
# Signing (the release build sets these; without them the package is unsigned, for local tests):
#   ARTFREQ_INSTALLER_IDENTITY  e.g. "Developer ID Installer: SELFIAT LLC (2UX2878V62)": productbuild
#                               signs the package with it (with a secure timestamp).
#   ARTFREQ_KEYCHAIN            the keychain that holds the identities (optional).
#   ARTFREQ_REQUIRE_DEVELOPER_ID=1  the plug-ins must already carry a Developer ID Application
#                               signature with the hardened runtime: never re-signed ad hoc here.
# Notarising is a separate step (installer/macos/notarize.sh), after this script.
set -euo pipefail

USAGE="usage: build-pkg.sh <build-dir> <output-dir> [version] [artfreq | pro]"
BUILD_DIR="${1:?$USAGE}"
OUT_DIR="${2:?$USAGE}"
VERSION="${3:-}"
EDITION="${4:-${ARTFREQ_EDITION:-pro}}"

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"

die()
{
    echo "build-pkg.sh: $*" >&2
    exit 1
}

for tool in pkgbuild productbuild ditto codesign xattr lipo /usr/libexec/PlistBuddy; do
    command -v "$tool" > /dev/null 2>&1 || die "$tool not found (this script runs on macOS only)"
done

if [ -z "$VERSION" ]; then
    VERSION=$(sed -nE 's/^project\(ArtFreq VERSION ([0-9.]+).*/\1/p' "$REPO/CMakeLists.txt")
fi
# Digits and dots only: the version also goes into file names and through sed below.
[[ "$VERSION" =~ ^[0-9]+(\.[0-9]+)*$ ]] || die "could not determine a version (got '$VERSION')"

# The edition: its name (the installer's title), its file and its plug-ins: bundle name (it has
# a space in the effect's), CMake target, package id's stem.
case "$EDITION" in
    artfreq)
        TITLE="ArtFreq"
        PKG_NAME="ArtFreq-$VERSION-macOS.pkg"
        PLUGINS=(
            "ArtFreq|ArtFreq|com.anymeans.artfreq"
        )
        ;;
    pro)
        TITLE="ArtFreq Pro"
        PKG_NAME="ArtFreq-Pro-$VERSION-macOS.pkg"
        PLUGINS=(
            "ArtFreq|ArtFreq|com.anymeans.artfreq"
            "ArtFreq FX|ArtFreqFX|com.anymeans.artfreqfx"
        )
        ;;
    *)
        die "unknown edition '$EDITION' (artfreq or pro)"
        ;;
esac
if [ "$EDITION" = "pro" ]; then OTHER_EDITION=artfreq; else OTHER_EDITION=pro; fi
echo "Building the $TITLE installer ($PKG_NAME)"

# The two formats of each: the build's folder, the bundle's extension, the end of the package's
# id and file name, and where it is installed.
FORMATS=(
    "VST3|vst3|vst3|/Library/Audio/Plug-Ins/VST3"
    "AU|component|au|/Library/Audio/Plug-Ins/Components"
)

for entry in "${PLUGINS[@]}"; do
    IFS='|' read -r NAME TARGET _ <<< "$entry"
    for format in "${FORMATS[@]}"; do
        IFS='|' read -r FOLDER EXTENSION _ _ <<< "$format"
        PLUGIN="$BUILD_DIR/${TARGET}_artefacts/Release/$FOLDER/$NAME.$EXTENSION"
        [ -f "$PLUGIN/Contents/MacOS/$NAME" ] || die "missing plug-in: $PLUGIN (build the $TARGET target in Release first)"
        [ -f "$PLUGIN/Contents/Info.plist" ] || die "not a complete bundle (no Info.plist): $PLUGIN"
    done
done

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/pkgs" "$WORK/scripts" "$WORK/resources" "$OUT_DIR"

plist_set_false()
{
    /usr/libexec/PlistBuddy -c "Set $2 false" "$1" 2> /dev/null \
        || /usr/libexec/PlistBuddy -c "Add $2 bool false" "$1"
}

# One component package per plug-in and format (the installer offers each plug-in as a choice,
# which installs both of its formats).
for entry in "${PLUGINS[@]}"; do
  for format in "${FORMATS[@]}"; do
    IFS='|' read -r NAME TARGET IDENTIFIER_STEM <<< "$entry"
    IFS='|' read -r FOLDER EXTENSION SUFFIX LOCATION <<< "$format"
    PLUGIN="$BUILD_DIR/${TARGET}_artefacts/Release/$FOLDER/$NAME.$EXTENSION"
    IDENTIFIER="$IDENTIFIER_STEM.$SUFFIX"
    PACKAGE="$TARGET-$SUFFIX"   # ArtFreq-vst3.pkg, ArtFreqFX-au.pkg, ... (distribution.xml)

    ROOT="$WORK/root-$PACKAGE"   # becomes $LOCATION
    mkdir -p "$ROOT"
    # The payload's top folder stands for the install location, and its permissions can end up on
    # that folder: make sure it is a normal 755 folder whatever the umask.
    chmod 755 "$ROOT"

    # ---- the plug-in --------------------------------------------------------------------------
    STAGED="$ROOT/$NAME.$EXTENSION"
    ditto "$PLUGIN" "$STAGED"
    # Extended attributes (quarantine, provenance) do not belong in an installer payload.
    xattr -cr "$STAGED"

    # JUCE signs the bundle before it writes moduleinfo.json into it, which breaks the signature's
    # seal. CI re-signs the build before calling this script; for a build straight out of CMake,
    # sign the installer's copy (ad hoc) here so what gets installed always verifies.
    if [ "${ARTFREQ_REQUIRE_DEVELOPER_ID:-0}" = "1" ]; then
        # A notarised package may only hold code signed with a Developer ID and the hardened
        # runtime: check, never re-sign here.
        codesign --verify --strict "$STAGED" || die "$NAME.$EXTENSION's signature does not verify"
        details=$(codesign -dvv "$STAGED" 2>&1)
        grep -q "^Authority=Developer ID Application:" <<< "$details" \
            || die "$NAME.$EXTENSION is not signed with a Developer ID Application certificate"
        grep -q "flags=.*runtime" <<< "$details" || die "$NAME.$EXTENSION is not signed with the hardened runtime"
        grep -q "^Timestamp=" <<< "$details" || die "$NAME.$EXTENSION's signature has no secure timestamp"
    elif ! codesign --verify --strict "$STAGED" > /dev/null 2>&1; then
        echo "$NAME's signature does not verify (normal straight after a build): signing the installer's copy ad hoc."
        codesign --force --sign - "$STAGED"
    fi
    codesign --verify --strict "$STAGED"

    if ! lipo "$STAGED/Contents/MacOS/$NAME" -verify_arch arm64 x86_64 2> /dev/null; then
        echo "warning: $NAME is not a universal binary ($(lipo -archs "$STAGED/Contents/MacOS/$NAME")); configure with -DCMAKE_OSX_ARCHITECTURES=\"arm64;x86_64\" for one that runs on every Mac." >&2
    fi

    # ---- its component package ----------------------------------------------------------------
    # Always install into the system plug-in folder: mark the bundle non-relocatable, so the
    # installer never "updates" a stray copy found elsewhere on the disk instead, and not
    # version-checked, so it can install over any other version (older or newer).
    PLIST="$WORK/$PACKAGE.plist"
    pkgbuild --analyze --root "$ROOT" "$PLIST" > /dev/null

    entries=0
    while /usr/libexec/PlistBuddy -c "Print :$entries" "$PLIST" > /dev/null 2>&1; do
        plist_set_false "$PLIST" ":$entries:BundleIsRelocatable"
        plist_set_false "$PLIST" ":$entries:BundleIsVersionChecked"
        entries=$((entries + 1))
    done
    # Only bundles can be relocated, so if pkgbuild did not see one there is nothing to switch off.
    if [ "$entries" -eq 0 ]; then
        echo "warning: pkgbuild did not list $NAME.$EXTENSION as a bundle; it will be installed as plain files." >&2
    fi

    pkgbuild --root "$ROOT" --component-plist "$PLIST" \
             --identifier "$IDENTIFIER" --version "$VERSION" \
             --install-location "$LOCATION" "$WORK/pkgs/$PACKAGE.pkg"
  done
done

# The last step: no files, only the postinstall script, which names the edition in its question.
# Copied so its permissions do not depend on how the repository was checked out.
sed "s/^PRODUCT=\"ArtFreq\"\$/PRODUCT=\"$TITLE\"/" "$HERE/scripts/postinstall" > "$WORK/scripts/postinstall"
grep -qx "PRODUCT=\"$TITLE\"" "$WORK/scripts/postinstall" || die "postinstall has no PRODUCT=\"ArtFreq\" line to name the edition in"
chmod 755 "$WORK/scripts/postinstall"
pkgbuild --nopayload --scripts "$WORK/scripts" \
         --identifier "com.anymeans.artfreq.finish" --version "$VERSION" "$WORK/pkgs/finish.pkg"

# ---- the product archive ------------------------------------------------------------------
# The distribution file and the pages hold both editions' words: the lines between a line with
# "<!-- pro -->" and one with "<!-- /pro -->" are ArtFreq Pro's only, those between
# "<!-- artfreq -->" and "<!-- /artfreq -->" ArtFreq's only. This keeps the edition's (without
# its marker lines) and fills in @TITLE@ and @VERSION@.
for_edition()
{
    sed -e "/<!-- $OTHER_EDITION -->/,/<!-- \/$OTHER_EDITION -->/d" \
        -e "/<!-- $EDITION -->/d" -e "/<!-- \/$EDITION -->/d" \
        -e "s/@TITLE@/$TITLE/g" -e "s/@VERSION@/$VERSION/g" "$1" > "$2"
    if grep -qE "@(TITLE|VERSION)@|<!-- /?(pro|artfreq) -->" "$2"; then
        die "$(basename "$1"): a placeholder or an edition marker is left (unpaired markers?)"
    fi
}
for_edition "$HERE/resources/welcome.html" "$WORK/resources/welcome.html"
for_edition "$HERE/resources/conclusion.html" "$WORK/resources/conclusion.html"
# The licence page: AnyMeans Audio's End User Licence Agreement, then its privacy policy
# (installer/legal, UTF-8 with a byte order mark, which the Installer needs for the dashes).
/usr/bin/python3 - "$REPO/installer/legal/EULA.txt" "$REPO/installer/legal/PRIVACY.txt" "$WORK/resources/license.txt" <<'PY'
import sys
eula, privacy, out = sys.argv[1:4]
read = lambda p: open(p, encoding="utf-8-sig").read().strip()
open(out, "w", encoding="utf-8-sig").write(read(eula) + "\n\n\n" + read(privacy) + "\n")
PY
for_edition "$HERE/distribution.xml" "$WORK/distribution.xml"
# Every package the distribution names is one built above, and the reverse: ArtFreq's installer
# never mentions ArtFreq FX's packages.
expected=$(cd "$WORK/pkgs" && ls -1 *.pkg | sort)
named=$(sed -nE 's/.*<pkg-ref id="[^"]+"[^>]*>([^<]+\.pkg)<\/pkg-ref>.*/\1/p' "$WORK/distribution.xml" | sort)
[ "$named" = "$expected" ] || die "distribution.xml names $(echo $named) but the packages are $(echo $expected)"

PKG="$OUT_DIR/$PKG_NAME"
rm -f "$PKG"
sign=()
if [ -n "${ARTFREQ_INSTALLER_IDENTITY:-}" ]; then
    sign=(--sign "$ARTFREQ_INSTALLER_IDENTITY" --timestamp)
    if [ -n "${ARTFREQ_KEYCHAIN:-}" ]; then sign+=(--keychain "$ARTFREQ_KEYCHAIN"); fi
fi
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" \
             --resources "$WORK/resources" --version "$VERSION" ${sign[@]+"${sign[@]}"} "$PKG"
if [ -n "${ARTFREQ_INSTALLER_IDENTITY:-}" ]; then
    pkgutil --check-signature "$PKG"
fi
echo "built $PKG"
