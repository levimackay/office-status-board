#!/bin/sh
# Builds the status board and flashes it to the badge over USB.
# Needs: arduino-cli with the esp32:esp32 3.3.x core and the "GFX Library for Arduino" library.
set -eu
dir="$(cd "$(dirname "$0")" && pwd)"
[ -f "$dir/board/secrets.h" ] || { echo "Copy board/secrets.example.h to board/secrets.h and fill it in first." >&2; exit 1; }
PORT="${PORT:-$(ls /dev/cu.usbserial-* 2>/dev/null | head -1)}"
[ -n "$PORT" ] || { echo "Badge not found. Plug it in, then check: ls /dev/cu.usbserial*" >&2; exit 1; }
FQBN="esp32:esp32:esp32s3:FlashSize=4M,PSRAM=enabled,PartitionScheme=no_ota,CPUFreq=240"
arduino-cli compile --fqbn "$FQBN" "$dir/board"
arduino-cli upload --fqbn "$FQBN" -p "$PORT" "$dir/board"
