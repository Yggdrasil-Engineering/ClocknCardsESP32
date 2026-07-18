#pragma once

#define CLOCKN_CARDS_VERSION "1.0.7"

// Chroma-key transparency for layered scene sprites (#FF00FF → RGB565).
#define SPRITE_CHROMA_KEY_RGB565 0xF81F
// 8-bit indexed BMP: palette index 51 is transparent (cards + scene layers).
#define SPRITE_CHROMA_PALETTE_INDEX 51

// CYD microSD (VSPI) — pin map from ESP32-Cheap-Yellow-Display/PINS.md
#define CYD_SD_CS 5

// Stop loading card sprites when cache or heap limits are hit (~52 faces ≈ 230 KB full deck).
#define SPRITE_MAX_CACHE_BYTES 98304
#define SPRITE_MAX_CACHED_CARDS 15
#define SPRITE_SCENE_MAX_BYTES 98304
#define SPRITE_BACKGROUND_MAX_BYTES 153600
#define BACKGROUND_CACHE_SCALE 2
#define CLOCK_FACE_CACHE_MAX_BYTES 73728
#define SPRITE_MIN_FREE_HEAP 65536
#define SPRITE_MIN_FREE_HEAP_HAND 24576

#define HIGHLIGHT_RAMP_MS 140

#define BACKLIGHT_DIM_LEVEL 24
#define SCENE_FADE_MS 150

// Bankrupt lose: ~1s flicker + fade to black + brief hold + brighten (~3.4s).
#define LOSE_FLICKER_MS 1000
#define LOSE_DIM_MS 1400
#define LOSE_HOLD_MS 500
#define LOSE_BRIGHTEN_MS 450

// Boot CRT warm-up: ~0.7s rising flicker + settle to full (~1.2s).
#define BOOT_FLICKER_MS 700
#define BOOT_BRIGHTEN_MS 500

#define PANEL_W 240
#define PANEL_H 320

#define SCREEN_W 320
#define SCREEN_H 240

#define SERIAL_BAUD 115200

// Serial debug (off for production flash budget).
// CLI = USB command sandboxes; VERBOSE = game/net/sprite chatter.
// Enabling either also calls Serial.begin() at boot.
#ifndef CLOCKN_CARDS_SERIAL_CLI
#define CLOCKN_CARDS_SERIAL_CLI 0
#endif
#ifndef CLOCKN_CARDS_SERIAL_VERBOSE
#define CLOCKN_CARDS_SERIAL_VERBOSE 0
#endif

#define DEBUG_TOUCH 0
