#pragma once
#include <string>

// Settings entered in the setup portal (plus the flip state). Stored only in ESP32 Preferences,
// namespace "hyperflux", keys user / key / flip - never in source code.
struct Settings {
  std::string user, key;  // Last.fm username and API key
  bool flipped = false;
};

bool settingsLoad(Settings& s);  // fills s; true if both username and API key are saved
void settingsSave(const Settings& s);
void settingsSaveFlip(bool flipped);
