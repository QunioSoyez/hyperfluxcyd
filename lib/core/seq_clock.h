#pragma once
#include <cstdint>

#include "pattern.h"

// Sample-accurate 16-step sequencer clock with MPC-style swing.
// tick() is called once per output sample by the audio engine. Timing is exact integer math:
// acc += bpm every sample; one pair of 16th steps = sampleRate * 30 units. The even step starts
// the pair; the odd step starts at 50% / 55% / 62% of it (Off / Light / Heavy). No drift, and a
// tempo change never moves the position, so steps are never skipped or repeated.
class SeqClock {
 public:
  explicit SeqClock(uint32_t sampleRate);
  void setTempo(uint16_t bpm, Swing swing);  // never resets the position
  void start();                              // the next tick() returns step 0
  void stop();                               // back to step 0; tick() returns -1 until start()
  bool running() const;
  int tick();  // step index (0-15) on the sample a step starts, else -1
  int currentStep() const;

 private:
  uint32_t pairUnits_;
  uint32_t oddAt_ = 0;
  uint16_t bpm_ = BPM_DEFAULT;
  uint32_t acc_ = 0;
  int step_ = 0;
  bool running_ = false;
  bool startPending_ = false;
  bool oddDone_ = false;
};
