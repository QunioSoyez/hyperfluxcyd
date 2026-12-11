#pragma once
#include "pattern.h"

// Starter grooves, in menu order: Hip-Hop, House, Trap, Rock.
constexpr int PRESET_COUNT = 4;
const char* presetName(int i);
Beat presetBeat(int i);  // i out of range -> emptyBeat()
