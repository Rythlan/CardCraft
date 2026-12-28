#pragma once

#include "Config.h"

namespace cc {

extern uint8_t blockTextures[BLOCK_COUNT][FACE_COUNT][64];
// Display-order (byte-swapped) RGB565 for direct M5Canvas buffer writes.
extern uint16_t blockPalettes[BLOCK_COUNT][FACE_COUNT][FOG_LEVELS][16];
extern uint16_t blockUiColor[BLOCK_COUNT];
extern const char* const blockNames[BLOCK_COUNT];

void initBlockLook();
uint16_t brighten565(uint16_t c, uint8_t add);
uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b);
inline uint16_t fb565(uint16_t c) { return (uint16_t)((c << 8) | (c >> 8)); }

}
