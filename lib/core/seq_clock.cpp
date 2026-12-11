#include "seq_clock.h"

namespace {
uint32_t swingRatio(Swing s) {  // odd step position within a pair, per mille
  switch (s) {
    case Swing::Light: return 550;
    case Swing::Heavy: return 620;
    default: return 500;
  }
}
}  // namespace

SeqClock::SeqClock(uint32_t sampleRate) : pairUnits_(sampleRate * 30) { setTempo(BPM_DEFAULT, Swing::Off); }

void SeqClock::setTempo(uint16_t bpm, Swing swing) {
  bpm_ = clampBpm(bpm);
  oddAt_ = uint32_t(uint64_t(pairUnits_) * swingRatio(swing) / 1000);
}

void SeqClock::start() {
  running_ = true;
  startPending_ = true;
}

void SeqClock::stop() {
  running_ = false;
  startPending_ = false;
  step_ = 0;
  acc_ = 0;
  oddDone_ = false;
}

bool SeqClock::running() const { return running_; }

int SeqClock::currentStep() const { return step_; }

int SeqClock::tick() {
  if (!running_) return -1;
  if (startPending_) {
    startPending_ = false;
    step_ = 0;
    acc_ = 0;
    oddDone_ = false;
    return 0;
  }
  acc_ += bpm_;
  if (!oddDone_ && acc_ >= oddAt_) {  // odd step of the pair (step_ is even here)
    oddDone_ = true;
    step_ = (step_ + 1) % STEPS;
    return step_;
  }
  if (acc_ >= pairUnits_) {  // next pair: even step
    acc_ -= pairUnits_;
    oddDone_ = false;
    step_ = (step_ + 1) % STEPS;
    return step_;
  }
  return -1;
}
