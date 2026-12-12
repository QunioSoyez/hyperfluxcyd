#pragma once
#include "save_codec.h"

// Menu screen (geometry in lib/core/layout.h): presets, beat slots, swing, volume, LED, flip, clear.
void menuDraw(const SaveData& d);            // full screen
void menuDrawButtons(const SaveData& d);     // just the buttons (after a setting changes)
void menuDrawConfirm(const char* question);  // dialog over the menu with Yes / No
void menuDrawMessage(const char* msg);       // box over the menu with a message, no buttons (SD export)
