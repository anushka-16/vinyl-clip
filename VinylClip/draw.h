#pragma once
// Everything that appears on the screen. No Wi-Fi or Bluetooth in here,
// so the same drawing code can also run on a computer for testing.
#include "logic.h"

constexpr int labelSize = 78;  // radius of the cover in the middle of the record
LGFX_Sprite canvas(&lcd), record(&lcd), design(&lcd);
float recordAngle = 0, designAngle = 0, scrollX = 0;

bool drawCover(const uint8_t *data, size_t size, bool vinyl) {
  LGFX_Sprite art(&lcd);
  art.setPsram(true);
  art.setColorDepth(16);
  if (!art.createSprite(240, 240)) return false;
  if (!art.drawJpg(data, size, 0, 0)) return false;
  if (vinyl) {
    // A black record with grooves, and the cover as a big centre label.
    record.fillSprite(TFT_BLACK);
    for (int r = 119; r > labelSize; r--) {
      uint8_t v = r % 4 == 0 ? 48 : r % 4 == 2 ? 24 : 32;
      record.fillCircle(120, 120, r, lcd.color565(v, v, v));
    }
    const int R = labelSize;
    for (int y = -R; y <= R; y++)
      for (int x = -R; x <= R; x++)
        if (x * x + y * y <= R * R)
          record.drawPixel(120 + x, 120 + y, art.readPixel(120 + x * 119 / R, 120 + y * 119 / R));
  } else {
    art.pushSprite(&record, 0, 0);
  }
  record.fillCircle(120, 120, 9, lcd.color565(230, 230, 230));
  record.fillCircle(120, 120, 6, TFT_BLACK);
  return true;
}

void fitText(std::string s, int y, int width, const lgfx::IFont *font, uint16_t color) {
  if (!fontCanShow(s)) return;
  canvas.setFont(font);
  canvas.setTextColor(color);
  if (canvas.textWidth(s.c_str()) > width) {
    while (!s.empty() && canvas.textWidth((s + "...").c_str()) > width) {
      do s.pop_back(); while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80);
      if (!s.empty() && (unsigned char)s.back() >= 0xC0) s.pop_back();
    }
    s += "...";
  }
  canvas.drawCenterString(s.c_str(), 120, y);
}

void drawTitle(const Track &t) {
  if (!fontCanShow(t.title) && !fontCanShow(t.artist)) return;
  canvas.fillRect(0, 156, 240, 52, TFT_BLACK);
  fitText(t.title, 160, 196, &fonts::efontJA_16_b, TFT_WHITE);
  fitText(t.artist, 183, 160, &fonts::efontJA_16_b, lcd.color565(190, 190, 190));
}

void drawPlaceholder(const Track &t) {
  // No cover yet: a plain record.
  canvas.fillSprite(TFT_BLACK);
  for (int r = 119; r > 44; r -= 5) canvas.drawCircle(120, 120, r, lcd.color565(52, 52, 52));
  canvas.fillCircle(120, 120, 40, lcd.color565(200, 40, 70));
  canvas.fillCircle(120, 120, 6, TFT_BLACK);
  // A mark on the label so you can see it turning.
  float a = recordAngle * DEG_TO_RAD;
  canvas.fillCircle(120 + cosf(a) * 26, 120 + sinf(a) * 26, 5, TFT_WHITE);
  drawTitle(t);
}

void drawSetup(bool joined, const std::string &password) {
  canvas.fillSprite(TFT_WHITE);
  if (!joined) {
    fitText("Scan to join", 14, 150, &fonts::efontJA_16_b, TFT_BLACK);
    canvas.qrcode(("WIFI:T:WPA;S:Vinyl Clip;P:" + password + ";;").c_str(), 54, 38, 132, 3);
    fitText("Password", 176, 160, &fonts::efontJA_16_b, TFT_BLACK);
    fitText(password, 196, 150, &fonts::efontJA_16_b, TFT_BLACK);
  } else {
    fitText("Now open", 30, 170, &fonts::efontJA_16_b, TFT_BLACK);
    canvas.qrcode("http://192.168.4.1", 60, 54, 120, 2);
    fitText("http://192.168.4.1", 184, 190, &fonts::efontJA_16_b, TFT_BLACK);
  }
}

void drawIdle(bool linked) {
  canvas.fillSprite(TFT_BLACK);
  canvas.drawCircle(120, 120, 112, lcd.color565(70, 70, 70));
  fitText("Vinyl Clip", 86, 200, &fonts::efontJA_16_b, TFT_WHITE);
  fitText(linked ? "Play a song" : "Pair in iPhone Bluetooth", 122, 200, &fonts::efontJA_16_b, TFT_WHITE);
  fitText("Hold B for setup", 146, 180, &fonts::efontJA_16_b, lcd.color565(150, 150, 150));
}

// The grooves look the same at any angle, so only the label has to turn.
void drawRecord(bool vinyl) {
  if (recordAngle == 0 || vinyl) record.pushSprite(&canvas, 0, 0);
  if (recordAngle == 0) return;
  if (vinyl) canvas.setClipRect(120 - labelSize, 120 - labelSize, labelSize * 2 + 1, labelSize * 2 + 1);
  record.pushRotateZoom(&canvas, 120, 120, recordAngle, 1, 1);
  canvas.clearClipRect();
}

void drawDesign(bool spin, bool scroll) {
  canvas.fillSprite(TFT_BLACK);
  if (spin && design.width() == 240) {
    design.pushRotateZoom(&canvas, 120, 120, designAngle, 1, 1);
    return;
  }
  int x = scroll ? (int)scrollX : 0;
  design.pushSprite(&canvas, -x, 0);
  if (x) design.pushSprite(&canvas, design.width() - x, 0);
}
