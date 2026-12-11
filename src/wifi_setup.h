#pragma once
#include "settings.h"

// Joins saved Wi-Fi, or opens the "HyperFlux-Setup" portal (shows the setup screen while open).
// forcePortal = true always opens the portal (first boot / 5 s hold) with no time limit.
// Otherwise, if saved Wi-Fi fails, the portal closes after 3 minutes and this returns false.
// Saves the Last.fm fields if they were submitted. Returns true when connected with a
// username and API key saved.
bool wifiConnectOrSetup(Settings& s, bool forcePortal);
