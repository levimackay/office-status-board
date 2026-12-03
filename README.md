# Office status board

A BYU-Idaho CSE eBadge (v4.1.1) that sits in a window and tells people where you are and when you'll be back. You post a short message from your phone and the badge shows it on a small pixel scene. Press A on the badge and it sends "Got it" back to your phone.

Messages like "at work until 5:30" or "home by 6" turn into a live countdown ("Leaving in 42 min", then "Home in 8 min") and fall back to the plain message once the day is over. The sky follows sunrise and sunset. The last message is kept across power cuts.

<p><img src="images/at-work.jpg" width="48%" alt="Badge showing 'At work until 5:30' with a countdown"> <img src="images/sleeping.jpg" width="48%" alt="Badge showing a sleeping message"></p>

## What you need

- the eBadge, plugged in over USB
- the [ntfy](https://ntfy.sh) app on your phone (free, no account)
- `arduino-cli` with the `esp32:esp32` 3.3.x core and the `GFX Library for Arduino` library

```sh
arduino-cli core install esp32:esp32
arduino-cli lib install "GFX Library for Arduino"
```

## Set up

1. Copy `board/secrets.example.h` to `board/secrets.h` and fill in the WiFi name, password and a topic. The topic is the only thing protecting the board, since anyone who knows it can read and post to it, so make it long and random:
   ```sh
   echo "board-$(openssl rand -hex 8)"
   ```
   The badge needs a WiFi network it can join with just a name and password. Campus networks that ask you to sign in in a browser won't work; a phone hotspot or home WiFi will.
2. In `board/config.h`, set `NAME_TAG` (shown over the message), `WALK_MIN` (minutes from your office to the front door), and `LATITUDE` / `LONGITUDE` / `TZ` if you're not in Rexburg.
3. In the ntfy app, subscribe to the same topic.
4. Plug in the badge and run:
   ```sh
   ./flash.sh
   ```

## Using it

Post to your topic from the ntfy app, for example:

- `In class until 2:30`
- `Out to lunch, home by 1`
- `Office hours Tue/Thu 10 to noon`

Or from a terminal: `curl -d "Back at 2:30" ntfy.sh/your-topic`.

## Tests

The countdown logic has no Arduino code in it, so it runs on a laptop:

```sh
g++ -std=c++17 -o /tmp/t board/test/logic_test.cpp && /tmp/t
```

## Notes

- If the picture glitches, drop `TFT_SPI_HZ` in `board/config.h` from 80 MHz to 40 MHz.
- Pin wiring is the stock eBadge v4.1.1 layout.
