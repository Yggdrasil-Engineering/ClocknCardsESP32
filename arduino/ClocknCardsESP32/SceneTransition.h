#pragma once

#include <stdint.h>

typedef void (*SceneTransitionAction)();

// Standard dim → action → brighten (menus, showdown, game start).
void sceneTransitionBegin(SceneTransitionAction action);

// Bankrupt lose: flicker → fade to black → action → brighten.
void sceneTransitionBeginLose(SceneTransitionAction action);

// Power-on CRT warm-up: rising flicker → settle to full brightness.
void sceneTransitionBeginBoot();

bool sceneTransitionActive();
bool sceneTransitionTick();
