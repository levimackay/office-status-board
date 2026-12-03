#include "scene.h"
#include <Arduino_GFX_Library.h>
#include <string>
#include <time.h>
#include "config.h"
#include "logic.h"

// Same screen setup as the NES sketch: DMA bus, landscape, IPS.
static Arduino_DataBus *bus = new Arduino_ESP32SPIDMA(TFT_DC, TFT_CS, TFT_SCLK, TFT_MOSI, GFX_NOT_DEFINED);
static Arduino_ST7789 *gfx = new Arduino_ST7789(bus, TFT_RST, 3 /* landscape, right side up on this board */, true /* IPS */, 240, 320);
static Arduino_Canvas *cv;  // drawn off screen, sent in one go: no flicker

static const int W = 320, H = 240;

// Palette. DUSK is the approved mock; DAY and NIGHT reuse its colors.
static const uint16_t INK = RGB565(18, 18, 26), PAPER = RGB565(238, 232, 214), AMBER = RGB565(240, 170, 92),
                      LIT = RGB565(255, 214, 120), DIM = RGB565(150, 150, 162), GREY = RGB565(90, 88, 96);
static const uint16_t PAL_DUSK[5] = {RGB565(30, 40, 78), RGB565(58, 52, 92), RGB565(150, 78, 70), RGB565(214, 118, 66), RGB565(240, 170, 92)};
static const uint16_t PAL_DAY[5] = {RGB565(78, 134, 208), RGB565(100, 156, 222), RGB565(128, 178, 232), RGB565(160, 200, 240), RGB565(196, 220, 244)};
static const uint16_t PAL_NIGHT[5] = {RGB565(10, 14, 34), RGB565(14, 20, 44), RGB565(18, 26, 54), RGB565(24, 32, 66), RGB565(30, 40, 78)};
static const uint16_t STAR = RGB565(220, 214, 200);
static const uint16_t WIN_OFF = RGB565(26, 26, 38);

// ---- drawing helpers (the mock's rect, char, text) ----

static void rect(int x, int y, int w, int h, uint16_t c) { cv->fillRect(x, y, w, h, c); }

static void chr(int x, int y, char ch, int s, uint16_t c) {
  cv->setTextSize(s);
  cv->drawChar(x, y, (unsigned char)ch, c, c);  // color == background: no background drawn
}

// Text width in pixels: 6 px per character at size 1, minus the blank column after the last.
static int tw(const char *t, int s) { return (int)strlen(t) * 6 * s - s; }

static void text(int x, int y, const char *t, int s, uint16_t c, int shadow = -1) {
  for (int i = 0; t[i]; i++) {
    if (shadow >= 0) chr(x + i * 6 * s + 1, y + 1, t[i], s, (uint16_t)shadow);
    chr(x + i * 6 * s, y, t[i], s, c);
  }
}

// Draws the first n characters of t.
static void text_n(int x, int y, const std::string &t, int n, int s, uint16_t c) {
  for (int i = 0; i < (int)t.size() && i < n; i++) chr(x + i * 6 * s, y, t[i], s, c);
}

static void sprite(int x, int y, const char *const *rows, int n, const char *keys, const uint16_t *cols, int s) {
  for (int r = 0; r < n; r++)
    for (int c = 0; rows[r][c]; c++) {
      if (rows[r][c] == '.') continue;
      for (int k = 0; keys[k]; k++)
        if (keys[k] == rows[r][c]) rect(x + c * s, y + r * s, s, s, cols[k]);
    }
}

// ---- the scene ----

static void draw_sky(const uint16_t *sky) {
  const int band_h = 24;
  for (int i = 0; i < 5; i++) rect(0, i * band_h, W, band_h, sky[i]);
  for (int i = 0; i < 4; i++) {  // one dithered row each side of every seam
    int y = (i + 1) * band_h - 1, y2 = (i + 1) * band_h;
    for (int x = 0; x < W; x += 2) {
      cv->drawPixel(x + (y % 2), y, sky[i + 1]);
      cv->drawPixel(x + ((y2 + 1) % 2), y2, sky[i]);
    }
  }
}

static void disc(int cx, int cy, int r, int y_from, int y_to, uint16_t c) {
  for (int yy = y_from; yy < y_to; yy++)
    for (int xx = cx - r; xx <= cx + r; xx++)
      if ((xx - cx) * (xx - cx) + (yy - cy) * (yy - cy) <= r * r) cv->drawPixel(xx, yy, c);
}

// Which office windows are lit: the mock's pattern at dusk (its (col % 4, row % 4) set), a few by day, about half at night.
static const char *const WIN_DUSK[5] = {".XX..", "X..XX", ".XX..", "X..XX", ".XX.."};

static bool office_lit(logic::Sky sky, int col, int row) {
  static const char *const day[5] = {".....", "...X.", "..X..", ".....", "....."};
  static const char *const night[5] = {"X.XX.", ".XX.X", "XX..X", ".X.XX", "X.X.."};
  const char *const *m = sky == logic::SKY_DUSK ? WIN_DUSK : sky == logic::SKY_DAY ? day : night;
  return m[row][col] == 'X';
}

static void draw_world(logic::Sky sky) {
  const uint16_t *pal = sky == logic::SKY_DAY ? PAL_DAY : sky == logic::SKY_NIGHT ? PAL_NIGHT : PAL_DUSK;
  draw_sky(pal);

  if (sky != logic::SKY_DAY) {
    static const int stars[][2] = {{40, 6}, {96, 14}, {150, 4}, {204, 18}, {118, 30}, {300, 34}, {20, 28},
                                   {88, 46}, {134, 56}, {176, 40}, {226, 22}, {240, 38}, {284, 12}, {312, 50}};
    int n = sky == logic::SKY_NIGHT ? 14 : 7;  // dusk has the mock's seven
    for (int i = 0; i < n; i++) cv->drawPixel(stars[i][0], stars[i][1], STAR);
  }

  if (sky == logic::SKY_DUSK) disc(168, 112, 15, 112 - 15, 112, RGB565(255, 200, 118));       // half under the horizon
  else if (sky == logic::SKY_DAY) disc(196, 36, 15, 36 - 15, 36 + 16, RGB565(255, 226, 150));  // up in the sky

  // work building
  const int bx = 18, by = 56, bw = 58;
  rect(bx, by, bw, 112 - by, RGB565(40, 40, 58));
  rect(bx, by - 4, bw, 4, RGB565(52, 52, 72));
  for (int row = 0; row < 5; row++)
    for (int col = 0; col < 5; col++)
      rect(bx + 5 + col * 10, by + 5 + row * 9, 6, 5, office_lit(sky, col, row) ? LIT : WIN_OFF);
  text(bx + (bw - tw("WORK", 1)) / 2, by - 14, "WORK", 1, PAPER, INK);

  // home
  const int hx = 238, hy = 84, hw = 60;
  const uint16_t wall = RGB565(70, 62, 74);
  for (int i = 0; i < 12; i++) rect(hx - 4 + i * 3, hy - 2 * i, hw + 8 - i * 6, 2, RGB565(120, 54, 50));  // stepped roof
  rect(hx, hy, hw, 112 - hy, wall);
  rect(hx + 10, hy + 7, 12, 10, sky == logic::SKY_DAY ? WIN_OFF : LIT);
  rect(hx + 15, hy + 7, 2, 10, wall);
  rect(hx + 38, hy + 9, 12, 19, RGB565(40, 30, 34));
  cv->drawPixel(hx + 47, hy + 19, LIT);
  text(hx + (hw - tw("HOME", 1)) / 2, hy - 36, "HOME", 1, PAPER, INK);

  // ground and road
  rect(0, 112, W, 16, RGB565(36, 38, 44));
  for (int x = 4; x < W; x += 12) rect(x, 119, 6, 1, RGB565(196, 184, 150));
}

static void draw_guy(int x, bool step) {
  static const char *const STAND[13] = {
      "...HHH...", "..HHHHH..", "..HSSSH..", "..SESES..", "..SSSSS..", "...SSS...", "..BBBBB..",
      ".SBBBBBS.", ".SBBBBBS.", "..BBBBB..", "..PP.PP..", "..PP.PP..", ".DDD.DDD."};
  // Mid-stride: legs together. The walk alternates between this and STAND.
  static const char *const STRIDE[13] = {
      "...HHH...", "..HHHHH..", "..HSSSH..", "..SESES..", "..SSSSS..", "...SSS...", "..BBBBB..",
      ".SBBBBBS.", ".SBBBBBS.", "..BBBBB..", "...PPP...", "...PPP...", "..DDDDD.."};
  static const uint16_t cols[6] = {RGB565(54, 36, 28), RGB565(232, 182, 140), INK, RGB565(44, 92, 160),
                                   RGB565(40, 40, 52), RGB565(20, 20, 24)};
  sprite(x, 112 - 26, step ? STRIDE : STAND, 13, "HSEBPD", cols, 2);
}

static const int TOP = 132;  // dialogue box

static void draw_box() {
  rect(4, TOP, W - 8, H - TOP - 4, INK);
  rect(4, TOP, W - 8, 2, PAPER);
  rect(4, H - 6, W - 8, 2, PAPER);
  rect(4, TOP, 2, H - TOP - 4, PAPER);
  rect(W - 6, TOP, 2, H - TOP - 4, PAPER);
  rect(8, TOP + 4, W - 16, 1, GREY);
  rect(8, H - 9, W - 16, 1, GREY);
  rect(8, TOP + 4, 1, H - TOP - 13, GREY);
  rect(W - 9, TOP + 4, 1, H - TOP - 13, GREY);
}

static void draw_tag() {
  int w = tw(NAME_TAG, 2) + 12;
  rect(16, TOP - 9, w, 18, AMBER);
  rect(16, TOP - 9, w, 1, PAPER);
  text(22, TOP - 7, NAME_TAG, 2, INK);
}

// The prompt at the box's lower right. The label sits right-aligned to x = 308, where the mock's
// "OK" ends. Returns where the prompt starts, so the sub-line can stay clear of it.
static int draw_prompt(const NetState &n, uint32_t now) {
  const int ax = 266, ay = TOP + 79, right = 308;
  if (n.acked) {
    int x = right - tw("\x03" "Sent", 2);
    chr(x, ay + 1, 3, 2, AMBER);  // CP437 heart
    text(x + 12, ay + 1, "Sent", 2, PAPER);
    return x;
  }
  if (n.reply == REPLY_SENDING) {
    text(right - tw("...", 2), ay + 1, "...", 2, PAPER);
    return right - tw("...", 2);
  }
  if (n.reply == REPLY_FAILED) {
    text(right - tw("Retry", 2), ay + 1, "Retry", 2, PAPER);
    return right - tw("Retry", 2);
  }
  if ((now / 500) % 2 == 0) {  // blinks at 1 Hz
    for (int yy = 0; yy < 16; yy++)
      for (int xx = 0; xx < 16; xx++)
        if ((xx - 7.5) * (xx - 7.5) + (yy - 7.5) * (yy - 7.5) <= 64) cv->drawPixel(ax + xx, ay + yy, AMBER);
    chr(ax + 5, ay + 4, 'A', 1, INK);
    text(ax + 20, ay + 1, "OK", 2, PAPER);
  }
  return ax;
}

static void draw_clock(const NetState &n, uint32_t now, const struct tm *tm) {
  char buf[12];
  if (!n.wifi_ok) {
    if ((now / 500) % 2 != 0) return;  // blinks
    strcpy(buf, "No WiFi");
  } else if (tm) {
    int h = tm->tm_hour % 12 == 0 ? 12 : tm->tm_hour % 12;
    snprintf(buf, sizeof buf, "%d:%02d %s", h, tm->tm_min, tm->tm_hour < 12 ? "AM" : "PM");
  } else {
    strcpy(buf, "--:--");
  }
  text(W - tw(buf, 2) - 8, 8, buf, 2, PAPER, INK);
}

// ---- state kept between frames ----

static bool first_frame = true;
static std::string shown;       // the box text last drawn, to restart the typing when it changes
static uint32_t typing_since;
static uint32_t failed_since;

#define TYPE_CPS 40  // characters per second

static void to_local(time_t t, long &local, int &y, int &mo, int &d, int &h, int &mi, int &s) {
  struct tm tm;
  localtime_r(&t, &tm);
  y = tm.tm_year + 1900, mo = tm.tm_mon + 1, d = tm.tm_mday, h = tm.tm_hour, mi = tm.tm_min, s = tm.tm_sec;
  local = logic::local_secs(y, mo, d, h, mi, s);
}

void scene_begin() {
  gfx->begin(TFT_SPI_HZ);
  bus->sendCommand(ST7789_DISPOFF);  // the panel starts on whatever was left in its memory: dark until frame one
  gfx->fillScreen(RGB565_BLACK);
  cv = new Arduino_Canvas(W, H, gfx);
  if (!cv->begin(GFX_SKIP_OUTPUT_BEGIN)) Serial.println("canvas: out of memory");
  cv->setTextWrap(false);
  pinMode(PIN_A, INPUT_PULLDOWN);
}

void scene_frame(const NetState &net) {
  uint32_t now = millis();
  time_t t = time(nullptr);
  bool tv = net.time_valid && t > 1700000000;

  long now_local = 0;
  int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
  struct tm tm;
  if (tv) {
    to_local(t, now_local, y, mo, d, h, mi, s);
    localtime_r(&t, &tm);
  }

  // Sky from the sun. Without a clock it shows the mock's dusk.
  logic::Sky sky = logic::SKY_DUSK;
  if (tv) {
    logic::SunTimes sun = logic::sun_times(y, mo, d, LATITUDE, LONGITUDE, (int)((now_local - (long)t) / 60));
    sky = logic::sky_for(h * 60 + mi + s / 60.0, sun);
  }

  // Where he is, and what the box says.
  logic::PhaseInfo ph;
  std::string body, sub;
  uint16_t body_color = PAPER;
  if (!net.has_msg) {
    body = "No messages yet.";
    body_color = DIM;
  } else {
    body = net.text;
    long pub = 0, leave = 0;
    int py, pmo, pd, ph_, pmi, ps;
    bool has_leave = false;
    if (tv) {
      to_local((time_t)net.msg_time, pub, py, pmo, pd, ph_, pmi, ps);
      has_leave = logic::parse_leave(net.text, pub, WALK_MIN, leave);
    }
    ph = logic::phase_for(has_leave, now_local, leave, WALK_MIN);
    if (ph.phase == logic::AT_WORK) sub = ph.countdown;
    else if (ph.phase == logic::WALKING) body = "On my way home!", sub = ph.home_in;
    else if (ph.phase == logic::HOME) body = "Should be home now.";
  }
  int guy_x = 84;
  if (ph.phase == logic::WALKING) guy_x = 84 + (int)((270 - 84) * ph.progress);
  else if (ph.phase == logic::HOME) guy_x = 270;

  if (body != shown) {
    shown = body;
    typing_since = now;
  }
  uint32_t since = now - typing_since;
  int typed = since > 60000 ? 9999 : (int)(since * TYPE_CPS / 1000) + 1;  // capped: no overflow on old messages

  // A failed reply shows "Retry" for 3 s, then the prompt comes back.
  if (net.reply == REPLY_FAILED) {
    if (!failed_since) failed_since = now;
    else if (now - failed_since >= 3000) net_clear_failure(), failed_since = 0;
  } else {
    failed_since = 0;
  }

  draw_world(sky);
  draw_guy(guy_x, ph.phase == logic::WALKING && (now / 200) % 2);
  draw_box();
  if (net.has_msg) draw_tag();

  logic::Layout lay = logic::layout_message(body);
  int line_y = TOP + 18, pitch = lay.size == 3 ? 28 : 20, left = typed;
  for (const std::string &line : lay.lines) {
    text_n(20, line_y, line, left, lay.size, body_color);
    left -= (int)line.size();
    line_y += pitch;
  }

  int prompt_x = net.has_msg ? draw_prompt(net, now) : W;
  if (!sub.empty()) {
    if (20 + tw(sub.c_str(), 2) <= prompt_x - 4) text(20, TOP + 82, sub.c_str(), 2, DIM);
    else text(20, TOP + 86, sub.c_str(), 1, DIM);  // too wide beside the prompt: smaller
  }
  draw_clock(net, now, tv ? &tm : nullptr);

  cv->flush();
  if (first_frame) {
    first_frame = false;
    bus->sendCommand(ST7789_DISPON);
  }
}

// Debounced rising edge of A. Ignored with no message, once it is answered, and while sending.
void scene_poll_button() {
  static bool stable, raw_prev;
  static uint32_t changed_at;
  uint32_t now = millis();
  bool raw = digitalRead(PIN_A) == HIGH;
  if (raw != raw_prev) {
    raw_prev = raw;
    changed_at = now;
  }
  if (raw != stable && now - changed_at >= 30) {
    stable = raw;
    if (stable) net_request_reply();  // checks for a message, an earlier answer and a send in progress
  }
}
