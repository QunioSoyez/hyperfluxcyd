#include "pattern.h"

Beat emptyBeat() {
  Beat b{};
  b.bpm = BPM_DEFAULT;
  b.swing = Swing::Off;
  return b;
}

bool stepOn(const Beat& b, int row, int step) { return (b.steps[row] >> step) & 1u; }

void toggleStep(Beat& b, int row, int step) { b.steps[row] ^= uint16_t(1u << step); }

bool isMuted(const Beat& b, int row) { return (b.mutedMask >> row) & 1u; }

void toggleMute(Beat& b, int row) { b.mutedMask ^= uint8_t(1u << row); }

void clearSteps(Beat& b) {
  for (int r = 0; r < ROWS; ++r) b.steps[r] = 0;
}

bool isEmpty(const Beat& b) {
  for (int r = 0; r < ROWS; ++r)
    if (b.steps[r]) return false;
  return true;
}

uint16_t clampBpm(int bpm) {
  if (bpm < BPM_MIN) return BPM_MIN;
  if (bpm > BPM_MAX) return BPM_MAX;
  return uint16_t(bpm);
}

int stepFor(int page, int col) { return page * PAGE_STEPS + col; }

int pageOf(int step) { return step / PAGE_STEPS; }
