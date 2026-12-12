#include "midi_export.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace {

uint32_t swingRatio(Swing s) {  // must match SeqClock
  switch (s) {
    case Swing::Light: return 550;
    case Swing::Heavy: return 620;
    default: return 500;
  }
}

// Appends bytes while there's room; ok turns false (and stays false) once anything doesn't fit.
struct Writer {
  uint8_t* out;
  size_t cap;
  size_t n = 0;
  bool ok = true;
  void byte(uint8_t b) {
    if (n < cap) out[n++] = b;
    else ok = false;
  }
  void bytes(const uint8_t* b, size_t len) {
    for (size_t i = 0; i < len; ++i) byte(b[i]);
  }
  void be32(uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) byte(uint8_t(v >> s));
  }
  void vlq(uint32_t v) {  // MIDI variable-length number
    uint8_t tmp[5];
    int k = 0;
    tmp[k++] = v & 0x7F;
    while (v >>= 7) tmp[k++] = uint8_t(0x80 | (v & 0x7F));
    while (k) byte(tmp[--k]);
  }
};

}  // namespace

uint32_t midiStepTick(int step, Swing swing) {
  const uint32_t pair = 2 * MIDI_STEP_TICKS;
  const uint32_t base = uint32_t(step / 2) * pair;
  if (step % 2 == 0) return base;
  return base + (pair * swingRatio(swing) + 500) / 1000;
}

size_t buildMidi(const Beat& b, uint8_t* out, size_t cap) {
  Writer w{out, cap};
  const uint8_t head[] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, uint8_t(MIDI_PPQ >> 8), uint8_t(MIDI_PPQ & 0xFF)};
  w.bytes(head, sizeof(head));
  const uint8_t trk[] = {'M', 'T', 'r', 'k'};
  w.bytes(trk, sizeof(trk));
  const size_t lenAt = w.n;
  w.be32(0);  // track length, filled in below

  const uint32_t usPerBeat = (60000000u + b.bpm / 2) / b.bpm;
  const uint8_t tempo[] = {0x00, 0xFF, 0x51, 0x03, uint8_t(usPerBeat >> 16), uint8_t(usPerBeat >> 8), uint8_t(usPerBeat)};
  w.bytes(tempo, sizeof(tempo));
  const uint8_t sig[] = {0x00, 0xFF, 0x58, 0x04, 4, 2, 0x18, 8};  // 4/4
  w.bytes(sig, sizeof(sig));

  // Per step: note-ons, then their note-offs MIDI_NOTE_TICKS later. Steps are at least 91 ticks apart,
  // so every event comes after the one before it.
  uint32_t last = 0;
  for (int step = 0; step < STEPS; ++step) {
    uint8_t rows = 0;
    for (int r = 0; r < ROWS; ++r)
      if (stepOn(b, r, step) && !isMuted(b, r)) rows |= uint8_t(1u << r);
    if (!rows) continue;
    const uint32_t on = midiStepTick(step, b.swing);
    for (int pass = 0; pass < 2; ++pass) {
      const uint32_t t = pass == 0 ? on : on + MIDI_NOTE_TICKS;
      for (int r = 0; r < ROWS; ++r) {
        if (!(rows & (1u << r))) continue;
        w.vlq(t - last);
        last = t;
        w.byte(pass == 0 ? 0x99 : 0x89);
        w.byte(MIDI_NOTES[r]);
        w.byte(pass == 0 ? MIDI_VELOCITY : 0);
      }
    }
  }
  w.vlq(MIDI_BAR_TICKS - last);  // end of track at one bar, so the clip loops cleanly
  const uint8_t eot[] = {0xFF, 0x2F, 0x00};
  w.bytes(eot, sizeof(eot));

  if (!w.ok) return 0;
  const uint32_t len = uint32_t(w.n - lenAt - 4);
  for (int i = 0; i < 4; ++i) out[lenAt + i] = uint8_t(len >> (24 - 8 * i));
  return w.n;
}

void exportName(int slot, int number, char* out, size_t cap) {
  snprintf(out, cap, "BEAT%d-%03d.mid", slot + 1, number);
}

int parseExportNumber(const char* name, int slot) {
  const char* slash = strrchr(name, '/');
  const char* s = slash ? slash + 1 : name;
  if (strlen(s) != 13) return -1;  // BEAT1-001.mid
  char want[8];
  snprintf(want, sizeof(want), "beat%d-", slot + 1);
  for (int i = 0; i < 6; ++i)
    if (tolower((unsigned char)s[i]) != want[i]) return -1;
  int n = 0;
  for (int i = 6; i < 9; ++i) {
    if (!isdigit((unsigned char)s[i])) return -1;
    n = n * 10 + (s[i] - '0');
  }
  const char* ext = ".mid";
  for (int i = 0; i < 4; ++i)
    if (tolower((unsigned char)s[9 + i]) != ext[i]) return -1;
  return n;
}

int nextExportNumber(int maxSeen) {
  if (maxSeen >= 999) return -1;
  if (maxSeen < 1) return 1;
  return maxSeen + 1;
}
