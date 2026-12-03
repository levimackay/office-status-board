#include <cassert>
#include <cmath>
#include <cstdio>
#include "../logic.h"

using namespace logic;

static const int WALK = 20;
static long at(int y, int mo, int d, int h, int mi, int s = 0) { return local_secs(y, mo, d, h, mi, s); }

// Leave time for msg published at pub, or -1 if no time was found.
static long leave(const char *msg, long pub) {
  long t = 0;
  return parse_leave(msg, pub, WALK, t) ? t : -1;
}

static void test_sanitize() {
  assert(sanitize("At work until 5:30") == "At work until 5:30");
  assert(sanitize("I\xe2\x80\x99m late \xe2\x80\x94 sorry") == "I'm late - sorry");
  assert(sanitize("\xe2\x80\x9cquote\xe2\x80\x9d") == "\"quote\"");
  assert(sanitize("9\xe2\x80\x93" "10") == "9-10");
  assert(sanitize("wait\xe2\x80\xa6") == "wait...");
  assert(sanitize("hi \xf0\x9f\x98\x80 there") == "hi there");   // emoji dropped, spaces collapse
  assert(sanitize("a\xf0\x9f\x98\x80" "b") == "ab");
  assert(sanitize("caf\xc3\xa9") == "caf");
  assert(sanitize("  a \t\n  b  ") == "a b");
  assert(sanitize("a\xc2\xa0" "b") == "a b");
  assert(sanitize("\xf0\x9f\x98\x80") == "");
  assert(sanitize("bad \x80 byte") == "bad byte");
  assert(sanitize("") == "");
}

static void test_parse() {
  long pub = at(2026, 11, 23, 16, 48);  // 4:48 PM
  long d = days_from_civil(2026, 11, 23) * 86400L;

  assert(leave("At work until 5:30", pub) == d + 17 * 3600 + 30 * 60);
  assert(leave("At work UNTIL 5:30.", pub) == d + 17 * 3600 + 30 * 60);  // case, trailing dot
  assert(leave("until 6", pub) == d + 18 * 3600);
  assert(leave("until 5:30pm", pub) == d + 17 * 3600 + 30 * 60);
  assert(leave("until 5:30 PM", pub) == d + 17 * 3600 + 30 * 60);
  assert(leave("until 5p", pub) == d + 17 * 3600);
  assert(leave("until 5 p.m.", pub) == d + 17 * 3600);
  assert(leave("until 17:30", pub) == d + 17 * 3600 + 30 * 60);
  assert(leave("till 6", pub) == d + 18 * 3600);

  // arrival: leave = home time minus the walk
  assert(leave("home at 6", pub) == d + 18 * 3600 - WALK * 60);
  assert(leave("Home by 6:15", pub) == d + 18 * 3600 + 15 * 60 - WALK * 60);
  assert(leave("home at 6:00 pm", pub) == d + 18 * 3600 - WALK * 60);

  // am/pm is used as given, and the day follows the publish-time rule
  assert(leave("until 5:30am", pub) == d + 86400 + 5 * 3600 + 30 * 60);  // tomorrow morning
  assert(leave("until 4:30pm", pub) == d + 16 * 3600 + 30 * 60);         // 18 min ago: inside the 60 min window
  assert(leave("until 3:30pm", pub) == d + 86400 + 15 * 3600 + 30 * 60); // 78 min ago: tomorrow

  // the publish-time rule without am/pm
  assert(leave("until 4", pub) == d + 16 * 3600);                // 4:00 PM is 48 min before publish
  assert(leave("until 3", pub) == d + 86400 + 3 * 3600);         // 3 PM is too old, 3 AM tomorrow is earlier than 3 PM tomorrow
  assert(leave("until 9", pub) == d + 21 * 3600);                // 9 PM tonight beats 9 AM tomorrow

  // 12-hour rollover
  long noon = at(2026, 11, 23, 12, 10);
  long dn = days_from_civil(2026, 11, 23) * 86400L;
  assert(leave("until 12:30", noon) == dn + 12 * 3600 + 30 * 60);
  assert(leave("until 12", noon) == dn + 12 * 3600);              // within the window
  assert(leave("until 12am", noon) == dn + 86400);                // midnight tonight
  assert(leave("until 1", noon) == dn + 13 * 3600);               // 1 PM
  assert(leave("until 11", noon) == dn + 23 * 3600);              // 11 AM was an hour+ ago, so 11 PM
  assert(leave("until 12pm", pub) == dn + 86400 + 12 * 3600);

  // past midnight
  long late = at(2026, 11, 23, 23, 30);
  assert(leave("until 1", late) == dn + 86400 + 1 * 3600);
  assert(leave("until 12:30", late) == dn + 86400 + 30 * 60);
  assert(leave("until 12:30am", late) == dn + 86400 + 30 * 60);
  assert(leave("until 11:45", late) == dn + 23 * 3600 + 45 * 60);
  long after_mid = at(2026, 11, 24, 0, 20);
  assert(leave("until 11:45pm", after_mid) == dn + 23 * 3600 + 45 * 60);  // yesterday evening is inside 60 min
  assert(leave("home at 1", late) == dn + 86400 + 3600 - WALK * 60);

  // no time
  assert(leave("Running errands", pub) == -1);
  assert(leave("until later", pub) == -1);
  assert(leave("until 25", pub) == -1);
  assert(leave("until 5:60", pub) == -1);
  assert(leave("until 5:3", pub) == -1);
  assert(leave("until 2026", pub) == -1);
  assert(leave("home at noon", pub) == -1);
  assert(leave("at home until Friday", pub) == -1);
  assert(leave("untilnow 5", pub) == -1);
  assert(leave("home around 6", pub) == -1);
  assert(leave("6 o'clock", pub) == -1);
  // a bad first match does not hide a good second one
  assert(leave("until later, home at 6", pub) == d + 18 * 3600 - WALK * 60);
}

static void test_phase() {
  long L = at(2026, 11, 23, 17, 30);
  PhaseInfo p;

  p = phase_for(false, L, 0, WALK);
  assert(p.phase == NO_TIME);

  p = phase_for(true, L - 59, L, WALK);
  assert(p.phase == AT_WORK && p.countdown == "Leaving now");
  p = phase_for(true, L - 60, L, WALK);
  assert(p.phase == AT_WORK && p.countdown == "Leaving in 1 min");
  p = phase_for(true, L - 42 * 60, L, WALK);
  assert(p.countdown == "Leaving in 42 min");
  p = phase_for(true, L - 42 * 60 - 30, L, WALK);
  assert(p.countdown == "Leaving in 42 min");  // rounds down
  p = phase_for(true, L - 65 * 60, L, WALK);
  assert(p.countdown == "Leaving in 1h 5m");
  p = phase_for(true, L - 60 * 60, L, WALK);
  assert(p.countdown == "Leaving in 1h");
  p = phase_for(true, L - 150 * 60, L, WALK);
  assert(p.countdown == "Leaving in 2h 30m");
  p = phase_for(true, L - 1, L, WALK);
  assert(p.phase == AT_WORK && p.countdown == "Leaving now");

  p = phase_for(true, L, L, WALK);
  assert(p.phase == WALKING && p.progress == 0 && p.home_in == "Home in 20 min");
  p = phase_for(true, L + 10 * 60, L, WALK);
  assert(p.phase == WALKING && std::fabs(p.progress - 0.5) < 1e-9 && p.home_in == "Home in 10 min");
  p = phase_for(true, L + 19 * 60 + 30, L, WALK);
  assert(p.phase == WALKING && p.home_in == "Home in 1 min");
  p = phase_for(true, L + WALK * 60 - 1, L, WALK);
  assert(p.phase == WALKING && p.progress < 1 && p.home_in == "Home in 1 min");
  p = phase_for(true, L + WALK * 60, L, WALK);
  assert(p.phase == HOME);
  p = phase_for(true, L + 5 * 3600, L, WALK);
  assert(p.phase == HOME);
  p = phase_for(true, L + WALK * 60 + 6 * 3600, L, WALK);  // next day: back to the plain message
  assert(p.phase == NO_TIME && p.countdown.empty());
}

static void test_wrap() {
  Layout l = layout_message("At work until 5:30.");
  assert(l.size == 3 && l.lines.size() == 2 && l.lines[0] == "At work until" && l.lines[1] == "5:30.");

  l = layout_message("Got it");
  assert(l.size == 3 && l.lines.size() == 1 && l.lines[0] == "Got it");

  l = layout_message("");
  assert(l.size == 3 && l.lines.empty());

  l = layout_message("exactly sixteen!");  // 16 chars
  assert(l.lines.size() == 1 && l.lines[0] == "exactly sixteen!");

  // 3 lines at size 3 => size 2
  l = layout_message("Picking up the kids then going to dinner");
  assert(l.size == 2 && l.lines.size() == 2);
  assert(l.lines[0] == "Picking up the kids then" && l.lines[1] == "going to dinner");
  l = layout_message("Picking up the kids then dinner");  // fits 2 lines at size 3
  assert(l.size == 3 && l.lines[0] == "Picking up the" && l.lines[1] == "kids then dinner");

  // too long even for size 2: 3 lines, last ends in "..."
  l = layout_message("Running late today because the meeting went long and then I have to stop at the store for milk and eggs");
  assert(l.size == 2 && l.lines.size() == 3);
  for (auto &s : l.lines) assert(s.size() <= 24);
  assert(l.lines[2].size() >= 3 && l.lines[2].substr(l.lines[2].size() - 3) == "...");

  // a long word is broken only when it can't fit a line
  l = layout_message("Go supercalifragilisticexpialidocious now");
  assert(l.size == 2 && l.lines.size() == 3 && l.lines[0] == "Go");
  assert(l.lines[1] == "supercalifragilisticexpi" && l.lines[2] == "alidocious now");
  l = layout_message("abcdefghijklmnopqrstuvwxyz");  // 26 chars, one word
  assert(l.size == 3 && l.lines.size() == 2 && l.lines[0] == "abcdefghijklmnop" && l.lines[1] == "qrstuvwxyz");
  l = layout_message("abcdefghijklmnopqrst");  // 20 chars: breaks at 16 only because no space helps
  assert(l.size == 3 && l.lines.size() == 2 && l.lines[1] == "qrst");
  l = layout_message("hi abcdefghijklmnopqrstuvwxyz");
  assert(l.size == 2 && l.lines.size() == 3 && l.lines[0] == "hi" && l.lines[1] == "abcdefghijklmnopqrstuvwx" && l.lines[2] == "yz");
  // unbroken words stay whole at size 3
  l = layout_message("one two three four");
  assert(l.size == 3 && l.lines[0] == "one two three" && l.lines[1] == "four");
  // truncation of a long single word
  l = layout_message(std::string(100, 'x'));
  assert(l.size == 2 && l.lines.size() == 3 && l.lines[2] == std::string(21, 'x') + "...");
}

// Real values (sunrise-sunset.org, Rexburg 43.826 N 111.789 W), local minutes after midnight.
static void test_sun() {
  const double lat = 43.826, lon = -111.789;
  SunTimes s = sun_times(2026, 6, 21, lat, lon, -360);  // MDT
  double rise = 5 * 60 + 45 + 3 / 60.0, set = 21 * 60 + 13 + 2 / 60.0;
  printf("jun21 rise %.1f (real %.1f) set %.1f (real %.1f)\n", s.rise, rise, s.set, set);
  assert(std::fabs(s.rise - rise) < 10 && std::fabs(s.set - set) < 10);

  s = sun_times(2026, 12, 21, lat, lon, -420);  // MST
  rise = 7 * 60 + 58 + 4 / 60.0, set = 16 * 60 + 52 + 40 / 60.0;
  printf("dec21 rise %.1f (real %.1f) set %.1f (real %.1f)\n", s.rise, rise, s.set, set);
  assert(std::fabs(s.rise - rise) < 10 && std::fabs(s.set - set) < 10);

  assert(sky_for(12 * 60, s) == SKY_DAY);
  assert(sky_for(s.set + 40, s) == SKY_DUSK);
  assert(sky_for(s.set + 41, s) == SKY_NIGHT);
  assert(sky_for(s.set - 40, s) == SKY_DUSK);
  assert(sky_for(s.set - 41, s) == SKY_DAY);
  assert(sky_for(s.rise - 40, s) == SKY_DUSK);
  assert(sky_for(s.rise - 41, s) == SKY_NIGHT);
  assert(sky_for(s.rise + 41, s) == SKY_DAY);
  assert(sky_for(0, s) == SKY_NIGHT);
  assert(sky_for(23 * 60, s) == SKY_NIGHT);
}

static void test_calendar() {
  int y, m, d;
  civil_from_days(days_from_civil(2026, 11, 23), y, m, d);
  assert(y == 2026 && m == 11 && d == 23);
  assert(days_from_civil(1970, 1, 1) == 0);
  civil_from_days(0, y, m, d);
  assert(y == 1970 && m == 1 && d == 1);
}

int main() {
  test_sanitize();
  test_parse();
  test_phase();
  test_wrap();
  test_sun();
  test_calendar();
  printf("all logic tests passed\n");
  return 0;
}
