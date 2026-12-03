#pragma once

// BYU-I eBadge v4.1.1, same screen and button wiring as the NES sketch (see nes/hw_config.h).
#define TFT_CS     0
#define TFT_RST    1
#define TFT_DC     45
#define TFT_MOSI   3
#define TFT_SCLK   46
#define TFT_SPI_HZ 80000000  // drop to 40 MHz if the picture glitches
#define PIN_A      34        // reads HIGH when pressed

#define NAME_TAG "CROSBY"  // shown on the name tag over the message
#define WALK_MIN 20      // minutes from the office to the front door
#define POLL_MS  10000   // how often to ask ntfy for new messages

// Rexburg, Idaho: sunrise and sunset set the sky.
#define LATITUDE  43.826
#define LONGITUDE -111.789
#define TZ        "MST7MDT,M3.2.0,M11.1.0"
