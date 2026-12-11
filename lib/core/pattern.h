#pragma once
#include <cstdint>

// One beat: 4 sounds (rows) x 16 steps, plus its mutes, sound choices, tempo and swing.
constexpr int ROWS = 4, STEPS = 16, PAGE_STEPS = 8, SOUND_ALTS = 2;
constexpr uint16_t BPM_MIN = 60, BPM_MAX = 180, BPM_DEFAULT = 120;

// Row order: 0 kick, 1 snare, 2 closed hat, 3 clap.
enum class Swing : uint8_t { Off, Light, Heavy };

struct Beat {
  uint16_t steps[ROWS];  // bit n = step n is on
  uint8_t mutedMask;     // bit r = row r is muted
  uint8_t sound[ROWS];   // 0..SOUND_ALTS-1: which sound the row plays
  uint16_t bpm;
  Swing swing;
};

Beat emptyBeat();  // no steps, no mutes, sound 0, 120 BPM, swing off

bool stepOn(const Beat& b, int row, int step);
void toggleStep(Beat& b, int row, int step);
bool isMuted(const Beat& b, int row);
void toggleMute(Beat& b, int row);
void clearSteps(Beat& b);     // steps only; keeps BPM, swing, mutes and sounds
bool isEmpty(const Beat& b);  // no steps set

uint16_t clampBpm(int bpm);     // to BPM_MIN..BPM_MAX
int stepFor(int page, int col);  // page 0/1, col 0-7 -> step 0-15
int pageOf(int step);            // step 0-15 -> page 0/1
