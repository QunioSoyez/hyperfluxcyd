#include "save_codec.h"

#include "presets.h"

SaveData defaultSave() {
  SaveData d;
  d.slots[0] = presetBeat(0);
  for (int i = 1; i < SLOTS; ++i) d.slots[i] = emptyBeat();
  d.settings = Settings{0, 2, true, false};
  return d;
}

size_t packSave(const SaveData& d, uint8_t* out, size_t cap) {
  if (!out || cap < SAVE_BYTES) return 0;
  uint8_t* p = out;
  *p++ = SAVE_VERSION;
  for (const Beat& b : d.slots) {
    for (int r = 0; r < ROWS; ++r) {
      *p++ = uint8_t(b.steps[r]);
      *p++ = uint8_t(b.steps[r] >> 8);
    }
    *p++ = b.mutedMask;
    for (int r = 0; r < ROWS; ++r) *p++ = b.sound[r];
    *p++ = uint8_t(b.bpm);
    *p++ = uint8_t(b.bpm >> 8);
    *p++ = uint8_t(b.swing);
  }
  *p++ = d.settings.currentSlot;
  *p++ = d.settings.volume;
  *p++ = d.settings.led ? 1 : 0;
  *p++ = d.settings.flipped ? 1 : 0;
  return size_t(p - out);
}

bool unpackSave(const uint8_t* in, size_t len, SaveData& out) {
  if (!in || len != SAVE_BYTES || in[0] != SAVE_VERSION) return false;
  SaveData d;
  const uint8_t* p = in + 1;
  for (Beat& b : d.slots) {
    for (int r = 0; r < ROWS; ++r) {
      b.steps[r] = uint16_t(p[0] | (p[1] << 8));
      p += 2;
    }
    b.mutedMask = *p++ & ((1u << ROWS) - 1);
    for (int r = 0; r < ROWS; ++r) {
      const uint8_t s = *p++;
      b.sound[r] = s < SOUND_ALTS ? s : 0;
    }
    b.bpm = clampBpm(p[0] | (p[1] << 8));
    p += 2;
    const uint8_t sw = *p++;
    b.swing = sw <= uint8_t(Swing::Heavy) ? Swing(sw) : Swing::Off;
  }
  d.settings.currentSlot = p[0] < SLOTS ? p[0] : 0;
  d.settings.volume = p[1] <= 3 ? p[1] : 2;
  d.settings.led = p[2] != 0;
  d.settings.flipped = p[3] != 0;
  out = d;
  return true;
}

SaveDebouncer::SaveDebouncer(uint32_t delayMs) : delayMs_(delayMs) {}

void SaveDebouncer::markDirty(uint32_t nowMs) {
  dirty_ = true;
  lastMs_ = nowMs;
}

bool SaveDebouncer::due(uint32_t nowMs) {
  if (!dirty_ || nowMs - lastMs_ < delayMs_) return false;  // unsigned subtraction: wrap safe
  dirty_ = false;
  return true;
}
