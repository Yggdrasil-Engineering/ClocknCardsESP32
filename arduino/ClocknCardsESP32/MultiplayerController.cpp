#include "MultiplayerController.h"

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

#include "ClockScreen.h"
#include "PlayLog.h"
#include "SerialLog.h"

// ---------------------------------------------------------------------------
// Card → ASCII helper (parseCard-compatible: "5s", "Kh", "10d", etc.)
// ---------------------------------------------------------------------------

static uint8_t cardToAscii(const Card& card, char* out, uint8_t maxLen) {
  card.toAsciiString(out, maxLen);
  const size_t len = strlen(out);
  if (len == 0 || strcmp(out, "--") == 0) {
    return 0;
  }
  return (uint8_t)len;
}

// ---------------------------------------------------------------------------
// JSON helpers — lightweight strstr-based parsing (no ArduinoJson dependency)
// ---------------------------------------------------------------------------

int16_t MultiplayerController::jsonInt(const char* json, const char* key) {
  const char* p = strstr(json, key);
  if (!p) return -1;
  p += strlen(key);
  while (*p == ':' || *p == ' ') p++;
  return (int16_t)atoi(p);
}

bool MultiplayerController::jsonStr(const char* json, const char* key,
                                    char* out, uint16_t maxLen) {
  const char* p = strstr(json, key);
  if (!p) return false;
  p += strlen(key);
  while (*p && *p != '"') p++;
  if (*p != '"') return false;
  p++;
  uint16_t i = 0;
  while (*p && *p != '"' && i < maxLen - 1) {
    out[i++] = *p++;
  }
  out[i] = '\0';
  return i > 0;
}

// ---------------------------------------------------------------------------
// Start / Stop
// ---------------------------------------------------------------------------

bool MultiplayerController::startHostGame(
    const char names[][Player::kMaxNameLen], uint8_t humanMask,
    const uint8_t clientSlotMap[WiFiNetworkManager::kMaxClients],
    uint32_t seed,
    const AIArchetype* archetypes) {
  _host = true;
  _active = true;
  _localIndex = 0;
  _phase = ControllerPhase::Idle;
  _displayRound = 0;
  _syncSeq = 0;
  _winnerIndex = -1;
  _lastTied = false;
  _pendingAfterReveal = PendingAfterReveal::None;
  _expectedHandSize = GameState::kInitialHandSize;
  _handSyncRound = 0xFFFF;
  _handSyncLastMs = 0;
  _events.reset();

  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    _isHuman[i] = (humanMask & (1 << i)) != 0;
    _clientForSlot[i] = 0xFF;
  }

  // Build slot ↔ client maps from the lobby's clientSlotMap
  memset(_slotForClient, 0xFF, sizeof(_slotForClient));
  for (uint8_t ci = 0; ci < WiFiNetworkManager::kMaxClients; ci++) {
    uint8_t slot = clientSlotMap[ci];
    if (slot < kMaxPlayers) {
      _clientForSlot[slot] = ci;
      _slotForClient[ci] = slot;
    }
  }

  // Initialize game state (deals cards, sets up clock, wallets, etc.)
  _state.setPlayerCount(kMaxPlayers);
  _state.initializeGame(seed);

  // Override player names and AI flags from lobby
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    _state.player(i).setName(names[i], !_isHuman[i]);
    if (!_isHuman[i]) {
      if (archetypes) {
        _state.player(i).setArchetype(archetypes[i]);
      } else {
        _state.player(i).setArchetype(
            (AIArchetype)(random((long)AIArchetype::Count)));
      }
    }
  }

  // Emit game start
  GameEvent ev;
  ev.type = GameEventType::GameStart;
  ev.round = 0;
  _events.emit(ev);

  CB_SERIAL_PRINTLN("[MP] Host game started");
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    CB_SERIAL_PRINT("  P");
    CB_SERIAL_PRINT(i + 1);
    CB_SERIAL_PRINT(": ");
    CB_SERIAL_PRINT(_state.player(i).name());
    CB_SERIAL_PRINTLN(_isHuman[i] ? " (human)" : " (AI)");
  }

  hostStartRound();
  return true;
}

bool MultiplayerController::startClientGame(
    uint8_t localSlot, const char names[][Player::kMaxNameLen],
    uint8_t humanMask, const AIArchetype* archetypes) {
  _host = false;
  _active = true;
  _localIndex = localSlot;
  _phase = ControllerPhase::Idle;
  _displayRound = 0;
  _syncSeq = 0;
  _winnerIndex = -1;
  _lastTied = false;
  _pendingAfterReveal = PendingAfterReveal::None;
  _expectedHandSize = GameState::kInitialHandSize;
  _handSyncRound = 0xFFFF;
  _handSyncLastMs = 0;
  _events.reset();

  _state.setPlayerCount(kMaxPlayers);
  _state.deck().markContentsUnknown();
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    const bool isAI = (humanMask & (1 << i)) == 0;
    _state.player(i).setName(names[i], isAI);
    if (!isAI) {
      continue;
    }
    if (archetypes) {
      _state.player(i).setArchetype(archetypes[i]);
    } else {
      _state.player(i).setArchetype(
          (AIArchetype)(random((long)AIArchetype::Count)));
    }
  }

  CB_SERIAL_PRINT("[MP] Client game started, local slot ");
  CB_SERIAL_PRINTLN(localSlot);
  return true;
}

void MultiplayerController::stop() {
  _active = false;
  _phase = ControllerPhase::Idle;
  CB_SERIAL_PRINTLN("[MP] Controller stopped");
}

// ---------------------------------------------------------------------------
// Network message dispatch
// ---------------------------------------------------------------------------

void MultiplayerController::handleNetMessage(uint8_t fromClientIndex,
                                             const char* json, uint16_t len) {
  if (!_active) return;
  (void)len;

  const char* tVal = strstr(json, "\"t\":\"");
  if (!tVal) return;
  tVal += 5;

  if (_host) {
    uint8_t fromSlot = 0xFF;
    if (fromClientIndex < WiFiNetworkManager::kMaxClients) {
      fromSlot = _slotForClient[fromClientIndex];
    }
    if (fromSlot >= kMaxPlayers) return;

    if (strncmp(tVal, "play\"", 5) == 0)
      hostHandlePlay(fromSlot, json);
    else if (strncmp(tVal, "pass\"", 5) == 0)
      hostHandlePass(fromSlot);
    else if (strncmp(tVal, "dir\"", 4) == 0)
      hostHandleDir(fromSlot, json);
    else if (strncmp(tVal, "cout\"", 5) == 0)
      hostHandleCout(fromSlot, json);
    else if (strncmp(tVal, "hsync\"", 6) == 0)
      hostHandleHandSync(fromSlot);
  } else {
    if (strncmp(tVal, "gsync\"", 6) == 0)
      clientHandleSync(json);
    else if (strncmp(tVal, "dirreq\"", 7) == 0)
      clientHandleDirReq(json);
    else if (strncmp(tVal, "coutreq\"", 8) == 0)
      clientHandleClockoutReq(json);
    else if (strncmp(tVal, "rr\"", 3) == 0)
      clientHandleRoundResult(json);
    else if (strncmp(tVal, "cmov\"", 5) == 0)
      clientHandleClockMoved(json);
    else if (strncmp(tVal, "coutr\"", 6) == 0)
      clientHandleClockoutResult(json);
    else if (strncmp(tVal, "gend\"", 5) == 0)
      clientHandleGameEnd(json);
  }
}

// ---------------------------------------------------------------------------
// Local player input
// ---------------------------------------------------------------------------

bool MultiplayerController::submitPlay(uint8_t denom, uint8_t qty) {
  if (!_active) return false;

  if (_host) {
    if (_phase != ControllerPhase::AwaitingPlay) return false;

    Player& p = _state.player(_localIndex);
    if (p.countDenomination(denom) < qty) {
      CB_SERIAL_PRINTLN("[MP] You don't have those cards");
      return false;
    }

    _plays[_localIndex].denom = denom;
    _plays[_localIndex].qty = qty;
    _plays[_localIndex].received = true;
    _plays[_localIndex].passed = false;

    // Save cards and remove from hand immediately for display
    _plays[_localIndex].savedCardCount =
        p.takeDenomination(denom, qty,
                           _plays[_localIndex].savedCards, 4);

    CB_SERIAL_PRINT("[MP] Host plays ");
    CB_SERIAL_PRINT(qty);
    CB_SERIAL_PRINT("x ");
    CB_SERIAL_PRINTLN(denom);

    _phase = ControllerPhase::Idle;
    if (hostAllPlaysIn()) hostResolve();
    return true;
  }

  // Client: send play to host
  if (_phase != ControllerPhase::AwaitingPlay) return false;

  char buf[48];
  snprintf(buf, sizeof(buf), "{\"t\":\"play\",\"d\":%d,\"q\":%d}", denom, qty);
  _net->sendToHost(buf, (uint16_t)strlen(buf));

  // Remove played cards from local hand for immediate visual feedback
  Card dummy[4];
  _state.player(_localIndex).takeDenomination(denom, qty, dummy, 4);

  _phase = ControllerPhase::Idle;
  CB_SERIAL_PRINT("[MP] Sent play d=");
  CB_SERIAL_PRINT(denom);
  CB_SERIAL_PRINT(" q=");
  CB_SERIAL_PRINTLN(qty);
  return true;
}

bool MultiplayerController::submitPass() {
  if (!_active) return false;

  Player& p = _state.player(_localIndex);
  if (!_state.money().isPlayerBankrupt(p) &&
      _state.money().canPlayerPlay(p)) {
    CB_SERIAL_PRINTLN("[MP] Pass not allowed — play cards or wait");
    return false;
  }

  if (_host) {
    if (_phase != ControllerPhase::AwaitingPlay) return false;
    _plays[_localIndex].denom = 0;
    _plays[_localIndex].qty = 0;
    _plays[_localIndex].received = true;
    _plays[_localIndex].passed = true;
    CB_SERIAL_PRINTLN("[MP] Host passes");

    _phase = ControllerPhase::Idle;
    if (hostAllPlaysIn()) hostResolve();
    return true;
  }

  if (_phase != ControllerPhase::AwaitingPlay) return false;
  const char* msg = "{\"t\":\"pass\"}";
  _net->sendToHost(msg, (uint16_t)strlen(msg));
  _phase = ControllerPhase::Idle;
  CB_SERIAL_PRINTLN("[MP] Sent pass");
  return true;
}

bool MultiplayerController::submitDirection(bool clockwise) {
  if (!_active) return false;

  if (_host) {
    if (_phase != ControllerPhase::AwaitingDirection) return false;
    hostApplyDirection(clockwise);
    return true;
  }

  if (_phase != ControllerPhase::AwaitingDirection) return false;
  char buf[32];
  snprintf(buf, sizeof(buf), "{\"t\":\"dir\",\"cw\":%d}", clockwise ? 1 : 0);
  _net->sendToHost(buf, (uint16_t)strlen(buf));
  _phase = ControllerPhase::Idle;
  CB_SERIAL_PRINT("[MP] Sent direction ");
  CB_SERIAL_PRINTLN(clockwise ? "CW" : "CCW");
  return true;
}

bool MultiplayerController::submitClockout(bool yes) {
  if (!_active) return false;

  if (_host) {
    if (_phase != ControllerPhase::AwaitingClockout) return false;
    hostApplyClockout(yes);
    return true;
  }

  if (_phase != ControllerPhase::AwaitingClockout) return false;
  char buf[32];
  snprintf(buf, sizeof(buf), "{\"t\":\"cout\",\"v\":%d}", yes ? 1 : 0);
  _net->sendToHost(buf, (uint16_t)strlen(buf));
  _phase = ControllerPhase::Idle;
  CB_SERIAL_PRINT("[MP] Sent clockout ");
  CB_SERIAL_PRINTLN(yes ? "yes" : "no");
  return true;
}

// ---------------------------------------------------------------------------
// Waiting message for UX log
// ---------------------------------------------------------------------------

void MultiplayerController::getWaitingMessage(char* buf, uint16_t maxLen) const {
  buf[0] = '\0';
  if (!_active || maxLen < 2) return;

  if (!_host) {
    snprintf(buf, maxLen, "Waiting for others...");
    return;
  }

  // Host: list human players who haven't submitted yet
  bool anyWaiting = false;
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    if (_isHuman[i] && !_plays[i].received) {
      anyWaiting = true;
      break;
    }
  }
  if (!anyWaiting) return;

  uint16_t pos = (uint16_t)snprintf(buf, maxLen, "Waiting: ");
  bool first = true;
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    if (_isHuman[i] && !_plays[i].received) {
      if (!first && pos < maxLen - 2) {
        buf[pos++] = ',';
        buf[pos++] = ' ';
        buf[pos] = '\0';
      }
      pos += (uint16_t)snprintf(buf + pos, maxLen - pos, "%s",
                                _state.player(i).name());
      first = false;
    }
  }
}

void MultiplayerController::storeRoundPlayField(const ShowdownPlay* sdPlays,
                                                uint8_t sdCount) {
  PlayLog::Entry entries[kMaxPlayers] = {};
  for (uint8_t i = 0; i < sdCount; i++) {
    const uint8_t idx = sdPlays[i].playerIndex;
    if (idx >= kMaxPlayers) {
      continue;
    }

    const bool skipped =
        _plays[idx].passed ||
        _state.money().isPlayerBankrupt(_state.player(idx));
    if (skipped) {
      entries[idx].bankrupt = true;
      continue;
    }

    if (sdPlays[i].cardCount > 0) {
      entries[idx].cardCount = sdPlays[i].cardCount;
      entries[idx].card = sdPlays[i].cards[0];
    } else if (_plays[idx].denom != 0 && _plays[idx].qty > 0) {
      entries[idx].cardCount = _plays[idx].qty;
      entries[idx].card = Card(_plays[idx].denom, Suit::Spades);
    }
  }
  PlayLog::buildField(entries, _lastPlayField, sizeof(_lastPlayField));
}

void MultiplayerController::writeRoundPlaysToLog(ClockScreen& screen) const {
  if (_lastPlayField[0] == '\0') {
    return;
  }
  PlayLog::addFromField(screen, _state, _localIndex, _lastPlayField);
}

// ---------------------------------------------------------------------------
// Host — round management
// ---------------------------------------------------------------------------

void MultiplayerController::hostStartRound() {
  if (_state.gameEnded()) {
    _phase = ControllerPhase::Finished;
    return;
  }

  // End game if all human players are bankrupt
  if (hostAllHumansBankrupt()) {
    int8_t richest = -1;
    uint32_t maxW = 0;
    for (uint8_t i = 0; i < _state.playerCount(); i++) {
      if (!_state.money().isPlayerBankrupt(_state.player(i)) &&
          _state.player(i).wallet() > maxW) {
        maxW = _state.player(i).wallet();
        richest = (int8_t)i;
      }
    }
    if (richest >= 0) {
      _state.money().settleBoardPoolTo(_state.players(), _state.playerCount(),
                                       (uint8_t)richest);
      _state.clock().clearAllCoins();
    }
    _state.markGameEnded();
    _phase = ControllerPhase::Finished;
    emitGameEnd("bankruptcy", richest);
    hostBroadcastGameEnd("bankruptcy", richest);
    return;
  }

  _displayRound++;
  _state.clock().commitPendingCoins();
  _state.dealUpToFive();

  // Clear hands of bankrupt players so they show no cards
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    if (_state.money().isPlayerBankrupt(_state.player(i))) {
      _state.player(i).clearHand();
    }
  }

  emitRoundStart();

  // Clear pending plays
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    _plays[i] = PendingPlay{};
  }

  // Collect AI plays and auto-pass bankrupt players
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    if (!_isHuman[i]) {
      hostCollectAIPlay(i);
    } else if (_state.money().isPlayerBankrupt(_state.player(i))) {
      _plays[i].received = true;
      _plays[i].passed = true;
    }
  }

  // Broadcast sync to each human client (with their personal hand)
  hostBroadcastSync();
  _roundSyncMs = millis();
  _hostSyncNudgeSent = false;

  // Set phase for local host player
  if (_isHuman[_localIndex] &&
      !_state.money().isPlayerBankrupt(_state.player(_localIndex))) {
    _phase = ControllerPhase::AwaitingPlay;
  } else {
    _phase = ControllerPhase::Idle;
  }

  // If all plays already in (e.g. only AI + host already passed), resolve
  if (hostAllPlaysIn()) hostResolve();
}

void MultiplayerController::hostCollectAIPlay(uint8_t slot) {
  Player& p = _state.player(slot);
  if (_state.money().isPlayerBankrupt(p) || !_state.money().canPlayerPlay(p)) {
    _plays[slot].received = true;
    _plays[slot].passed = true;
    _plays[slot].denom = 0;
    _plays[slot].qty = 0;
    return;
  }

  const AIPlay rawPlay = AIBrain::selectCards(p, _state.clock(), _state.money());
  const AIPlay aiPlay = AIBrain::applyDifficulty(rawPlay, p, _aiDifficulty);
  if (aiPlay.denomination != 0 && aiPlay.quantity > 0) {
    _plays[slot].denom = aiPlay.denomination;
    _plays[slot].qty = aiPlay.quantity;
    _plays[slot].savedCardCount = p.takeDenomination(
        aiPlay.denomination, aiPlay.quantity, _plays[slot].savedCards, 4);
    _plays[slot].received = true;
    _plays[slot].passed = false;
    return;
  }

  if (p.handSize() > 0) {
    const uint8_t denom = p.handCard(0).value();
    _plays[slot].denom = denom;
    _plays[slot].qty = 1;
    _plays[slot].savedCardCount =
        p.takeDenomination(denom, 1, _plays[slot].savedCards, 4);
    _plays[slot].received = true;
    _plays[slot].passed = false;
    return;
  }

  _plays[slot].received = true;
  _plays[slot].passed = true;
  _plays[slot].denom = 0;
  _plays[slot].qty = 0;
}

bool MultiplayerController::hostAllPlaysIn() const {
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    if (!_plays[i].received) return false;
  }
  return true;
}

void MultiplayerController::hostResolve() {
  // Build ShowdownPlay array
  ShowdownPlay sdPlays[kMaxPlayers];
  uint8_t sdCount = 0;

  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    sdPlays[sdCount].playerIndex = i;
    sdPlays[sdCount].cardCount = 0;

    Player& p = _state.player(i);
    const bool skipped =
        _plays[i].passed ||
        _state.money().isPlayerBankrupt(p);
    if (skipped) {
      sdCount++;
      continue;
    }

    if (_plays[i].savedCardCount > 0) {
      for (uint8_t c = 0; c < _plays[i].savedCardCount; c++) {
        sdPlays[sdCount].cards[c] = _plays[i].savedCards[c];
      }
      sdPlays[sdCount].cardCount = _plays[i].savedCardCount;
    } else if (_plays[i].denom != 0 && _plays[i].qty > 0) {
      sdPlays[sdCount].cardCount = p.takeDenomination(
          _plays[i].denom, _plays[i].qty, sdPlays[sdCount].cards, 4);
    }
    sdCount++;
  }

  // Check if anyone played cards
  bool anyCards = false;
  for (uint8_t i = 0; i < sdCount; i++) {
    if (sdPlays[i].cardCount > 0) { anyCards = true; break; }
  }

  if (!anyCards) {
    storeRoundPlayField(sdPlays, sdCount);

    GameEvent ev;
    ev.type = GameEventType::RoundSkipped;
    ev.round = _displayRound;
    _events.emit(ev);

    char rrMsg[96];
    snprintf(rrMsg, sizeof(rrMsg),
             "{\"t\":\"rr\",\"wi\":-1,\"tied\":0,\"skip\":1,\"pl\":\"%s\"}",
             _lastPlayField);
    hostBroadcast(rrMsg, (uint16_t)strlen(rrMsg));

    hostAdvanceRound();
    return;
  }

  _state.incrementRound();
  storeRoundPlayField(sdPlays, sdCount);

  // Determine winner
  const HighCardResult result =
      GameEngine::determineHighCard(_state.clock(), sdPlays, sdCount);

  // Charge card play costs
  _state.money().chargeCardPlay(_state.players(), _state.playerCount(),
                                sdPlays, sdCount);
  // Stage played cards (bound at next round start)
  GameEngine::stagePlayedCards(_state.clock(), sdPlays, sdCount);

  // Remove played cards from hands
  for (uint8_t i = 0; i < sdCount; i++) {
    if (sdPlays[i].cardCount > 0) {
      _state.player(sdPlays[i].playerIndex)
          .removeCards(sdPlays[i].cards, sdPlays[i].cardCount);
    }
  }

  _lastTied = result.tied;
  _winnerIndex = result.winnerIndex;
  _winningCard = result.winningCard;

  if (_lastTied) {
    _pendingAfterReveal = PendingAfterReveal::TieCharge;
  } else if (_winnerIndex < 0) {
    _pendingAfterReveal = PendingAfterReveal::None;
  } else {
    // Direction prompt (human or AI) runs after reveal
    _pendingAfterReveal = PendingAfterReveal::HumanDirection;
  }
  _phase = ControllerPhase::AwaitingReveal;

  // Emit round result event (for host UI)
  emitRoundResult();
  emitWalletUpdated();
  emitCoinsUpdated();

  // Broadcast round result to clients (include coins + wallets so clients
  // have accurate state before any clockout prompt arrives)
  {
    char rrBuf[192];
    char wcBuf[6] = "";
    if (_winningCard.isValid()) {
      cardToAscii(_winningCard, wcBuf, sizeof(wcBuf));
    }
    char coinStr[14];
    for (uint8_t i = 0; i < Clock::kPositions; i++) {
      coinStr[i] = '0' + _state.clock().coinsAt(i + 1);
    }
    coinStr[13] = '\0';
    snprintf(rrBuf, sizeof(rrBuf),
             "{\"t\":\"rr\",\"wi\":%d,\"tied\":%d,\"wc\":\"%s\",\"skip\":0,"
             "\"co\":\"%s\",\"w0\":%lu,\"w1\":%lu,\"w2\":%lu,\"w3\":%lu,"
             "\"bp\":%lu,\"ch\":%d,\"pl\":\"%s\"}",
             _winnerIndex, _lastTied ? 1 : 0, wcBuf, coinStr,
             (unsigned long)_state.player(0).wallet(),
             (unsigned long)_state.player(1).wallet(),
             (unsigned long)_state.player(2).wallet(),
             (unsigned long)_state.player(3).wallet(),
             (unsigned long)_state.money().boardCoinPool(),
             _state.clock().chargeCount(), _lastPlayField);
    hostBroadcast(rrBuf, (uint16_t)strlen(rrBuf));
  }
}

bool MultiplayerController::continueAfterReveal() {
  if (!_host || _phase != ControllerPhase::AwaitingReveal) {
    return false;
  }

  const PendingAfterReveal pending = _pendingAfterReveal;
  _pendingAfterReveal = PendingAfterReveal::None;

  if (pending == PendingAfterReveal::TieCharge) {
    const uint8_t pos = _state.clock().position();
    _state.clock().forceCharge();
    emitClockMoved(pos, pos, true, true, true);

    char cmBuf[64];
    snprintf(cmBuf, sizeof(cmBuf),
             "{\"t\":\"cmov\",\"op\":%d,\"np\":%d,\"cw\":1,\"tie\":1}",
             pos, pos);
    hostBroadcast(cmBuf, (uint16_t)strlen(cmBuf));

    hostAdvanceRound();
    return true;
  }

  if (pending == PendingAfterReveal::None || _winnerIndex < 0) {
    hostAdvanceRound();
    return true;
  }

  hostPromptDirection();
  return true;
}

void MultiplayerController::hostPromptDirection() {
  _pendingPlayer = (uint8_t)_winnerIndex;

  if (_pendingPlayer == _localIndex) {
    _phase = ControllerPhase::AwaitingDirection;
    CB_SERIAL_PRINTLN("[MP] You won — pick direction");
  } else if (_isHuman[_pendingPlayer]) {
    // Remote human — send direction request
    _phase = ControllerPhase::Idle;
    char buf[48];
    snprintf(buf, sizeof(buf), "{\"t\":\"dirreq\",\"cv\":%d,\"cp\":%d}",
             _winningCard.value(), _state.clock().position());
    hostSendToSlot(_pendingPlayer, buf, (uint16_t)strlen(buf));
    CB_SERIAL_PRINT("[MP] Sent dirreq to slot ");
    CB_SERIAL_PRINTLN(_pendingPlayer);
  } else {
    // AI — auto choose
    const bool rawCw = AIBrain::chooseDirection(
        _state.player(_pendingPlayer), _winningCard.value(), _state.clock());
    const bool cw = AIBrain::applyDirectionDifficulty(rawCw, _aiDifficulty);
    CB_SERIAL_PRINT("[MP] AI P");
    CB_SERIAL_PRINT(_pendingPlayer + 1);
    CB_SERIAL_PRINT(" chooses ");
    CB_SERIAL_PRINTLN(cw ? "CW" : "CCW");
    hostApplyDirection(cw);
  }
}

void MultiplayerController::hostApplyDirection(bool clockwise) {
  const uint8_t oldPos = _state.clock().position();
  const bool charged =
      _state.clock().moveHand(_winningCard.value(), clockwise);
  const uint8_t newPos = _state.clock().position();

  _phase = ControllerPhase::Idle;

  emitClockMoved(oldPos, newPos, charged, false, clockwise);

  // Broadcast clock moved
  char cmBuf[64];
  snprintf(cmBuf, sizeof(cmBuf),
           "{\"t\":\"cmov\",\"op\":%d,\"np\":%d,\"cw\":%d,\"tie\":0}",
           oldPos, newPos, clockwise ? 1 : 0);
  hostBroadcast(cmBuf, (uint16_t)strlen(cmBuf));

  hostCheckClockout();
}

void MultiplayerController::hostCheckClockout() {
  if (_lastTied || _winnerIndex < 0) {
    hostAdvanceRound();
    return;
  }

  const uint8_t pos = _state.clock().position();
  const uint8_t coins = _state.clock().boundCoinsAt(pos);
  if (coins == 0) {
    hostAdvanceRound();
    return;
  }

  const uint32_t payout = _state.money().estimateClockoutPayout(
      _state.players(), _state.playerCount(), (uint8_t)_winnerIndex, coins,
      _state.clock().chargeCount(), _state.currentRound());
  _pendingPlayer = (uint8_t)_winnerIndex;

  if (_pendingPlayer == _localIndex) {
    _phase = ControllerPhase::AwaitingClockout;
    CB_SERIAL_PRINT("[MP] Clockout available — $");
    CB_SERIAL_PRINTLN(payout);

    GameEvent ev;
    ev.type = GameEventType::ClockoutPrompt;
    ev.round = _displayRound;
    ev.newClockPos = pos;
    ev.bindCoins = coins;
    ev.amount = payout;
    _events.emit(ev);
  } else if (_isHuman[_pendingPlayer]) {
    _phase = ControllerPhase::Idle;
    char buf[80];
    snprintf(buf, sizeof(buf),
             "{\"t\":\"coutreq\",\"pos\":%d,\"coins\":%d,\"pay\":%lu}",
             pos, coins, (unsigned long)payout);
    hostSendToSlot(_pendingPlayer, buf, (uint16_t)strlen(buf));
    CB_SERIAL_PRINT("[MP] Sent clockout req to slot ");
    CB_SERIAL_PRINTLN(_pendingPlayer);
  } else {
    // AI clockout decision
    const bool rawWant = AIBrain::decideClockout(
        _state.player(_pendingPlayer), _state.clock(), _state.money(),
        _state.currentRound());
    const bool want =
        AIBrain::applyClockoutDifficulty(rawWant, _aiDifficulty);
    if (want) {
      hostApplyClockout(true);
    } else {
      CB_SERIAL_PRINT("[MP] AI P");
      CB_SERIAL_PRINT(_pendingPlayer + 1);
      CB_SERIAL_PRINTLN(" declines clockout");
      hostAdvanceRound();
    }
  }
}

void MultiplayerController::hostApplyClockout(bool yes) {
  _phase = ControllerPhase::Idle;

  GameEvent dec;
  dec.type = GameEventType::ClockoutDecision;
  dec.round = _displayRound;
  dec.boolValue = yes;
  _events.emit(dec);

  if (!yes) {
    hostAdvanceRound();
    return;
  }

  const uint8_t pos = _state.clock().position();
  const uint8_t coins = _state.clock().boundCoinsAt(pos);
  const uint32_t payout = _state.money().executeClockout(
      _state.players(), _state.playerCount(), (uint8_t)_winnerIndex,
      coins, _state.clock().chargeCount(), _state.currentRound());

  _state.clock().clearAllCoins();

  emitWalletUpdated();
  emitCoinsUpdated();

  // Broadcast clockout result
  char crBuf[64];
  snprintf(crBuf, sizeof(crBuf),
           "{\"t\":\"coutr\",\"wi\":%d,\"pay\":%lu}",
           _winnerIndex, (unsigned long)payout);
  hostBroadcast(crBuf, (uint16_t)strlen(crBuf));

  if (hostCheckBankruptcy()) return;

  emitClockoutWin(_winnerIndex, payout);

  hostAdvanceRound();
}

void MultiplayerController::hostAdvanceRound() {
  if (hostCheckBankruptcy()) return;
  hostStartRound();
}

bool MultiplayerController::hostCheckBankruptcy() {
  // Standard check: only 1 solvent player left
  const BankruptcyResult br = _state.money().getBankruptcyGameEnd(
      _state.players(), _state.playerCount());
  if (br.shouldEnd) {
    if (br.winnerIndex >= 0) {
      _state.money().settleBoardPoolTo(_state.players(), _state.playerCount(),
                                       (uint8_t)br.winnerIndex);
      _state.clock().clearAllCoins();
    }
    _state.markGameEnded();
    _phase = ControllerPhase::Finished;
    emitGameEnd("bankruptcy", br.winnerIndex);
    hostBroadcastGameEnd("bankruptcy", br.winnerIndex);
    return true;
  }

  // MP-specific: all humans bankrupt → AI wins, no reason to keep playing
  if (hostAllHumansBankrupt()) {
    int8_t richest = -1;
    uint32_t maxW = 0;
    for (uint8_t i = 0; i < kMaxPlayers; i++) {
      if (!_state.money().isPlayerBankrupt(_state.player(i)) &&
          _state.player(i).wallet() > maxW) {
        maxW = _state.player(i).wallet();
        richest = (int8_t)i;
      }
    }
    if (richest >= 0) {
      _state.money().settleBoardPoolTo(_state.players(), _state.playerCount(),
                                       (uint8_t)richest);
      _state.clock().clearAllCoins();
    }
    _state.markGameEnded();
    _phase = ControllerPhase::Finished;
    emitGameEnd("bankruptcy", richest);
    hostBroadcastGameEnd("bankruptcy", richest);
    return true;
  }

  return false;
}

bool MultiplayerController::hostAllHumansBankrupt() const {
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    if (_isHuman[i] && !_state.money().isPlayerBankrupt(_state.player(i))) {
      return false;
    }
  }
  return true;
}

// ---------------------------------------------------------------------------
// Host — message handlers for client actions
// ---------------------------------------------------------------------------

void MultiplayerController::hostHandlePlay(uint8_t fromSlot,
                                           const char* json) {
  if (_plays[fromSlot].received) return;

  int16_t d = jsonInt(json, "\"d\"");
  int16_t q = jsonInt(json, "\"q\"");
  if (d < 1 || d > 13 || q < 1 || q > 4) return;

  Player& p = _state.player(fromSlot);
  if (p.countDenomination((uint8_t)d) < (uint8_t)q) {
    CB_SERIAL_PRINT("[MP] Invalid play from slot ");
    CB_SERIAL_PRINTLN(fromSlot);
    // Client already removed cards optimistically — push authoritative hand back.
    hostResyncSlot(fromSlot);
    return;
  }

  _plays[fromSlot].denom = (uint8_t)d;
  _plays[fromSlot].qty = (uint8_t)q;
  _plays[fromSlot].received = true;
  _plays[fromSlot].passed = false;
  _plays[fromSlot].savedCardCount = p.takeDenomination(
      (uint8_t)d, (uint8_t)q, _plays[fromSlot].savedCards, 4);
  if (_plays[fromSlot].savedCardCount != (uint8_t)q) {
    _plays[fromSlot] = PendingPlay{};
    CB_SERIAL_PRINT("[MP] Play resolution failed for slot ");
    CB_SERIAL_PRINTLN(fromSlot);
    hostResyncSlot(fromSlot);
    return;
  }

  CB_SERIAL_PRINT("[MP] Slot ");
  CB_SERIAL_PRINT(fromSlot);
  CB_SERIAL_PRINT(" plays ");
  CB_SERIAL_PRINT(q);
  CB_SERIAL_PRINT("x ");
  CB_SERIAL_PRINTLN(d);

  if (hostAllPlaysIn()) hostResolve();
}

void MultiplayerController::hostHandlePass(uint8_t fromSlot) {
  if (_plays[fromSlot].received) return;

  Player& p = _state.player(fromSlot);
  if (!_state.money().isPlayerBankrupt(p) &&
      _state.money().canPlayerPlay(p)) {
    CB_SERIAL_PRINT("[MP] Pass rejected for slot ");
    CB_SERIAL_PRINTLN(fromSlot);
    return;
  }

  _plays[fromSlot].denom = 0;
  _plays[fromSlot].qty = 0;
  _plays[fromSlot].received = true;
  _plays[fromSlot].passed = true;

  CB_SERIAL_PRINT("[MP] Slot ");
  CB_SERIAL_PRINT(fromSlot);
  CB_SERIAL_PRINTLN(" skipped (bankrupt)");

  if (hostAllPlaysIn()) hostResolve();
}

void MultiplayerController::hostHandleDir(uint8_t fromSlot,
                                          const char* json) {
  if (fromSlot != _pendingPlayer) return;
  int16_t cw = jsonInt(json, "\"cw\"");
  hostApplyDirection(cw != 0);
}

void MultiplayerController::hostHandleCout(uint8_t fromSlot,
                                           const char* json) {
  if (fromSlot != _pendingPlayer) return;
  int16_t v = jsonInt(json, "\"v\"");
  hostApplyClockout(v != 0);
}

void MultiplayerController::hostResyncSlot(uint8_t slot) {
  if (!_net || slot >= kMaxPlayers) return;
  uint8_t ci = _clientForSlot[slot];
  if (ci < WiFiNetworkManager::kMaxClients) {
    hostSendSyncTo(ci, slot);
  }
}

void MultiplayerController::hostHandleHandSync(uint8_t fromSlot) {
  CB_SERIAL_PRINT("[MP] Hand sync req from slot ");
  CB_SERIAL_PRINTLN(fromSlot);
  hostResyncSlot(fromSlot);
}

void MultiplayerController::hostPollPendingSync() {
  if (!_host || !_active || !_net) return;
  if (_hostSyncNudgeSent || _roundSyncMs == 0) return;
  if (hostAllPlaysIn()) return;

  const uint32_t now = millis();
  if ((now - _roundSyncMs) < 4000) return;

  _hostSyncNudgeSent = true;
  for (uint8_t slot = 0; slot < kMaxPlayers; slot++) {
    if (slot == _localIndex) continue;
    if (!_isHuman[slot]) continue;
    if (_plays[slot].received) continue;
    hostResyncSlot(slot);
  }
}

// ---------------------------------------------------------------------------
// Host — networking helpers
// ---------------------------------------------------------------------------

void MultiplayerController::hostBroadcast(const char* json, uint16_t len) {
  if (!_net) return;
  _net->broadcast(json, len);
}

void MultiplayerController::hostSendToSlot(uint8_t slot, const char* json,
                                           uint16_t len) {
  if (!_net || slot >= kMaxPlayers) return;
  uint8_t ci = _clientForSlot[slot];
  if (ci < WiFiNetworkManager::kMaxClients) {
    _net->sendToClient(ci, json, len);
  }
}

void MultiplayerController::hostBroadcastSync() {
  if (!_net) return;
  for (uint8_t slot = 0; slot < kMaxPlayers; slot++) {
    if (slot == _localIndex) continue;
    if (!_isHuman[slot]) continue;
    uint8_t ci = _clientForSlot[slot];
    if (ci >= WiFiNetworkManager::kMaxClients) continue;
    hostSendSyncTo(ci, slot);
  }
}

void MultiplayerController::hostSendSyncTo(uint8_t clientIdx,
                                           uint8_t forPlayerIdx) {
  char buf[WiFiNetworkManager::kMaxMessageLen];
  buildSyncJson(forPlayerIdx, buf, sizeof(buf));
  _net->sendToClient(clientIdx, buf, (uint16_t)strlen(buf));
}

// ---------------------------------------------------------------------------
// Sync JSON builder (host → client)
// ---------------------------------------------------------------------------

void MultiplayerController::buildHandString(uint8_t playerIdx, char* buf,
                                            uint16_t maxLen) const {
  buf[0] = '\0';
  const Player& p = _state.player(playerIdx);
  uint16_t pos = 0;
  for (uint8_t i = 0; i < p.handSize() && pos < maxLen - 5; i++) {
    if (i > 0 && pos < maxLen - 1) buf[pos++] = ',';
    char card[6];
    uint8_t cl = cardToAscii(p.handCard(i), card, sizeof(card));
    if (cl == 0 || pos + cl >= maxLen) break;
    memcpy(buf + pos, card, cl);
    pos += cl;
  }
  buf[pos] = '\0';
}

void MultiplayerController::buildSyncJson(uint8_t forPlayer, char* buf,
                                          uint16_t maxLen) const {
  char handStr[48];
  buildHandString(forPlayer, handStr, sizeof(handStr));

  // Coins at each position (1–13) as 13-char string
  char coinStr[14];
  for (uint8_t i = 0; i < Clock::kPositions; i++) {
    coinStr[i] = '0' + _state.clock().coinsAt(i + 1);
  }
  coinStr[13] = '\0';

  // Hand sizes as 4-char string
  char hsStr[5];
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    hsStr[i] = '0' + (_state.player(i).handSize() & 0x0F);
  }
  hsStr[4] = '\0';

  _syncSeq++;
  const bool awaitPlay =
      !_state.money().isPlayerBankrupt(_state.player(forPlayer)) &&
      !_plays[forPlayer].received;
  snprintf(buf, maxLen,
           "{\"t\":\"gsync\",\"seq\":%u,\"r\":%u,\"cp\":%d,\"ch\":%d,"
           "\"bp\":%lu,\"w0\":%lu,\"w1\":%lu,\"w2\":%lu,\"w3\":%lu,"
           "\"hs\":\"%s\",\"h\":\"%s\",\"co\":\"%s\",\"ph\":%d,\"dr\":%d}",
           _syncSeq, _displayRound,
           _state.clock().position(), _state.clock().chargeCount(),
           (unsigned long)_state.money().boardCoinPool(),
           (unsigned long)_state.player(0).wallet(),
           (unsigned long)_state.player(1).wallet(),
           (unsigned long)_state.player(2).wallet(),
           (unsigned long)_state.player(3).wallet(),
           hsStr, handStr, coinStr,
           awaitPlay ? 1 : 0,
           _state.deck().remaining());
}

// ---------------------------------------------------------------------------
// Client — message handlers
// ---------------------------------------------------------------------------

void MultiplayerController::clientHandleSync(const char* json) {
  int16_t seq = jsonInt(json, "\"seq\"");
  if (seq >= 0 && (uint16_t)seq <= _syncSeq) {
    return;  // stale
  }
  if (seq >= 0) _syncSeq = (uint16_t)seq;

  int16_t r  = jsonInt(json, "\"r\"");
  int16_t cp = jsonInt(json, "\"cp\"");
  int16_t ch = jsonInt(json, "\"ch\"");
  int16_t bp = jsonInt(json, "\"bp\"");
  int16_t ph = jsonInt(json, "\"ph\"");
  int16_t dr = jsonInt(json, "\"dr\"");

  bool newRound = (r >= 0 && (uint16_t)r > _displayRound);
  if (r >= 0) _displayRound = (uint16_t)r;

  // Update clock position
  if (cp >= 0) _state.clock().setPosition((uint8_t)cp);

  // Update board pool
  if (bp >= 0) _state.money().setBoardCoinPool((uint32_t)bp);

  // Update wallets
  {
    int16_t w;
    w = jsonInt(json, "\"w0\"");
    if (w >= 0) _state.player(0).setWallet((uint32_t)w);
    w = jsonInt(json, "\"w1\"");
    if (w >= 0) _state.player(1).setWallet((uint32_t)w);
    w = jsonInt(json, "\"w2\"");
    if (w >= 0) _state.player(2).setWallet((uint32_t)w);
    w = jsonInt(json, "\"w3\"");
    if (w >= 0) _state.player(3).setWallet((uint32_t)w);
  }

  // Update expected hand size from host (hs is like "5435")
  _expectedHandSize = GameState::kInitialHandSize;
  {
    char hs[8] = {};
    if (jsonStr(json, "\"hs\"", hs, sizeof(hs)) &&
        _localIndex < kMaxPlayers &&
        hs[_localIndex] >= '0' && hs[_localIndex] <= '9') {
      _expectedHandSize = (uint8_t)(hs[_localIndex] - '0');
    }
  }

  // Update coins at each clock position (clearAllCoins resets chargeCount,
  // so setChargeCount must come after this block)
  {
    char co[16] = {};
    if (jsonStr(json, "\"co\"", co, sizeof(co))) {
      _state.clock().clearAllCoins();
      for (uint8_t i = 0; i < Clock::kPositions && co[i]; i++) {
        uint8_t c = (uint8_t)(co[i] - '0');
        if (c > 0) _state.clock().bindCoins(i + 1, c);
      }
    }
  }

  // Restore charge count after clearAllCoins zeroed it
  if (ch >= 0) _state.clock().setChargeCount((uint8_t)ch);

  if (dr >= 0) _state.deck().setRemainingCount((uint8_t)dr);

  // Update local player's hand
  {
    char hand[64] = {};
    if (jsonStr(json, "\"h\"", hand, sizeof(hand))) {
      Player& local = _state.player(_localIndex);
      local.clearHand();
      char* tok = hand;
      while (*tok) {
        char cardStr[6] = {};
        uint8_t ci = 0;
        while (*tok && *tok != ',' && ci < sizeof(cardStr) - 1) {
          cardStr[ci++] = *tok++;
        }
        cardStr[ci] = '\0';
        if (*tok == ',') tok++;

        Card card;
        if (GameEngine::parseCard(cardStr, card)) {
          local.addCard(card);
        }
      }
    }
  }

  // Emit round start event if this is a new round
  if (newRound) {
    emitRoundStart();
  }

  // Set phase for local input
  if (ph == 1 &&
      !_state.money().isPlayerBankrupt(_state.player(_localIndex))) {
    _phase = ControllerPhase::AwaitingPlay;
  } else if (ph == 0 && _phase == ControllerPhase::AwaitingPlay) {
    // Mid-round resync after we already submitted — stay idle.
    _phase = ControllerPhase::Idle;
  }

  CB_SERIAL_PRINT("[MP] Sync r=");
  CB_SERIAL_PRINT(_displayRound);
  CB_SERIAL_PRINT(" cp=");
  CB_SERIAL_PRINT(_state.clock().position());
  CB_SERIAL_PRINT(" hand=");
  CB_SERIAL_PRINTLN(_state.player(_localIndex).handSize());

  clientMaybeRequestHandSync();
}

void MultiplayerController::clientMaybeRequestHandSync() {
  if (_host || !_active || !_net) return;
  if (_phase != ControllerPhase::AwaitingPlay) return;

  Player& local = _state.player(_localIndex);
  if (_state.money().isPlayerBankrupt(local)) return;
  if (local.handSize() >= _expectedHandSize) return;
  if (_handSyncRound == _displayRound) return;

  const uint32_t now = millis();
  if (_handSyncLastMs != 0 && (now - _handSyncLastMs) < 1500) return;

  const char* msg = "{\"t\":\"hsync\"}";
  _net->sendToHost(msg, (uint16_t)strlen(msg));
  _handSyncRound = _displayRound;
  _handSyncLastMs = now;

  CB_SERIAL_PRINT("[MP] Hand sync req (have ");
  CB_SERIAL_PRINT(local.handSize());
  CB_SERIAL_PRINT(" want ");
  CB_SERIAL_PRINTLN(_expectedHandSize);
}

void MultiplayerController::clientPollHandSync() {
  clientMaybeRequestHandSync();
}

void MultiplayerController::clientHandleDirReq(const char* json) {
  (void)json;
  _phase = ControllerPhase::AwaitingDirection;
  CB_SERIAL_PRINTLN("[MP] You won — pick direction!");
}

void MultiplayerController::clientHandleClockoutReq(const char* json) {
  int16_t pos = jsonInt(json, "\"pos\"");
  int16_t coins = jsonInt(json, "\"coins\"");
  int16_t pay = jsonInt(json, "\"pay\"");

  _phase = ControllerPhase::AwaitingClockout;

  GameEvent ev;
  ev.type = GameEventType::ClockoutPrompt;
  ev.round = _displayRound;
  ev.newClockPos = (pos >= 0) ? (uint8_t)pos : _state.clock().position();
  ev.bindCoins = (coins >= 0) ? (uint8_t)coins : 0;
  ev.amount = (pay >= 0) ? (uint32_t)pay : 0;
  _events.emit(ev);

  CB_SERIAL_PRINT("[MP] Clockout available — $");
  CB_SERIAL_PRINTLN(ev.amount);
}

void MultiplayerController::clientHandleRoundResult(const char* json) {
  int16_t wi = jsonInt(json, "\"wi\"");
  int16_t tied = jsonInt(json, "\"tied\"");
  int16_t skip = jsonInt(json, "\"skip\"");

  if (skip == 1) {
    char pl[40] = {};
    jsonStr(json, "\"pl\"", pl, sizeof(pl));
    if (pl[0]) {
      strncpy(_lastPlayField, pl, sizeof(_lastPlayField) - 1);
      _lastPlayField[sizeof(_lastPlayField) - 1] = '\0';
    }

    GameEvent ev;
    ev.type = GameEventType::RoundSkipped;
    ev.round = _displayRound;
    _events.emit(ev);
    return;
  }

  _winnerIndex = (int8_t)wi;
  _lastTied = (tied == 1);

  char pl[40] = {};
  if (jsonStr(json, "\"pl\"", pl, sizeof(pl))) {
    strncpy(_lastPlayField, pl, sizeof(_lastPlayField) - 1);
    _lastPlayField[sizeof(_lastPlayField) - 1] = '\0';
  } else {
    _lastPlayField[0] = '\0';
  }

  char wc[6] = {};
  if (jsonStr(json, "\"wc\"", wc, sizeof(wc))) {
    GameEngine::parseCard(wc, _winningCard);
  }

  // Apply coin positions (totals include unbound coins from this round)
  char co[16] = {};
  if (jsonStr(json, "\"co\"", co, sizeof(co))) {
    _state.clock().applyCoinTotals(co);
  }

  // Apply wallets
  {
    int16_t w;
    w = jsonInt(json, "\"w0\"");
    if (w >= 0) _state.player(0).setWallet((uint32_t)w);
    w = jsonInt(json, "\"w1\"");
    if (w >= 0) _state.player(1).setWallet((uint32_t)w);
    w = jsonInt(json, "\"w2\"");
    if (w >= 0) _state.player(2).setWallet((uint32_t)w);
    w = jsonInt(json, "\"w3\"");
    if (w >= 0) _state.player(3).setWallet((uint32_t)w);
  }

  // Apply board pool and charge count
  int16_t bp = jsonInt(json, "\"bp\"");
  if (bp >= 0) _state.money().setBoardCoinPool((uint32_t)bp);
  int16_t ch = jsonInt(json, "\"ch\"");
  if (ch >= 0) _state.clock().setChargeCount((uint8_t)ch);

  // Emit round result event (drives log + overlay logic in .ino)
  emitRoundResult();
}

void MultiplayerController::clientHandleClockMoved(const char* json) {
  int16_t op = jsonInt(json, "\"op\"");
  int16_t np = jsonInt(json, "\"np\"");
  int16_t cw = jsonInt(json, "\"cw\"");
  int16_t tie = jsonInt(json, "\"tie\"");

  if (np >= 0) _state.clock().setPosition((uint8_t)np);

  emitClockMoved(
      (op >= 0) ? (uint8_t)op : 0,
      (np >= 0) ? (uint8_t)np : 0,
      false, (tie == 1), (cw != 0));
}

void MultiplayerController::clientHandleClockoutResult(const char* json) {
  int16_t wi = jsonInt(json, "\"wi\"");
  int16_t pay = jsonInt(json, "\"pay\"");

  emitClockoutWin((int8_t)wi, (pay >= 0) ? (uint32_t)pay : 0);
}

void MultiplayerController::clientHandleGameEnd(const char* json) {
  int16_t wi = jsonInt(json, "\"wi\"");
  char reason[12] = "bankruptcy";
  jsonStr(json, "\"r\"", reason, sizeof(reason));

  // Apply final settled wallets from host (includes swept board pool).
  {
    int16_t w;
    w = jsonInt(json, "\"w0\"");
    if (w >= 0) _state.player(0).setWallet((uint32_t)w);
    w = jsonInt(json, "\"w1\"");
    if (w >= 0) _state.player(1).setWallet((uint32_t)w);
    w = jsonInt(json, "\"w2\"");
    if (w >= 0) _state.player(2).setWallet((uint32_t)w);
    w = jsonInt(json, "\"w3\"");
    if (w >= 0) _state.player(3).setWallet((uint32_t)w);
  }
  int16_t bp = jsonInt(json, "\"bp\"");
  if (bp >= 0) {
    _state.money().setBoardCoinPool((uint32_t)bp);
  } else {
    _state.money().setBoardCoinPool(0);
  }
  _state.clock().clearAllCoins();

  _phase = ControllerPhase::Finished;
  _active = false;
  emitGameEnd(reason, (int8_t)wi);
}

void MultiplayerController::hostBroadcastGameEnd(const char* reason,
                                                 int8_t winner) {
  char msg[160];
  snprintf(msg, sizeof(msg),
           "{\"t\":\"gend\",\"wi\":%d,\"r\":\"%s\","
           "\"w0\":%lu,\"w1\":%lu,\"w2\":%lu,\"w3\":%lu,\"bp\":%lu}",
           winner, reason ? reason : "bankruptcy",
           (unsigned long)_state.player(0).wallet(),
           (unsigned long)_state.player(1).wallet(),
           (unsigned long)_state.player(2).wallet(),
           (unsigned long)_state.player(3).wallet(),
           (unsigned long)_state.money().boardCoinPool());
  hostBroadcast(msg, (uint16_t)strlen(msg));
}

// ---------------------------------------------------------------------------
// Event emission
// ---------------------------------------------------------------------------

void MultiplayerController::emitRoundStart() {
  GameEvent ev;
  ev.type = GameEventType::RoundStart;
  ev.round = _displayRound;
  _events.emit(ev);
}

void MultiplayerController::emitRoundResult() {
  GameEvent ev;
  ev.type = GameEventType::RoundResult;
  ev.round = _displayRound;
  ev.tied = _lastTied;
  ev.winnerIndex = _winnerIndex;
  if (_winningCard.isValid()) {
    ev.winCardValue = _winningCard.value();
    ev.winCardSuit = (uint8_t)_winningCard.suit();
  }
  _events.emit(ev);
}

void MultiplayerController::emitClockMoved(uint8_t oldPos, uint8_t newPos,
                                           bool charged, bool tie, bool cw) {
  GameEvent ev;
  ev.type = GameEventType::ClockMoved;
  ev.round = _displayRound;
  ev.oldClockPos = oldPos;
  ev.newClockPos = newPos;
  ev.clockCharged = charged;
  ev.tied = tie;
  ev.clockwise = cw;
  _events.emit(ev);
}

void MultiplayerController::emitClockoutWin(int8_t winner, uint32_t payout) {
  GameEvent ev;
  ev.type = GameEventType::ClockoutWin;
  ev.round = _displayRound;
  ev.winnerIndex = winner;
  ev.amount = payout;
  _events.emit(ev);
}

void MultiplayerController::emitGameEnd(const char* reason, int8_t winner) {
  GameEvent ev;
  ev.type = GameEventType::GameEnd;
  ev.round = _displayRound;
  ev.winnerIndex = winner;
  if (reason) strncpy(ev.reason, reason, sizeof(ev.reason) - 1);
  _events.emit(ev);
}

void MultiplayerController::emitWalletUpdated() {
  GameEvent ev;
  ev.type = GameEventType::WalletUpdated;
  ev.round = _displayRound;
  ev.amount = _state.money().boardCoinPool();
  _events.emit(ev);
}

void MultiplayerController::emitCoinsUpdated() {
  GameEvent ev;
  ev.type = GameEventType::CoinsUpdated;
  ev.round = _displayRound;
  ev.amount = _state.clock().totalBoardCoins();
  _events.emit(ev);
}
