#!/bin/sh
# Builds the status board and uploads it to the badge over USB.
# Set PORT yourself if it can't find the badge, e.g. PORT=/dev/ttyUSB0 ./flash.sh
set -eu
cd "$(dirname "$0")"

FQBN="esp32:esp32:esp32s3:FlashSize=4M,PSRAM=enabled,PartitionScheme=no_ota,CPUFreq=240"

if [ ! -f board/secrets.h ]; then
  echo "Run ./setup.sh first." >&2
  exit 1
fi

# The badge's USB chip shows up as usbserial on a Mac and ttyUSB on Linux.
PORT="${PORT:-$(ls /dev/cu.usbserial-* /dev/ttyUSB* 2>/dev/null | head -1 || true)}"
if [ -z "$PORT" ]; then
  echo "Badge not found. Check the USB cable (some only charge), then try again." >&2
  exit 1
fi

echo "==> Building"
arduino-cli compile --fqbn "$FQBN" board
echo "==> Uploading to $PORT"
arduino-cli upload --fqbn "$FQBN" -p "$PORT" board
echo "==> Done. The badge restarts and shows your latest message."
