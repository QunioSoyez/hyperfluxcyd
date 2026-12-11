#include "presets.h"

namespace {

// Pattern strings: 16 chars, 'x' = step on, '.' = off. Step 0 first; groups of 4 = one beat.
constexpr uint16_t bits(const char* s) {
  uint16_t m = 0;
  for (int i = 0; i < STEPS && s[i]; ++i)
    if (s[i] == 'x') m |= uint16_t(1u << i);
  return m;
}

struct Preset {
  const char* name;
  const char* rows[ROWS];  // kick, snare, closed hat, clap
  uint16_t bpm;
  Swing swing;
};

constexpr Preset PRESETS[PRESET_COUNT] = {
    {"Hip-Hop", {"x..x....x.x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", "............x..."}, 90, Swing::Light},
    {"House",   {"x...x...x...x...", "................", "..x...x...x...x.", "....x.......x..."}, 124, Swing::Off},
    {"Trap",    {"x......x..x.....", "........x.......", "xxxxxxxxxxxxxxxx", "........x......."}, 140, Swing::Off},
    {"Rock",    {"x.......x.x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", "................"}, 110, Swing::Off},
};

}  // namespace

const char* presetName(int i) { return (i >= 0 && i < PRESET_COUNT) ? PRESETS[i].name : ""; }

Beat presetBeat(int i) {
  Beat b = emptyBeat();
  if (i < 0 || i >= PRESET_COUNT) return b;
  const Preset& p = PRESETS[i];
  for (int r = 0; r < ROWS; ++r) b.steps[r] = bits(p.rows[r]);
  b.bpm = p.bpm;
  b.swing = p.swing;
  return b;
}
