#pragma once

#include <stddef.h>
#include <stdint.h>

class TFT_eSPI;
class Card;
class GameState;

enum class SceneSprite : uint8_t {
  Background,
  ClockFace,
  ClockHand,
  Count
};

class SpriteAssets {
 public:
  static constexpr int16_t kCardW = 40;
  static constexpr int16_t kCardH = 56;
  static constexpr uint8_t kCardCount = 52;

  bool begin();
  void end();

  bool sdReady() const { return _sdReady; }
  bool hasCardSprites() const { return _loadedCount > 0; }
  uint8_t loadedCardCount() const { return _loadedCount; }
  size_t cachedBytes() const { return _cachedBytes; }
  size_t sceneCachedBytes() const { return _sceneCachedBytes; }

  // Call each frame (or before hand draw) so eviction knows live vs discard cards.
  void refreshCardCache(const GameState* state, uint8_t localPlayerIndex);

  // Drop all cached card faces (e.g. between games). Scene art and SD stay mounted.
  void clearCardCache();

  // Dim-window helpers: pin/load reveal faces, then release them after showdown.
  // Also re-asserts clock-hand scene art so it survives heap pressure.
  void beginRevealCache(const Card* cards, uint8_t count);
  void endRevealCache();

  bool hasBackgroundAsset() const { return _backgroundReady; }
  bool drawBackground(TFT_eSPI& tft, int16_t screenW, int16_t screenH);
  bool restoreBackground(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w,
                         int16_t h);
  bool restoreBackgroundCircle(TFT_eSPI& tft, int16_t cx, int16_t cy,
                               int16_t radius);

  const uint16_t* cardPixels(const Card& card, int16_t& w, int16_t& h);

  bool hasSceneSprite(SceneSprite id) const;
  bool sceneUsesChromaKey(SceneSprite id) const;
  const uint16_t* scenePixels(SceneSprite id, int16_t& w, int16_t& h);

  static uint8_t cardIndex(const Card& card);
  static Card cardFromIndex(uint8_t index);
  static void cardFilename(const Card& card, char* buf, size_t len);
  static void sceneFilename(SceneSprite id, char* buf, size_t len);

 private:
  struct Entry {
    uint16_t* pixels = nullptr;
    int16_t w = 0;
    int16_t h = 0;
  };

  struct SceneEntry {
    uint16_t* pixels = nullptr;
    int16_t w = 0;
    int16_t h = 0;
    bool chromaKey = false;
    bool attempted = false;
  };

  struct CardPresence {
    bool live = false;
    bool inHumanHand = false;
    bool inDeck = false;
    bool inReveal = false;
  };

  bool loadCardFace(uint8_t index, const Card& card);
  bool loadSceneSprite(SceneSprite id);
  bool ensureSceneLoaded(SceneSprite id);
  bool tryCacheBackground(const char* path, int16_t displayW, int16_t displayH);
  void freeBackground();
  void freeEntry(Entry& entry);
  void freeSceneEntry(SceneEntry& entry);
  void evictCard(uint8_t index);
  size_t entryBytes(const Entry& entry) const;
  void buildCardPresence(const GameState* state, uint8_t localPlayerIndex,
                         CardPresence out[kCardCount]) const;
  bool isConservativeDeck(const GameState* state) const;
  int16_t findEvictionCandidate(const CardPresence* presence,
                                int8_t minPriority) const;
  int8_t evictionPriority(const CardPresence& presence) const;
  int16_t pickEvictionVictim(const CardPresence* presence,
                             uint8_t forIndex) const;
  bool ensureCardCacheRoom(const CardPresence* presence, uint8_t forIndex);
  // Evict discard / low-priority faces until free heap meets needBytes.
  bool ensureHeapRoom(const CardPresence* presence, uint8_t forIndex,
                      size_t needBytes);
  bool tryLoadCard(uint8_t index, const Card& card, bool handPriority);
  void preloadHandCards(const GameState* state, uint8_t localPlayerIndex);
  void logCardLoad(const Card& card);
  void clearRevealPins();

  bool _sdReady = false;
  uint8_t _loadedCount = 0;
  size_t _cachedBytes = 0;
  size_t _sceneCachedBytes = 0;
  const GameState* _cacheState = nullptr;
  uint8_t _localPlayerIndex = 0;
  bool _revealActive = false;
  bool _revealPinned[kCardCount] = {};
  bool _backgroundReady = false;
  bool _backgroundLogged = false;
  bool _backgroundCached = false;
  int16_t _backgroundDstX = 0;
  int16_t _backgroundDstY = 0;
  int16_t _backgroundImgW = 0;
  int16_t _backgroundImgH = 0;
  int16_t _backgroundDisplayW = 0;
  int16_t _backgroundDisplayH = 0;
  uint8_t _backgroundScale = 1;
  uint16_t* _backgroundPixels = nullptr;
  Entry _cards[kCardCount];
  SceneEntry _scenes[(uint8_t)SceneSprite::Count];
};

SpriteAssets& sprites();
