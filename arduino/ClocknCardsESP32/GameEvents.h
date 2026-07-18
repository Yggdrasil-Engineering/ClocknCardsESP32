#pragma once

#include <stdint.h>

enum class GameEventType : uint8_t {
  GameStart = 0,
  RoundStart,
  CardsPlayed,
  AiThinking,
  RoundResult,
  WalletUpdated,
  CoinsUpdated,
  ClockMoved,
  ClockoutPrompt,
  ClockoutDecision,
  GameEnd,
  RoundSkipped,
  ClockoutWin,
  Count
};

struct GameEvent {
  GameEventType type = GameEventType::GameStart;
  uint16_t sequence = 0;
  uint16_t round = 0;
  uint8_t playerIndex = 0;
  uint8_t cardCount = 0;
  int8_t winnerIndex = -1;
  bool tied = false;
  bool clockwise = true;
  bool clockCharged = false;
  bool boolValue = false;
  uint8_t oldClockPos = 0;
  uint8_t newClockPos = 0;
  uint8_t bindCoins = 0;
  uint8_t aiIndex = 0;
  uint32_t amount = 0;
  uint8_t winCardValue = 0;
  uint8_t winCardSuit = 0;
  char reason[12] = {};
};

using GameEventHandler = void (*)(const GameEvent& event, void* context);

class GameEvents {
 public:
  static constexpr uint8_t kHistorySize = 64;

  void reset();
  void setSerialLog(bool enabled) { _serialLog = enabled; }
  bool serialLog() const { return _serialLog; }

  void setHandler(GameEventHandler handler, void* context = nullptr);

  void emit(const GameEvent& event);
  void printSummary() const;
  void printLast(uint8_t count = 10) const;

  uint16_t sequence() const { return _sequence; }
  uint16_t count(GameEventType type) const;

  const char* typeName(GameEventType type) const;

 private:
  void dispatch(const GameEvent& event);
  void logToSerial(const GameEvent& event) const;
  void pushHistory(const GameEvent& event);

  GameEventHandler _handler = nullptr;
  void* _handlerContext = nullptr;
  bool _serialLog = false;

  uint16_t _sequence = 0;
  uint16_t _typeCounts[(uint8_t)GameEventType::Count] = {};
  GameEvent _history[kHistorySize];
  uint8_t _historyCount = 0;
  uint8_t _historyHead = 0;
};
