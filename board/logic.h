#pragma once
// Message board logic with no Arduino dependencies, so it runs in the host tests too.
// "Local seconds" below means seconds since 1970-01-01 00:00 on the local wall clock.
#include <cmath>
#include <string>
#include <vector>

namespace logic {

// ---- text ----

// Cuts a UTF-8 message down to ASCII the 5x7 font can draw. Curly quotes, dashes and the
// ellipsis become their ASCII look-alikes; emoji and everything else non-ASCII is dropped.
inline std::string sanitize(const std::string &in) {
  std::string out;
  bool space = false;
  auto put = [&](char c) {
    if (space && !out.empty()) out += ' ';
    space = false;
    out += c;
  };
  size_t i = 0;
  while (i < in.size()) {
    unsigned char c = in[i];
    if (c < 0x80) {
      i++;
      if (c <= ' ' || c == 0x7f) space = true;
      else put((char)c);
      continue;
    }
    int len = c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : c >= 0xc0 ? 2 : 1;  // 1: stray continuation byte
    if (len == 1 || i + len > in.size()) {
      i++;
      continue;
    }
    unsigned cp = len == 2 ? c & 0x1f : len == 3 ? c & 0x0f : c & 0x07;
    for (int k = 1; k < len; k++) cp = (cp << 6) | (in[i + k] & 0x3f);
    i += len;
    switch (cp) {
      case 0x00a0: space = true; break;
      case 0x2018: case 0x2019: case 0x201a: case 0x2032: put('\''); break;
      case 0x201c: case 0x201d: case 0x201e: case 0x2033: put('"'); break;
      case 0x2013: case 0x2014: case 0x2212: put('-'); break;
      case 0x2026: put('.'); put('.'); put('.'); break;
      default: break;
    }
  }
  return out;
}

// Greedy word wrap. A word longer than a line goes on its own lines, cut at the width.
inline std::vector<std::string> wrap_lines(const std::string &s, size_t width) {
  std::vector<std::string> lines;
  std::string cur;
  size_t i = 0;
  while (i < s.size()) {
    while (i < s.size() && s[i] == ' ') i++;
    size_t j = i;
    while (j < s.size() && s[j] != ' ') j++;
    std::string word = s.substr(i, j - i);
    i = j;
    if (word.empty()) break;
    if (word.size() > width) {
      if (!cur.empty()) lines.push_back(cur), cur.clear();
      while (word.size() > width) {
        lines.push_back(word.substr(0, width));
        word.erase(0, width);
      }
      cur = word;
    } else if (cur.empty()) {
      cur = word;
    } else if (cur.size() + 1 + word.size() <= width) {
      cur += ' ' + word;
    } else {
      lines.push_back(cur);
      cur = word;
    }
  }
  if (!cur.empty()) lines.push_back(cur);
  return lines;
}

struct Layout {
  int size = 3;  // text size: 3 is 16 chars a line, 2 is 24
  std::vector<std::string> lines;
};

// Size 3 if it fits in 2 lines, else size 2 with at most 3 lines; a cut ends in "...".
inline Layout layout_message(const std::string &text) {
  Layout l;
  l.lines = wrap_lines(text, 16);
  if (l.lines.size() <= 2) return l;
  l.size = 2;
  l.lines = wrap_lines(text, 24);
  if (l.lines.size() > 3) {
    l.lines.resize(3);
    std::string &last = l.lines[2];
    if (last.size() > 21) last.resize(21);
    while (!last.empty() && last.back() == ' ') last.pop_back();
    last += "...";
  }
  return l;
}

// ---- calendar ----

inline long days_from_civil(int y, int m, int d) {
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  long yoe = y - era * 400;
  long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

inline long local_secs(int y, int mo, int d, int h, int mi, int s = 0) {
  return days_from_civil(y, mo, d) * 86400L + h * 3600L + mi * 60L + s;
}

inline void civil_from_days(long z, int &y, int &m, int &d) {
  z += 719468;
  long era = (z >= 0 ? z : z - 146096) / 146097;
  long doe = z - era * 146097;
  long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  long mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y = (int)(yoe + era * 400 + (m <= 2));
}

// ---- "until 5:30" / "home at 6" ----

namespace detail {

inline bool is_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
inline bool is_digit(char c) { return c >= '0' && c <= '9'; }

struct Clock {
  int h, m;
  int ampm;  // 0 none, 1 am, 2 pm
};

// Reads H or H:MM with an optional a/am/p/pm starting at s[i] (after any spaces).
inline bool read_clock(const std::string &s, size_t i, Clock &c) {
  auto at = [&](size_t k) { return k < s.size() ? s[k] : '\0'; };
  while (at(i) == ' ') i++;
  if (!is_digit(at(i))) return false;
  int h = at(i++) - '0';
  if (is_digit(at(i))) h = h * 10 + (at(i++) - '0');
  if (is_digit(at(i))) return false;
  int m = 0;
  if (at(i) == ':') {
    if (!is_digit(at(i + 1)) || !is_digit(at(i + 2)) || is_digit(at(i + 3))) return false;
    m = (at(i + 1) - '0') * 10 + (at(i + 2) - '0');
    i += 3;
  }
  int ampm = 0;
  size_t k = i;
  if (at(k) == ' ') k++;
  char a = at(k);
  if (a == 'a' || a == 'p') {
    size_t e = k + 1;
    if (at(e) == '.') e++;
    if (at(e) == 'm') e++;
    if (at(e) == '.') e++;
    if (!is_alpha(at(e)) && !is_digit(at(e))) {
      ampm = a == 'a' ? 1 : 2;
      i = e;
    }
  }
  if (ampm == 0 && is_alpha(at(i))) return false;  // "5th", "6ish"
  if (ampm) {
    if (h < 1 || h > 12) return false;
  } else if (h > 23) {
    return false;
  }
  if (m > 59) return false;
  c = {h, m, ampm};
  return true;
}

}  // namespace detail

// Finds "until 5:30" (he leaves then) or "home at 6" / "home by 6:15" (he gets home then, so
// he leaves walk_min earlier). With no am/pm it takes the earliest H or H+12 that is at or after
// 60 minutes before publish_local; for the arrival wording that rule applies to the home time.
// Returns the leave time in local seconds.
inline bool parse_leave(const std::string &msg, long publish_local, int walk_min, long &leave_local) {
  std::string s = msg;
  for (char &c : s) c = (c >= 'A' && c <= 'Z') ? c + 32 : c;
  struct Kw { const char *word; bool arrive; };
  static const Kw kws[] = {{"until", false}, {"till", false}, {"home at", true}, {"home by", true}};
  for (size_t i = 0; i < s.size(); i++) {
    if (i > 0 && (detail::is_alpha(s[i - 1]) || detail::is_digit(s[i - 1]))) continue;
    for (const Kw &kw : kws) {
      std::string w = kw.word;
      if (s.compare(i, w.size(), w) != 0) continue;
      size_t after = i + w.size();
      if (after >= s.size() || s[after] != ' ') continue;
      detail::Clock c;
      if (!detail::read_clock(s, after, c)) continue;

      int cand[2], n = 0;
      if (c.ampm) cand[n++] = (c.h % 12 + (c.ampm == 2 ? 12 : 0)) * 60 + c.m;
      else if (c.h == 0 || c.h >= 13) cand[n++] = c.h * 60 + c.m;
      else {
        cand[n++] = (c.h % 12) * 60 + c.m;
        cand[n++] = (c.h % 12 + 12) * 60 + c.m;
      }
      long day = publish_local >= 0 ? publish_local / 86400 : -((-publish_local + 86399) / 86400);
      long floor_t = publish_local - 3600, best = -1;
      for (int k = 0; k < n; k++)
        for (int dd = -1; dd <= 1; dd++) {
          long t = (day + dd) * 86400L + cand[k] * 60L;
          if (t >= floor_t && (best < 0 || t < best)) best = t;
        }
      if (best < 0) continue;
      leave_local = kw.arrive ? best - walk_min * 60L : best;
      return true;
    }
  }
  return false;
}

// ---- phase ----

enum Phase { NO_TIME, AT_WORK, WALKING, HOME };

struct PhaseInfo {
  Phase phase = NO_TIME;
  double progress = 0;     // WALKING: 0..1 of the way home
  std::string countdown;   // AT_WORK: "Leaving in 42 min"
  std::string home_in;     // WALKING: "Home in 12 min"
};

inline std::string countdown_text(long seconds) {
  if (seconds < 60) return "Leaving now";
  long mins = seconds / 60;
  long hr = mins / 60, mn = mins % 60;
  // Over an hour it's "1h 5m", so the line still fits beside the A prompt at size 2.
  if (hr == 0) return "Leaving in " + std::to_string(mn) + " min";
  std::string s = "Leaving in " + std::to_string(hr) + "h";
  if (mn > 0) s += " " + std::to_string(mn) + "m";
  return s;
}

const long HOME_HOLD_S = 6 * 3600L;  // how long "Should be home now." stays up after arriving

inline PhaseInfo phase_for(bool has_time, long now_local, long leave_local, int walk_min) {
  PhaseInfo p;
  if (!has_time) return p;
  long walk = walk_min * 60L;
  if (now_local < leave_local) {
    p.phase = AT_WORK;
    p.countdown = countdown_text(leave_local - now_local);
  } else if (now_local < leave_local + walk) {
    p.phase = WALKING;
    p.progress = (double)(now_local - leave_local) / (double)walk;
    long left = leave_local + walk - now_local;
    p.home_in = "Home in " + std::to_string((left + 59) / 60) + " min";
  } else if (now_local < leave_local + walk + HOME_HOLD_S) {
    p.phase = HOME;
  }  // later than that the time is stale (yesterday's "until 5:30"): just show the message
  return p;
}

// ---- sun ----

struct SunTimes {
  double rise, set;  // minutes after local midnight
};

// Sunrise and sunset (NOAA's formulas) for a date. lon is positive east, utc_offset_min is the
// local zone's offset (-420 for MST, -360 for MDT).
inline SunTimes sun_times(int year, int month, int day, double lat, double lon, int utc_offset_min) {
  const double PI_ = 3.14159265358979323846, RAD = PI_ / 180;
  double jd = days_from_civil(year, month, day) + 2440587.5 + 0.5 - utc_offset_min / 1440.0;  // local noon
  double T = (jd - 2451545.0) / 36525.0;
  double L0 = std::fmod(280.46646 + T * (36000.76983 + T * 0.0003032), 360.0);
  double M = 357.52911 + T * (35999.05029 - 0.0001537 * T);
  double e = 0.016708634 - T * (0.000042037 + 0.0000001267 * T);
  double C = std::sin(M * RAD) * (1.914602 - T * (0.004817 + 0.000014 * T)) +
             std::sin(2 * M * RAD) * (0.019993 - 0.000101 * T) + std::sin(3 * M * RAD) * 0.000289;
  double omega = 125.04 - 1934.136 * T;
  double lambda = L0 + C - 0.00569 - 0.00478 * std::sin(omega * RAD);
  double eps0 = 23.0 + (26.0 + (21.448 - T * (46.815 + T * (0.00059 - T * 0.001813))) / 60.0) / 60.0;
  double eps = eps0 + 0.00256 * std::cos(omega * RAD);
  double decl = std::asin(std::sin(eps * RAD) * std::sin(lambda * RAD));
  double y = std::tan(eps * RAD / 2) * std::tan(eps * RAD / 2);
  double eq = 4 / RAD * (y * std::sin(2 * L0 * RAD) - 2 * e * std::sin(M * RAD) +
                       4 * e * y * std::sin(M * RAD) * std::cos(2 * L0 * RAD) -
                       0.5 * y * y * std::sin(4 * L0 * RAD) - 1.25 * e * e * std::sin(2 * M * RAD));
  double c = std::cos(90.833 * RAD) / (std::cos(lat * RAD) * std::cos(decl)) - std::tan(lat * RAD) * std::tan(decl);
  if (c > 1) c = 1;
  if (c < -1) c = -1;
  double ha = std::acos(c) / RAD;  // degrees
  double noon_utc = 720 - 4 * lon - eq;
  return {noon_utc - 4 * ha + utc_offset_min, noon_utc + 4 * ha + utc_offset_min};
}

enum Sky { SKY_NIGHT, SKY_DUSK, SKY_DAY };

// Dusk within 40 minutes either side of sunrise or sunset, day between them, night otherwise.
inline Sky sky_for(double minute, const SunTimes &sun) {
  if (std::fabs(minute - sun.rise) <= 40 || std::fabs(minute - sun.set) <= 40) return SKY_DUSK;
  return minute > sun.rise && minute < sun.set ? SKY_DAY : SKY_NIGHT;
}

}  // namespace logic
