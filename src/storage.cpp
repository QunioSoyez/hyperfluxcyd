#include "storage.h"

#include <Arduino.h>
#include <Preferences.h>

namespace {
constexpr const char* NS = "hyperflux";
constexpr const char* KEY = "save";
}  // namespace

SaveData storageLoad() {
  SaveData d = defaultSave();
  Preferences prefs;
  if (!prefs.begin(NS, true)) {  // read-only; fails on first boot (namespace not created yet)
    Serial.println("storage: nothing saved, using defaults");
    return d;
  }
  uint8_t buf[SAVE_BYTES];
  const size_t len = prefs.getBytesLength(KEY);
  SaveData loaded;
  if (len == SAVE_BYTES && prefs.getBytes(KEY, buf, len) == len && unpackSave(buf, len, loaded)) {
    d = loaded;
    Serial.printf("storage: loaded (slot %u)\n", d.settings.currentSlot + 1);
  } else {
    Serial.printf("storage: no valid save (%u bytes), using defaults\n", (unsigned)len);
  }
  prefs.end();
  return d;
}

void storageSave(const SaveData& d) {
  uint8_t buf[SAVE_BYTES];
  const size_t len = packSave(d, buf, sizeof(buf));
  Preferences prefs;
  if (len == 0 || !prefs.begin(NS, false)) {
    Serial.println("storage: save failed");
    return;
  }
  const size_t written = prefs.putBytes(KEY, buf, len);
  prefs.end();
  Serial.println(written == len ? "storage: saved" : "storage: save failed");
}
