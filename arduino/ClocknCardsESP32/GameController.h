#pragma once

#include <stdint.h>

#include "GameEngine.h"
#include "GameEvents.h"
#include "GameState.h"
#include "UserSettings.h"

enum class ControllerPhase : uint8_t {
  Idle = 0,
  AwaitingPlay,
  AwaitingReveal,
  AwaitingDirection,
  AwaitingClockout,
  Finished,
};

enum class PendingAfterReveal : uint8_t {
  None = 0,
  TieCharge,
  AiDirection,
  HumanDirection,
};

class GameController {
 public:
  static constexpr uint8_t kHumanIndex = 0;

  explicit GameController(GameState& state) : _state(state) {}

  bool startGame(uint32_t seed = 0);
  bool submitPlay(uint8_t denomination, uint8_t quantity);
  bool submitPass();
  bool submitDirection(bool clockwise);
  bool submitClockout(bool yes);
  // Call when the showdown reveal animation finishes.
  bool continueAfterReveal();

  void setAiDifficulty(AIDifficulty diff) { _aiDifficulty = diff; }
  AIDifficulty aiDifficulty() const { return _aiDifficulty; }

  void printStatus() const;
  void printHand() const;

  static uint8_t parseDenomination(const char* str);

  GameEvents& events() { return _events; }
  const GameEvents& events() const { return _events; }

  ControllerPhase phase() const { return _phase; }
  bool isActive() const {
    return _phase == ControllerPhase::AwaitingPlay ||
           _phase == ControllerPhase::AwaitingReveal ||
           _phase == ControllerPhase::AwaitingDirection ||
           _phase == ControllerPhase::AwaitingClockout;
  }

  void writeRoundPlaysToLog(class ClockScreen& screen, uint8_t localIndex) const;

  int8_t lastWinnerIndex() const { return _winnerIndex; }
  bool lastTied() const { return _lastTied; }
  Card lastWinningCard() const { return _winningCard; }
  uint8_t roundLogCount() const { return _roundLogCount; }
  bool roundLogPlay(uint8_t i, uint8_t& playerIndex, Card& card,
                    uint8_t& cardCount) const;

 private:
  struct PlayerPlay {
    uint8_t playerIndex = 0;
    Card cards[4];
    uint8_t cardCount = 0;
  };

  bool startNextRound();
  bool checkBankruptcyEnd(const char* reason = "bankruptcy");
  void collectAiPlays(PlayerPlay* plays, uint8_t& playCount);
  bool resolvePlays(const PlayerPlay* plays, uint8_t playCount);
  void applyDirection(bool clockwise);
  void applyTieCharge();
  bool handleClockoutPrompt();
  bool handleAiClockout();
  void finishRoundAndAdvance();
  void printRoundHeader() const;

  void emitCardsPlayed(uint8_t playerIndex, uint8_t cardCount,
                       bool bankrupt = false);
  void emitRoundResult();
  void emitWalletUpdated();
  void emitCoinsUpdated();
  void emitClockMoved(uint8_t oldPos, uint8_t newPos, bool charged, bool tie,
                      bool clockwise);
  void emitGameEnd(const char* reason, int8_t winnerIndex);
  void emitClockoutWin(int8_t winnerIndex, uint32_t payout);

  void storeRoundLog(const PlayerPlay* plays, uint8_t playCount);

  static void toShowdownPlays(const PlayerPlay* in, uint8_t inCount,
                              ShowdownPlay* out);

  GameState& _state;
  GameEvents _events;
  ControllerPhase _phase = ControllerPhase::Idle;
  uint16_t _displayRound = 0;
  int8_t _winnerIndex = -1;
  Card _winningCard;
  bool _lastTied = false;
  PendingAfterReveal _pendingAfterReveal = PendingAfterReveal::None;
  AIDifficulty _aiDifficulty = AIDifficulty::Hard;

  PlayerPlay _roundLog[GameState::kMaxPlayers];
  bool _roundLogBankrupt[GameState::kMaxPlayers] = {};
  uint8_t _roundLogCount = 0;
};
