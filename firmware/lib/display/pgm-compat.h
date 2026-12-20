#pragma once

// Flash (PROGMEM) access on the ESP boards; plain memory on the PC (tests).
#if defined(ARDUINO)
#include <pgmspace.h>
#else
#include <stdint.h>
#define PROGMEM
#define pgm_read_byte(addr) (*(const uint8_t *)(addr))
#define pgm_read_word(addr) (*(const uint16_t *)(addr))
#endif
