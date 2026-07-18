#include "UiBridge.h"

static UiScreenMode s_mode = UiScreenMode::MainMenu;
static bool s_clockDirty = true;
static ClockRedrawScope s_clockScope = ClockRedrawScope::Full;

namespace {

uint8_t scopeRank(ClockRedrawScope scope) {
  switch (scope) {
    case ClockRedrawScope::HandAndStatus:
      return 1;
    case ClockRedrawScope::PostAnimation:
      return 2;
    case ClockRedrawScope::RoundUpdate:
      return 3;
    case ClockRedrawScope::Full:
      return 4;
    default:
      return 0;
  }
}

}  // namespace

void uiSetMode(UiScreenMode mode) {
  s_mode = mode;
  s_clockDirty = true;
  s_clockScope = ClockRedrawScope::Full;
}

UiScreenMode uiGetMode() { return s_mode; }

bool uiConsumeClockDirty() {
  if (!s_clockDirty) {
    return false;
  }
  s_clockDirty = false;
  return true;
}

ClockRedrawScope uiConsumeClockRedrawScope() {
  const ClockRedrawScope scope = s_clockScope;
  s_clockScope = ClockRedrawScope::RoundUpdate;
  return scope;
}

void uiRequestClockRedraw(ClockRedrawScope scope) {
  if (!s_clockDirty) {
    s_clockDirty = true;
    s_clockScope = scope;
    return;
  }

  // Critical MP case: a late RoundUpdate (gsync / overlay) must not replace
  // PostAnimation. RoundUpdate calls drawClockBase() and tears the clock face
  // right after the hand finishes moving. PostAnimation already refreshes
  // coins + hand without repainting the whole face.
  if (s_clockScope == ClockRedrawScope::PostAnimation &&
      scope == ClockRedrawScope::RoundUpdate) {
    return;
  }

  if (scopeRank(scope) < scopeRank(s_clockScope)) {
    return;
  }

  s_clockScope = scope;
}
