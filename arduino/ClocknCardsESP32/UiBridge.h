#pragma once

#include "UiScreenMode.h"

enum class ClockRedrawScope : uint8_t {
  HandAndStatus = 0,
  PostAnimation,
  RoundUpdate,
  Full,
};

void uiSetMode(UiScreenMode mode);
UiScreenMode uiGetMode();
bool uiConsumeClockDirty();
ClockRedrawScope uiConsumeClockRedrawScope();
void uiRequestClockRedraw(ClockRedrawScope scope = ClockRedrawScope::RoundUpdate);
