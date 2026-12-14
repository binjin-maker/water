#!/bin/bash
# curl | bash installer. Downloads made by curl aren't quarantined, so Gatekeeper's
# "could not verify" prompt never comes up for the ad hoc signed app.
set -eu

URL="https://github.com/binjin-maker/water/raw/main/FloodlineMac.zip"
APP="Floodline.app"
tmp=""

main() {
  if [ "$(uname -s)" != "Darwin" ]; then
    echo "This installs the Mac version of Floodline. On Windows, download FloodlineTD.ex_ instead."
    exit 1
  fi

  dest="/Applications"
  if [ ! -w "$dest" ]; then
    dest="$HOME/Applications"
    mkdir -p "$dest"
  fi

  tmp="$(mktemp -d)"
  trap 'rm -rf "$tmp"' EXIT

  echo "Downloading Floodline..."
  curl -fL --progress-bar "$URL" -o "$tmp/Floodline.zip"
  ditto -x -k "$tmp/Floodline.zip" "$tmp/x"
  if [ ! -x "$tmp/x/$APP/Contents/MacOS/Floodline" ]; then
    echo "The download looks broken. Run the command again."
    exit 1
  fi

  if pgrep -x Floodline >/dev/null 2>&1; then
    echo "Closing Floodline..."
    pkill -x Floodline || true
    sleep 1
  fi

  if [ -e "$dest/$APP" ] && ! rm -rf "${dest:?}/${APP:?}" 2>/dev/null; then
    echo "Couldn't replace the old Floodline in $dest. Drag it to the Trash, then run this again."
    exit 1
  fi
  ditto "$tmp/x/$APP" "$dest/$APP"
  xattr -dr com.apple.quarantine "$dest/$APP" 2>/dev/null || true

  echo "Installed Floodline to $dest. It updates itself from now on."
  if [ -z "${FLOODLINE_NO_OPEN:-}" ]; then
    open "$dest/$APP"
  fi
}

main
