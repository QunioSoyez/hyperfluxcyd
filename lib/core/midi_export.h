#pragma once
#include <cstddef>
#include <cstdint>

#include "pattern.h"

// One-bar Standard MIDI File (format 0, PPQ 480, channel 10) of a beat, for Ableton, plus the
// SD file naming: HyperFlux/BEAT<slot>-<NNN>.mid, a new number per export.
constexpr uint16_t MIDI_PPQ = 480;
constexpr uint32_t MIDI_STEP_TICKS = 120;   // one 16th
constexpr uint32_t MIDI_BAR_TICKS = 1920;   // 16 steps
constexpr uint32_t MIDI_NOTE_TICKS = 60;    // drum hits are short
constexpr uint8_t MIDI_VELOCITY = 100;
constexpr uint8_t MIDI_NOTES[ROWS] = {36, 38, 42, 39};  // kick C1, snare D1, closed hat F#1, clap D#1 (GM drums)
constexpr size_t MIDI_MAX_BYTES = 768;      // all 64 steps on fits

// Tick a step starts on, with the same swing as SeqClock (odd steps at 50% / 55% / 62% of a step pair).
uint32_t midiStepTick(int step, Swing swing);

// Muted rows are left out; the sound choice doesn't change the note. Returns bytes written, 0 if cap is too small.
size_t buildMidi(const Beat& b, uint8_t* out, size_t cap);

void exportName(int slot, int number, char* out, size_t cap);  // slot 0-2 -> "BEAT<slot+1>-<NNN>.mid"
int parseExportNumber(const char* name, int slot);             // NNN of BEAT<slot+1>-NNN.mid (any case, path ignored), else -1
int nextExportNumber(int maxSeen);                             // < 1 -> 1, >= 999 -> -1 (no numbers left), else maxSeen + 1
