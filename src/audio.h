#pragma once
#include <cstdint>

#include "pattern.h"

// Audio engine: a FreeRTOS task on core 0 that owns the sequencer clock and the mixer and streams
// to the speaker (built-in DAC on GPIO 26) through I2S DMA. Tempo is counted in samples, so screen
// drawing on core 1 can never make it drift. All functions are called from the Arduino loop.
void audioBegin();
void audioSetBeat(const Beat& b);  // pattern/mutes/sounds/tempo/swing; never moves the playhead
void audioPlay(bool on);           // on: restart at step 0; off: stop and back to step 0
bool audioPlaying();
int audioCurrentStep();            // last step that started (0-15)
uint8_t audioTakeHits();           // row bits that played since the last call (for the LED)
void audioSetVolume(uint8_t level);  // 0-3
void audioPreview(int row, uint8_t sound);  // play one sound now (sound swap / pad mode)
