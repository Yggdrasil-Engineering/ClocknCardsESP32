#include "GameEvents.h"

#include <Arduino.h>
#include <string.h>

#include "config.h"
// typeName gated

void GameEvents::reset() {
  _sequence = 0;
  _historyCount = 0;
  _historyHead = 0;
  memset(_typeCounts, 0, sizeof(_typeCounts));
}

void GameEvents::setHandler(GameEventHandler handler, void* context) {
  _handler = handler;
  _handlerContext = context;
}

uint16_t GameEvents::count(GameEventType type) const {
  const uint8_t idx = (uint8_t)type;
  if (idx >= (uint8_t)GameEventType::Count) {
    return 0;
  }
  return _typeCounts[idx];
}

#if CLOCKN_CARDS_SERIAL_VERBOSE
const char* GameEvents::typeName(GameEventType type) const {
  switch (type) {
    case GameEventType::GameStart:
      return "gameStart";
    case GameEventType::RoundStart:
      return "roundStart";
    case GameEventType::CardsPlayed:
      return "cardsPlayed";
    case GameEventType::AiThinking:
      return "aiThinking";
    case GameEventType::RoundResult:
      return "roundResult";
    case GameEventType::WalletUpdated:
      return "walletUpdated";
    case GameEventType::CoinsUpdated:
      return "coinsUpdated";
    case GameEventType::ClockMoved:
      return "clockMoved";
    case GameEventType::ClockoutPrompt:
      return "clockoutPrompt";
    case GameEventType::ClockoutDecision:
      return "clockoutDecision";
    case GameEventType::GameEnd:
      return "gameEnd";
    case GameEventType::RoundSkipped:
      return "roundSkipped";
    case GameEventType::ClockoutWin:
      return "clockoutWin";
    default:
      return "unknown";
  }
}
#else
const char* GameEvents::typeName(GameEventType type) const {
  (void)type;
  return "";
}
#endif

void GameEvents::pushHistory(const GameEvent& event) {
  _history[_historyHead] = event;
  _historyHead = (uint8_t)((_historyHead + 1) % kHistorySize);
  if (_historyCount < kHistorySize) {
    _historyCount++;
  }
}

void GameEvents::emit(const GameEvent& event) {
  GameEvent copy = event;
  copy.sequence = ++_sequence;
  pushHistory(copy);

  const uint8_t idx = (uint8_t)copy.type;
  if (idx < (uint8_t)GameEventType::Count) {
    _typeCounts[idx]++;
  }

  dispatch(copy);
}

void GameEvents::dispatch(const GameEvent& event) {
  if (_serialLog) {
    logToSerial(event);
  }
  if (_handler) {
    _handler(event, _handlerContext);
  }
}

#if CLOCKN_CARDS_SERIAL_VERBOSE
void GameEvents::logToSerial(const GameEvent& event) const {
  Serial.print("[EVT #");
  Serial.print(event.sequence);
  Serial.print("] ");
  Serial.print(typeName(event.type));

  if (event.round > 0) {
    Serial.print(" round=");
    Serial.print(event.round);
  }

  switch (event.type) {
    case GameEventType::CardsPlayed:
      Serial.print(" P");
      Serial.print(event.playerIndex);
      Serial.print(" cards=");
      Serial.print(event.cardCount);
      if (event.boolValue) {
        Serial.print(" bankrupt");
      }
      break;
    case GameEventType::AiThinking:
      Serial.print(" ai=");
      Serial.print(event.aiIndex);
      Serial.print(event.boolValue ? " start" : " end");
      break;
    case GameEventType::RoundResult:
      Serial.print(event.tied ? " TIE" : "");
      if (!event.tied && event.winnerIndex >= 0) {
        Serial.print(" winner=P");
        Serial.print(event.winnerIndex);
      }
      break;
    case GameEventType::WalletUpdated:
      Serial.print(" board=$");
      Serial.print(event.amount);
      break;
    case GameEventType::CoinsUpdated:
      Serial.print(" boardCoins=");
      Serial.print(event.amount);
      break;
    case GameEventType::ClockMoved:
      Serial.print(" ");
      Serial.print(event.oldClockPos);
      Serial.print("->");
      Serial.print(event.newClockPos);
      if (event.tied) {
        Serial.print(" tie");
      } else {
        Serial.print(event.clockwise ? " cw" : " ccw");
      }
      if (event.clockCharged) {
        Serial.print(" CHARGED");
      }
      break;
    case GameEventType::ClockoutPrompt:
      Serial.print(" pos=");
      Serial.print(event.newClockPos);
      Serial.print(" coins=");
      Serial.print(event.bindCoins);
      Serial.print(" est=$");
      Serial.print(event.amount);
      break;
    case GameEventType::ClockoutDecision:
      Serial.print(event.boolValue ? " YES" : " NO");
      break;
    case GameEventType::GameEnd:
      Serial.print(" reason=");
      Serial.print(event.reason);
      if (event.winnerIndex >= 0) {
        Serial.print(" winner=P");
        Serial.print(event.winnerIndex);
      }
      break;
    default:
      break;
  }

  Serial.println();
}
#else
void GameEvents::logToSerial(const GameEvent& event) const {
  (void)event;
}
#endif

#if CLOCKN_CARDS_SERIAL_VERBOSE
void GameEvents::printSummary() const {
  Serial.println("Event summary:");
  Serial.print("  Total: ");
  Serial.println(_sequence);

  for (uint8_t i = 0; i < (uint8_t)GameEventType::Count; i++) {
    const uint16_t n = _typeCounts[i];
    if (n == 0) {
      continue;
    }
    Serial.print("  ");
    Serial.print(typeName((GameEventType)i));
    Serial.print(": ");
    Serial.println(n);
  }
}
#else
void GameEvents::printSummary() const {
  (void)0;
}
#endif

#if CLOCKN_CARDS_SERIAL_VERBOSE
void GameEvents::printLast(uint8_t count) const {
  if (_historyCount == 0) {
    Serial.println("No events recorded");
    return;
  }

  if (count > _historyCount) {
    count = _historyCount;
  }

  Serial.print("Last ");
  Serial.print(count);
  Serial.println(" events:");

  for (uint8_t i = 0; i < count; i++) {
    const uint8_t idx =
        (uint8_t)((_historyHead + kHistorySize - 1 - i) % kHistorySize);
    logToSerial(_history[idx]);
  }
}
#else
void GameEvents::printLast(uint8_t count) const {
  (void)count;
}
#endif
