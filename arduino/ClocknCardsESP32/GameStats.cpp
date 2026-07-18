#include "GameStats.h"

#include <Arduino.h>
#include <string.h>

namespace {

GameStats s_stats;

}  // namespace

GameStats& gameStats() { return s_stats; }

const char* GameStats::rankLabel(uint8_t rank) {
  static const char* const kLabels[] = {
      "-", "A",  "2", "3", "4", "5",  "6",
      "7", "8",  "9", "10", "J", "Q", "K"};
  if (rank >= 1 && rank <= 13) {
    return kLabels[rank];
  }
  return "-";
}

void GameStats::begin() {
  _prefs.begin("cb_stats", false);
  load();
}

void GameStats::load() {
  _data = Data{};
  _data.magic = kMagic;
  const size_t got = _prefs.getBytes("blob", &_data, sizeof(_data));
  if (got != sizeof(_data) || _data.magic != kMagic) {
    _data = Data{};
    _data.magic = kMagic;
    _dirty = true;
    save();
    return;
  }
  if (_data.opponentCount > kMaxOpponents) {
    _data.opponentCount = kMaxOpponents;
  }
  _dirty = false;
}

void GameStats::save() {
  if (!_dirty) {
    return;
  }
  _data.magic = kMagic;
  _prefs.putBytes("blob", &_data, sizeof(_data));
  _dirty = false;
}

void GameStats::reset() {
  _data = Data{};
  _data.magic = kMagic;
  _dirty = true;
  save();
}

void GameStats::recordRankPlayed(uint8_t rank) {
  if (rank < 1 || rank > 13) {
    return;
  }
  _data.rankPlayed[rank]++;
  _dirty = true;
}

void GameStats::recordRankLostTo(uint8_t rank) {
  if (rank < 1 || rank > 13) {
    return;
  }
  _data.rankLostTo[rank]++;
  _dirty = true;
}

void GameStats::recordSoloResult(bool won) {
  if (won) {
    _data.soloWins++;
  } else {
    _data.soloLosses++;
  }
  _dirty = true;
  save();
}

void GameStats::recordMpResult(bool won) {
  if (won) {
    _data.mpWins++;
  } else {
    _data.mpLosses++;
  }
  _dirty = true;
  save();
}

int8_t GameStats::findOpponent(const char* name) const {
  if (!name || !name[0]) {
    return -1;
  }
  for (uint8_t i = 0; i < _data.opponentCount; i++) {
    if (strncmp(_data.opponents[i].name, name, Player::kMaxNameLen) == 0) {
      return (int8_t)i;
    }
  }
  return -1;
}

void GameStats::recordOpponent(const char* name, bool localWon) {
  if (!name || !name[0]) {
    return;
  }

  int8_t idx = findOpponent(name);
  if (idx < 0) {
    if (_data.opponentCount < kMaxOpponents) {
      idx = (int8_t)_data.opponentCount++;
    } else {
      // Replace least-played opponent to keep the list useful.
      uint16_t minGames = 0xFFFF;
      idx = 0;
      for (uint8_t i = 0; i < kMaxOpponents; i++) {
        if (_data.opponents[i].games < minGames) {
          minGames = _data.opponents[i].games;
          idx = (int8_t)i;
        }
      }
      _data.opponents[idx] = OpponentRecord{};
    }
    strncpy(_data.opponents[idx].name, name, Player::kMaxNameLen - 1);
    _data.opponents[idx].name[Player::kMaxNameLen - 1] = '\0';
  }

  _data.opponents[idx].games++;
  if (localWon) {
    _data.opponents[idx].wins++;
  } else {
    _data.opponents[idx].losses++;
  }
  _dirty = true;
}
