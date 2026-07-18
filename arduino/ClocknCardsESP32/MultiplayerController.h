#pragma once

#include "AIBrain.h"
#include "GameController.h"
#include "GameEngine.h"
#include "GameEvents.h"
#include "GameState.h"
#include "Player.h"
#include "WiFiNetworkManager.h"

/*
 * Wire protocol — all messages use {"t":"<type>", ...} JSON.
 *
 * Host → Client:
 *   gsync  — full game state sync (personalized hand per client)
 *   rr     — round result (winner info for log/animation trigger)
 *   cmov   — clock moved (old/new pos for hand animation)
 *   dirreq — you won, pick CW/CCW
 *   coutreq— you can clockout, yes/no
 *   coutr  — clockout happened (for log)
 *   gend   — game over
 *
 * Client → Host:
 *   play   — card play  {"t":"play","d":<denom>,"q":<qty>}
 *   pass   — pass turn  {"t":"pass"}
 *   dir    — direction   {"t":"dir","cw":<0|1>}
 *   cout   — clockout    {"t":"cout","v":<0|1>}
 *   hsync  — hand sync request (host replies with personalized gsync)
 */

class MultiplayerController {
 public:
  static constexpr uint8_t kMaxPlayers = GameState::kMaxPlayers;

  MultiplayerController() { memset(_clientForSlot, 0xFF, sizeof(_clientForSlot)); }

  bool startHostGame(const char names[][Player::kMaxNameLen], uint8_t humanMask,
                     const uint8_t clientSlotMap[WiFiNetworkManager::kMaxClients],
                     uint32_t seed = 0,
                     const AIArchetype* archetypes = nullptr);
  bool startClientGame(uint8_t localSlot,
                       const char names[][Player::kMaxNameLen],
                       uint8_t humanMask,
                       const AIArchetype* archetypes = nullptr);
  void stop();

  void handleNetMessage(uint8_t fromClientIndex, const char* json,
                        uint16_t len);

  bool submitPlay(uint8_t denomination, uint8_t quantity);
  bool submitPass();
  bool submitDirection(bool clockwise);
  bool submitClockout(bool yes);
  // Host only — apply deferred tie/direction after reveal animation.
  bool continueAfterReveal();

  bool isActive() const { return _active; }
  bool isHost() const { return _host; }
  bool isHumanSlot(uint8_t slot) const {
    return slot < kMaxPlayers && _isHuman[slot];
  }
  GameState& game() { return _state; }
  const GameState& game() const { return _state; }
  GameEvents& events() { return _events; }
  ControllerPhase controllerPhase() const { return _phase; }
  uint8_t localPlayerIndex() const { return _localIndex; }

  int8_t lastWinnerIndex() const { return _winnerIndex; }
  bool lastTied() const { return _lastTied; }
  Card lastWinningCard() const { return _winningCard; }
  const char* lastPlayField() const { return _lastPlayField; }

  void getWaitingMessage(char* buf, uint16_t maxLen) const;
  void writeRoundPlaysToLog(class ClockScreen& screen) const;

  void setNetworkManager(WiFiNetworkManager* net) { _net = net; }
  void setAiDifficulty(AIDifficulty diff) { _aiDifficulty = diff; }

  // Client: if awaiting play with a short hand vs host expectation, request gsync.
  void clientPollHandSync();
  // Host: one nudge resync to humans still missing a play this round.
  void hostPollPendingSync();

 private:
  // Host game loop
  void hostStartRound();
  bool hostAllPlaysIn() const;
  void hostResolve();
  void hostPromptDirection();
  void hostApplyDirection(bool clockwise);
  void hostCheckClockout();
  void hostApplyClockout(bool yes);
  void hostAdvanceRound();
  bool hostCheckBankruptcy();
  bool hostAllHumansBankrupt() const;
  void hostCollectAIPlay(uint8_t slot);

  // Host network
  void hostBroadcastSync();
  void hostSendSyncTo(uint8_t clientIdx, uint8_t forPlayerIdx);
  void hostBroadcast(const char* json, uint16_t len);
  void hostSendToSlot(uint8_t slot, const char* json, uint16_t len);

  // Host message routing
  void hostHandlePlay(uint8_t fromSlot, const char* json);
  void hostHandlePass(uint8_t fromSlot);
  void hostHandleDir(uint8_t fromSlot, const char* json);
  void hostHandleCout(uint8_t fromSlot, const char* json);
  void hostHandleHandSync(uint8_t fromSlot);
  void hostResyncSlot(uint8_t slot);

  // Client message handlers
  void clientHandleSync(const char* json);
  void clientMaybeRequestHandSync();
  void clientHandleDirReq(const char* json);
  void clientHandleClockoutReq(const char* json);
  void clientHandleRoundResult(const char* json);
  void clientHandleClockMoved(const char* json);
  void clientHandleClockoutResult(const char* json);
  void clientHandleGameEnd(const char* json);

  // JSON helpers
  void buildSyncJson(uint8_t forPlayer, char* buf, uint16_t maxLen) const;
  void buildHandString(uint8_t playerIdx, char* buf, uint16_t maxLen) const;
  static int16_t jsonInt(const char* json, const char* key);
  static bool jsonStr(const char* json, const char* key, char* out,
                      uint16_t maxLen);

  // Event emission (drives UI via same handler as solo mode)
  void emitRoundStart();
  void emitRoundResult();
  void emitClockMoved(uint8_t oldPos, uint8_t newPos, bool charged, bool tie,
                      bool cw);
  void emitClockoutWin(int8_t winner, uint32_t payout);
  void emitGameEnd(const char* reason, int8_t winner);
  void emitWalletUpdated();
  void emitCoinsUpdated();
  void hostBroadcastGameEnd(const char* reason, int8_t winner);

  void storeRoundPlayField(const ShowdownPlay* sdPlays, uint8_t sdCount);

  GameState _state;
  GameEvents _events;
  WiFiNetworkManager* _net = nullptr;

  bool _active = false;
  bool _host = false;
  AIDifficulty _aiDifficulty = AIDifficulty::Hard;
  ControllerPhase _phase = ControllerPhase::Idle;

  uint8_t _localIndex = 0;
  bool _isHuman[kMaxPlayers] = {};
  uint8_t _clientForSlot[kMaxPlayers];
  uint8_t _slotForClient[WiFiNetworkManager::kMaxClients] = {};

  struct PendingPlay {
    uint8_t denom = 0;
    uint8_t qty = 0;
    bool received = false;
    bool passed = false;
    Card savedCards[4];
    uint8_t savedCardCount = 0;
  };
  PendingPlay _plays[kMaxPlayers];

  int8_t _winnerIndex = -1;
  Card _winningCard;
  bool _lastTied = false;
  PendingAfterReveal _pendingAfterReveal = PendingAfterReveal::None;
  uint16_t _displayRound = 0;
  mutable uint16_t _syncSeq = 0;
  uint8_t _pendingPlayer = 0;
  char _lastPlayField[40] = {};

  // Client hand-sync recovery (one request per display round).
  uint8_t _expectedHandSize = GameState::kInitialHandSize;
  uint16_t _handSyncRound = 0xFFFF;
  uint32_t _handSyncLastMs = 0;

  // Host: one delayed resync for clients that may have missed round-start gsync.
  uint32_t _roundSyncMs = 0;
  bool _hostSyncNudgeSent = false;
};
