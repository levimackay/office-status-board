<h1 align="center">Office Status Board</h1>

<p align="center">
  A small screen for your window that tells people where you are<br>
  and when you'll be back. Update it from your phone.
</p>

<p align="center">
  <img src="images/at-work.jpg" width="49%" alt="The badge showing 'At work until 5:30' with a live countdown">
  <img src="images/sleeping.jpg" width="49%" alt="The badge showing a custom message">
</p>

Built on the BYU-Idaho CSE eBadge (v4.1.1). You post a short message in the free [ntfy](https://ntfy.sh) app, and the badge shows it over a little pixel scene: the sky follows the real sunrise and sunset, and a tiny person walks between "work" and "home" as the time gets close. Press **A** on the badge and a "Got it" is sent back to your phone.

## How it works

1. You post a message from your phone, like `In class until 2:30`.
2. The badge checks for new messages every 10 seconds over WiFi and shows the latest one. It remembers it through power cuts.
3. If the message has a time in it (`until 5:30`, `home by 6`), the badge turns it into a countdown: "Leaving in 42 min", then "Home in 8 min", then back to the plain message once the day is over.

## Quick start

You need the badge, a USB cable, the ntfy app on your phone, and [`arduino-cli`](https://arduino.github.io/arduino-cli/).

**1. Install the tools**

```sh
arduino-cli core install esp32:esp32
arduino-cli lib install "GFX Library for Arduino"
```

**2. Add your WiFi and a private topic**

```sh
cp board/secrets.example.h board/secrets.h
echo "board-$(openssl rand -hex 8)"    # prints a long random topic name
```

Open `board/secrets.h` and fill in your WiFi name, WiFi password and the topic. Anyone who knows the topic can read and post to your board, so keep it to yourself. `secrets.h` is ignored by git and never gets uploaded.

**3. Subscribe on your phone**

In the ntfy app, subscribe to the same topic.

**4. Flash the badge**

Plug it in and run:

```sh
./flash.sh
```

That's it. Post a message and it shows up within about ten seconds.

## Posting messages

From the ntfy app, or from a terminal:

```sh
curl -d "Office hours until 11:30" ntfy.sh/your-topic
```

Some that work well: `In class until 2:30`, `Out to lunch, home by 1`, `Back Monday`.

## Settings

Everything you might want to change is in [`board/config.h`](board/config.h).

| Setting | What it does | Default |
| --- | --- | --- |
| `NAME_TAG` | Name shown above the message | `CROSBY` |
| `WALK_MIN` | Minutes from your office to the front door | `20` |
| `POLL_MS` | How often the badge checks for messages | `10000` |
| `LATITUDE`, `LONGITUDE` | Where you are, for sunrise and sunset | Rexburg, ID |
| `TZ` | Your time zone | Mountain |

## Troubleshooting

- **Nothing shows up.** Check that the badge and the phone use the exact same topic, and that the WiFi name and password in `secrets.h` are right.
- **It won't connect to WiFi.** The badge can only join networks that need just a name and password. Campus networks that ask you to sign in on a web page won't work. Use a phone hotspot or a regular WiFi network.
- **`Badge not found`.** Unplug it and plug it back in, then check `ls /dev/cu.usbserial*`.
- **The picture glitches.** Lower `TFT_SPI_HZ` in `board/config.h` from 80 MHz to 40 MHz.

## Project layout

```
board/
  board.ino      entry point
  net.cpp        WiFi and ntfy (fetching and replying)
  logic.h        reads times out of messages and works out the countdown
  scene.cpp      draws the screen
  config.h       settings
  test/          tests for the countdown logic
flash.sh         builds and uploads to the badge
```

The countdown logic has no hardware code in it, so you can test it on a laptop:

```sh
g++ -std=c++17 -o /tmp/logic_test board/test/logic_test.cpp && /tmp/logic_test
```

## License

[MIT](LICENSE)
