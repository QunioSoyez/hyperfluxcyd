#pragma once
#include <cstddef>
#include <cstdint>

#include "pattern.h"

// Everything saved in flash (Preferences namespace "hyperflux", key "save", one byte blob).
constexpr int SLOTS = 3;
constexpr uint8_t SAVE_VERSION = 1;
constexpr size_t BEAT_BYTES = 2 * ROWS + 1 + ROWS + 2 + 1;  // steps, mutes, sounds, bpm, swing
constexpr size_t SAVE_BYTES = 1 + SLOTS * BEAT_BYTES + 4;   // version, slots, settings

struct Settings {
  uint8_t currentSlot;  // 0..SLOTS-1
  uint8_t volume;       // 0-3
  bool led;
  bool flipped;
};

struct SaveData {
  Beat slots[SLOTS];
  Settings settings;
};

SaveData defaultSave();  // slot 1 = Hip-Hop, slots 2-3 empty, volume 2, LED on, not flipped

// Writes SAVE_BYTES (version byte first, little-endian fields). Returns 0 if cap is too small.
size_t packSave(const SaveData& d, uint8_t* out, size_t cap);

// False (out untouched) on wrong version or length. Otherwise loads and clamps every field:
// BPM to 60-180, bad swing -> Off, bad sound -> 0, slot >= 3 -> 0, volume > 3 -> 2.
bool unpackSave(const uint8_t* in, size_t len, SaveData& out);

// Saves are written delayMs after the LAST change, so rapid edits cause one flash write.
class SaveDebouncer {
 public:
  explicit SaveDebouncer(uint32_t delayMs = 3000);
  void markDirty(uint32_t nowMs);
  bool due(uint32_t nowMs);  // true once per burst of changes; millis() rollover safe

 private:
  uint32_t delayMs_;
  uint32_t lastMs_ = 0;
  bool dirty_ = false;
};
