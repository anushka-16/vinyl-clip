#pragma once
// The round screen (GC9A01, 240 x 240) and the small button marked B.
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// Which hole on the tiny board each screen pin is wired to.
// VCC goes to 3V3 and GND goes to GND.
constexpr int pinSCL = 1, pinSDA = 2, pinDC = 4, pinCS = 5, pinRST = 6;
constexpr int pinButton = 0;  // the B button on the board itself

class RoundScreen : public lgfx::LGFX_Device {
  lgfx::Panel_GC9A01 panel;
  lgfx::Bus_SPI bus;

public:
  RoundScreen() {
    {
      auto c = bus.config();
      c.spi_host = SPI2_HOST;
      c.freq_write = 27000000;  // gentle enough for 10 cm wires
      c.pin_sclk = pinSCL;
      c.pin_mosi = pinSDA;
      c.pin_miso = -1;
      c.pin_dc = pinDC;
      c.dma_channel = SPI_DMA_CH_AUTO;
      bus.config(c);
      panel.setBus(&bus);
    }
    {
      auto c = panel.config();
      c.pin_cs = pinCS;
      c.pin_rst = pinRST;
      c.pin_busy = -1;
      c.panel_width = c.memory_width = 240;
      c.panel_height = c.memory_height = 240;
      c.invert = true;  // if colours look like a photo negative, make this false
      c.rgb_order = false;  // if red and blue are swapped, make this true
      c.readable = false;
      c.bus_shared = false;
      panel.config(c);
    }
    setPanel(&panel);
  }
};

RoundScreen lcd;

struct Button {
  bool down = false, longSent = false;
  uint32_t since = 0;
  void begin() { pinMode(pinButton, INPUT_PULLUP); }
  // Returns 1 for a press, 2 once when held for three seconds, otherwise 0.
  int poll() {
    static uint32_t last = 0;
    uint32_t now = millis();
    if (now - last < 30) return 0;
    last = now;
    bool pressed = digitalRead(pinButton) == LOW;
    if (pressed && !down) { down = true; longSent = false; since = now; }
    else if (pressed && !longSent && now - since >= 3000) { longSent = true; return 2; }
    else if (!pressed && down) { down = false; if (!longSent) return 1; }
    return 0;
  }
} button;
