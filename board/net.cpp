#include "net.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include "ca.h"
#include "config.h"
#include "logic.h"
#include "secrets.h"

// st is shared with the screen. Only touch it with the mutex held.
static NetState st;
static SemaphoreHandle_t mu;
static volatile bool reply_wanted;
static Preferences prefs;

static void lock() { xSemaphoreTake(mu, portMAX_DELAY); }
static void unlock() { xSemaphoreGive(mu); }

// The message survives a power cut: it is back on screen at boot, before WiFi is up.
static void save_message() {
  prefs.begin("board", false);
  prefs.putString("text", st.text);
  prefs.putULong("time", (unsigned long)st.msg_time);
  prefs.putString("id", st.id);
  prefs.putBool("acked", st.acked);
  prefs.end();
}

static void load_message() {
  prefs.begin("board", true);
  String text = prefs.getString("text", "");
  if (text.length()) {
    strlcpy(st.text, text.c_str(), sizeof st.text);
    st.msg_time = (long)prefs.getULong("time", 0);
    strlcpy(st.id, prefs.getString("id", "").c_str(), sizeof st.id);
    st.acked = prefs.getBool("acked", false);
    st.has_msg = true;
  }
  prefs.end();
  Serial.printf("saved message: %s\n", st.has_msg ? st.text : "(none)");
}

static String topic_url() { return String("https://ntfy.sh/") + NTFY_TOPIC; }

// ntfy's own ids are 12 letters and digits. Anything else is ignored, and it never reaches a URL.
static bool valid_id(const char *s) {
  size_t n = strlen(s);
  if (n == 0 || n >= sizeof st.id) return false;
  for (size_t i = 0; i < n; i++)
    if (!isalnum((unsigned char)s[i])) return false;
  return true;
}

// Skips the newlines between JSON lines. False once the server has closed and nothing is left,
// so the end of a poll doesn't sit out a read timeout.
static bool next_line_ready(WiFiClientSecure &c, uint32_t deadline) {
  for (;;) {
    while (c.available()) {
      int ch = c.peek();
      if (ch != '\n' && ch != '\r' && ch != ' ') return true;
      c.read();
    }
    if (!c.connected() || (int32_t)(millis() - deadline) > 0) return false;
    delay(10);
  }
}

// Asks ntfy for messages after since_id (or the last 12 hours) and keeps the newest one that
// isn't one of our own replies.
static void poll(String &since_id) {
  WiFiClientSecure client;
  client.setCACert(NTFY_ROOT_CA);
  HTTPClient http;
  http.setTimeout(10000);
  http.useHTTP10(true);  // a plain body, not chunked, so it can be parsed as it arrives
  String url = topic_url() + "/json?poll=1&since=" + (since_id.length() ? since_id : String("12h"));
  if (!http.begin(client, url)) {
    Serial.println("poll: begin failed");
    return;
  }
  int code = http.GET();
  if (code != 200) {
    Serial.printf("poll: HTTP %d\n", code);
    if (since_id.length() && (code == 400 || code == 404)) since_id = "";  // ntfy forgot that id
    http.end();
    return;
  }
  // One JSON line at a time straight off the socket, keeping only the fields used, so a flood
  // of big messages can't run the board out of memory. Whatever is left waits for the next poll.
  JsonDocument filter;
  for (const char *f : {"id", "event", "time", "message", "tags"}) filter[f] = true;
  uint32_t deadline = millis() + 8000;
  int count = 0;
  String new_id, new_text;
  long new_time = 0;
  while (next_line_ready(client, deadline)) {
    JsonDocument doc;
    if (deserializeJson(doc, client, DeserializationOption::Filter(filter))) break;  // stream out of step: stop
    if (strcmp(doc["event"] | "", "message") != 0) continue;
    const char *id = doc["id"] | "";
    if (!valid_id(id)) continue;
    count++;
    since_id = id;
    bool reply = false;
    for (JsonVariant tag : doc["tags"].as<JsonArray>())
      if (strcmp(tag | "", "reply") == 0) reply = true;
    if (reply) continue;
    std::string text = logic::sanitize(doc["message"] | "");
    if (text.empty()) continue;
    if (text.size() > MSG_MAX) text.resize(MSG_MAX);
    new_id = since_id;
    new_text = text.c_str();
    new_time = doc["time"] | 0L;
  }
  http.end();
  Serial.printf("poll: %d messages\n", count);

  if (!new_id.length()) return;
  lock();
  bool changed = new_id != st.id;
  if (changed) {
    strlcpy(st.text, new_text.c_str(), sizeof st.text);
    strlcpy(st.id, new_id.c_str(), sizeof st.id);
    st.msg_time = new_time;
    st.has_msg = true;
    st.acked = false;
    st.reply = REPLY_IDLE;
    save_message();
  }
  unlock();
  if (changed) Serial.printf("new message %s: %s\n", new_id.c_str(), new_text.c_str());
}

static bool send_reply() {
  WiFiClientSecure client;
  client.setCACert(NTFY_ROOT_CA);
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, topic_url())) return false;
  http.addHeader("Title", "Message board");
  http.addHeader("Tags", "reply");
  http.addHeader("Content-Type", "text/plain");
  int code = http.POST("Got it");
  http.end();
  Serial.printf("reply: HTTP %d\n", code);
  return code == 200;
}

static void finish_reply(bool ok, const char *id) {
  lock();
  if (strcmp(id, st.id) == 0) {  // a newer message may have arrived while sending
    st.acked = ok;
    st.reply = ok ? REPLY_IDLE : REPLY_FAILED;
    if (ok) save_message();
  }
  unlock();
  Serial.printf("reply %s\n", ok ? "sent" : "failed");
}

// The message A was pressed for. A newer one may have arrived since; it doesn't get marked Sent.
static char reply_id[sizeof st.id];

static void take_reply(char *id) {
  lock();
  strlcpy(id, reply_id, sizeof st.id);
  reply_wanted = false;
  unlock();
}

static void run_reply() {
  char id[sizeof st.id];
  take_reply(id);
  finish_reply(send_reply(), id);
}

static void net_task(void *) {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  uint32_t backoff = 1000, last_poll = 0;
  bool polled = false, clock_set = false;
  String since_id = st.id;  // after a reboot, pick up from the saved message

  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      lock();
      st.wifi_ok = false;
      unlock();
      Serial.printf("wifi: connecting to %s\n", WIFI_SSID);
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
      for (uint32_t t0 = millis(); WiFi.status() != WL_CONNECTED && millis() - t0 < 15000;) {
        if (reply_wanted) {  // no WiFi: don't leave the button waiting
          char id[sizeof st.id];
          take_reply(id);
          finish_reply(false, id);
        }
        vTaskDelay(pdMS_TO_TICKS(200));
      }
      if (WiFi.status() != WL_CONNECTED) {
        Serial.printf("wifi: failed, retrying in %u s\n", (unsigned)(backoff / 1000));
        vTaskDelay(pdMS_TO_TICKS(backoff));
        backoff = min<uint32_t>(backoff * 2, 30000);
        continue;
      }
      backoff = 1000;
      Serial.printf("wifi: connected, ip %s\n", WiFi.localIP().toString().c_str());
      if (!clock_set) {
        configTzTime(TZ, "pool.ntp.org", "time.nist.gov");
        clock_set = true;
      }
    }

    bool valid = time(nullptr) > 1700000000;
    lock();
    st.wifi_ok = true;
    if (valid && !st.time_valid) Serial.println("clock: set");
    st.time_valid = valid;
    unlock();

    if (reply_wanted) {
      run_reply();
    } else if (!polled || millis() - last_poll >= POLL_MS) {
      polled = true;
      last_poll = millis();
      poll(since_id);
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

void net_begin() {
  mu = xSemaphoreCreateMutex();
  load_message();
  xTaskCreatePinnedToCore(net_task, "net", 16384, nullptr, 1, nullptr, 0);
}

NetState net_get() {
  lock();
  NetState copy = st;
  unlock();
  return copy;
}

void net_request_reply() {
  lock();
  if (st.has_msg && !st.acked && st.reply != REPLY_SENDING) {
    st.reply = REPLY_SENDING;
    strlcpy(reply_id, st.id, sizeof reply_id);
    reply_wanted = true;
  }
  unlock();
}

void net_clear_failure() {
  lock();
  if (st.reply == REPLY_FAILED) st.reply = REPLY_IDLE;
  unlock();
}
