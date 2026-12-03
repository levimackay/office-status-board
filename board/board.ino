#include "config.h"
#include "net.h"
#include "scene.h"

#define FRAME_MS 83  // about 12 fps

void setup() {
  Serial.begin(115200);
  scene_begin();
  net_begin();
}

void loop() {
  uint32_t start = millis();
  scene_frame(net_get());
  while (millis() - start < FRAME_MS) {
    scene_poll_button();
    delay(5);
  }
}
