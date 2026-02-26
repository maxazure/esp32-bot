/**
 * ESP32-S3 Hello World - ST7789 TFT LCD
 *
 * ST7789 TFT (240x240, 1.54", SPI) "Hello World"
 * zhengchen-1.54tft-wifi board
 *
 * Pins:
 *   MOSI (SDA): GPIO 41
 *   SCLK (SCL): GPIO 42
 *   CS:         GPIO 21
 *   DC:         GPIO 40
 *   RST:        GPIO 45
 *   Backlight:  GPIO 20
 */

#include <stdio.h>
#include <stdbool.h>
#include <ctype.h>
#include <stdlib.h>
#include <limits.h>
#include <strings.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/i2s_std.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "lilywarp/lilywarp_engine.h"
#include "lilywarp/lilywarp_model.h"

#if __has_include("esp_mn_iface.h") && __has_include("esp_mn_models.h") && __has_include("esp_mn_speech_commands.h") && __has_include("esp_wn_iface.h") && __has_include("esp_wn_models.h") && __has_include("model_path.h")
#define HAS_ESP_SR 1
#include "esp_mn_iface.h"
#include "esp_mn_models.h"
#include "esp_mn_speech_commands.h"
#include "esp_wn_iface.h"
#include "esp_wn_models.h"
#include "model_path.h"
#else
#define HAS_ESP_SR 0
#endif

static const char *TAG = "hello-world";

#define DISPLAY_SDA     GPIO_NUM_41
#define DISPLAY_SCL     GPIO_NUM_42
#define DISPLAY_CS      GPIO_NUM_21
#define DISPLAY_DC      GPIO_NUM_40
#define DISPLAY_RES     GPIO_NUM_45
#define DISPLAY_BLK     GPIO_NUM_20

#define DISPLAY_WIDTH   240
#define DISPLAY_HEIGHT  240

#define BOOT_BUTTON_GPIO GPIO_NUM_0
#define MIC_WS          GPIO_NUM_4
#define MIC_SCK         GPIO_NUM_5
#define MIC_DIN         GPIO_NUM_6

#define SCREEN_IDLE_TIMEOUT_MS 30000
#define WAKE_WORD_TARGET "hilily"
#define WAKE_WORD_ALIAS  "hilili"

#define COLOR_BLACK     0x0000
#define COLOR_WHITE     0xFFFF
#define COLOR_YELLOW    0xFFE0
#define COLOR_GREEN     0x07E0
#define COLOR_CYAN      0x07FF
#define COLOR_DARK_GRAY 0x4208

/* 8x16 ASCII font, chars 0x20 (' ') through 0x7A ('z') */
static const uint8_t font8x16[][16] = {
    /* 0x20 ' ' */ {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x21 '!' */ {0x00,0x00,0x18,0x3C,0x3C,0x3C,0x18,0x18,0x18,0x00,0x18,0x18,0x00,0x00,0x00,0x00},
    /* 0x22 '"' */ {0x00,0x66,0x66,0x24,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x23 '#' */ {0x00,0x00,0x6C,0xFE,0x6C,0x6C,0xFE,0x6C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x24 '$' */ {0x00,0x10,0x7C,0xD6,0xD0,0x7C,0x16,0xD6,0x7C,0x10,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x25 '%' */ {0x00,0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x26 '&' */ {0x00,0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x27 ''' */ {0x00,0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x28 '(' */ {0x00,0x0C,0x18,0x30,0x30,0x30,0x30,0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x29 ')' */ {0x00,0x30,0x18,0x0C,0x0C,0x0C,0x0C,0x0C,0x18,0x30,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x2A '*' */ {0x00,0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x2B '+' */ {0x00,0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x2C ',' */ {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x2D '-' */ {0x00,0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x2E '.' */ {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x2F '/' */ {0x00,0x06,0x0C,0x18,0x30,0x60,0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x30 '0' */ {0x00,0x7C,0xC6,0xCE,0xDE,0xF6,0xE6,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x31 '1' */ {0x00,0x18,0x38,0x18,0x18,0x18,0x18,0x18,0x7E,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x32 '2' */ {0x00,0x7C,0xC6,0x06,0x0C,0x18,0x30,0x60,0xFE,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x33 '3' */ {0x00,0x7C,0xC6,0x06,0x3C,0x06,0x06,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x34 '4' */ {0x00,0x0C,0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x0C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x35 '5' */ {0x00,0xFE,0xC0,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x36 '6' */ {0x00,0x38,0x60,0xC0,0xFC,0xC6,0xC6,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x37 '7' */ {0x00,0xFE,0x06,0x0C,0x18,0x30,0x30,0x30,0x30,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x38 '8' */ {0x00,0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x39 '9' */ {0x00,0x7C,0xC6,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x3A ':' */ {0x00,0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x3B ';' */ {0x00,0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x3C '<' */ {0x00,0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x3D '=' */ {0x00,0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x3E '>' */ {0x00,0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x3F '?' */ {0x00,0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x18,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x40 '@' */ {0x00,0x7C,0xC6,0xDE,0xDE,0xDE,0xC0,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x41 'A' */ {0x00,0x10,0x38,0x6C,0xC6,0xFE,0xC6,0xC6,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x42 'B' */ {0x00,0xFC,0x66,0x66,0x7C,0x66,0x66,0x66,0xFC,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x43 'C' */ {0x00,0x3C,0x66,0xC0,0xC0,0xC0,0xC0,0x66,0x3C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x44 'D' */ {0x00,0xF8,0x6C,0x66,0x66,0x66,0x66,0x6C,0xF8,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x45 'E' */ {0x00,0xFE,0x62,0x68,0x78,0x68,0x60,0x62,0xFE,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x46 'F' */ {0x00,0xFE,0x62,0x68,0x78,0x68,0x60,0x60,0xF0,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x47 'G' */ {0x00,0x3C,0x66,0xC0,0xC0,0xCE,0xC6,0x66,0x3E,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x48 'H' */ {0x00,0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x49 'I' */ {0x00,0x3C,0x18,0x18,0x18,0x18,0x18,0x18,0x3C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x4A 'J' */ {0x00,0x1E,0x0C,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x4B 'K' */ {0x00,0xE6,0x66,0x6C,0x78,0x6C,0x66,0x66,0xE6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x4C 'L' */ {0x00,0xF0,0x60,0x60,0x60,0x60,0x60,0x62,0xFE,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x4D 'M' */ {0x00,0xC6,0xEE,0xFE,0xD6,0xC6,0xC6,0xC6,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x4E 'N' */ {0x00,0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x4F 'O' */ {0x00,0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x50 'P' */ {0x00,0xFC,0x66,0x66,0x7C,0x60,0x60,0x60,0xF0,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x51 'Q' */ {0x00,0x7C,0xC6,0xC6,0xC6,0xD6,0xDE,0x7C,0x0E,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x52 'R' */ {0x00,0xFC,0x66,0x66,0x7C,0x6C,0x66,0x66,0xE6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x53 'S' */ {0x00,0x7C,0xC6,0xE0,0x38,0x0E,0x06,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x54 'T' */ {0x00,0xFF,0xDB,0x18,0x18,0x18,0x18,0x18,0x3C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x55 'U' */ {0x00,0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x56 'V' */ {0x00,0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x10,0x10,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x57 'W' */ {0x00,0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x58 'X' */ {0x00,0xC6,0xC6,0x6C,0x38,0x6C,0xC6,0xC6,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x59 'Y' */ {0x00,0xCC,0xCC,0xCC,0x78,0x30,0x30,0x30,0x78,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x5A 'Z' */ {0x00,0xFE,0xC6,0x8C,0x18,0x32,0x66,0xC6,0xFE,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x5B '[' */ {0x00,0x3C,0x30,0x30,0x30,0x30,0x30,0x30,0x3C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x5C '\' */ {0x00,0xC0,0x60,0x30,0x18,0x0C,0x06,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x5D ']' */ {0x00,0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x5E '^' */ {0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x5F '_' */ {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFE,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x60 '`' */ {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x61 'a' */ {0x00,0x00,0x00,0x78,0x0C,0x7C,0xCC,0xCC,0x76,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x62 'b' */ {0x00,0xE0,0x60,0x7C,0x66,0x66,0x66,0x66,0xDC,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x63 'c' */ {0x00,0x00,0x00,0x7C,0xC6,0xC0,0xC0,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x64 'd' */ {0x00,0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0xCC,0x76,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x65 'e' */ {0x00,0x00,0x00,0x7C,0xC6,0xFE,0xC0,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x66 'f' */ {0x00,0x1C,0x36,0x30,0x78,0x30,0x30,0x30,0x78,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x67 'g' */ {0x00,0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0xCC,0x78,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x68 'h' */ {0x00,0xE0,0x60,0x6C,0x76,0x66,0x66,0x66,0xE6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x69 'i' */ {0x00,0x18,0x00,0x38,0x18,0x18,0x18,0x18,0x3C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x6A 'j' */ {0x00,0x06,0x00,0x0E,0x06,0x06,0x06,0x66,0x66,0x3C,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x6B 'k' */ {0x00,0xE0,0x60,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x6C 'l' */ {0x00,0x38,0x18,0x18,0x18,0x18,0x18,0x18,0x3C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x6D 'm' */ {0x00,0x00,0x00,0xEC,0xFE,0xD6,0xD6,0xC6,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x6E 'n' */ {0x00,0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x66,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x6F 'o' */ {0x00,0x00,0x00,0x7C,0xC6,0xC6,0xC6,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x70 'p' */ {0x00,0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x71 'q' */ {0x00,0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x0C,0x1E,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x72 'r' */ {0x00,0x00,0x00,0xDC,0x76,0x60,0x60,0x60,0xF0,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x73 's' */ {0x00,0x00,0x00,0x7C,0xC6,0x70,0x1C,0xC6,0x7C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x74 't' */ {0x00,0x10,0x30,0xFC,0x30,0x30,0x30,0x36,0x1C,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x75 'u' */ {0x00,0x00,0x00,0xCC,0xCC,0xCC,0xCC,0xCC,0x76,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x76 'v' */ {0x00,0x00,0x00,0xC6,0xC6,0x6C,0x6C,0x38,0x10,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x77 'w' */ {0x00,0x00,0x00,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x78 'x' */ {0x00,0x00,0x00,0xC6,0x6C,0x38,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x79 'y' */ {0x00,0x00,0x00,0xC6,0xC6,0xC6,0x7E,0x06,0x0C,0xF8,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 0x7A 'z' */ {0x00,0x00,0x00,0xFE,0x8C,0x18,0x30,0x62,0xFE,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
};

static uint16_t line_buf[DISPLAY_WIDTH];

static void fill_rect(esp_lcd_panel_handle_t panel, int x, int y, int w, int h, uint16_t color)
{
    uint16_t swapped = (color >> 8) | (color << 8);
    for (int row = y; row < y + h && row < DISPLAY_HEIGHT; row++) {
        for (int col = 0; col < w && (x + col) < DISPLAY_WIDTH; col++) {
            line_buf[col] = swapped;
        }
        esp_lcd_panel_draw_bitmap(panel, x, row, x + w, row + 1, line_buf);
    }
}

static void draw_char(esp_lcd_panel_handle_t panel, int x, int y, char c,
                      uint16_t fg, uint16_t bg, int scale)
{
    if (c < 0x20 || c > 0x7A) c = '?';
    int idx = c - 0x20;
    if (idx >= (int)(sizeof(font8x16) / sizeof(font8x16[0]))) idx = '?' - 0x20;

    uint16_t fg_swap = (fg >> 8) | (fg << 8);
    uint16_t bg_swap = (bg >> 8) | (bg << 8);

    for (int row = 0; row < 16; row++) {
        uint8_t bits = font8x16[idx][row];
        for (int col = 0; col < 8; col++) {
            uint16_t color = (bits & (0x80 >> col)) ? fg_swap : bg_swap;
            for (int sx = 0; sx < scale; sx++) {
                int px = col * scale + sx;
                if (x + px < DISPLAY_WIDTH) {
                    line_buf[px] = color;
                }
            }
        }
        int draw_w = 8 * scale;
        if (x + draw_w > DISPLAY_WIDTH) draw_w = DISPLAY_WIDTH - x;
        for (int sy = 0; sy < scale; sy++) {
            int draw_y = y + row * scale + sy;
            if (draw_y < DISPLAY_HEIGHT) {
                esp_lcd_panel_draw_bitmap(panel, x, draw_y, x + draw_w, draw_y + 1, line_buf);
            }
        }
    }
}

static void draw_string(esp_lcd_panel_handle_t panel, int x, int y,
                        const char *str, uint16_t fg, uint16_t bg, int scale)
{
    while (*str) {
        draw_char(panel, x, y, *str, fg, bg, scale);
        x += 8 * scale;
        str++;
    }
}

static void draw_string_centered(esp_lcd_panel_handle_t panel, int y,
                                 const char *str, uint16_t fg, uint16_t bg, int scale)
{
    int len = strlen(str);
    int text_width = len * 8 * scale;
    int x = (DISPLAY_WIDTH - text_width) / 2;
    if (x < 0) x = 0;
    draw_string(panel, x, y, str, fg, bg, scale);
}

static void draw_hline(esp_lcd_panel_handle_t panel, int x, int y, int w, uint16_t color)
{
    uint16_t swapped = (color >> 8) | (color << 8);
    for (int i = 0; i < w; i++) {
        line_buf[i] = swapped;
    }
    esp_lcd_panel_draw_bitmap(panel, x, y, x + w, y + 1, line_buf);
}

static void init_backlight(void)
{
    ledc_timer_config_t timer_conf = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_8_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&timer_conf);

    ledc_channel_config_t channel_conf = {
        .gpio_num = DISPLAY_BLK,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 255,
        .hpoint = 0,
    };
    ledc_channel_config(&channel_conf);
}

static esp_lcd_panel_handle_t s_panel = NULL;
static bool s_screen_on = true;
static int64_t s_last_activity_ms = 0;
static portMUX_TYPE s_screen_lock = portMUX_INITIALIZER_UNLOCKED;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static void set_backlight(uint8_t duty)
{
    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0));
}

static bool screen_is_on(void)
{
    bool on = false;
    portENTER_CRITICAL(&s_screen_lock);
    on = s_screen_on;
    portEXIT_CRITICAL(&s_screen_lock);
    return on;
}

static int64_t screen_idle_ms(void)
{
    int64_t idle_ms = 0;
    portENTER_CRITICAL(&s_screen_lock);
    idle_ms = now_ms() - s_last_activity_ms;
    portEXIT_CRITICAL(&s_screen_lock);
    return idle_ms;
}

static void screen_set_power(bool on, const char *reason)
{
    bool changed = false;

    portENTER_CRITICAL(&s_screen_lock);
    if (s_screen_on != on) {
        s_screen_on = on;
        if (on) {
            s_last_activity_ms = now_ms();
        }
        changed = true;
    }
    portEXIT_CRITICAL(&s_screen_lock);

    if (!changed || s_panel == NULL) {
        return;
    }

    if (on) {
        esp_lcd_panel_disp_on_off(s_panel, true);
        set_backlight(255);
    } else {
        set_backlight(0);
        esp_lcd_panel_disp_on_off(s_panel, false);
    }

    ESP_LOGI(TAG, "Screen %s (%s)", on ? "ON" : "OFF", reason);
}

static void register_activity(const char *source)
{
    bool should_wake = false;

    portENTER_CRITICAL(&s_screen_lock);
    s_last_activity_ms = now_ms();
    should_wake = !s_screen_on;
    portEXIT_CRITICAL(&s_screen_lock);

    if (should_wake) {
        screen_set_power(true, source);
    }
}

static void idle_timer_task(void *arg)
{
    (void)arg;
    while (1) {
        if (screen_is_on() && screen_idle_ms() >= SCREEN_IDLE_TIMEOUT_MS) {
            screen_set_power(false, "idle timeout 30s");
        }
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

static void manual_button_task(void *arg)
{
    (void)arg;

    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << BOOT_BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));

    int stable_level = 1;
    int last_level = 1;
    int64_t last_change_ms = now_ms();

    while (1) {
        int level = gpio_get_level(BOOT_BUTTON_GPIO);
        int64_t now = now_ms();
        if (level != last_level) {
            last_level = level;
            last_change_ms = now;
        }

        if ((now - last_change_ms) > 30 && level != stable_level) {
            stable_level = level;
            if (stable_level == 0) {
                if (screen_is_on()) {
                    screen_set_power(false, "manual button");
                } else {
                    screen_set_power(true, "manual button");
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void serial_command_task(void *arg)
{
    (void)arg;
    char line[64];

    while (1) {
        if (fgets(line, sizeof(line), stdin) == NULL) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }

        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (len == 0) {
            continue;
        }

        if (strcasecmp(line, "off") == 0 || strcasecmp(line, "sleep") == 0) {
            screen_set_power(false, "serial command");
        } else if (strcasecmp(line, "on") == 0 || strcasecmp(line, "wake") == 0) {
            screen_set_power(true, "serial command");
        } else {
            register_activity("serial command");
        }
    }
}

#if HAS_ESP_SR
typedef enum {
    WAKE_ENGINE_NONE = 0,
    WAKE_ENGINE_MULTINET = 1,
    WAKE_ENGINE_WAKENET = 2,
} wake_engine_mode_t;

typedef struct {
    wake_engine_mode_t mode;
    srmodel_list_t *models;
    esp_mn_iface_t *mn_iface;
    model_iface_data_t *mn_data;
    esp_wn_iface_t *wn_iface;
    model_iface_data_t *wn_data;
    int chunk_size;
    bool strict_match;
} wake_engine_t;

static void normalize_text(const char *src, char *dst, size_t dst_size)
{
    size_t out = 0;
    if (dst_size == 0) {
        return;
    }

    while (src != NULL && *src != '\0' && out + 1 < dst_size) {
        unsigned char ch = (unsigned char)(*src++);
        if (isalnum(ch)) {
            dst[out++] = (char)tolower(ch);
        }
    }
    dst[out] = '\0';
}

static bool wake_engine_init(wake_engine_t *engine)
{
    memset(engine, 0, sizeof(*engine));
    engine->models = esp_srmodel_init("model");

    if (engine->models == NULL || engine->models->num <= 0) {
        ESP_LOGE(TAG, "No speech models found, wake word disabled");
        return false;
    }

    /* Prefer WakeNet for wake-word trigger. It is more robust for connected speech like "HiLily". */
    char *wn_name = esp_srmodel_filter(engine->models, ESP_WN_PREFIX, NULL);
    if (wn_name != NULL) {
        engine->wn_iface = (esp_wn_iface_t *)esp_wn_handle_from_name(wn_name);
        if (engine->wn_iface != NULL) {
            engine->wn_data = engine->wn_iface->create(wn_name, DET_MODE_95);
            if (engine->wn_data != NULL) {
                int words = engine->wn_iface->get_word_num(engine->wn_data);
                for (int i = 1; i <= words; i++) {
                    /* Lower threshold => easier trigger for continuous pronunciation. */
                    engine->wn_iface->set_det_threshold(engine->wn_data, 0.60f, i);
                }
                engine->chunk_size = engine->wn_iface->get_samp_chunksize(engine->wn_data);
                engine->mode = WAKE_ENGINE_WAKENET;
                engine->strict_match = (words > 1);
                ESP_LOGI(TAG, "Wake engine: wakenet='%s', words=%d, chunk=%d, strict=%s",
                         wn_name, words, engine->chunk_size, engine->strict_match ? "ON" : "OFF");
                return true;
            }
        }
    }

    char *mn_name = esp_srmodel_filter(engine->models, ESP_MN_PREFIX, NULL);
    if (mn_name != NULL) {
        engine->mn_iface = esp_mn_handle_from_name(mn_name);
        if (engine->mn_iface != NULL) {
            engine->mn_data = engine->mn_iface->create(mn_name, 3000);
            if (engine->mn_data != NULL) {
                /* Slightly lower threshold to improve recall for connected speech. */
                engine->mn_iface->set_det_threshold(engine->mn_data, 0.15f);
                esp_mn_commands_clear();
                esp_mn_commands_add(1, WAKE_WORD_TARGET);
                esp_mn_commands_add(2, "hi lily");
                esp_mn_commands_add(3, WAKE_WORD_ALIAS);
                esp_mn_commands_add(4, "hilyly");
                esp_mn_commands_update();

                engine->chunk_size = engine->mn_iface->get_samp_chunksize(engine->mn_data);
                engine->mode = WAKE_ENGINE_MULTINET;
                engine->strict_match = true;

                ESP_LOGW(TAG, "WakeNet missing, fallback to MultiNet command='%s', chunk=%d", WAKE_WORD_TARGET, engine->chunk_size);
                return true;
            }
        }
    }

    ESP_LOGE(TAG, "No usable wake-word model found");
    return false;
}

static void wake_engine_deinit(wake_engine_t *engine)
{
    if (engine->mn_data != NULL && engine->mn_iface != NULL) {
        engine->mn_iface->destroy(engine->mn_data);
    }
    if (engine->wn_data != NULL && engine->wn_iface != NULL) {
        engine->wn_iface->destroy(engine->wn_data);
    }
    if (engine->models != NULL) {
        esp_srmodel_deinit(engine->models);
    }
    memset(engine, 0, sizeof(*engine));
}

static void wake_engine_process_chunk(wake_engine_t *engine, int16_t *chunk)
{
    if (engine->mode == WAKE_ENGINE_MULTINET) {
        esp_mn_state_t state = engine->mn_iface->detect(engine->mn_data, chunk);
        if (state == ESP_MN_STATE_DETECTED) {
            bool matched = false;
            esp_mn_results_t *result = engine->mn_iface->get_results(engine->mn_data);
            if (result != NULL) {
                for (int i = 0; i < result->num; i++) {
                    if (result->command_id[i] == 1 || result->command_id[i] == 2 || result->command_id[i] == 3) {
                        matched = true;
                        break;
                    }
                }
            }
            engine->mn_iface->clean(engine->mn_data);
            if (matched) {
                ESP_LOGI(TAG, "Wake word detected: %s", WAKE_WORD_TARGET);
                register_activity("wake word");
            }
        } else if (state == ESP_MN_STATE_TIMEOUT) {
            engine->mn_iface->clean(engine->mn_data);
        }
        return;
    }

    if (engine->mode == WAKE_ENGINE_WAKENET) {
        int ret = engine->wn_iface->detect(engine->wn_data, chunk);
        if (ret > 0) {
            const char *name = engine->wn_iface->get_word_name(engine->wn_data, ret);
            char normalized[64] = {0};
            normalize_text(name, normalized, sizeof(normalized));

            bool matched = strstr(normalized, WAKE_WORD_TARGET) != NULL ||
                           strstr(normalized, WAKE_WORD_ALIAS) != NULL;
            if (matched || !engine->strict_match) {
                ESP_LOGI(TAG, "Wake event from model word: %s", name);
                register_activity("wake word");
                engine->wn_iface->clean(engine->wn_data);
            }
        }
    }
}

static esp_err_t init_microphone(i2s_chan_handle_t *rx_handle)
{
    i2s_chan_config_t chan_cfg = {
        .id = 1,
        .role = I2S_ROLE_MASTER,
        .dma_desc_num = 6,
        .dma_frame_num = 240,
        .auto_clear_after_cb = true,
        .auto_clear_before_cb = false,
        .intr_priority = 0,
    };
    esp_err_t err = i2s_new_channel(&chan_cfg, NULL, rx_handle);
    if (err != ESP_OK) {
        return err;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = 16000,
            .clk_src = I2S_CLK_SRC_DEFAULT,
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,
#ifdef I2S_HW_VERSION_2
            .ext_clk_freq_hz = 0,
#endif
        },
        .slot_cfg = {
            .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_MONO,
            .slot_mask = I2S_STD_SLOT_LEFT,
            .ws_width = I2S_DATA_BIT_WIDTH_32BIT,
            .ws_pol = false,
            .bit_shift = true,
#ifdef I2S_HW_VERSION_2
            .left_align = true,
            .big_endian = false,
            .bit_order_lsb = false,
#endif
        },
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = MIC_SCK,
            .ws = MIC_WS,
            .dout = I2S_GPIO_UNUSED,
            .din = MIC_DIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    err = i2s_channel_init_std_mode(*rx_handle, &std_cfg);
    if (err != ESP_OK) {
        return err;
    }
    return i2s_channel_enable(*rx_handle);
}

static void wake_word_task(void *arg)
{
    (void)arg;
    wake_engine_t engine;
    bool esp_sr_ready = wake_engine_init(&engine);

    lilywarp_engine_t *lilywarp_engine = NULL;
    bool lilywarp_ready = false;
    if (lilywarp_model_valid(&g_lilywarp_hilily_model)) {
        lilywarp_engine = (lilywarp_engine_t *)heap_caps_malloc(sizeof(lilywarp_engine_t), MALLOC_CAP_INTERNAL);
        if (lilywarp_engine == NULL) {
            ESP_LOGW(TAG, "LilyWarp alloc failed, fallback to esp-sr only");
        } else {
            lilywarp_ready = lilywarp_engine_init(lilywarp_engine, &g_lilywarp_hilily_model);
            if (!lilywarp_ready) {
                free(lilywarp_engine);
                lilywarp_engine = NULL;
            }
        }
    }

    if (!lilywarp_ready) {
        ESP_LOGW(TAG, "LilyWarp model missing or invalid. Run tools/lilywarp/train_lilywarp_hilily.py first.");
    } else {
        ESP_LOGI(TAG, "LilyWarp engine enabled for '%s'", WAKE_WORD_TARGET);
    }

    if (!esp_sr_ready && !lilywarp_ready) {
        ESP_LOGW(TAG, "Wake-word task stopped: no usable wake engine");
        if (lilywarp_engine != NULL) {
            free(lilywarp_engine);
        }
        vTaskDelete(NULL);
        return;
    }

    i2s_chan_handle_t rx_handle = NULL;
    if (init_microphone(&rx_handle) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to init microphone");
        if (esp_sr_ready) {
            wake_engine_deinit(&engine);
        }
        if (lilywarp_engine != NULL) {
            free(lilywarp_engine);
        }
        vTaskDelete(NULL);
        return;
    }

    int chunk_size = esp_sr_ready ? engine.chunk_size : 512;
    int32_t *raw = (int32_t *)heap_caps_malloc((size_t)chunk_size * sizeof(int32_t), MALLOC_CAP_INTERNAL);
    int16_t *pcm = (int16_t *)heap_caps_malloc((size_t)chunk_size * sizeof(int16_t), MALLOC_CAP_INTERNAL);
    int16_t *pending = NULL;
    if (esp_sr_ready) {
        pending = (int16_t *)heap_caps_malloc((size_t)chunk_size * sizeof(int16_t), MALLOC_CAP_INTERNAL);
    }
    if (raw == NULL || pcm == NULL || (esp_sr_ready && pending == NULL)) {
        ESP_LOGE(TAG, "Out of memory for wake-word buffers");
        if (esp_sr_ready) {
            wake_engine_deinit(&engine);
        }
        if (lilywarp_engine != NULL) {
            free(lilywarp_engine);
        }
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "Wake-word task running, chunk=%d, esp_sr=%s, lilywarp=%s",
             chunk_size, esp_sr_ready ? "ON" : "OFF", lilywarp_ready ? "ON" : "OFF");

    int pending_samples = 0;
    while (1) {
        size_t bytes_read = 0;
        if (i2s_channel_read(rx_handle, raw, (size_t)chunk_size * sizeof(int32_t), &bytes_read, portMAX_DELAY) != ESP_OK) {
            continue;
        }
        int samples = (int)(bytes_read / sizeof(int32_t));
        for (int i = 0; i < samples; i++) {
            int32_t value = raw[i] >> 12;
            if (value > INT16_MAX) {
                value = INT16_MAX;
            } else if (value < INT16_MIN) {
                value = INT16_MIN;
            }
            pcm[i] = (int16_t)value;
        }

        if (lilywarp_ready) {
            float score = 0.0f;
            if (lilywarp_engine_process(lilywarp_engine, pcm, samples, &score)) {
                ESP_LOGI(TAG, "LilyWarp detected '%s' (score=%.3f)", WAKE_WORD_TARGET, (double)score);
                register_activity("lilywarp");
            }
        }

        if (!esp_sr_ready) {
            continue;
        }

        int offset = 0;
        while (offset < samples) {
            int free_slots = chunk_size - pending_samples;
            int remaining = samples - offset;
            int copy_samples = (remaining < free_slots) ? remaining : free_slots;
            memcpy(&pending[pending_samples], &pcm[offset], (size_t)copy_samples * sizeof(int16_t));
            pending_samples += copy_samples;
            offset += copy_samples;

            if (pending_samples == chunk_size) {
                wake_engine_process_chunk(&engine, pending);
                pending_samples = 0;
            }
        }
    }
}
#else
static void wake_word_task(void *arg)
{
    (void)arg;
    ESP_LOGW(TAG, "esp-sr not found at build time, voice wake-up disabled");
    vTaskDelete(NULL);
}
#endif

void app_main(void)
{
    ESP_LOGI(TAG, "ESP32-S3 Hello World - ST7789 TFT 240x240");

    /* Initialize backlight */
    init_backlight();

    /* Initialize SPI bus */
    spi_bus_config_t buscfg = {};
    buscfg.mosi_io_num = DISPLAY_SDA;
    buscfg.miso_io_num = GPIO_NUM_NC;
    buscfg.sclk_io_num = DISPLAY_SCL;
    buscfg.quadwp_io_num = GPIO_NUM_NC;
    buscfg.quadhd_io_num = GPIO_NUM_NC;
    buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));

    /* Create LCD panel IO (SPI) */
    esp_lcd_panel_io_handle_t panel_io = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {};
    io_config.cs_gpio_num = DISPLAY_CS;
    io_config.dc_gpio_num = DISPLAY_DC;
    io_config.spi_mode = 3;
    io_config.pclk_hz = 80 * 1000 * 1000;
    io_config.trans_queue_depth = 10;
    io_config.lcd_cmd_bits = 8;
    io_config.lcd_param_bits = 8;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

    /* Create ST7789 panel */
    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_panel_dev_config_t panel_config = {};
    panel_config.reset_gpio_num = DISPLAY_RES;
    panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
    panel_config.bits_per_pixel = 16;
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));

    /* Initialize panel */
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, false));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, false, false));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

    ESP_LOGI(TAG, "ST7789 init done");

    /* Fill screen with dark blue background */
    fill_rect(panel, 0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT, 0x000F);

    /* Draw decorative lines */
    for (int i = 0; i < 3; i++) {
        draw_hline(panel, 10, 30 + i, 220, COLOR_CYAN);
        draw_hline(panel, 10, 190 + i, 220, COLOR_CYAN);
    }

    /* Draw "Hello World!" text */
    draw_string_centered(panel, 55, "Hello", COLOR_YELLOW, 0x000F, 3);
    draw_string_centered(panel, 100, "World!", COLOR_GREEN, 0x000F, 3);

    /* Draw device info */
    draw_string_centered(panel, 145, "ESP32-S3 Bot", COLOR_WHITE, 0x000F, 1);
    draw_string_centered(panel, 165, "ST7789 240x240", COLOR_CYAN, 0x000F, 1);
    draw_string_centered(panel, 205, "zhengcheng tech", COLOR_DARK_GRAY, 0x000F, 1);

    ESP_LOGI(TAG, "Hello World displayed on TFT!");

    s_panel = panel;
    register_activity("boot");

    xTaskCreate(idle_timer_task, "idle_timer", 2048, NULL, 4, NULL);
    xTaskCreate(manual_button_task, "button_task", 2048, NULL, 5, NULL);
    xTaskCreate(wake_word_task, "wake_word", 12288, NULL, 5, NULL);
    xTaskCreate(serial_command_task, "serial_cmd", 3072, NULL, 3, NULL);

    /* Keep running with heartbeat */
    int count = 0;
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(5000));
        count++;
        ESP_LOGI(TAG, "Running... %d sec, screen=%s, idle=%lld ms",
                 count * 5,
                 screen_is_on() ? "ON" : "OFF",
                 (long long)screen_idle_ms());
    }
}
