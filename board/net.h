#pragma once
#include <Arduino.h>

#define MSG_MAX 200  // characters kept of a message

enum ReplyState { REPLY_IDLE, REPLY_SENDING, REPLY_FAILED };

// A copy of what the network task knows, for the screen to draw.
struct NetState {
  bool wifi_ok;
  bool time_valid;
  bool has_msg;
  char text[MSG_MAX + 1];  // already sanitized to ASCII
  long msg_time;           // unix seconds the message was published
  char id[24];
  bool acked;              // "Got it" went out for this message
  ReplyState reply;
};

// Loads the saved message, then starts WiFi and polling on core 0.
void net_begin();
NetState net_get();
// Posts "Got it" in the background. The result shows up in NetState (acked or REPLY_FAILED).
void net_request_reply();
// Back to idle after a failure has been shown.
void net_clear_failure();
