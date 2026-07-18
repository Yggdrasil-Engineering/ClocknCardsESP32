#pragma once

#include <Preferences.h>

enum class AIDifficulty : uint8_t {
  Easy = 0,
  Medium,
  Hard
};

const char* difficultyName(AIDifficulty d);

class UserSettings {
 public:
  static constexpr uint8_t kMaxNameLen = 12;

  void begin();

  const char* playerName() const { return _name; }
  void setPlayerName(const char* name);

  AIDifficulty aiDifficulty() const { return _difficulty; }
  void setAiDifficulty(AIDifficulty diff);

 private:
  Preferences _prefs;
  char _name[kMaxNameLen] = {};
  AIDifficulty _difficulty = AIDifficulty::Hard;
};
