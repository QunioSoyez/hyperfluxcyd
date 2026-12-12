#pragma once

#include "gesture.h"
#include "pattern.h"

// Screen geometry (320x240 landscape, in view coordinates - mapTouch already handles the flip)
// and hit-testing for the main sequencer screen and the menu. A point hits a Rect when
// x <= p.x < x + w and y <= p.y < y + h.
struct Rect {
  int x, y, w, h;
};
bool contains(const Rect& r, Point p);

// ---- main screen ----
// Top bar y 0-29: [Play] [-] BPM [+] ... [1-8] [9-16] [=]
// Row labels x 0-33; grid x 36-316: 8 columns of 33 px, 2 px gaps, 5 px gap between beats.
// Rows 48 px tall with 3 px gaps from y 34.
enum class MainTarget { None, Cell, RowLabel, Play, BpmDown, BpmUp, Page1, Page2, Menu };
struct MainHit {
  MainTarget target;
  int row;  // Cell, RowLabel
  int col;  // Cell: 0-7 on the shown page
};
MainHit hitMain(Point p);
Rect cellRect(int row, int col);
Rect rowLabelRect(int row);
Rect mainButtonRect(MainTarget t);  // Play..Menu; others -> empty
Rect bpmTextRect();                 // BPM number between - and +

// ---- menu ----
enum class MenuTarget { None, Back, Preset, Slot, Swing, Volume, Led, Flip, Clear, Export, ConfirmYes, ConfirmNo };
struct MenuHit {
  MenuTarget target;
  int index;  // Preset 0-3, Slot 0-2, Swing 0-2, Volume 0-3; 0 otherwise
};
// confirmOpen: the "Replace beat N...?" / "Clear beat N?" dialog is showing; only Yes / No respond.
MenuHit hitMenu(Point p, bool confirmOpen);
Rect menuButtonRect(MenuTarget t, int index);  // bad target/index -> empty
Rect menuRowLabelRect(MenuTarget t);           // "Beats", "Swing", "Volume" text area; Preset (full-width row) -> empty
Rect confirmBoxRect();                         // dialog background
