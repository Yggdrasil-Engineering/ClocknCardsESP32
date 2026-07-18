/**
 * Clockn' Cards ESP32 — Step 6.3 (Arduino IDE)
 * Menu → lobby → multiplayer game sync with host-authoritative game loop
 */

#include <TFT_eSPI.h>
#include "Card.h"
#include "UiScreenMode.h"
#include "ClockRenderer.h"
#include "ClockScreen.h"
#include "HandRenderer.h"
#include "LobbyScreen.h"
#include "config.h"
#include "CYDTouchInput.h"
#include "DisplayManager.h"
#include "GameController.h"
#include "GameState.h"
#include "MainMenuScreen.h"
#include "MultiplayerController.h"
#include "SerialConsole.h"
#include "SettingsScreen.h"
#include "TouchInput.h"
#include "UserSettings.h"
#include "UiBridge.h"
#include "UiOverlay.h"
#include "WiFiNetworkManager.h"
#include "BacklightController.h"
#include "SceneTransition.h"
#include "SpriteAssets.h"
#include "SerialLog.h"
#include "ShowdownReveal.h"
#include "GameStats.h"
#include "StatsScreen.h"
#include "GameEngine.h"

TFT_eSPI tft = TFT_eSPI();
DisplayManager display(tft);
WiFiNetworkManager netManager;
ClockRenderer clockRenderer(tft);
HandRenderer handRenderer(tft);
ClockScreen clockScreen(display, clockRenderer, handRenderer);
CYDTouchInput touch(SCREEN_W, SCREEN_H);
TouchInput touchInput;
MainMenuScreen mainMenu(display);
SettingsScreen settingsScreen(display);
StatsScreen statsScreen(display);
LobbyScreen lobbyScreen(display);
SerialConsole serialConsole;
UiOverlay overlay(tft);
UserSettings userSettings;
ShowdownReveal showdownReveal;

static bool s_pendingResultShow = false;
static int8_t s_pendingWinner = -1;
static bool s_pendingTied = false;
static char s_pendingWinCard[6] = {};
static uint8_t s_pendingWinValue = 0;
static bool s_pendingClockoutShow = false;
static int8_t s_pendingClockoutWinner = -1;
static uint32_t s_pendingClockoutPayout = 0;

// Buffer clock-move UI while the reveal intermission is still playing (MP clients).
static bool s_bufferedClockMoved = false;
static uint8_t s_bufOldPos = 0;
static uint8_t s_bufNewPos = 0;
static bool s_bufClockwise = true;
static bool s_bufTied = false;

// Solo only: brief beat after reveal before AI direction moves the clock.
static bool s_aiDirectionPause = false;
static uint32_t s_aiDirectionPauseUntil = 0;
static constexpr uint16_t kAiDirectionPauseMs = 750;

// Deferred GameEnd overlay payload for the bankrupt lose transition.
static char s_pendingEndReason[16] = {};
static int8_t s_pendingEndWinner = -1;
static uint32_t s_pendingEndWallet = 0;
static char s_pendingEndWinnerName[12] = {};
static bool s_pendingLoseTransition = false;

static MultiplayerController s_mpController;
static bool s_isMultiplayer = false;
static uint8_t s_clientSlotMap[WiFiNetworkManager::kMaxClients];

enum class PendingLobbyWork : uint8_t { None, HostStart, ClientScan };
static PendingLobbyWork s_pendingLobbyWork = PendingLobbyWork::None;

static uint8_t localHumanIndex() {
  if (s_isMultiplayer) return s_mpController.localPlayerIndex();
  return GameController::kHumanIndex;
}

static ControllerPhase currentPhase() {
  if (s_isMultiplayer) return s_mpController.controllerPhase();
  return serialConsole.controller().phase();
}

static const GameState& currentGame() {
  if (s_isMultiplayer) return s_mpController.game();
  return serialConsole.game();
}

static void clearOverlayFromScreen() {
  if (!overlay.isActive()) {
    return;
  }
  const UiRect bounds = overlay.boundsRect();
  overlay.dismiss();
  clockScreen.restoreRegion(bounds.x, bounds.y, bounds.w, bounds.h);
}

static void refreshClockViewAfterOverlay() {
  if (uiGetMode() == UiScreenMode::ClockView) {
    clockScreen.drawRoundUpdate(currentGame(), currentPhase());
  }
}

static void dismissGameplayOverlay() {
  clearOverlayFromScreen();
  refreshClockViewAfterOverlay();
}

static bool s_refreshCoinColors = false;
static bool s_deferRoundStartCoinRefresh = false;

static void checkPendingOverlays();

static void redrawClockView() {
  const ClockRedrawScope scope = uiConsumeClockRedrawScope();
  if (scope == ClockRedrawScope::HandAndStatus) {
    clockScreen.drawHandSelection(currentGame(), currentPhase());
  } else if (scope == ClockRedrawScope::PostAnimation) {
    clockScreen.drawPostAnimationUpdate(currentGame(), currentPhase(),
                                        s_refreshCoinColors);
    s_refreshCoinColors = false;
  } else if (scope == ClockRedrawScope::Full) {
    clockScreen.requestFullRedraw();
    clockScreen.draw(currentGame(), currentPhase());
  } else {
    // RoundUpdate — partial clock refresh (no full background restore).
    clockScreen.draw(currentGame(), currentPhase());
  }
  if (overlay.isActive()) {
    overlay.draw();
  }
}

static void redrawMainMenu() {
  mainMenu.draw();
  // uiSetMode() always sets the clock-dirty flag. Consume it here so the
  // end-of-loop MainMenu handler does not blit the background a second time
  // at full brightness (visible tear/wipe right after the fade-up).
  (void)uiConsumeClockDirty();
}

static void goToMainMenuNow() {
  if (s_isMultiplayer) {
    s_mpController.stop();
    s_isMultiplayer = false;
  }
  s_pendingLobbyWork = PendingLobbyWork::None;
  overlay.dismiss();
  showdownReveal.cancel();
  s_bufferedClockMoved = false;
  s_aiDirectionPause = false;
  clockRenderer.clearDirectionPreview();
  s_pendingResultShow = false;
  s_pendingWinner = -1;
  s_pendingTied = false;
  s_pendingWinValue = 0;
  s_pendingClockoutShow = false;
  s_deferRoundStartCoinRefresh = false;
  s_refreshCoinColors = false;
  s_pendingLoseTransition = false;
  clockScreen.clearLog();
  clockScreen.requestFullRedraw();
  sprites().clearCardCache();
  uiSetMode(UiScreenMode::MainMenu);
  redrawMainMenu();
}

static void goToMainMenu() {
  if (sceneTransitionActive()) {
    return;
  }
  sceneTransitionBegin(goToMainMenuNow);
}

static void startShowdownReveal() {
  ShowdownRevealPlay plays[ShowdownReveal::kMaxSlots];
  uint8_t playCount = 0;
  const GameState& state = currentGame();
  const uint8_t localIdx = localHumanIndex();

  if (s_isMultiplayer) {
    playCount = ShowdownReveal::playsFromField(
        s_mpController.lastPlayField(), state, localIdx, plays,
        ShowdownReveal::kMaxSlots);
  } else {
    GameController& ctrl = serialConsole.controller();
    for (uint8_t i = 0; i < ctrl.roundLogCount() &&
                        playCount < ShowdownReveal::kMaxSlots;
         i++) {
      uint8_t playerIndex = 0;
      Card card;
      uint8_t cardCount = 0;
      if (!ctrl.roundLogPlay(i, playerIndex, card, cardCount) ||
          cardCount == 0) {
        continue;
      }
      ShowdownRevealPlay& play = plays[playCount++];
      play = {};
      play.playerIndex = playerIndex;
      play.card = card;
      play.cardCount = cardCount;
      if (playerIndex == localIdx) {
        strncpy(play.label, "You", sizeof(play.label) - 1);
      } else {
        strncpy(play.label, state.player(playerIndex).name(),
                sizeof(play.label) - 1);
      }
    }
  }

  if (playCount == 0) {
    return;
  }

  // Dim window: pin + load reveal faces, re-assert clock hand before paint.
  Card revealCards[ShowdownReveal::kMaxSlots];
  for (uint8_t i = 0; i < playCount; i++) {
    revealCards[i] = plays[i].card;
  }
  sprites().refreshCardCache(&state, localIdx);
  sprites().beginRevealCache(revealCards, playCount);

  const Card winCard =
      s_isMultiplayer ? s_mpController.lastWinningCard()
                      : serialConsole.controller().lastWinningCard();
  showdownReveal.begin(tft, plays, playCount, s_pendingWinner, s_pendingTied,
                       winCard, state.clock().position(), localIdx);
}

static void applyBufferedClockMoved() {
  if (!s_bufferedClockMoved) {
    return;
  }
  s_bufferedClockMoved = false;

  char logBuf[32];
  const char* dir = s_bufClockwise ? "clockwise" : "counter-cw";
  if (s_bufTied) {
    snprintf(logBuf, sizeof(logBuf), "TIE %s charged", s_pendingWinCard);
    clockScreen.addLogLine(logBuf);
    const uint8_t pos = s_bufOldPos > 0 ? s_bufOldPos
                                        : currentGame().clock().position();
    clockRenderer.startFullCircleAnimation(pos, s_bufClockwise);
  } else {
    if (s_pendingWinner == (int8_t)localHumanIndex()) {
      snprintf(logBuf, sizeof(logBuf), "You won with %s", s_pendingWinCard);
      clockScreen.addLogLine(logBuf);
    } else if (s_pendingWinner >= 0) {
      snprintf(logBuf, sizeof(logBuf), "P%d won with %s", s_pendingWinner + 1,
               s_pendingWinCard);
      clockScreen.addLogLine(logBuf);
    }
    snprintf(logBuf, sizeof(logBuf), "Clock moved %s", dir);
    clockScreen.addLogLine(logBuf);

    if (s_bufOldPos != s_bufNewPos) {
      uint8_t steps;
      if (s_bufClockwise) {
        steps = (uint8_t)((s_bufNewPos - s_bufOldPos + 13) % 13);
      } else {
        steps = (uint8_t)((s_bufOldPos - s_bufNewPos + 13) % 13);
      }
      if (steps == 0) steps = 13;
      clockRenderer.startHandAnimation(s_bufOldPos, s_bufNewPos, s_bufClockwise,
                                       steps);
    } else {
      const uint8_t pos = s_bufOldPos > 0 ? s_bufOldPos
                                          : currentGame().clock().position();
      clockRenderer.startFullCircleAnimation(pos, s_bufClockwise);
    }
  }
}

static void finishShowdownReveal() {
  showdownReveal.cancel();
  sprites().endRevealCache();

  // Restore the real playfield *now* so the clock-hand animation (and any
  // overlays) never paint over leftover reveal-stage pixels.
  clockScreen.requestFullRedraw();
  uiRequestClockRedraw(ClockRedrawScope::Full);
  redrawClockView();
  (void)uiConsumeClockDirty();

  // AI win (solo or MP host): brief beat on the restored board before the
  // hand moves. Human winners / ties continue immediately.
  const bool aiWon = !s_pendingTied && s_pendingWinner >= 0 &&
                     (s_isMultiplayer
                          ? (s_mpController.isHost() &&
                             !s_mpController.isHumanSlot(
                                 (uint8_t)s_pendingWinner))
                          : (s_pendingWinner !=
                             (int8_t)GameController::kHumanIndex));
  const bool awaitingReveal =
      currentPhase() == ControllerPhase::AwaitingReveal;

  if (aiWon && awaitingReveal) {
    s_aiDirectionPause = true;
    s_aiDirectionPauseUntil = millis() + kAiDirectionPauseMs;
    return;
  }

  if (s_isMultiplayer) {
    if (s_mpController.isHost()) {
      s_mpController.continueAfterReveal();
    }
  } else {
    serialConsole.controller().continueAfterReveal();
  }

  applyBufferedClockMoved();
  checkPendingOverlays();
}

static void startShowdownRevealAction() {
  startShowdownReveal();
  if (!showdownReveal.active()) {
    // No cards to animate — continue under the same dim without a 2nd fade.
    finishShowdownReveal();
  }
}

static void showPendingGameEndNow() {
  overlay.showGameEnd(s_pendingEndReason, s_pendingEndWinner,
                      s_pendingEndWallet, s_pendingEndWinnerName);
  uiRequestClockRedraw(ClockRedrawScope::Full);
  redrawClockView();
  (void)uiConsumeClockDirty();
}

static void tickAiDirectionPause() {
  if (!s_aiDirectionPause) {
    return;
  }
  if ((int32_t)(millis() - s_aiDirectionPauseUntil) < 0) {
    return;
  }
  s_aiDirectionPause = false;

  if (s_isMultiplayer) {
    if (s_mpController.isHost()) {
      s_mpController.continueAfterReveal();
    }
  } else {
    serialConsole.controller().continueAfterReveal();
  }

  applyBufferedClockMoved();
  checkPendingOverlays();
}

static void enterSettingsScreen() {
  uiSetMode(UiScreenMode::Settings);
  settingsScreen.draw();
}

static void enterStatsScreen() {
  uiSetMode(UiScreenMode::Stats);
  statsScreen.draw();
}

static uint8_t localPlayedRankFromRound() {
  if (s_isMultiplayer) {
    const char* field = s_mpController.lastPlayField();
    if (!field || !field[0]) {
      return 0;
    }
    // Play field: "qty;As|BK|1;Kh|BK" — one slot per player index.
    char buf[48];
    strncpy(buf, field, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    char* tok = buf;
    const uint8_t local = localHumanIndex();
    for (uint8_t i = 0; i < GameState::kMaxPlayers; i++) {
      char* next = strchr(tok, '|');
      if (next) {
        *next = '\0';
      }
      if (i == local && strcmp(tok, "BK") != 0) {
        char* semi = strchr(tok, ';');
        if (semi) {
          Card card;
          if (GameEngine::parseCard(semi + 1, card)) {
            return card.value();
          }
        }
      }
      if (!next) {
        break;
      }
      tok = next + 1;
    }
    return 0;
  }

  GameController& ctrl = serialConsole.controller();
  for (uint8_t i = 0; i < ctrl.roundLogCount(); i++) {
    uint8_t playerIndex = 0;
    Card card;
    uint8_t cardCount = 0;
    if (!ctrl.roundLogPlay(i, playerIndex, card, cardCount)) {
      continue;
    }
    if (playerIndex == GameController::kHumanIndex && cardCount > 0) {
      return card.value();
    }
  }
  return 0;
}

static void recordRoundStats(const GameEvent& event) {
  const uint8_t played = localPlayedRankFromRound();
  if (played >= 1 && played <= 13) {
    gameStats().recordRankPlayed(played);
  }

  // Lost-to: someone else won with a real card (not a tie / all-pass).
  if (!event.tied && event.winnerIndex >= 0 &&
      event.winnerIndex != (int8_t)localHumanIndex() &&
      event.winCardValue >= 1 && event.winCardValue <= 13 && played > 0) {
    gameStats().recordRankLostTo(event.winCardValue);
  }
  gameStats().save();
}

static void recordGameEndStats(const GameEvent& event) {
  const int8_t local = (int8_t)localHumanIndex();
  const bool won = (event.winnerIndex == local);

  if (s_isMultiplayer) {
    gameStats().recordMpResult(won);
    const GameState& state = currentGame();
    for (uint8_t i = 0; i < state.playerCount(); i++) {
      if ((int8_t)i == local) {
        continue;
      }
      if (!s_mpController.isHumanSlot(i)) {
        continue;
      }
      gameStats().recordOpponent(state.player(i).name(), won);
    }
    gameStats().save();
  } else {
    gameStats().recordSoloResult(won);
  }
}

static void onGameEvent(const GameEvent& event, void* context) {
  (void)context;
  char logBuf[32];

  switch (event.type) {
    case GameEventType::RoundStart:
      if (clockRenderer.isAnimating()) {
        s_deferRoundStartCoinRefresh = true;
      } else {
        s_refreshCoinColors = true;
        uiRequestClockRedraw(ClockRedrawScope::PostAnimation);
      }
      break;

    case GameEventType::RoundResult:
      if (s_isMultiplayer) {
        s_mpController.writeRoundPlaysToLog(clockScreen);
      } else {
        serialConsole.controller().writeRoundPlaysToLog(clockScreen,
                                                        localHumanIndex());
      }
      s_pendingWinner = event.winnerIndex;
      s_pendingTied = event.tied;
      s_pendingWinValue = event.winCardValue;
      // Rank only — TFT font 1 can't render UTF-8 suit glyphs cleanly.
      if (event.winCardValue == 1) {
        snprintf(s_pendingWinCard, sizeof(s_pendingWinCard), "A");
      } else if (event.winCardValue == 11) {
        snprintf(s_pendingWinCard, sizeof(s_pendingWinCard), "J");
      } else if (event.winCardValue == 12) {
        snprintf(s_pendingWinCard, sizeof(s_pendingWinCard), "Q");
      } else if (event.winCardValue == 13) {
        snprintf(s_pendingWinCard, sizeof(s_pendingWinCard), "K");
      } else if (event.winCardValue >= 2 && event.winCardValue <= 10) {
        snprintf(s_pendingWinCard, sizeof(s_pendingWinCard), "%u",
                 event.winCardValue);
      } else {
        s_pendingWinCard[0] = '\0';
      }
      recordRoundStats(event);
      if (sceneTransitionActive()) {
        startShowdownRevealAction();
      } else {
        sceneTransitionBegin(startShowdownRevealAction);
      }
      break;

    case GameEventType::ClockMoved: {
      if (showdownReveal.active()) {
        s_bufferedClockMoved = true;
        s_bufOldPos = event.oldClockPos;
        s_bufNewPos = event.newClockPos;
        s_bufClockwise = event.clockwise;
        s_bufTied = event.tied;
        break;
      }

      const char* dir = event.clockwise ? "clockwise" : "counter-cw";
      if (event.tied) {
        snprintf(logBuf, sizeof(logBuf), "TIE %s charged",
                 s_pendingWinCard);
        clockScreen.addLogLine(logBuf);
        const uint8_t pos = event.oldClockPos > 0
                                ? event.oldClockPos
                                : currentGame().clock().position();
        clockRenderer.startFullCircleAnimation(pos, event.clockwise);
      } else {
        if (s_pendingWinner == (int8_t)localHumanIndex()) {
          snprintf(logBuf, sizeof(logBuf), "You won with %s",
                   s_pendingWinCard);
          clockScreen.addLogLine(logBuf);
        } else if (s_pendingWinner >= 0) {
          snprintf(logBuf, sizeof(logBuf), "P%d won with %s",
                   s_pendingWinner + 1, s_pendingWinCard);
          clockScreen.addLogLine(logBuf);
        }
        snprintf(logBuf, sizeof(logBuf), "Clock moved %s", dir);
        clockScreen.addLogLine(logBuf);

        if (event.oldClockPos != event.newClockPos) {
          uint8_t steps;
          if (event.clockwise) {
            steps = (uint8_t)((event.newClockPos - event.oldClockPos + 13) % 13);
          } else {
            steps = (uint8_t)((event.oldClockPos - event.newClockPos + 13) % 13);
          }
          if (steps == 0) steps = 13;
          clockRenderer.startHandAnimation(event.oldClockPos,
                                           event.newClockPos,
                                           event.clockwise, steps);
        } else {
          // King (13 steps) — full lap ends at the same position
          const uint8_t pos = event.oldClockPos > 0
                                  ? event.oldClockPos
                                  : currentGame().clock().position();
          clockRenderer.startFullCircleAnimation(pos, event.clockwise);
        }
      }
      break;
    }

    case GameEventType::RoundSkipped:
      if (s_isMultiplayer) {
        s_mpController.writeRoundPlaysToLog(clockScreen);
      } else {
        serialConsole.controller().writeRoundPlaysToLog(clockScreen,
                                                        localHumanIndex());
      }
      clockScreen.addLogLine("Round skipped");
      uiRequestClockRedraw();
      break;

    case GameEventType::ClockoutWin:
      s_pendingClockoutShow = true;
      s_pendingClockoutWinner = event.winnerIndex;
      s_pendingClockoutPayout = event.amount;
      if (event.winnerIndex == (int8_t)localHumanIndex()) {
        snprintf(logBuf, sizeof(logBuf), "You clockout $%lu",
                 (unsigned long)event.amount);
      } else {
        snprintf(logBuf, sizeof(logBuf), "P%d clockout $%lu",
                 event.winnerIndex + 1, (unsigned long)event.amount);
      }
      clockScreen.addLogLine(logBuf);
      uiRequestClockRedraw();
      break;

    case GameEventType::GameEnd: {
      recordGameEndStats(event);
      const char* wName = (event.winnerIndex >= 0)
          ? currentGame().player((uint8_t)event.winnerIndex).name()
          : "";
      const uint32_t wallet =
          currentGame().player(localHumanIndex()).wallet();
      const bool localWon =
          event.winnerIndex == (int8_t)localHumanIndex();

      if (!localWon) {
        // Stash overlay data. Bankruptcy often fires inside finishShowdownReveal
        // while a scene fade is still active — queue the lose sequence so it
        // isn't skipped for the plain Game Over dialog.
        strncpy(s_pendingEndReason, event.reason,
                sizeof(s_pendingEndReason) - 1);
        s_pendingEndReason[sizeof(s_pendingEndReason) - 1] = '\0';
        s_pendingEndWinner = event.winnerIndex;
        s_pendingEndWallet = wallet;
        strncpy(s_pendingEndWinnerName, wName,
                sizeof(s_pendingEndWinnerName) - 1);
        s_pendingEndWinnerName[sizeof(s_pendingEndWinnerName) - 1] = '\0';
        if (!sceneTransitionActive()) {
          s_pendingLoseTransition = false;
          sceneTransitionBeginLose(showPendingGameEndNow);
        } else {
          s_pendingLoseTransition = true;
        }
      } else {
        overlay.showGameEnd(event.reason, event.winnerIndex, wallet, wName);
        uiRequestClockRedraw();
      }
      break;
    }

    default:
      break;
  }
}

static void startSoloGame() {
  s_isMultiplayer = false;
  overlay.dismiss();
  showdownReveal.cancel();
  s_bufferedClockMoved = false;
  s_aiDirectionPause = false;
  s_pendingResultShow = false;
  s_pendingClockoutShow = false;
  sprites().clearCardCache();
  clockScreen.clearLog();
  clockScreen.setLocalPlayerIndex(GameController::kHumanIndex);
  overlay.setLocalPlayerIndex(GameController::kHumanIndex);
  serialConsole.controller().events().setHandler(onGameEvent, nullptr);
  serialConsole.controller().startGame(0);
  clockScreen.handRenderer().clearSelection();
  clockScreen.requestFullRedraw();
  uiSetMode(UiScreenMode::ClockView);
  // Paint while backlight is dim so the fade-up reveals the playfield.
  redrawClockView();
  (void)uiConsumeClockDirty();
}

static void startMultiplayerHostGame() {
  s_isMultiplayer = true;
  overlay.dismiss();
  showdownReveal.cancel();
  s_bufferedClockMoved = false;
  s_aiDirectionPause = false;
  s_pendingResultShow = false;
  s_pendingClockoutShow = false;
  sprites().clearCardCache();
  clockScreen.clearLog();

  // Build player info from lobby
  char names[GameState::kMaxPlayers][Player::kMaxNameLen];
  uint8_t humanMask = 0;
  AIArchetype archetypes[GameState::kMaxPlayers] = {};
  for (uint8_t i = 0; i < LobbyScreen::kMaxSlots; i++) {
    const LobbyScreen::Slot& sl = lobbyScreen.slot(i);
    if (sl.occupied && !sl.isAI) {
      strncpy(names[i], sl.name, Player::kMaxNameLen - 1);
      names[i][Player::kMaxNameLen - 1] = '\0';
      humanMask |= (1 << i);
    } else if (sl.isAI) {
      snprintf(names[i], Player::kMaxNameLen, "P%d", i + 1);
      archetypes[i] = sl.archetype;
    } else {
      snprintf(names[i], Player::kMaxNameLen, "P%d", i + 1);
    }
  }

  s_mpController.setNetworkManager(&netManager);
  s_mpController.setAiDifficulty(lobbyScreen.lobbyDifficulty());
  s_mpController.events().setHandler(onGameEvent, nullptr);
  s_mpController.startHostGame(names, humanMask, s_clientSlotMap, 0,
                               archetypes);

  clockScreen.setLocalPlayerIndex(0);
  overlay.setLocalPlayerIndex(0);
  clockScreen.handRenderer().clearSelection();
  clockScreen.requestFullRedraw();
  uiSetMode(UiScreenMode::ClockView);
  redrawClockView();
  (void)uiConsumeClockDirty();
}

static void initMultiplayerClient() {
  s_isMultiplayer = true;
  showdownReveal.cancel();
  sprites().endRevealCache();
  s_bufferedClockMoved = false;
  s_aiDirectionPause = false;
  s_pendingResultShow = false;
  s_pendingClockoutShow = false;

  char names[GameState::kMaxPlayers][Player::kMaxNameLen];
  uint8_t humanMask = 0;
  AIArchetype archetypes[GameState::kMaxPlayers] = {};
  for (uint8_t i = 0; i < LobbyScreen::kMaxSlots; i++) {
    const LobbyScreen::Slot& sl = lobbyScreen.slot(i);
    if (sl.occupied && !sl.isAI) {
      strncpy(names[i], sl.name, Player::kMaxNameLen - 1);
      names[i][Player::kMaxNameLen - 1] = '\0';
      humanMask |= (1 << i);
    } else if (sl.isAI) {
      snprintf(names[i], Player::kMaxNameLen, "P%d", i + 1);
      archetypes[i] = sl.archetype;
    } else {
      snprintf(names[i], Player::kMaxNameLen, "P%d", i + 1);
    }
  }

  uint8_t localSlot = lobbyScreen.localSlot();
  s_mpController.setNetworkManager(&netManager);
  s_mpController.events().setHandler(onGameEvent, nullptr);
  s_mpController.startClientGame(localSlot, names, humanMask, archetypes);
}

static void startMultiplayerClientGame() {
  overlay.dismiss();
  sprites().clearCardCache();
  clockScreen.clearLog();

  uint8_t localSlot = s_mpController.localPlayerIndex();
  clockScreen.setLocalPlayerIndex(localSlot);
  overlay.setLocalPlayerIndex(localSlot);
  clockScreen.handRenderer().clearSelection();
  clockScreen.requestFullRedraw();
  uiSetMode(UiScreenMode::ClockView);
  redrawClockView();
  (void)uiConsumeClockDirty();
}

static void lobbyBroadcastState() {
  char buf[256];
  lobbyScreen.buildLobbyJson(buf, sizeof(buf));
  uint16_t len = (uint16_t)strlen(buf);
  netManager.broadcast(buf, len);
}

static void onNetMessage(uint8_t fromIndex, const char* json, uint16_t len,
                         void* ctx) {
  (void)ctx;
  (void)len;

  const char* tVal = strstr(json, "\"t\":\"");
  if (!tVal) return;
  tVal += 5;

  // Forward game messages to multiplayer controller when active
  if (s_isMultiplayer && s_mpController.isActive()) {
    bool isGameMsg = false;
    if (netManager.role() == NetRole::Host) {
      isGameMsg = (strncmp(tVal, "play\"", 5) == 0 ||
                   strncmp(tVal, "pass\"", 5) == 0 ||
                   strncmp(tVal, "dir\"", 4) == 0 ||
                   strncmp(tVal, "cout\"", 5) == 0 ||
                   strncmp(tVal, "hsync\"", 6) == 0);
    } else {
      isGameMsg = (strncmp(tVal, "gsync\"", 6) == 0 ||
                   strncmp(tVal, "dirreq\"", 7) == 0 ||
                   strncmp(tVal, "coutreq\"", 8) == 0 ||
                   strncmp(tVal, "rr\"", 3) == 0 ||
                   strncmp(tVal, "cmov\"", 5) == 0 ||
                   strncmp(tVal, "coutr\"", 6) == 0 ||
                   strncmp(tVal, "gend\"", 5) == 0);
    }
    if (isGameMsg) {
      const bool wasAnimating = clockRenderer.isAnimating();
      const bool wasRevealing = showdownReveal.active();
      s_mpController.handleNetMessage(fromIndex, json, len);

      // Do NOT blanket RoundUpdate here — that redraws the whole clock face
      // (drawClockBase) and causes MP-only tearing. Match solo: let game events
      // drive animation / PostAnimation, and only request light redraws.
      if (strncmp(tVal, "cmov\"", 5) == 0 || strncmp(tVal, "rr\"", 3) == 0) {
        // Hand anim / showdown reveal own the display.
      } else if (strncmp(tVal, "gsync\"", 6) == 0) {
        if (clockRenderer.isAnimating() || showdownReveal.active() ||
            s_aiDirectionPause) {
          // RoundStart already defers coin refresh until the hand finishes.
        } else if (wasAnimating || wasRevealing) {
          // Transition frame — prefer a clean full restore over RoundUpdate.
          clockScreen.requestFullRedraw();
          uiRequestClockRedraw(ClockRedrawScope::Full);
        } else {
          // Mid-round sync / new round while idle: hand + HUD is enough when
          // RoundStart already scheduled PostAnimation; otherwise refresh UI.
          uiRequestClockRedraw(ClockRedrawScope::HandAndStatus);
        }
      } else if (strncmp(tVal, "dirreq\"", 7) == 0 ||
                 strncmp(tVal, "coutreq\"", 8) == 0) {
        // Overlays via checkPendingOverlays — no clock-face redraw.
      } else if (strncmp(tVal, "play\"", 5) == 0 ||
                 strncmp(tVal, "pass\"", 5) == 0 ||
                 strncmp(tVal, "hsync\"", 6) == 0) {
        // Host received a remote play/sync-req while waiting — don't touch the clock.
        if (!showdownReveal.active() && !clockRenderer.isAnimating()) {
          uiRequestClockRedraw(ClockRedrawScope::HandAndStatus);
        }
      } else if (strncmp(tVal, "dir\"", 4) == 0 ||
                 strncmp(tVal, "cout\"", 5) == 0) {
        // Host applied direction/clockout — ClockMoved / events drive UI.
      } else {
        uiRequestClockRedraw(ClockRedrawScope::HandAndStatus);
      }

      checkPendingOverlays();
      return;
    }
  }

  if (netManager.role() == NetRole::Host) {
    if (strncmp(tVal, "join\"", 5) == 0) {
      char name[LobbyScreen::kNameLen] = "Player";
      char nBuf[LobbyScreen::kNameLen];
      const char* nKey = strstr(json, "\"n\":\"");
      if (nKey) {
        nKey += 5;
        uint8_t i = 0;
        while (*nKey && *nKey != '"' && i < sizeof(nBuf) - 1) {
          nBuf[i++] = *nKey++;
        }
        nBuf[i] = '\0';
        if (i > 0) strncpy(name, nBuf, sizeof(name) - 1);
      }
      uint8_t slot = lobbyScreen.assignSlot(name);
      if (slot != 0xFF) {
        s_clientSlotMap[fromIndex] = slot;
        char welcome[48];
        snprintf(welcome, sizeof(welcome), "{\"t\":\"welcome\",\"s\":%d}", slot);
        netManager.sendToClient(fromIndex, welcome, (uint16_t)strlen(welcome));
        lobbyBroadcastState();
        lobbyScreen.requestRedraw();
        CB_SERIAL_PRINT("[LOBBY] ");
        CB_SERIAL_PRINT(name);
        CB_SERIAL_PRINT(" joined slot ");
        CB_SERIAL_PRINTLN(slot);
      } else {
        const char* full = "{\"t\":\"kick\",\"r\":\"full\"}";
        netManager.sendToClient(fromIndex, full, (uint16_t)strlen(full));
      }
    } else if (strncmp(tVal, "ready\"", 6) == 0) {
      uint8_t slot = s_clientSlotMap[fromIndex];
      const char* vKey = strstr(json, "\"v\":");
      if (vKey) {
        bool ready = (*(vKey + 4) == '1');
        lobbyScreen.setSlotReady(slot, ready);
        lobbyBroadcastState();
        lobbyScreen.requestRedraw();
      }
    } else if (strncmp(tVal, "leave\"", 6) == 0) {
      uint8_t slot = s_clientSlotMap[fromIndex];
      lobbyScreen.removeSlot(slot);
      s_clientSlotMap[fromIndex] = 0xFF;
      lobbyBroadcastState();
      lobbyScreen.requestRedraw();
      CB_SERIAL_PRINT("[LOBBY] Client left slot ");
      CB_SERIAL_PRINTLN(slot);
    }
  }

  if (netManager.role() == NetRole::Client) {
    if (strncmp(tVal, "welcome\"", 8) == 0) {
      const char* sKey = strstr(json, "\"s\":");
      if (sKey) {
        uint8_t slot = (uint8_t)atoi(sKey + 4);
        lobbyScreen.setLocalSlot(slot);
        lobbyScreen.setPhase(LobbyPhase::ClientInLobby);
        CB_SERIAL_PRINT("[LOBBY] Assigned slot ");
        CB_SERIAL_PRINTLN(slot);
      }
    } else if (strncmp(tVal, "lobby\"", 6) == 0) {
      lobbyScreen.parseLobbyJson(json);
    } else if (strncmp(tVal, "start\"", 6) == 0) {
      CB_SERIAL_PRINTLN("[LOBBY] Host started the game!");
      initMultiplayerClient();
      sceneTransitionBegin(startMultiplayerClientGame);
    } else if (strncmp(tVal, "kick\"", 5) == 0) {
      netManager.stop();
      goToMainMenu();
    }
  }
}

static void onNetConnect(uint8_t index, void* ctx) {
  (void)ctx;
  if (netManager.role() == NetRole::Client) {
    char joinMsg[48];
    snprintf(joinMsg, sizeof(joinMsg), "{\"t\":\"join\",\"n\":\"%s\"}",
             userSettings.playerName());
    netManager.sendToHost(joinMsg, (uint16_t)strlen(joinMsg));
    CB_SERIAL_PRINTLN("[LOBBY] Sent join request");
  }
}

static void onNetDisconnect(uint8_t index, void* ctx) {
  (void)ctx;
  if (netManager.role() == NetRole::Host) {
    if (index < WiFiNetworkManager::kMaxClients) {
      uint8_t slot = s_clientSlotMap[index];
      if (slot < LobbyScreen::kMaxSlots) {
        lobbyScreen.removeSlot(slot);
        s_clientSlotMap[index] = 0xFF;
        lobbyBroadcastState();
        lobbyScreen.requestRedraw();
        CB_SERIAL_PRINT("[LOBBY] Client disconnected from slot ");
        CB_SERIAL_PRINTLN(slot);
      }
    }
  } else if (netManager.role() == NetRole::Client) {
    if (uiGetMode() == UiScreenMode::Lobby ||
        uiGetMode() == UiScreenMode::ClockView) {
      netManager.stop();
      goToMainMenu();
    }
  }
}

static void setupLobbyNetHandlers() {
  netManager.setMessageHandler(onNetMessage, nullptr);
  netManager.setConnectHandler(onNetConnect, nullptr);
  netManager.setDisconnectHandler(onNetDisconnect, nullptr);
}

static void runDeferredClientScan() {
  WiFiNetworkManager::HostInfo hosts[WiFiNetworkManager::kMaxScanResults];
  uint8_t count = netManager.scanForHosts(hosts,
                                          WiFiNetworkManager::kMaxScanResults);
  lobbyScreen.setScanResults(hosts, count);
  lobbyScreen.draw();
}

static void runDeferredHostStart() {
  netManager.startHost();
  lobbyScreen.startHost(netManager.ssid(), userSettings.playerName());
  lobbyScreen.draw();
}

static void pollDeferredLobbyWork() {
  if (s_pendingLobbyWork == PendingLobbyWork::None) return;
  if (sceneTransitionActive()) return;

  const PendingLobbyWork work = s_pendingLobbyWork;
  s_pendingLobbyWork = PendingLobbyWork::None;

  switch (work) {
    case PendingLobbyWork::ClientScan:
      runDeferredClientScan();
      break;
    case PendingLobbyWork::HostStart:
      runDeferredHostStart();
      break;
    default:
      break;
  }
}

static void enterHostLobby() {
  setupLobbyNetHandlers();
  for (uint8_t i = 0; i < WiFiNetworkManager::kMaxClients; i++) {
    s_clientSlotMap[i] = 0xFF;
  }
  lobbyScreen.setLobbyDifficulty(userSettings.aiDifficulty());
  lobbyScreen.startHost("Starting...", userSettings.playerName());
  uiSetMode(UiScreenMode::Lobby);
  lobbyScreen.draw();
  s_pendingLobbyWork = PendingLobbyWork::HostStart;
}

static void enterJoinLobby() {
  setupLobbyNetHandlers();
  lobbyScreen.startScan();
  uiSetMode(UiScreenMode::Lobby);
  lobbyScreen.draw();
  s_pendingLobbyWork = PendingLobbyWork::ClientScan;
}

static void handleLobbyAction(LobbyAction action) {
  switch (action) {
    case LobbyAction::Cancel:
      s_pendingLobbyWork = PendingLobbyWork::None;
      netManager.stop();
      goToMainMenu();
      break;

    case LobbyAction::StartGame: {
      if (!lobbyScreen.canStart()) break;
      const char* startMsg = "{\"t\":\"start\"}";
      netManager.broadcast(startMsg, (uint16_t)strlen(startMsg));
      CB_SERIAL_PRINTLN("[LOBBY] Starting multiplayer game!");
      sceneTransitionBegin(startMultiplayerHostGame);
      break;
    }

    case LobbyAction::ToggleReady: {
      uint8_t slot = lobbyScreen.localSlot();
      bool newReady = !lobbyScreen.slot(slot).ready;
      char msg[32];
      snprintf(msg, sizeof(msg), "{\"t\":\"ready\",\"v\":%d}", newReady ? 1 : 0);
      netManager.sendToHost(msg, (uint16_t)strlen(msg));
      break;
    }

    case LobbyAction::Leave: {
      s_pendingLobbyWork = PendingLobbyWork::None;
      const char* leaveMsg = "{\"t\":\"leave\"}";
      netManager.sendToHost(leaveMsg, (uint16_t)strlen(leaveMsg));
      netManager.stop();
      goToMainMenu();
      break;
    }

    case LobbyAction::Rescan:
      if (s_pendingLobbyWork != PendingLobbyWork::None) break;
      lobbyScreen.startScan();
      lobbyScreen.draw();
      s_pendingLobbyWork = PendingLobbyWork::ClientScan;
      break;

    case LobbyAction::SelectHost: {
      const char* ssid = lobbyScreen.selectedHostSSID();
      if (ssid[0] != '\0') {
        lobbyScreen.setPhase(LobbyPhase::ClientConnecting);
        lobbyScreen.draw();
        netManager.startClient(ssid);
      }
      break;
    }

    default:
      break;
  }
}

static void handleMenuTap(MenuButtonId hit) {
  CB_SERIAL_PRINT("Menu tap: ");
  CB_SERIAL_PRINTLN(mainMenu.buttonLabel(hit));

  if (sceneTransitionActive()) {
    return;
  }

  if (hit == MENU_SOLO) {
    sceneTransitionBegin(startSoloGame);
  } else if (hit == MENU_HOST) {
    sceneTransitionBegin(enterHostLobby);
  } else if (hit == MENU_JOIN) {
    sceneTransitionBegin(enterJoinLobby);
  } else if (hit == MENU_SETTINGS) {
    sceneTransitionBegin(enterSettingsScreen);
  }
}

static void checkPendingOverlays() {
  if (uiGetMode() != UiScreenMode::ClockView) {
    return;
  }
  if (showdownReveal.active()) {
    return;
  }
  if (clockRenderer.isAnimating()) {
    return;
  }
  if (overlay.isActive()) {
    return;
  }

  const ControllerPhase phase = currentPhase();

  if (s_pendingClockoutShow) {
    s_pendingClockoutShow = false;
    const char* wName = (s_pendingClockoutWinner >= 0)
        ? currentGame().player((uint8_t)s_pendingClockoutWinner).name()
        : "";
    overlay.showClockoutResult(s_pendingClockoutWinner,
                               s_pendingClockoutPayout, wName);
    // Overlay only — avoid RoundUpdate/drawClockBase tearing the face.
    uiRequestClockRedraw(ClockRedrawScope::HandAndStatus);
    return;
  }

  if (phase == ControllerPhase::AwaitingDirection) {
    clockRenderer.setDirectionPreview(s_pendingWinValue);
    overlay.showDirection();
    uiRequestClockRedraw(ClockRedrawScope::HandAndStatus);
    return;
  }

  if (phase == ControllerPhase::AwaitingClockout) {
    const GameState& state = currentGame();
    const uint8_t pos = state.clock().position();
    const uint8_t coins = state.clock().boundCoinsAt(pos);
    const uint32_t totalPayout = state.money().estimateClockoutPayout(
        state.players(), state.playerCount(), localHumanIndex(), coins,
        state.clock().chargeCount(), state.currentRound());
    overlay.showClockout(pos, coins, totalPayout);
    uiRequestClockRedraw(ClockRedrawScope::HandAndStatus);
  }
}

static void handleOverlayTap(int16_t x, int16_t y) {
  const OverlayResult result = overlay.hitTest(x, y);
  if (result == OverlayResult::None) {
    return;
  }

  switch (result) {
    case OverlayResult::PlayerCount2:
    case OverlayResult::PlayerCount3:
    case OverlayResult::PlayerCount4:
      sceneTransitionBegin(startSoloGame);
      break;

    case OverlayResult::DirectionCW:
      clockRenderer.clearDirectionPreview();
      dismissGameplayOverlay();
      if (s_isMultiplayer)
        s_mpController.submitDirection(true);
      else
        serialConsole.controller().submitDirection(true);
      break;

    case OverlayResult::DirectionCCW:
      clockRenderer.clearDirectionPreview();
      dismissGameplayOverlay();
      if (s_isMultiplayer)
        s_mpController.submitDirection(false);
      else
        serialConsole.controller().submitDirection(false);
      break;

    case OverlayResult::ClockoutYes:
      clearOverlayFromScreen();
      if (s_isMultiplayer)
        s_mpController.submitClockout(true);
      else
        serialConsole.controller().submitClockout(true);
      refreshClockViewAfterOverlay();
      break;

    case OverlayResult::ClockoutNo:
      clearOverlayFromScreen();
      if (s_isMultiplayer)
        s_mpController.submitClockout(false);
      else
        serialConsole.controller().submitClockout(false);
      refreshClockViewAfterOverlay();
      break;

    case OverlayResult::Dismiss:
      if (overlay.type() == OverlayType::GameEnd) {
        goToMainMenu();
      } else {
        dismissGameplayOverlay();
      }
      break;

    case OverlayResult::ResumeGame:
      dismissGameplayOverlay();
      break;

    case OverlayResult::QuitToMenu:
      goToMainMenu();
      break;

    default:
      break;
  }

  checkPendingOverlays();
}

static void handleClockViewTouch(bool down, const CYDTouchPoint& point) {
  if (showdownReveal.active() || s_aiDirectionPause) {
    return;
  }

  CYDTouchPoint tap;
  if (!touchInput.update(down, point, tap)) {
    return;
  }

  if (overlay.isActive()) {
    handleOverlayTap(tap.x, tap.y);
    return;
  }

  const GameState& state = currentGame();
  const Player& human = state.player(localHumanIndex());
  HandRenderer& hand = clockScreen.handRenderer();
  const ControllerPhase phase = currentPhase();

  if (hand.hitTestPlayButton(tap.x, tap.y)) {
    uint8_t denom = 0;
    uint8_t qty = 0;
    if (hand.getPlaySelection(human, denom, qty) &&
        phase == ControllerPhase::AwaitingPlay) {
      bool ok = false;
      if (s_isMultiplayer)
        ok = s_mpController.submitPlay(denom, qty);
      else
        ok = serialConsole.controller().submitPlay(denom, qty);
      if (ok) {
        hand.clearSelection();
        if (s_isMultiplayer) {
          char waitMsg[32];
          s_mpController.getWaitingMessage(waitMsg, sizeof(waitMsg));
          if (waitMsg[0]) clockScreen.addLogLine(waitMsg);
          // Hand/log only — clock is unchanged while waiting for other players.
          uiRequestClockRedraw(ClockRedrawScope::HandAndStatus);
        } else {
          uiRequestClockRedraw();
        }
        checkPendingOverlays();
      }
    }
    return;
  }

  uint8_t cardIndex = 0;
  if (hand.hitTestCard(tap.x, tap.y, human, cardIndex)) {
    if (hand.onCardTap(cardIndex, human)) {
      uiRequestClockRedraw(ClockRedrawScope::HandAndStatus);
    }
    return;
  }

}

void setup() {
#if CLOCKN_CARDS_SERIAL_CLI || CLOCKN_CARDS_SERIAL_VERBOSE
  Serial.begin(SERIAL_BAUD);
  delay(300);
#endif
  touch.begin();

  display.begin(1);
#if defined(TFT_BL)
  backlight().begin(TFT_BL, 0);
#else
  backlight().begin(BacklightController::kDefaultPin, 0);
#endif
  (void)sprites().begin();

  clockScreen.refreshLayout();

  userSettings.begin();
  gameStats().begin();
  settingsScreen.setPlayerName(userSettings.playerName());
  settingsScreen.setDifficulty(userSettings.aiDifficulty());
  serialConsole.controller().setAiDifficulty(userSettings.aiDifficulty());
  serialConsole.setNetworkManager(&netManager);

  uiSetMode(UiScreenMode::MainMenu);
  redrawMainMenu();
  sceneTransitionBeginBoot();
  serialConsole.begin();
}

void loop() {
  serialConsole.poll();
  netManager.poll();

  if (s_isMultiplayer && s_mpController.isActive()) {
    if (s_mpController.isHost()) {
      s_mpController.hostPollPendingSync();
    } else {
      s_mpController.clientPollHandSync();
    }
  }

  if (sceneTransitionTick()) {
    delay(16);
    return;
  }

  // Bankruptcy GameEnd often arrives during the showdown-close fade — start
  // the lose sequence only once that transition has fully returned to idle.
  if (s_pendingLoseTransition) {
    s_pendingLoseTransition = false;
    sceneTransitionBeginLose(showPendingGameEndNow);
    delay(16);
    return;
  }

  pollDeferredLobbyWork();

  if (uiGetMode() == UiScreenMode::ClockView && showdownReveal.active()) {
    if (!showdownReveal.tick()) {
      if (!sceneTransitionActive()) {
        sceneTransitionBegin(finishShowdownReveal);
      } else {
        finishShowdownReveal();
      }
    }
    delay(16);
    return;
  }

  if (uiGetMode() == UiScreenMode::ClockView) {
    tickAiDirectionPause();
  }

  if (uiGetMode() == UiScreenMode::ClockView && clockRenderer.isAnimating()) {
    if (!clockRenderer.tickAnimation(currentGame().clock())) {
      if (s_deferRoundStartCoinRefresh) {
        s_refreshCoinColors = true;
        s_deferRoundStartCoinRefresh = false;
      }
      uiRequestClockRedraw(ClockRedrawScope::PostAnimation);
      checkPendingOverlays();
    }
    delay(16);
    return;
  }

  if (uiGetMode() == UiScreenMode::ClockView && uiConsumeClockDirty()) {
    redrawClockView();
  }

  CYDTouchPoint point;
  const bool down = touch.read(point);

  if (uiGetMode() == UiScreenMode::ClockView) {
    handleClockViewTouch(down, point);
  } else if (uiGetMode() == UiScreenMode::MainMenu) {
    if (overlay.isActive()) {
      CYDTouchPoint tap;
      if (touchInput.update(down, point, tap)) {
        handleOverlayTap(tap.x, tap.y);
      }
    } else {
      mainMenu.updateTouch(down, point.x, point.y);
      CYDTouchPoint tap;
      if (touchInput.update(down, point, tap)) {
        MenuButtonId hit = MENU_BUTTON_COUNT;
        if (mainMenu.hitTest(tap.x, tap.y, hit)) {
          handleMenuTap(hit);
        } else if (mainMenu.hitTestStats(tap.x, tap.y)) {
          if (!sceneTransitionActive()) {
            sceneTransitionBegin(enterStatsScreen);
          }
        }
      }
    }
  } else if (uiGetMode() == UiScreenMode::Settings) {
    CYDTouchPoint tap;
    if (touchInput.update(down, point, tap)) {
      SettingsAction sAction = settingsScreen.onTap(tap.x, tap.y);
      if (sAction == SettingsAction::Back) {
        goToMainMenu();
      } else if (sAction == SettingsAction::NameChanged) {
        userSettings.setPlayerName(settingsScreen.editedName());
      } else if (sAction == SettingsAction::DifficultyChanged) {
        userSettings.setAiDifficulty(settingsScreen.editedDifficulty());
        serialConsole.controller().setAiDifficulty(settingsScreen.editedDifficulty());
      }
    }
  } else if (uiGetMode() == UiScreenMode::Stats) {
    CYDTouchPoint tap;
    if (touchInput.update(down, point, tap)) {
      if (statsScreen.onTap(tap.x, tap.y) == StatsAction::Back) {
        goToMainMenu();
      }
    }
  } else if (uiGetMode() == UiScreenMode::Lobby) {
    if (lobbyScreen.consumeRedraw()) {
      lobbyScreen.draw();
      if (netManager.role() == NetRole::Host) {
        lobbyBroadcastState();
      }
    }
    CYDTouchPoint tap;
    if (touchInput.update(down, point, tap)) {
      LobbyAction action = lobbyScreen.onTap(tap.x, tap.y);
      if (action != LobbyAction::None) {
        handleLobbyAction(action);
      }
    }
    if (lobbyScreen.phase() == LobbyPhase::ClientConnecting &&
        netManager.state() == NetState::Disconnected) {
      netManager.stop();
      goToMainMenu();
    }
  }

#if DEBUG_TOUCH
  if (down) {
    CB_SERIAL_PRINT("touch x=");
    CB_SERIAL_PRINT(point.x);
    CB_SERIAL_PRINT(" y=");
    CB_SERIAL_PRINTLN(point.y);
  }
#endif

  if (uiGetMode() == UiScreenMode::MainMenu && uiConsumeClockDirty()) {
    redrawMainMenu();
  }

  delay(10);
}
