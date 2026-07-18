#pragma once

#include "ClockScreen.h"
#include "GameState.h"

namespace PlayLog {

struct Entry {
  uint8_t cardCount = 0;
  Card card;
  bool bankrupt = false;
};

void buildField(const Entry entries[GameState::kMaxPlayers], char* out,
                size_t outLen);
void addFromField(ClockScreen& screen, const GameState& state,
                  uint8_t localIndex, const char* field);
void addRound(ClockScreen& screen, const GameState& state, uint8_t localIndex,
              const Entry entries[GameState::kMaxPlayers]);

}  // namespace PlayLog
