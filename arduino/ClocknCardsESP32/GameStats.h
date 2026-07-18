#pragma once

#include <Preferences.h>
#include <stdint.h>

#include "Player.h"

// Persistent career stats (NVS). Small enough to keep on-device — no SD needed.
class GameStats {
 public:
  static constexpr uint32_t kMagic = 0xCB570001;
  static constexpr uint8_t kMaxOpponents = 12;
  static constexpr uint8_t kRankSlots = 14;  // index 1..13 used

  struct OpponentRecord {
    char name[Player::kMaxNameLen] = {};
    uint16_t games = 0;
    uint16_t wins = 0;    // local player beat this opponent
    uint16_t losses = 0;  // local player lost to this opponent
  };

  struct Data {
    uint32_t magic = kMagic;
    uint32_t soloWins = 0;
    uint32_t soloLosses = 0;
    uint32_t mpWins = 0;
    uint32_t mpLosses = 0;
    uint32_t rankPlayed[kRankSlots] = {};
    uint32_t rankLostTo[kRankSlots] = {};
    uint8_t opponentCount = 0;
    OpponentRecord opponents[kMaxOpponents] = {};
  };

  void begin();
  void save();
  void reset();

  const Data& data() const { return _data; }

  void recordRankPlayed(uint8_t rank);
  void recordRankLostTo(uint8_t rank);
  void recordSoloResult(bool won);
  void recordMpResult(bool won);
  void recordOpponent(const char* name, bool localWon);

  static const char* rankLabel(uint8_t rank);

 private:
  void load();
  int8_t findOpponent(const char* name) const;

  Preferences _prefs;
  Data _data;
  bool _dirty = false;
};

GameStats& gameStats();
