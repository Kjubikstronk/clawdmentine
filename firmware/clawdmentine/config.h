// Clawdmentine: everything you might need to change lives in this file.
#pragma once

// ---- Wiring (ESP32-C3 Super Mini to GC9A01 round display) ----
// GPIO 2, 8 and 9 are deliberately unused by the display: the chip reads them
// at power-on to decide how to boot.
#define PIN_SCL 4    // display SCL / SCK
#define PIN_SDA 5    // display SDA / MOSI / DIN
#define PIN_CS 6     // display CS
#define PIN_DC 7     // display DC
#define PIN_RST 10   // display RST / RES
#define PIN_BL 3     // display BL / BLK. Leave unconnected if yours has no such pin.
#define PIN_BUTTON 9 // the BOOT button already on the board

// How fast the picture goes to the display. Safe for loose jumper wires. If you still see
// coloured noise or garbage, lower SPI_HZ to 20000000.
#define SPI_HZ 40000000
// The same with "Faster display" switched on in his settings, for short and firm wires.
#define SPI_HZ_FAST 80000000

// If colours look like a photo negative, change this to 0.
#define DISPLAY_INVERTED 1

// ---- Version, shown on the web page ----
#define VERSION "2027.01.01-29"

// ---- Names ----
#define DEVICE_NAME "Clawdmentine"
#define MDNS_NAME "clawdmentine"          // gives http://clawdmentine-XXXX.local, XXXX being the device tag

// ---- Time ----
// POSIX time zone. The default is Central Europe with automatic summer time.
// It can also be changed from the web page.
#define DEFAULT_TZ "CET-1CEST,M3.5.0,M10.5.0/3"
