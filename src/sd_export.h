#pragma once
#include <cstddef>

#include "pattern.h"

// Writes the beat as HyperFlux/BEAT<slot+1>-<NNN>.mid on the microSD card (new number each time).
// The SD slot shares the touch chip's SPI bus (VSPI): touch is paused while this runs, then restored.
// The audio task doesn't use SPI, so the beat keeps playing. Never hangs on a missing, full or bad card.
enum class ExportResult { Ok, NoCard, TooMany, WriteFailed };

// nameOut gets the file name (e.g. "BEAT1-003.mid") when the result is Ok, else "".
ExportResult sdExport(const Beat& b, int slot, char* nameOut, size_t cap);
