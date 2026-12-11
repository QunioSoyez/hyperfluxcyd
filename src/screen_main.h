#pragma once
#include <cstdint>

#include "pattern.h"

// Main sequencer screen (geometry in lib/core/layout.h). The grid shows one page of 8 steps.
// "step" arguments are 0-15; drawing a step that isn't on the shown page does nothing.
// playStep -1 = no playhead (stopped). Only small partial redraws while playing.
void mainDrawAll(const Beat& b, int page, int playStep, bool playing);  // full screen
void mainDrawGrid(const Beat& b, int page, int playStep);  // all 32 cells; sets the shown page
void mainDrawCell(const Beat& b, int row, int step, bool playhead);
void mainDrawColumn(const Beat& b, int step, bool playhead);
void mainDrawRowLabel(const Beat& b, int row);  // dimmed when the row is muted
void mainDrawBpm(uint16_t bpm);
void mainDrawPlayButton(bool playing);
void mainDrawPages(int page);
