#include "sd_export.h"

#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include <SPI.h>

#include "board.h"
#include "midi_export.h"
#include "touch.h"

namespace {

const char* const EXPORT_DIR = "/HyperFlux";
SPIClass sdSpi(VSPI);  // same bus as touch, other pins: only begun during an export

const char* resultName(ExportResult r) {
  switch (r) {
    case ExportResult::Ok: return "Ok";
    case ExportResult::NoCard: return "NoCard";
    case ExportResult::TooMany: return "TooMany";
    default: return "WriteFailed";
  }
}

// Card is mounted. Finds the next free number for the slot and writes the file.
ExportResult writeExport(const Beat& b, int slot, char* nameOut, size_t cap) {
  if (!SD.exists(EXPORT_DIR) && !SD.mkdir(EXPORT_DIR)) return ExportResult::WriteFailed;
  File dir = SD.open(EXPORT_DIR);
  if (!dir || !dir.isDirectory()) {  // missing, or a file named HyperFlux is in the way
    if (dir) dir.close();
    return ExportResult::WriteFailed;
  }
  int maxSeen = -1;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    if (!f.isDirectory()) {
      const int n = parseExportNumber(f.name(), slot);
      if (n > maxSeen) maxSeen = n;
    }
    f.close();
  }
  dir.close();

  const int number = nextExportNumber(maxSeen);
  if (number < 0) return ExportResult::TooMany;

  static uint8_t buf[MIDI_MAX_BYTES];  // static: keep it off the loop task's stack
  const size_t len = buildMidi(b, buf, sizeof(buf));
  if (!len) return ExportResult::WriteFailed;

  char name[24];
  exportName(slot, number, name, sizeof(name));
  char path[48];
  snprintf(path, sizeof(path), "%s/%s", EXPORT_DIR, name);
  File f = SD.open(path, FILE_WRITE);
  if (!f) return ExportResult::WriteFailed;
  const size_t wrote = f.write(buf, len);
  f.close();
  if (wrote != len) {
    SD.remove(path);  // don't leave a half file behind
    return ExportResult::WriteFailed;
  }
  snprintf(nameOut, cap, "%s", name);
  return ExportResult::Ok;
}

}  // namespace

ExportResult sdExport(const Beat& b, int slot, char* nameOut, size_t cap) {
  const uint32_t t0 = millis();
  if (cap) nameOut[0] = '\0';
  touchPause();
  sdSpi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  ExportResult r = ExportResult::NoCard;
  uint32_t cardMb = 0;
  if (SD.begin(PIN_SD_CS, sdSpi, SD_FREQ) && SD.cardType() != CARD_NONE) {
    cardMb = uint32_t(SD.cardSize() / (1024ULL * 1024ULL));
    r = writeExport(b, slot, nameOut, cap);
  }
  // Always hand the bus back to touch, whatever happened above.
  SD.end();
  sdSpi.end();
  touchResume();
  Serial.printf("export: %s %s, card %u MB, %u ms\n", resultName(r), cap ? nameOut : "", unsigned(cardMb),
                unsigned(millis() - t0));
  return r;
}
