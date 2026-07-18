#include "UserSettings.h"

#include <Arduino.h>
#include <string.h>

const char* difficultyName(AIDifficulty d) {
  switch (d) {
    case AIDifficulty::Easy:   return "EASY";
    case AIDifficulty::Medium: return "MEDIUM";
    case AIDifficulty::Hard:   return "HARD";
    default:                   return "HARD";
  }
}

void UserSettings::begin() {
  _prefs.begin("clockncards", false);

  if (_prefs.isKey("name")) {
    _prefs.getString("name", _name, kMaxNameLen);
  } else {
    strncpy(_name, "PLAYER", kMaxNameLen - 1);
  }
  _name[kMaxNameLen - 1] = '\0';

  if (_prefs.isKey("aiDiff")) {
    uint8_t raw = _prefs.getUChar("aiDiff", (uint8_t)AIDifficulty::Hard);
    if (raw <= (uint8_t)AIDifficulty::Hard) {
      _difficulty = (AIDifficulty)raw;
    }
  }
}

void UserSettings::setPlayerName(const char* name) {
  if (!name || name[0] == '\0') return;
  strncpy(_name, name, kMaxNameLen - 1);
  _name[kMaxNameLen - 1] = '\0';
  _prefs.putString("name", _name);
}

void UserSettings::setAiDifficulty(AIDifficulty diff) {
  _difficulty = diff;
  _prefs.putUChar("aiDiff", (uint8_t)diff);
}
