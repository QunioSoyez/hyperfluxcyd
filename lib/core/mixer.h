#pragma once
#include <cstdint>

// A drum sound: signed 8-bit samples at the engine's sample rate.
struct Sample {
  const int8_t* data;
  uint32_t len;
};

// Mixes 4 voices (one per row) into signed 16-bit output.
// trigger() restarts a voice from its first sample; a voice goes silent when its sample ends.
// Each voice is scaled to 16 bits (x256), summed in 32 bits, multiplied by the volume gain /256
// and clipped. Volume levels 0-3 = Mute / 1 / 2 / 3.
class Mixer {
 public:
  static constexpr int VOICES = 4;
  static constexpr uint16_t GAINS[4] = {0, 96, 160, 256};  // retuned after the speaker test

  void trigger(int voice, const Sample& s);
  void setVolume(uint8_t level);  // > 3 -> 3
  int16_t next();

 private:
  struct Voice {
    const int8_t* data = nullptr;
    uint32_t len = 0, pos = 0;
  };
  Voice voices_[VOICES];
  uint16_t gain_ = GAINS[2];
};
