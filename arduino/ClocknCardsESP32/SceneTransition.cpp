#include "SceneTransition.h"

#include <Arduino.h>

#include "BacklightController.h"
#include "config.h"

namespace {

enum class State : uint8_t {
  Idle,
  Dimming,
  Brightening,
  LoseFlicker,
  LoseDimOut,
  LoseHold,
  BootFlicker,
};

State s_state = State::Idle;
SceneTransitionAction s_action = nullptr;
unsigned long s_phaseStartMs = 0;

void runAction() {
  if (s_action) {
    s_action();
    s_action = nullptr;
  }
}

void beginBrighten(uint16_t durationMs) {
  s_state = State::Brightening;
  backlight().fadeTo(BacklightController::kFullBrightness, durationMs);
}

}  // namespace

void sceneTransitionBegin(SceneTransitionAction action) {
  if (!action || s_state != State::Idle) {
    return;
  }

  s_action = action;
  s_state = State::Dimming;
  backlight().fadeTo(BACKLIGHT_DIM_LEVEL, SCENE_FADE_MS);
}

void sceneTransitionBeginLose(SceneTransitionAction action) {
  if (!action || s_state != State::Idle) {
    return;
  }

  s_action = action;
  s_state = State::LoseFlicker;
  s_phaseStartMs = millis();
}

void sceneTransitionBeginBoot() {
  if (s_state != State::Idle) {
    return;
  }

  s_action = nullptr;
  backlight().setImmediate(0);
  s_state = State::BootFlicker;
  s_phaseStartMs = millis();
}

bool sceneTransitionActive() { return s_state != State::Idle; }

bool sceneTransitionTick() {
  if (s_state == State::Idle) {
    return false;
  }

  if (s_state == State::Dimming) {
    if (backlight().tickFade()) {
      return true;
    }
    runAction();
    beginBrighten(SCENE_FADE_MS);
    return true;
  }

  if (s_state == State::LoseFlicker) {
    const unsigned long elapsed = millis() - s_phaseStartMs;
    if (elapsed >= LOSE_FLICKER_MS) {
      s_state = State::LoseDimOut;
      backlight().fadeTo(0, LOSE_DIM_MS);
      return true;
    }

    // Dying-power envelope: spikes get rarer and darker over the second.
    const uint16_t t = (uint16_t)elapsed;
    const uint8_t env = (uint8_t)(255 - (uint16_t)t * 200 / LOSE_FLICKER_MS);
    const uint8_t noise =
        (uint8_t)(((millis() * 1103515245u) + 12345u) >> 16);
    uint8_t level;
    if ((noise & 0x0F) == 0) {
      level = 0;  // hard black flash
    } else if ((noise & 0x07) == 0) {
      level = env;  // bright spike
    } else if ((noise & 0x03) == 0) {
      level = (uint8_t)(env / 3);
    } else {
      level = (uint8_t)((uint16_t)(20 + (noise % 50)) * env / 255);
    }
    backlight().setImmediate(level);
    return true;
  }

  if (s_state == State::BootFlicker) {
    const unsigned long elapsed = millis() - s_phaseStartMs;
    if (elapsed >= BOOT_FLICKER_MS) {
      beginBrighten(BOOT_BRIGHTEN_MS);
      return true;
    }

    // CRT warm-up envelope: spikes grow brighter as the tube comes alive.
    const uint16_t t = (uint16_t)elapsed;
    const uint8_t env = (uint8_t)((uint16_t)t * 200 / BOOT_FLICKER_MS);
    const uint8_t noise =
        (uint8_t)(((millis() * 1103515245u) + 12345u) >> 16);
    uint8_t level;
    if ((noise & 0x0F) == 0) {
      level = 0;  // hard black flash
    } else if ((noise & 0x07) == 0) {
      level = env;  // bright spike
    } else if ((noise & 0x03) == 0) {
      level = (uint8_t)(env / 3);
    } else {
      level = (uint8_t)((uint16_t)(10 + (noise % 40)) * env / 255);
    }
    backlight().setImmediate(level);
    return true;
  }

  if (s_state == State::LoseDimOut) {
    if (backlight().tickFade()) {
      return true;
    }
    s_state = State::LoseHold;
    s_phaseStartMs = millis();
    backlight().setImmediate(0);
    return true;
  }

  if (s_state == State::LoseHold) {
    if ((millis() - s_phaseStartMs) < LOSE_HOLD_MS) {
      return true;
    }
    runAction();
    beginBrighten(LOSE_BRIGHTEN_MS);
    return true;
  }

  if (s_state == State::Brightening) {
    if (backlight().tickFade()) {
      return true;
    }
    s_state = State::Idle;
    return false;
  }

  s_state = State::Idle;
  return false;
}
