#include "LobbyScreen.h"

#include <Arduino.h>
#include <string.h>

static constexpr int16_t kTitleY = 8;
static constexpr int16_t kSubtitleY = 30;
static constexpr int16_t kSlotStartY = 54;
static constexpr int16_t kSlotH = 26;
static constexpr int16_t kBtnY = 200;
static constexpr int16_t kBtnH = 34;
static constexpr int16_t kBtnGap = 10;
static constexpr int16_t kScanItemH = 26;
static constexpr int16_t kScanStartY = 50;

static const char* jsonFind(const char* json, const char* key) {
  char pattern[20];
  snprintf(pattern, sizeof(pattern), "\"%s\":", key);
  const char* p = strstr(json, pattern);
  if (!p) return nullptr;
  p += strlen(pattern);
  while (*p == ' ') p++;
  return p;
}

static bool jsonStr(const char* json, const char* key, char* out,
                    uint8_t maxLen) {
  const char* p = jsonFind(json, key);
  if (!p || *p != '"') return false;
  p++;
  uint8_t i = 0;
  while (*p && *p != '"' && i < maxLen - 1) {
    out[i++] = *p++;
  }
  out[i] = '\0';
  return true;
}

static bool jsonInt(const char* json, const char* key, int* out) {
  const char* p = jsonFind(json, key);
  if (!p) return false;
  *out = atoi(p);
  return true;
}

void LobbyScreen::startHost(const char* ssid, const char* hostName) {
  strncpy(_ssid, ssid, sizeof(_ssid) - 1);
  _ssid[sizeof(_ssid) - 1] = '\0';

  for (uint8_t i = 0; i < kMaxSlots; i++) {
    _slots[i] = Slot{};
  }
  _slots[0].occupied = true;
  _slots[0].ready = true;
  strncpy(_slots[0].name, hostName, kNameLen - 1);
  _slots[0].name[kNameLen - 1] = '\0';

  _localSlot = 0;
  _phase = LobbyPhase::HostWaiting;
  _needsRedraw = true;
}

void LobbyScreen::startScan() {
  _scanCount = 0;
  _phase = LobbyPhase::ClientScanning;
  _needsRedraw = true;
}

void LobbyScreen::setPhase(LobbyPhase phase) {
  _phase = phase;
  _needsRedraw = true;
}

void LobbyScreen::setScanResults(
    const WiFiNetworkManager::HostInfo* hosts, uint8_t count) {
  _scanCount = count;
  for (uint8_t i = 0; i < count; i++) {
    _scanHosts[i] = hosts[i];
  }
  _needsRedraw = true;
}

const char* LobbyScreen::selectedHostSSID() const {
  if (_selectedHost >= _scanCount) return "";
  return _scanHosts[_selectedHost].ssid;
}

uint8_t LobbyScreen::assignSlot(const char* name) {
  for (uint8_t i = 1; i < kMaxSlots; i++) {
    if (!_slots[i].occupied && !_slots[i].isAI) {
      _slots[i].occupied = true;
      _slots[i].ready = false;
      _slots[i].isAI = false;
      strncpy(_slots[i].name, name, kNameLen - 1);
      _slots[i].name[kNameLen - 1] = '\0';
      _needsRedraw = true;
      return i;
    }
  }
  return 0xFF;
}

void LobbyScreen::removeSlot(uint8_t slot) {
  if (slot >= kMaxSlots) return;
  _slots[slot].occupied = false;
  _slots[slot].ready = false;
  _slots[slot].isAI = false;
  _slots[slot].name[0] = '\0';
  _needsRedraw = true;
}

void LobbyScreen::setSlotReady(uint8_t slot, bool ready) {
  if (slot >= kMaxSlots) return;
  _slots[slot].ready = ready;
  _needsRedraw = true;
}

bool LobbyScreen::canStart() const {
  uint8_t active = 0;
  for (uint8_t i = 0; i < kMaxSlots; i++) {
    if (_slots[i].isAI) {
      active++;
      continue;
    }
    if (!_slots[i].occupied) continue;
    active++;
    if (!_slots[i].ready) return false;
  }
  return active >= 2;
}

uint8_t LobbyScreen::occupiedCount() const {
  uint8_t c = 0;
  for (uint8_t i = 0; i < kMaxSlots; i++) {
    if (_slots[i].occupied || _slots[i].isAI) c++;
  }
  return c;
}

void LobbyScreen::buildLobbyJson(char* buf, uint16_t maxLen) const {
  int pos = snprintf(buf, maxLen, "{\"t\":\"lobby\"");
  for (uint8_t i = 0; i < kMaxSlots; i++) {
    if (_slots[i].isAI) {
      pos += snprintf(buf + pos, maxLen - pos,
                      ",\"n%d\":\"%s\",\"r%d\":1,\"ai%d\":%d", i,
                      _slots[i].name, i, i, (int)_slots[i].archetype);
    } else if (_slots[i].occupied) {
      pos += snprintf(buf + pos, maxLen - pos, ",\"n%d\":\"%s\",\"r%d\":%d", i,
                      _slots[i].name, i, _slots[i].ready ? 1 : 0);
    } else {
      pos += snprintf(buf + pos, maxLen - pos, ",\"n%d\":\"\",\"r%d\":0", i,
                      i);
    }
  }
  snprintf(buf + pos, maxLen - pos, "}");
}

void LobbyScreen::parseLobbyJson(const char* json) {
  for (uint8_t i = 0; i < kMaxSlots; i++) {
    char nKey[4], rKey[4], aiKey[4];
    snprintf(nKey, sizeof(nKey), "n%d", i);
    snprintf(rKey, sizeof(rKey), "r%d", i);
    snprintf(aiKey, sizeof(aiKey), "ai%d", i);

    char name[kNameLen] = {};
    int ready = 0;
    int aiArch = -1;
    jsonStr(json, nKey, name, kNameLen);
    jsonInt(json, rKey, &ready);
    jsonInt(json, aiKey, &aiArch);

    if (aiArch >= 0) {
      _slots[i].occupied = false;
      _slots[i].isAI = true;
      _slots[i].archetype = (AIArchetype)aiArch;
      _slots[i].ready = true;
      snprintf(_slots[i].name, kNameLen, "AI %s",
               archetypeName(_slots[i].archetype));
    } else if (name[0] != '\0') {
      _slots[i].occupied = true;
      _slots[i].isAI = false;
      strncpy(_slots[i].name, name, kNameLen - 1);
      _slots[i].name[kNameLen - 1] = '\0';
      _slots[i].ready = (ready != 0);
    } else {
      _slots[i] = Slot{};
    }
  }
  _needsRedraw = true;
}

bool LobbyScreen::consumeRedraw() {
  if (!_needsRedraw) return false;
  _needsRedraw = false;
  return true;
}

void LobbyScreen::drawButton(const UiRect& rect, const char* label,
                              uint16_t color) {
  TFT_eSPI& tft = _display.tft();
  tft.fillRoundRect(rect.x, rect.y, rect.w, rect.h, 6, 0x0841);
  tft.drawRoundRect(rect.x, rect.y, rect.w, rect.h, 6, color);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, 0x0841);
  tft.drawString(label, rect.x + rect.w / 2, rect.y + rect.h / 2, 2);
  tft.setTextDatum(TL_DATUM);
}

void LobbyScreen::drawSlotList(bool isHost) {
  TFT_eSPI& tft = _display.tft();
  const int16_t screenW = _display.width();

  for (uint8_t i = 0; i < kMaxSlots; i++) {
    const int16_t y = kSlotStartY + i * kSlotH;
    _slotRects[i] = {10, y, (int16_t)(screenW - 20), (int16_t)(kSlotH - 2)};

    const uint16_t bgColor = (_slots[i].isAI) ? 0x1082 : 0x0841;
    const uint16_t borderColor =
        (isHost && i > 0 && !_slots[i].occupied) ? TFT_CYAN : TFT_DARKGREY;
    tft.fillRect(10, y, screenW - 20, kSlotH - 2, bgColor);
    tft.drawRect(10, y, screenW - 20, kSlotH - 2, borderColor);

    tft.setTextDatum(ML_DATUM);
    char label[32];

    if (_slots[i].isAI) {
      snprintf(label, sizeof(label), " %d. AI: %s", i + 1,
               archetypeName(_slots[i].archetype));
      tft.setTextColor(TFT_YELLOW, bgColor);
      tft.drawString(label, 14, y + kSlotH / 2 - 1, 2);
      if (isHost && i > 0) {
        tft.setTextDatum(MR_DATUM);
        tft.setTextColor(TFT_CYAN, bgColor);
        tft.drawString("TAP", screenW - 14, y + kSlotH / 2 - 1, 2);
      }
    } else if (_slots[i].occupied) {
      snprintf(label, sizeof(label), " %d. %s", i + 1, _slots[i].name);
      tft.setTextColor(TFT_WHITE, bgColor);
      tft.drawString(label, 14, y + kSlotH / 2 - 1, 2);

      if (_slots[i].ready) {
        tft.setTextColor(TFT_GREEN, bgColor);
        tft.setTextDatum(MR_DATUM);
        tft.drawString("READY", screenW - 14, y + kSlotH / 2 - 1, 2);
      }
    } else {
      snprintf(label, sizeof(label), " %d. -- open --", i + 1);
      tft.setTextColor(TFT_DARKGREY, bgColor);
      tft.drawString(label, 14, y + kSlotH / 2 - 1, 2);
      if (isHost && i > 0) {
        tft.setTextDatum(MR_DATUM);
        tft.setTextColor(TFT_CYAN, bgColor);
        tft.drawString("TAP", screenW - 14, y + kSlotH / 2 - 1, 2);
      }
    }
  }
  tft.setTextDatum(TL_DATUM);
}

void LobbyScreen::cycleSlotForward(uint8_t slot) {
  if (slot == 0 || slot >= kMaxSlots) return;
  if (_slots[slot].occupied && !_slots[slot].isAI) return;

  if (!_slots[slot].isAI) {
    _slots[slot].isAI = true;
    _slots[slot].archetype = AIArchetype::Calculator;
    _slots[slot].ready = true;
    snprintf(_slots[slot].name, kNameLen, "AI %s",
             archetypeName(_slots[slot].archetype));
  } else {
    uint8_t next = (uint8_t)_slots[slot].archetype + 1;
    if (next >= (uint8_t)AIArchetype::Count) {
      _slots[slot].isAI = false;
      _slots[slot].ready = false;
      _slots[slot].name[0] = '\0';
    } else {
      _slots[slot].archetype = (AIArchetype)next;
      snprintf(_slots[slot].name, kNameLen, "AI %s",
               archetypeName(_slots[slot].archetype));
    }
  }
  _needsRedraw = true;
}

void LobbyScreen::drawHostWaiting() {
  TFT_eSPI& tft = _display.tft();
  const int16_t screenW = _display.width();

  _display.fillBackground(TFT_BLACK);

  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_ORANGE, TFT_BLACK);
  tft.drawString("HOSTING GAME", screenW / 2, kTitleY, 4);

  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  char sub[40];
  snprintf(sub, sizeof(sub), "SSID: %s", _ssid);
  tft.drawString(sub, screenW / 2, kSubtitleY, 2);
  tft.setTextDatum(TL_DATUM);

  drawSlotList(true);

  // AI Difficulty selector below slots
  const int16_t diffY = kSlotStartY + kMaxSlots * kSlotH + 4;
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString("AI Diff:", 12, diffY + 7, 2);

  const int16_t arrowW = 28;
  const int16_t valW = 80;
  const int16_t diffStartX = 90;

  _diffLeftBtn = {diffStartX, diffY, arrowW, 24};
  tft.fillRoundRect(_diffLeftBtn.x, _diffLeftBtn.y,
                    _diffLeftBtn.w, _diffLeftBtn.h, 4, TFT_NAVY);
  tft.drawRoundRect(_diffLeftBtn.x, _diffLeftBtn.y,
                    _diffLeftBtn.w, _diffLeftBtn.h, 4, TFT_CYAN);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_CYAN, TFT_NAVY);
  tft.drawString("<", _diffLeftBtn.x + _diffLeftBtn.w / 2,
                 _diffLeftBtn.y + _diffLeftBtn.h / 2, 2);

  const int16_t valX = (int16_t)(diffStartX + arrowW);
  tft.fillRect(valX, diffY, valW, 24, 0x0841);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, 0x0841);
  tft.drawString(difficultyName(_lobbyDifficulty), valX + valW / 2,
                 diffY + 12, 2);

  _diffRightBtn = {(int16_t)(valX + valW), diffY, arrowW, 24};
  tft.fillRoundRect(_diffRightBtn.x, _diffRightBtn.y,
                    _diffRightBtn.w, _diffRightBtn.h, 4, TFT_NAVY);
  tft.drawRoundRect(_diffRightBtn.x, _diffRightBtn.y,
                    _diffRightBtn.w, _diffRightBtn.h, 4, TFT_CYAN);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_CYAN, TFT_NAVY);
  tft.drawString(">", _diffRightBtn.x + _diffRightBtn.w / 2,
                 _diffRightBtn.y + _diffRightBtn.h / 2, 2);

  // Hint
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString("Tap slots to toggle AI/Open", 12, diffY + 28, 1);

  const int16_t btnW = (screenW - 30) / 2;
  _btn1 = {10, kBtnY, btnW, kBtnH};
  _btn2 = {(int16_t)(20 + btnW), kBtnY, btnW, kBtnH};

  drawButton(_btn1, "START GAME", canStart() ? TFT_GREEN : TFT_DARKGREY);
  drawButton(_btn2, "CANCEL", TFT_RED);
}

void LobbyScreen::drawClientScanning() {
  TFT_eSPI& tft = _display.tft();
  const int16_t screenW = _display.width();

  _display.fillBackground(TFT_BLACK);

  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);

  if (_scanCount == 0) {
    tft.drawString("SCANNING...", screenW / 2, kTitleY, 4);
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.drawString("Looking for Clockn' Cards hosts", screenW / 2, kSubtitleY, 2);
  } else {
    tft.drawString("SELECT A HOST", screenW / 2, kTitleY, 4);
    char sub[32];
    snprintf(sub, sizeof(sub), "%d host(s) found", _scanCount);
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.drawString(sub, screenW / 2, kSubtitleY, 2);
  }
  tft.setTextDatum(TL_DATUM);

  for (uint8_t i = 0; i < _scanCount; i++) {
    const int16_t y = kScanStartY + i * kScanItemH;
    _scanItems[i] = {10, y, (int16_t)(screenW - 20), kScanItemH - 2};

    tft.fillRoundRect(10, y, screenW - 20, kScanItemH - 2, 4, 0x0841);
    tft.drawRoundRect(10, y, screenW - 20, kScanItemH - 2, 4, TFT_CYAN);

    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(TFT_WHITE, 0x0841);
    tft.drawString(_scanHosts[i].ssid, 18, y + kScanItemH / 2 - 1, 2);

    char rssi[16];
    snprintf(rssi, sizeof(rssi), "%d dBm >", _scanHosts[i].rssi);
    tft.setTextDatum(MR_DATUM);
    tft.setTextColor(TFT_CYAN, 0x0841);
    tft.drawString(rssi, screenW - 18, y + kScanItemH / 2 - 1, 2);
  }
  tft.setTextDatum(TL_DATUM);

  const int16_t btnW = (screenW - 30) / 2;
  _btn1 = {10, kBtnY, btnW, kBtnH};
  _btn2 = {20 + btnW, kBtnY, btnW, kBtnH};

  drawButton(_btn1, "RESCAN", TFT_CYAN);
  drawButton(_btn2, "CANCEL", TFT_RED);
}

void LobbyScreen::drawClientConnecting() {
  TFT_eSPI& tft = _display.tft();
  const int16_t screenW = _display.width();

  _display.fillBackground(TFT_BLACK);

  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawString("CONNECTING...", screenW / 2, 60, 4);

  char sub[40];
  snprintf(sub, sizeof(sub), "Joining %s", _ssid);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString(sub, screenW / 2, 95, 2);
  tft.setTextDatum(TL_DATUM);

  const int16_t btnW = 120;
  _btn2 = {(int16_t)((screenW - btnW) / 2), kBtnY, btnW, kBtnH};
  _btn1 = {0, 0, 0, 0};
  drawButton(_btn2, "CANCEL", TFT_RED);
}

void LobbyScreen::drawClientInLobby() {
  TFT_eSPI& tft = _display.tft();
  const int16_t screenW = _display.width();

  _display.fillBackground(TFT_BLACK);

  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawString("JOINED GAME", screenW / 2, kTitleY, 4);

  char sub[40];
  snprintf(sub, sizeof(sub), "Host: %s", _ssid);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString(sub, screenW / 2, kSubtitleY, 2);
  tft.setTextDatum(TL_DATUM);

  drawSlotList(false);

  const int16_t btnW = (screenW - 30) / 2;
  _btn1 = {10, kBtnY, btnW, kBtnH};
  _btn2 = {20 + btnW, kBtnY, btnW, kBtnH};

  bool localReady = _slots[_localSlot].ready;
  drawButton(_btn1, localReady ? "UNREADY" : "READY",
             localReady ? TFT_ORANGE : TFT_GREEN);
  drawButton(_btn2, "LEAVE", TFT_RED);
}

void LobbyScreen::draw() {
  switch (_phase) {
    case LobbyPhase::HostWaiting:
      drawHostWaiting();
      break;
    case LobbyPhase::ClientScanning:
      drawClientScanning();
      break;
    case LobbyPhase::ClientConnecting:
      drawClientConnecting();
      break;
    case LobbyPhase::ClientInLobby:
      drawClientInLobby();
      break;
    default:
      break;
  }
}

LobbyAction LobbyScreen::onTap(int16_t x, int16_t y) {
  switch (_phase) {
    case LobbyPhase::HostWaiting:
      if (_btn1.contains(x, y)) return LobbyAction::StartGame;
      if (_btn2.contains(x, y)) return LobbyAction::Cancel;

      if (_diffLeftBtn.contains(x, y)) {
        if (_lobbyDifficulty == AIDifficulty::Medium)
          _lobbyDifficulty = AIDifficulty::Easy;
        else if (_lobbyDifficulty == AIDifficulty::Hard)
          _lobbyDifficulty = AIDifficulty::Medium;
        _needsRedraw = true;
        return LobbyAction::None;
      }
      if (_diffRightBtn.contains(x, y)) {
        if (_lobbyDifficulty == AIDifficulty::Easy)
          _lobbyDifficulty = AIDifficulty::Medium;
        else if (_lobbyDifficulty == AIDifficulty::Medium)
          _lobbyDifficulty = AIDifficulty::Hard;
        _needsRedraw = true;
        return LobbyAction::None;
      }

      for (uint8_t i = 1; i < kMaxSlots; i++) {
        if (_slotRects[i].contains(x, y) && !_slots[i].occupied) {
          cycleSlotForward(i);
          return LobbyAction::None;
        }
      }
      break;

    case LobbyPhase::ClientScanning:
      for (uint8_t i = 0; i < _scanCount; i++) {
        if (_scanItems[i].contains(x, y)) {
          _selectedHost = i;
          return LobbyAction::SelectHost;
        }
      }
      if (_btn1.contains(x, y)) return LobbyAction::Rescan;
      if (_btn2.contains(x, y)) return LobbyAction::Cancel;
      break;

    case LobbyPhase::ClientConnecting:
      if (_btn2.contains(x, y)) return LobbyAction::Cancel;
      break;

    case LobbyPhase::ClientInLobby:
      if (_btn1.contains(x, y)) return LobbyAction::ToggleReady;
      if (_btn2.contains(x, y)) return LobbyAction::Leave;
      break;

    default:
      break;
  }
  return LobbyAction::None;
}
