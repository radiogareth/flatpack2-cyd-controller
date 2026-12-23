// TFT_eSPI setup for the ESP32-2432S028R "Cheap Yellow Display" (2.8" 320x240)
//
// Arduino IDE: copy this file over  <Arduino>/libraries/TFT_eSPI/User_Setup.h
// (keep a backup of the original). Re-do this after updating TFT_eSPI.
// Works for both the single-USB and the dual-USB CYD; for the dual-USB one set
// CYD_2USB_BOARD to 1 in the sketch's config.h.

#define CYD_TFT_SETUP          // lets the Flatpack2 sketch check this file is in use

#define ILI9341_2_DRIVER

#define TFT_WIDTH  240
#define TFT_HEIGHT 320

// Display on the ESP32 HSPI bus
#define TFT_MISO 12
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST  -1            // tied to the ESP32 reset
#define TFT_BL   21
#define TFT_BACKLIGHT_ON HIGH
#define USE_HSPI_PORT

// Touch (XPT2046) is on its own pins and is handled by the
// XPT2046_Touchscreen library, so TOUCH_CS is deliberately NOT defined here.

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_FONT8
#define LOAD_GFXFF
#define SMOOTH_FONT

#define SPI_FREQUENCY      55000000
#define SPI_READ_FREQUENCY 20000000
