#pragma once
#include "net.h"

// Starts the screen. It stays dark until the first frame is drawn.
void scene_begin();
// Draws and sends one frame from the latest network state.
void scene_frame(const NetState &net);
// Reads the A button. Call it often (every few ms) so a short tap isn't missed.
void scene_poll_button();
