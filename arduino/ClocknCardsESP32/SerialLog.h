#pragma once

#include <Arduino.h>

#include "config.h"

// Compile-time Serial gates. When off, arguments are discarded from the
// binary (including string literals) — this is the flash saver on ESP32.
// F() is used when verbose is on so literals live in flash cleanly.

#if CLOCKN_CARDS_SERIAL_VERBOSE
#define CB_SERIAL_PRINT(...) Serial.print(__VA_ARGS__)
#define CB_SERIAL_PRINTLN(...) Serial.println(__VA_ARGS__)
#define CB_SERIAL_PRINT_P(msg) Serial.print(F(msg))
#define CB_SERIAL_PRINTLN_P(msg) Serial.println(F(msg))
#else
#define CB_SERIAL_PRINT(...) ((void)0)
#define CB_SERIAL_PRINTLN(...) ((void)0)
#define CB_SERIAL_PRINT_P(msg) ((void)0)
#define CB_SERIAL_PRINTLN_P(msg) ((void)0)
#endif
