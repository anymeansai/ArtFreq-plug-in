#!/bin/bash
# Sends a file to Apple's notary service and waits for its verdict (ArtFreq by AnyMeans).
#
#   installer/macos/notarize.sh <file.pkg | file.zip>
#
# Reads the App Store Connect API key from the environment, as the release build passes it in
# from the repository's secrets: ASC_API_KEY_ID, ASC_API_ISSUER_ID and ASC_API_KEY_P8_BASE64
# (the .p8 file, base64). The key is written to a private temporary folder for the submission
# only and deleted again, whatever happens. Nothing secret is printed.
#
# Exits 0 only when Apple answers "Accepted". Otherwise it prints Apple's log for the submission
# (which says what was wrong) and exits 1. Stapling is up to the caller: a .pkg can be stapled,
# a .zip cannot (the plug-ins in it are checked online by Gatekeeper instead).
set -euo pipefail

FILE="${1:?usage: notarize.sh <file.pkg | file.zip>}"
[ -f "$FILE" ] || { echo "notarize.sh: no such file: $FILE" >&2; exit 1; }

missing=()
for name in ASC_API_KEY_ID ASC_API_ISSUER_ID ASC_API_KEY_P8_BASE64; do
    [ -n "${!name:-}" ] || missing+=("$name")
done
if [ "${#missing[@]}" -gt 0 ]; then
    echo "::error::Notarising needs the repository secret(s) ${missing[*]}, which are missing or empty."
    exit 1
fi

WORK="$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/notary.XXXXXX")"
chmod 700 "$WORK"
trap 'rm -rf "$WORK"' EXIT

KEY="$WORK/AuthKey_${ASC_API_KEY_ID}.p8"
( umask 077; printf '%s' "$ASC_API_KEY_P8_BASE64" | tr -d ' \r\n' | base64 --decode > "$KEY" ) 2> /dev/null \
    || ( umask 077; printf '%s' "$ASC_API_KEY_P8_BASE64" | tr -d ' \r\n' | base64 -D > "$KEY" ) 2> /dev/null \
    || true
if ! grep -q "BEGIN PRIVATE KEY" "$KEY" 2> /dev/null; then
    echo "::error::The repository secret ASC_API_KEY_P8_BASE64 does not decode to an App Store Connect API key (.p8)."
    exit 1
fi

auth=(--key "$KEY" --key-id "$ASC_API_KEY_ID" --issuer "$ASC_API_ISSUER_ID")
RESULT="$WORK/result.json"

echo "Sending $(basename "$FILE") to Apple's notary service (this usually takes a few minutes)..."
if ! xcrun notarytool submit "$FILE" "${auth[@]}" --wait --timeout 45m --output-format json > "$RESULT" 2> "$WORK/stderr.txt"; then
    # notarytool exits non-zero for a rejected submission as well as for one it could not send.
    :
fi

field()
{
    /usr/bin/python3 -c 'import json, sys
try:
    print(json.load(open(sys.argv[1])).get(sys.argv[2], ""))
except Exception:
    print("")' "$RESULT" "$1"
}

STATUS="$(field status)"
ID="$(field id)"
echo "Notary service: status ${STATUS:-unknown}${ID:+ (submission $ID)}"

if [ "$STATUS" != "Accepted" ]; then
    echo "::error::Apple did not accept $(basename "$FILE") (status: ${STATUS:-no answer})."
    # What notarytool said (an authentication or role problem with the API key shows here).
    sed -e 's/^/notarytool: /' "$WORK/stderr.txt" >&2 || true
    if [ -n "$ID" ]; then
        echo "Apple's log for submission $ID:"
        xcrun notarytool log "$ID" "${auth[@]}" "$WORK/log.json" > /dev/null 2>&1 && cat "$WORK/log.json" || true
    fi
    exit 1
fi
