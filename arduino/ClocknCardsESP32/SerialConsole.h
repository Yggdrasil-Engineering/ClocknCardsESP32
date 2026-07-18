#pragma once

#include "Clock.h"
#include "GameController.h"
#include "GameEngine.h"
#include "GameState.h"

class WiFiNetworkManager;

class SerialConsole {
 public:
  SerialConsole() : _controller(_game) {}

  void begin();
  void poll();

  GameState& game() { return _game; }
  GameController& controller() { return _controller; }

  void setNetworkManager(WiFiNetworkManager* net) { _net = net; }

 private:
  void handleLine(char* line);
  void printHelp() const;

  void cmdDeck(char* arg);
  void cmdClock(char* arg);
  void cmdState(char* arg);
  void cmdShowdown(char* arg);
  void cmdMoney(char* arg);
  void cmdGame(char* arg);
  void cmdPlay(char* arg);
  void cmdDir(char* arg);
  void cmdClockout(char* arg);
  void cmdEvents(char* arg);
  void cmdUi(char* arg);
  void cmdNet(char* arg);

  void moneyPrintWallets() const;
  void moneyRunTest(const char* name);

  void showdownReset();
  void showdownClearPlays();
  ShowdownPlay* showdownFindPlay(uint8_t playerIndex);
  void showdownPrintHighCard(const HighCardResult& result) const;
  void showdownPrintResolve(const ShowdownResolveResult& result,
                            bool clockwise) const;
  void showdownRunTest(const char* name);

  GameState _game;
  GameController _controller;
  WiFiNetworkManager* _net = nullptr;
  Clock _showdownClock;
  ShowdownPlay _showdownPlays[GameState::kMaxPlayers];
  uint8_t _showdownPlayCount = 0;
  char _lineBuf[128];
  uint8_t _lineLen = 0;
};
