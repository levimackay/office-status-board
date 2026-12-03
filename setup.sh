#!/bin/sh
# One-time setup. Installs ESP32 support and the two libraries the badge needs, then
# asks for your WiFi and writes board/secrets.h with a private ntfy topic.
set -eu
cd "$(dirname "$0")"

ESP32_INDEX="https://espressif.github.io/arduino-esp32/package_esp32_index.json"

if ! command -v arduino-cli >/dev/null 2>&1; then
  echo "arduino-cli isn't installed."
  echo "  Mac:   brew install arduino-cli"
  echo "  Other: https://arduino.github.io/arduino-cli/latest/installation/"
  exit 1
fi

echo "==> Installing ESP32 board support (a few minutes the first time)"
arduino-cli core update-index --additional-urls "$ESP32_INDEX"
arduino-cli core install "esp32:esp32@3.3.12" --additional-urls "$ESP32_INDEX"

echo "==> Installing libraries"
arduino-cli lib install "GFX Library for Arduino@1.6.9" "ArduinoJson@7.4.3"

if [ -f board/secrets.h ]; then
  echo "==> board/secrets.h already exists, keeping it"
  topic="$(sed -n 's/^#define NTFY_TOPIC "\(.*\)"/\1/p' board/secrets.h)"
else
  echo "==> WiFi for the badge (2.4 GHz, no sign-in page)"
  printf "    Network name: "
  IFS= read -r ssid
  printf "    Password: "
  if [ -t 0 ]; then
    trap 'stty echo 2>/dev/null' EXIT  # typing comes back even after Ctrl-C
    trap 'exit 130' INT TERM
    stty -echo
  fi
  IFS= read -r pass
  if [ -t 0 ]; then stty echo; fi
  echo

  # Escape backslashes and quotes so the values are valid C strings.
  esc() { printf '%s' "$1" | sed 's/\\/\\\\/g; s/"/\\"/g'; }
  topic="board-$(od -An -N8 -tx1 /dev/urandom | tr -d ' \n')"

  cat > board/secrets.h <<SECRETS
// Written by setup.sh. Git ignores this file.
#define WIFI_SSID "$(esc "$ssid")"
#define WIFI_PASS "$(esc "$pass")"
#define NTFY_TOPIC "$topic"
SECRETS
  echo "==> Wrote board/secrets.h"
fi

cat <<DONE

All set. Your private topic is:

    $topic

Next:
  1. In the ntfy app on your phone, tap + and subscribe to that topic.
  2. Plug in the badge and run ./flash.sh

Anyone who knows the topic can post to your board, so keep it to yourself.
DONE
