#include "screen_menu.h"

#include <Arduino.h>
#include <TFT_eSPI.h>

#include "display.h"
#include "layout.h"
#include "presets.h"
#include "ui.h"

void menuDrawButtons(const SaveData& d) {
  const Settings& s = d.settings;
  const Beat& b = d.slots[s.currentSlot];
  for (int i = 0; i < PRESET_COUNT; ++i) ui::labelButton(menuButtonRect(MenuTarget::Preset, i), presetName(i), false);
  const char* const slots[] = {"1", "2", "3"};
  for (int i = 0; i < SLOTS; ++i) ui::labelButton(menuButtonRect(MenuTarget::Slot, i), slots[i], i == s.currentSlot, true);
  const char* const swings[] = {"Off", "Light", "Heavy"};
  for (int i = 0; i < 3; ++i) ui::labelButton(menuButtonRect(MenuTarget::Swing, i), swings[i], i == int(b.swing));
  const char* const vols[] = {"Mute", "1", "2", "3"};
  for (int i = 0; i < 4; ++i) ui::labelButton(menuButtonRect(MenuTarget::Volume, i), vols[i], i == s.volume, i > 0);
  ui::labelButton(menuButtonRect(MenuTarget::Led, 0), s.led ? "LED glow on" : "LED glow off", s.led);
  ui::labelButton(menuButtonRect(MenuTarget::Flip, 0), "Flip screen", false);
  ui::labelButton(menuButtonRect(MenuTarget::Clear, 0), "Clear beat", false);
  ui::labelButton(menuButtonRect(MenuTarget::Export, 0), "Export to SD", false);
}

void menuDraw(const SaveData& d) {
  displayTft().fillScreen(ui::BG);
  ui::text("Menu", Rect{8, 2, 100, 36}, ui::PINK, ui::BG, true, true);
  ui::labelButton(menuButtonRect(MenuTarget::Back, 0), "Back", false, true);
  const MenuTarget rows[] = {MenuTarget::Slot, MenuTarget::Swing, MenuTarget::Volume};
  const char* const names[] = {"Beats", "Swing", "Volume"};
  for (int i = 0; i < 3; ++i) ui::text(names[i], menuRowLabelRect(rows[i]), ui::DIM_TEXT, ui::BG, false, true);
  menuDrawButtons(d);
}

void menuDrawMessage(const char* msg) {
  const Rect box = confirmBoxRect();
  TFT_eSPI& t = displayTft();
  t.fillRoundRect(box.x, box.y, box.w, box.h, 8, ui::BTN_FILL);
  t.drawRoundRect(box.x, box.y, box.w, box.h, 8, ui::PINK);
  ui::text(msg, Rect{box.x, box.y + box.h / 2 - 20, box.w, 40}, ui::WHITE, ui::BTN_FILL, false);
}

void menuDrawConfirm(const char* question) {
  const Rect box = confirmBoxRect();
  TFT_eSPI& t = displayTft();
  t.fillRoundRect(box.x, box.y, box.w, box.h, 8, ui::BTN_FILL);
  t.drawRoundRect(box.x, box.y, box.w, box.h, 8, ui::PINK);
  ui::text(question, Rect{box.x, box.y + 20, box.w, 40}, ui::WHITE, ui::BTN_FILL, false);
  // Buttons sit on the box color, not black: draw them without ui::button's black clear.
  const Rect yes = menuButtonRect(MenuTarget::ConfirmYes, 0), no = menuButtonRect(MenuTarget::ConfirmNo, 0);
  t.fillRoundRect(yes.x, yes.y, yes.w, yes.h, 5, ui::PINK);
  ui::text("Yes", yes, ui::BG, ui::PINK);
  t.fillRoundRect(no.x, no.y, no.w, no.h, 5, ui::BG);
  t.drawRoundRect(no.x, no.y, no.w, no.h, 5, ui::BTN_EDGE);
  ui::text("No", no, ui::BTN_TEXT, ui::BG);
}
