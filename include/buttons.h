#pragma once

// Buttons / footswitch: up to 8, pin and function from state.pins (page System → Anschlüsse).
// Each between GPIO and GND (internal pull-up; GPIO 34–39 need an external one).
// Unconnected pins do nothing.

void setupButtons();

// Call in loop() (debounced, ~30 ms)
void handleButtons();
