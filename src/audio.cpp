#include "audio.h"

#include <Arduino.h>
#include <driver/i2s.h>

#include "assets/drums.h"
#include "board.h"
#include "mixer.h"
#include "seq_clock.h"

namespace {

constexpr i2s_port_t PORT = I2S_NUM_0;  // only I2S0 can drive the built-in DAC
constexpr int FRAMES = 256;             // samples per buffer (~11.6 ms at 22050 Hz)

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

// Shared with the loop (written under mux, read under mux by the audio task once per buffer).
Beat sharedBeat;
uint8_t sharedVolume = 2;
bool wantPlaying = false;
bool playChanged = false;
int previewRow = -1;
uint8_t previewSound = 0;
volatile int publishedStep = 0;
volatile bool publishedPlaying = false;
uint8_t pendingHits = 0;

// Owned by the audio task.
SeqClock seqClock(SAMPLE_RATE);
Mixer mixer;
uint16_t out[FRAMES * 2];  // stereo frames: the DAC reads one slot per channel

void audioTask(void*) {
  Beat beat = emptyBeat();
  for (;;) {
    bool doPlay = false, doStop = false;
    int pRow = -1;
    uint8_t pSound = 0, vol;
    portENTER_CRITICAL(&mux);
    beat = sharedBeat;
    vol = sharedVolume;
    if (playChanged) {
      playChanged = false;
      (wantPlaying ? doPlay : doStop) = true;
    }
    pRow = previewRow;
    pSound = previewSound;
    previewRow = -1;
    portEXIT_CRITICAL(&mux);

    seqClock.setTempo(beat.bpm, beat.swing);
    mixer.setVolume(vol);
    if (doPlay) seqClock.start();
    if (doStop) seqClock.stop();
    if (pRow >= 0 && pRow < ROWS && pSound < SOUND_ALTS) mixer.trigger(pRow, DRUMS[pRow][pSound]);

    uint8_t hits = 0;
    for (int i = 0; i < FRAMES; ++i) {
      const int step = seqClock.tick();
      if (step >= 0) {
        publishedStep = step;
        for (int r = 0; r < ROWS; ++r) {
          if (stepOn(beat, r, step) && !isMuted(beat, r)) {
            mixer.trigger(r, DRUMS[r][beat.sound[r] < SOUND_ALTS ? beat.sound[r] : 0]);
            hits |= 1u << r;
          }
        }
      }
      // Built-in DAC takes the high byte of each 16-bit slot as unsigned: offset by 32768.
      const uint16_t v = uint16_t(int32_t(mixer.next()) + 32768);
      out[2 * i] = v;
      out[2 * i + 1] = v;
    }
    publishedPlaying = seqClock.running();
    if (hits) {
      portENTER_CRITICAL(&mux);
      pendingHits |= hits;
      portEXIT_CRITICAL(&mux);
    }
    size_t written = 0;
    i2s_write(PORT, out, sizeof(out), &written, portMAX_DELAY);  // blocks until DMA has room
  }
}

}  // namespace

void audioBegin() {
  // ESP32-32E board: GPIO 4 enables the speaker amp (LOW = on). Leave it on; the DAC idles at
  // mid-scale (silence) when stopped.
  pinMode(PIN_AMP_EN, OUTPUT);
  digitalWrite(PIN_AMP_EN, LOW);
  sharedBeat = emptyBeat();
  i2s_config_t cfg = {};
  cfg.mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_DAC_BUILT_IN);
  cfg.sample_rate = SAMPLE_RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_MSB;
  cfg.intr_alloc_flags = 0;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = FRAMES;
  cfg.use_apll = false;
  cfg.tx_desc_auto_clear = true;  // silence instead of a repeating buffer if we ever fall behind
  if (i2s_driver_install(PORT, &cfg, 0, nullptr) != ESP_OK) {
    Serial.println("audio: i2s_driver_install failed");
    return;
  }
  // NOT i2s_set_pin(PORT, nullptr): that enables BOTH DAC channels, and DAC 1 is GPIO 25 = touch CLK.
  // LEFT_EN = DAC channel 2 = GPIO 26 (speaker) only.
  i2s_set_dac_mode(I2S_DAC_CHANNEL_LEFT_EN);
  i2s_zero_dma_buffer(PORT);
  // Core 0, above the Arduino loop (priority 1 on core 1) so drawing can't starve it.
  xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 5, nullptr, 0);
}

void audioSetBeat(const Beat& b) {
  portENTER_CRITICAL(&mux);
  sharedBeat = b;
  portEXIT_CRITICAL(&mux);
}

void audioPlay(bool on) {
  portENTER_CRITICAL(&mux);
  wantPlaying = on;
  playChanged = true;
  portEXIT_CRITICAL(&mux);
  if (!on) publishedStep = 0;
}

bool audioPlaying() { return publishedPlaying; }

int audioCurrentStep() { return publishedStep; }

uint8_t audioTakeHits() {
  portENTER_CRITICAL(&mux);
  const uint8_t h = pendingHits;
  pendingHits = 0;
  portEXIT_CRITICAL(&mux);
  return h;
}

void audioSetVolume(uint8_t level) {
  portENTER_CRITICAL(&mux);
  sharedVolume = level > 3 ? 3 : level;
  portEXIT_CRITICAL(&mux);
}

void audioPreview(int row, uint8_t sound) {
  portENTER_CRITICAL(&mux);
  previewRow = row;
  previewSound = sound;
  portEXIT_CRITICAL(&mux);
}
