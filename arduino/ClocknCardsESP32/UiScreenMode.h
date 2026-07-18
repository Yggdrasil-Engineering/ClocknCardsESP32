#pragma once

#include <stdint.h>

enum class UiScreenMode : uint8_t {
  MainMenu = 0,
  ClockView,
  Settings,
  Lobby,
  Stats,
};
