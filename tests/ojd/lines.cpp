// SPDX-License-Identifier: GPL-3.0-or-later
#include "nexus/ojd/protocol.hpp"
#include <iostream>

int main() {
  using namespace nexus::ojd;
  auto emit = [](const std::string &line){ std::cout << line << '\n'; };
  emit(build_hello_token("sunshine", "fixture", "fixture-nonce"));
  emit(build_hello_signature_grant());
  emit(build_feed_request(Persona::sdl_compatible));
  emit(build_feed_request(Persona::generic));
  Frame frame;
  frame.buttons = {Button::west, Button::left_shoulder};
  frame.axes = {{Axis::left_stick_x, -0.5}, {Axis::right_trigger, 0.75}};
  frame.dpad = {Button::dpad_up};
  emit(build_frame(frame));
  emit(build_frame({}));
  emit(build_keepalive());
  emit(build_drain());
}
