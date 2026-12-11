#include "wifi_setup.h"

#include <WiFi.h>
#include <WiFiManager.h>

#include <algorithm>
#include <cctype>
#include <vector>

#include "display.h"

namespace {

constexpr const char* AP_NAME = "HyperFlux-Setup";
bool paramsSubmitted = false;

// Phones like to add a trailing space after autocomplete.
std::string trim(const char* in) {
  std::string s = in ? in : "";
  auto notSpace = [](unsigned char c) { return !std::isspace(c); };
  s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
  s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
  return s;
}

}  // namespace

bool wifiConnectOrSetup(Settings& s, bool forcePortal) {
  WiFi.mode(WIFI_STA);
  WiFiManager wm;
  wm.setDebugOutput(false);  // its debug log can echo form fields, including the API key
  paramsSubmitted = false;

  WiFiManagerParameter pUser("user", "Last.fm username", s.user.c_str(), 64);
  // The saved key is never sent back to the browser. Blank = keep the saved one.
  WiFiManagerParameter pKey("key",
                            s.key.empty() ? "Last.fm API key" : "Last.fm API key (leave blank to keep saved)",
                            "", 64, "type='password'");
  wm.addParameter(&pUser);
  wm.addParameter(&pKey);

  std::vector<const char*> menu = {"wifi", "info", "exit"};  // no firmware "Update" page
  wm.setMenu(menu);
  wm.setTitle("HyperFlux");
  // First setup / 5 s hold: stay open until done. Saved Wi-Fi that won't connect (router down):
  // give up after 3 min so main.cpp restarts and tries the saved Wi-Fi again.
  wm.setConfigPortalTimeout(forcePortal ? 0 : 180);
  wm.setBreakAfterConfig(true);  // return (and save the Last.fm fields) even if Wi-Fi fails
  wm.setAPCallback([](WiFiManager*) { displayShowSetup(); });
  wm.setSaveParamsCallback([]() { paramsSubmitted = true; });

  const bool connected = forcePortal ? wm.startConfigPortal(AP_NAME) : wm.autoConnect(AP_NAME);

  if (paramsSubmitted) {
    Settings n = s;
    const std::string user = trim(pUser.getValue());  // Last.fm usernames keep their case
    if (!user.empty()) n.user = user;
    const std::string key = trim(pKey.getValue());
    if (!key.empty()) n.key = key;
    settingsSave(n);
    s = n;
    Serial.println("Settings saved.");  // never print the values
  }

  return connected && !s.user.empty() && !s.key.empty();
}
