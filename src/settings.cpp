#include "settings.h"

#include <Preferences.h>

namespace {
constexpr const char* NS = "hyperflux";
}  // namespace

bool settingsLoad(Settings& s) {
  Preferences p;
  p.begin(NS, false);  // read-write so a first boot doesn't log a "namespace not found" error
  s.user = p.getString("user", "").c_str();
  s.key = p.getString("key", "").c_str();
  s.flipped = p.getBool("flip", false);
  p.end();
  return !s.user.empty() && !s.key.empty();
}

void settingsSave(const Settings& s) {
  Preferences p;
  p.begin(NS, false);
  p.putString("user", s.user.c_str());
  p.putString("key", s.key.c_str());
  p.putBool("flip", s.flipped);
  p.end();
}

void settingsSaveFlip(bool flipped) {
  Preferences p;
  p.begin(NS, false);
  p.putBool("flip", flipped);
  p.end();
}
