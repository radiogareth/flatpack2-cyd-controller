#pragma once
// Display driver set-up for the ESP32-2432S028R "Cheap Yellow Display".
//
// Uses LovyanGFX, which is configured here in the sketch, so no library
// files need editing and other sketches are unaffected.
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"

class CydDisplay : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 panel_;
  lgfx::Bus_SPI bus_;

public:
  CydDisplay() {
    {
      auto cfg = bus_.config();
      cfg.spi_host = SPI2_HOST;      // "HSPI" - the display's own bus on the CYD
      cfg.spi_mode = 0;
      cfg.freq_write = 40000000;
      cfg.freq_read = 16000000;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = 14;
      cfg.pin_mosi = 13;
      cfg.pin_miso = 12;
      cfg.pin_dc = 2;
      bus_.config(cfg);
      panel_.setBus(&bus_);
    }
    {
      auto cfg = panel_.config();
      cfg.pin_cs = 15;
      cfg.pin_rst = -1;              // tied to the ESP32 reset
      cfg.pin_busy = -1;
      cfg.panel_width = 240;
      cfg.panel_height = 320;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits = 1;
      cfg.readable = true;
      cfg.invert = CYD_2USB_BOARD ? true : false;
      cfg.rgb_order = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;        // touch is on separate pins
      panel_.config(cfg);
    }
    setPanel(&panel_);
  }
};
