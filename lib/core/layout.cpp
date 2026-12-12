#include "layout.h"

namespace {

constexpr Rect EMPTY{0, 0, 0, 0};

// Main grid
constexpr int GRID_X = 36, CELL_W = 33, COL_GAP = 2, BEAT_GAP_EXTRA = 3;
constexpr int GRID_Y = 34, CELL_H = 48, ROW_GAP = 3;
constexpr int LABEL_W = 34;

// Top bar buttons
constexpr int BAR_Y = 2, BAR_H = 26;

// Menu
constexpr int MENU_LEFT = 74;           // buttons start right of the row labels
constexpr int MENU_ROW_Y[] = {44, 84, 124, 164};  // Presets, My beats, Swing, Volume
constexpr int MENU_ROW_H = 36;

int menuRow(MenuTarget t) {
  switch (t) {
    case MenuTarget::Preset: return 0;
    case MenuTarget::Slot: return 1;
    case MenuTarget::Swing: return 2;
    case MenuTarget::Volume: return 3;
    default: return -1;
  }
}

int menuCount(MenuTarget t) {
  switch (t) {
    case MenuTarget::Preset: return 4;
    case MenuTarget::Slot: return 3;
    case MenuTarget::Swing: return 3;
    case MenuTarget::Volume: return 4;
    default: return 1;
  }
}

}  // namespace

bool contains(const Rect& r, Point p) { return p.x >= r.x && p.x < r.x + r.w && p.y >= r.y && p.y < r.y + r.h; }

// ---------------- main ----------------

Rect cellRect(int row, int col) {
  if (row < 0 || row >= ROWS || col < 0 || col >= PAGE_STEPS) return EMPTY;
  const int x = GRID_X + col * (CELL_W + COL_GAP) + (col >= 4 ? BEAT_GAP_EXTRA : 0);
  return Rect{x, GRID_Y + row * (CELL_H + ROW_GAP), CELL_W, CELL_H};
}

Rect rowLabelRect(int row) {
  if (row < 0 || row >= ROWS) return EMPTY;
  return Rect{0, GRID_Y + row * (CELL_H + ROW_GAP), LABEL_W, CELL_H};
}

Rect mainButtonRect(MainTarget t) {
  switch (t) {
    case MainTarget::Play: return Rect{2, BAR_Y, 40, BAR_H};
    case MainTarget::BpmDown: return Rect{48, BAR_Y, 34, BAR_H};
    case MainTarget::BpmUp: return Rect{122, BAR_Y, 34, BAR_H};
    case MainTarget::Page1: return Rect{178, BAR_Y, 48, BAR_H};
    case MainTarget::Page2: return Rect{228, BAR_Y, 48, BAR_H};
    case MainTarget::Menu: return Rect{282, BAR_Y, 36, BAR_H};
    default: return EMPTY;
  }
}

Rect bpmTextRect() { return Rect{82, BAR_Y, 40, BAR_H}; }

MainHit hitMain(Point p) {
  const MainTarget buttons[] = {MainTarget::Play,  MainTarget::BpmDown, MainTarget::BpmUp,
                                MainTarget::Page1, MainTarget::Page2,   MainTarget::Menu};
  for (MainTarget t : buttons)
    if (contains(mainButtonRect(t), p)) return MainHit{t, 0, 0};
  for (int row = 0; row < ROWS; ++row) {
    if (contains(rowLabelRect(row), p)) return MainHit{MainTarget::RowLabel, row, 0};
    for (int col = 0; col < PAGE_STEPS; ++col)
      if (contains(cellRect(row, col), p)) return MainHit{MainTarget::Cell, row, col};
  }
  return MainHit{MainTarget::None, 0, 0};
}

// ---------------- menu ----------------

Rect menuButtonRect(MenuTarget t, int index) {
  const int row = menuRow(t);
  if (row >= 0) {
    if (index < 0 || index >= menuCount(t)) return EMPTY;
    // Presets use the full width (no row label) so "Hip-Hop" fits.
    if (t == MenuTarget::Preset) return Rect{4 + index * 78, MENU_ROW_Y[row], 75, MENU_ROW_H};
    const int pitch = (t == MenuTarget::Swing || t == MenuTarget::Slot) ? 81 : 61;
    const int w = pitch - 3;
    return Rect{MENU_LEFT + index * pitch, MENU_ROW_Y[row], w, MENU_ROW_H};
  }
  if (index != 0) return EMPTY;
  switch (t) {
    case MenuTarget::Back: return Rect{246, 2, 70, 36};
    case MenuTarget::Led: return Rect{4, 204, 100, 34};
    case MenuTarget::Flip: return Rect{110, 204, 100, 34};
    case MenuTarget::Clear: return Rect{216, 204, 100, 34};
    case MenuTarget::Export: return Rect{116, 2, 124, 36};  // top bar, between the title and Back
    case MenuTarget::ConfirmYes: return Rect{70, 150, 80, 40};
    case MenuTarget::ConfirmNo: return Rect{170, 150, 80, 40};
    default: return EMPTY;
  }
}

Rect menuRowLabelRect(MenuTarget t) {
  const int row = menuRow(t);
  if (row <= 0) return EMPTY;  // Preset row has no label
  return Rect{4, MENU_ROW_Y[row], MENU_LEFT - 8, MENU_ROW_H};
}

Rect confirmBoxRect() { return Rect{40, 60, 240, 140}; }

MenuHit hitMenu(Point p, bool confirmOpen) {
  if (confirmOpen) {
    if (contains(menuButtonRect(MenuTarget::ConfirmYes, 0), p)) return MenuHit{MenuTarget::ConfirmYes, 0};
    if (contains(menuButtonRect(MenuTarget::ConfirmNo, 0), p)) return MenuHit{MenuTarget::ConfirmNo, 0};
    return MenuHit{MenuTarget::None, 0};
  }
  const MenuTarget multi[] = {MenuTarget::Preset, MenuTarget::Slot, MenuTarget::Swing, MenuTarget::Volume};
  for (MenuTarget t : multi)
    for (int i = 0; i < menuCount(t); ++i)
      if (contains(menuButtonRect(t, i), p)) return MenuHit{t, i};
  const MenuTarget single[] = {MenuTarget::Back, MenuTarget::Led, MenuTarget::Flip, MenuTarget::Clear,
                               MenuTarget::Export};
  for (MenuTarget t : single)
    if (contains(menuButtonRect(t, 0), p)) return MenuHit{t, 0};
  return MenuHit{MenuTarget::None, 0};
}
