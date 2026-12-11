#include "mixer.h"

constexpr uint16_t Mixer::GAINS[4];

void Mixer::trigger(int voice, const Sample& s) {
  if (voice < 0 || voice >= VOICES) return;
  Voice& v = voices_[voice];
  v.data = s.data;
  v.len = s.data ? s.len : 0;
  v.pos = 0;
}

void Mixer::setVolume(uint8_t level) { gain_ = GAINS[level > 3 ? 3 : level]; }

int16_t Mixer::next() {
  int32_t sum = 0;
  for (Voice& v : voices_) {
    if (v.pos < v.len) sum += int32_t(v.data[v.pos++]) * 256;
  }
  sum = (sum * int32_t(gain_)) >> 8;
  if (sum > 32767) return 32767;
  if (sum < -32768) return -32768;
  return int16_t(sum);
}
