#pragma once
#include <cstdint>

// Row colors (0 kick coral, 1 snare teal, 2 closed hat amber, 3 clap pink), for the grid and LED.
uint32_t rowColorRgb(int row);  // 0xRRGGBB
uint16_t rowColor565(int row);  // TFT RGB565

// LED color for the rows that just played: none -> 0 (off), one -> its color, several -> per-channel
// average. Only the low 4 bits of rowsMask count.
uint32_t ledColorFor(uint8_t rowsMask);
