#pragma once

#include <TFT_eSPI.h>

#include "DisplayManager.h"
#include "Player.h"
#include "UserSettings.h"
#include "WiFiNetworkManager.h"

enum class LobbyPhase : uint8_t {
  Idle,
  HostWaiting,
  ClientScanning,
  ClientConnecting,
  ClientInLobby,
};

enum class LobbyAction : uint8_t {
  None,
  Cancel,
  StartGame,
  ToggleReady,
  Leave,
  Rescan,
  SelectHost,
};

class LobbyScreen {
 public:
  static constexpr uint8_t kMaxSlots = 4;
  static constexpr uint8_t kNameLen = 12;

  struct Slot {
    bool occupied = false;
    bool ready = false;
    bool isAI = false;
    AIArchetype archetype = AIArchetype::Calculator;
    char name[kNameLen] = {};
  };

  explicit LobbyScreen(DisplayManager& display) : _display(display) {}

  void startHost(const char* ssid, const char* hostName = "Host");
  void startScan();
  void setPhase(LobbyPhase phase);
  LobbyPhase phase() const { return _phase; }

  void draw();
  LobbyAction onTap(int16_t x, int16_t y);

  void setScanResults(const WiFiNetworkManager::HostInfo* hosts, uint8_t count);
  uint8_t selectedHostIndex() const { return _selectedHost; }
  const char* selectedHostSSID() const;

  uint8_t assignSlot(const char* name);
  void removeSlot(uint8_t slot);
  void setSlotReady(uint8_t slot, bool ready);
  void setLocalSlot(uint8_t slot) { _localSlot = slot; }
  uint8_t localSlot() const { return _localSlot; }
  const Slot& slot(uint8_t i) const { return _slots[i]; }
  bool canStart() const;
  uint8_t occupiedCount() const;

  AIDifficulty lobbyDifficulty() const { return _lobbyDifficulty; }
  void setLobbyDifficulty(AIDifficulty d) { _lobbyDifficulty = d; }

  void buildLobbyJson(char* buf, uint16_t maxLen) const;
  void parseLobbyJson(const char* json);

  void requestRedraw() { _needsRedraw = true; }
  bool consumeRedraw();

 private:
  void drawHostWaiting();
  void drawClientScanning();
  void drawClientConnecting();
  void drawClientInLobby();
  void drawSlotList(bool isHost);
  void drawButton(const UiRect& rect, const char* label, uint16_t color);
  void cycleSlotForward(uint8_t slot);

  DisplayManager& _display;
  LobbyPhase _phase = LobbyPhase::Idle;

  char _ssid[24] = {};
  Slot _slots[kMaxSlots];
  uint8_t _localSlot = 0;
  AIDifficulty _lobbyDifficulty = AIDifficulty::Hard;

  WiFiNetworkManager::HostInfo _scanHosts[WiFiNetworkManager::kMaxScanResults];
  uint8_t _scanCount = 0;
  uint8_t _selectedHost = 0;

  UiRect _btn1;
  UiRect _btn2;
  UiRect _slotRects[kMaxSlots];
  UiRect _diffLeftBtn;
  UiRect _diffRightBtn;
  UiRect _scanItems[WiFiNetworkManager::kMaxScanResults];

  bool _needsRedraw = true;
};
