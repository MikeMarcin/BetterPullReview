#!/bin/sh
# Renders html/*.html to png/ with headless Chrome. Replies frames are tall so all twelve replies show.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
chrome="/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
for f in "$here"/html/*.html; do
  stem=$(basename "$f" .html)
  case "$stem" in replies-*) size=1280,2300 ;; *) size=1280,800 ;; esac
  "$chrome" --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=2 \
    --window-size=$size --screenshot="$here/png/$stem.png" "file://$f" >/dev/null 2>&1
done
ls "$here/png"
