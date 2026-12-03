<div align="center">

# Office Status Board

**A little pixel-art sign for your office window.**<br>
Post a message from your phone, and anyone walking by can see where you are and when you'll be back.

[![CI](https://github.com/levimackay/office-status-board/actions/workflows/ci.yml/badge.svg)](https://github.com/levimackay/office-status-board/actions/workflows/ci.yml)

<img src="images/hero.jpg" width="720" alt="The status board in its case, showing 'At work until 5:30' with a countdown">

</div>

## What it does

<table>
  <tr>
    <td width="50%"><img src="images/screen-countdown.jpg" alt="Screen showing 'At work until 5:30' and 'Leaving in 9h 55m'"></td>
    <td width="50%"><img src="images/screen-message.jpg" alt="Screen showing a plain message marked Sent"></td>
  </tr>
  <tr>
    <td><b>Counts down for you.</b> Post <code>At work until 5:30</code> and it shows how long until you leave.</td>
    <td><b>Shows anything else as is.</b> Press A on the badge and your phone gets a "Got it".</td>
  </tr>
</table>

- Shows a new message within 10 seconds of posting it
- The sky follows the real sunrise and sunset where you are
- Keeps the last message through power cuts
- No account and no server: it uses the free [ntfy](https://ntfy.sh) app

## How it works

```mermaid
%%{init: {'sequence': {'mirrorActors': false}}}%%
sequenceDiagram
    participant P as Your phone
    participant N as ntfy.sh
    participant B as Badge
    P->>N: "In class until 2:30"
    N->>B: picked up within 10 s
    Note over B: shows the message
    B->>N: press A: "Got it"
    N->>P: "Got it"
```

Your phone posts to a private topic on ntfy.sh. The badge checks that topic over WiFi and draws the newest message. Setup makes you a long random topic name, so only you can post to your board.

## Setup

**You'll need**

- A BYU-Idaho CSE eBadge (v4.1.1) and a USB-C data cable
- A Mac or Linux computer with [arduino-cli](https://arduino.github.io/arduino-cli/latest/installation/) (on a Mac: `brew install arduino-cli`)
- The ntfy app for [iPhone](https://apps.apple.com/us/app/ntfy/id1625396347) or [Android](https://play.google.com/store/apps/details?id=io.heckel.ntfy)

**1. Get the code**

```sh
git clone https://github.com/levimackay/office-status-board.git
cd office-status-board
```

**2. Run setup.** It installs everything the badge needs, asks for your WiFi, and prints your private topic.

```sh
./setup.sh
```

**3. Subscribe on your phone.** In the ntfy app, tap **+** and enter the topic from step 2.

**4. Flash the badge.** Plug it in, then:

```sh
./flash.sh
```

That's it. Post something from ntfy and it shows up on the badge.

## Posting messages

Type a message in the ntfy app and send it. If it has a time after **until**, **till**, **home at** or **home by**, the badge counts down to it:

| You post | The badge shows |
| --- | --- |
| `In class until 2:30` | the message, with *Leaving in 42 min* under it |
| `Office hours till 11` | the message, with *Leaving in 1h 5m* under it |
| `Back Monday` | just the message |

When the time comes, the little person walks from WORK to HOME and the box says *On my way home!*, then *Should be home now.* for six hours before going back to your message.

- No am/pm needed: it picks the next 2:30 coming up.
- Up to 200 characters. Emoji are skipped.
- From a computer: `curl -d "Back at 2:30" ntfy.sh/your-topic`, or open `ntfy.sh/your-topic` in a browser.

## Settings

Change these in [`board/config.h`](board/config.h), then run `./flash.sh` again.

| Setting | What it does | Default |
| --- | --- | --- |
| `NAME_TAG` | Name on the tag above the message | `CROSBY` |
| `WALK_MIN` | Minutes from your office to the door, for the walk | `20` |
| `LATITUDE`, `LONGITUDE` | Where you are, for sunrise and sunset | Rexburg, ID |
| `TZ` | Your time zone | Mountain |
| `POLL_MS` | How often it checks for messages, in ms | `10000` |

## Troubleshooting

<details>
<summary><b>The clock says "No WiFi"</b></summary>
<br>
The badge only sees 2.4 GHz networks, and it can't get past a sign-in page like most guest WiFi has. A phone hotspot is a quick test (on iPhone, turn on Maximize Compatibility). To change networks, edit <code>board/secrets.h</code> and run <code>./flash.sh</code> again.
</details>

<details>
<summary><b>It still says "No messages yet."</b></summary>
<br>
Check that your phone and the badge use exactly the same topic. The badge's is in <code>board/secrets.h</code>.
</details>

<details>
<summary><b><code>./flash.sh</code> says "Badge not found"</b></summary>
<br>
Some USB-C cables only charge, so try another one. On Linux, add yourself to the <code>dialout</code> group. You can also point it at the port yourself: <code>PORT=/dev/ttyUSB0 ./flash.sh</code>.
</details>

<details>
<summary><b>Pressing A does nothing</b></summary>
<br>
On the eBadge, each button reaches the chip through a pair on the J4 "Jumpable IO" header. Button A needs pair 13 bridged.
</details>

<details>
<summary><b>The picture glitches</b></summary>
<br>
Lower <code>TFT_SPI_HZ</code> in <code>board/config.h</code> from <code>80000000</code> to <code>40000000</code>.
</details>

## Under the hood

- **Two cores.** WiFi and HTTPS run on one core and the 12 fps animation on the other, so a slow network never freezes the screen.
- **HTTPS with pinned roots.** It checks ntfy's certificate against the Let's Encrypt roots in `board/ca.h`.
- **Survives power cuts.** The last message is saved to flash and is back on screen at boot, before WiFi connects.
- **Real sunsets.** Sunrise and sunset are worked out on the badge from your location, using NOAA's formulas.
- **Tested.** Reading times out of messages and the countdown are plain C++ with no hardware code, so they run as tests on a laptop.

```
board/
├── board.ino            starts everything and runs the frame loop
├── net.cpp, net.h       WiFi, checking ntfy, sending "Got it"
├── logic.h              times in messages, the countdown, sunrise and sunset
├── scene.cpp, scene.h   draws the screen
├── config.h             settings
├── ca.h                 certificates for ntfy.sh
└── test/                tests for logic.h
setup.sh                 one-time setup
flash.sh                 build and upload
```

Run the tests:

```sh
g++ -std=c++17 -o logic_test board/test/logic_test.cpp && ./logic_test
```

## License

[MIT](LICENSE)
