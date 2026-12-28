#include "BlockLook.h"

#include <math.h>

namespace cc {

uint8_t blockTextures[BLOCK_COUNT][FACE_COUNT][64];
uint16_t blockPalettes[BLOCK_COUNT][FACE_COUNT][FOG_LEVELS][16];
uint16_t blockUiColor[BLOCK_COUNT];
const char* const blockNames[BLOCK_COUNT] = {
  "AIR", "GRASS", "DIRT", "STONE", "COBBLE",
  "COAL", "OAK LOG", "LEAVES", "SAND", "PLANKS"
};

namespace {

struct Rgb {
  uint8_t r, g, b;
};

static const float FACE_SHADE[FACE_COUNT] = {
  0.68f, 0.78f, 0.46f, 1.00f, 0.86f, 0.92f
};

static const Rgb FOG_COLOR = {118, 166, 208};
static const Rgb GRASS_TOP = {92, 166, 74};
static const Rgb DIRT_BASE = {134, 96, 67};
static const Rgb STONE_BASE = {128, 132, 138};
static const Rgb COBBLE_BASE = {116, 118, 124};
static const Rgb LOG_SIDE = {112, 82, 50};
static const Rgb LOG_TOP = {166, 132, 86};
static const Rgb LEAVES_BASE = {58, 136, 54};
static const Rgb SAND_BASE = {214, 198, 132};
static const Rgb PLANKS_BASE = {176, 134, 84};

inline uint32_t hash32(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

inline uint8_t texNoise(int x, int y, int salt) {
  uint32_t h = hash32((uint32_t)(y * 8 + x) + (uint32_t)salt * 2654435761U);
  return (uint8_t)(h >> 24);
}

inline uint8_t clamp8(float v) {
  int i = (int)(v + 0.5f);
  if (i < 0) return 0;
  if (i > 255) return 255;
  return (uint8_t)i;
}

inline Rgb scaleRgb(Rgb c, float f, float shade) {
  float k = f * shade;
  return {clamp8(c.r * k), clamp8(c.g * k), clamp8(c.b * k)};
}

inline Rgb mixRgb(Rgb a, Rgb b, float t) {
  return {
    clamp8(a.r + (b.r - a.r) * t),
    clamp8(a.g + (b.g - a.g) * t),
    clamp8(a.b + (b.b - a.b) * t)
  };
}

inline uint16_t pack565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

void bakePalette(int block, int face, const uint16_t ramp[16]) {
  for (int f = 0; f < FOG_LEVELS; ++f) {
    float m = (float)f / (float)(FOG_LEVELS - 1);
    for (int t = 0; t < 16; ++t) {
      uint16_t c = ramp[t];
      uint8_t r = (uint8_t)(((c >> 11) & 0x1F) << 3);
      uint8_t g = (uint8_t)(((c >> 5) & 0x3F) << 2);
      uint8_t b = (uint8_t)((c & 0x1F) << 3);
      Rgb out = mixRgb({r, g, b}, FOG_COLOR, m);
      blockPalettes[block][face][f][t] = fb565(pack565(out.r, out.g, out.b));
    }
  }
}

void buildRamp(uint16_t ramp[16], Rgb base, float shade, int start, int count, float lo, float hi) {
  for (int i = 0; i < count; ++i) {
    float t = (count > 1) ? ((float)i / (float)(count - 1)) : 0.0f;
    float f = lo + (hi - lo) * t;
    Rgb c = scaleRgb(base, f, shade);
    ramp[start + i] = pack565(c.r, c.g, c.b);
  }
}

inline void putTex(int block, int face, int x, int y, uint8_t tone) {
  blockTextures[block][face][y * 8 + x] = tone & 15;
}

void genNoiseFace(int block, int face, int salt, int baseTone, int span) {
  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      uint8_t n = texNoise(x, y, salt);
      putTex(block, face, x, y, (uint8_t)(baseTone + (n % span)));
    }
  }
}

void buildTextures() {
  int salt = 11;

  for (int face = 0; face < FACE_COUNT; ++face) {
    genNoiseFace(BLOCK_GRASS, face, salt + face, 4, 6);
    genNoiseFace(BLOCK_DIRT, face, salt + face, 4, 6);
    genNoiseFace(BLOCK_STONE, face, salt + face, 4, 7);
    genNoiseFace(BLOCK_COBBLE, face, salt + face, 5, 5);
    genNoiseFace(BLOCK_COAL, face, salt + face, 4, 7);
    genNoiseFace(BLOCK_LOG, face, salt + face, 5, 5);
    genNoiseFace(BLOCK_LEAVES, face, salt + face, 5, 7);
    genNoiseFace(BLOCK_SAND, face, salt + face, 5, 6);
    genNoiseFace(BLOCK_PLANKS, face, salt + face, 5, 5);
  }

  for (int face = 0; face < FACE_COUNT; ++face) {
    for (int y = 0; y < 8; ++y) {
      for (int x = 0; x < 8; ++x) {
        uint8_t n = texNoise(x, y, 101 + face);

        if (face == FACE_XN || face == FACE_XP || face == FACE_ZN || face == FACE_ZP) {
          int edge = (x + (int)(n & 1)) % 4;
          if (y <= 1) putTex(BLOCK_GRASS, face, x, y, (uint8_t)(11 + (n % 4)));
          else if (y == 2 && edge != 3) putTex(BLOCK_GRASS, face, x, y, (uint8_t)(10 + (n % 3)));
          else if (y >= 3) putTex(BLOCK_GRASS, face, x, y, (uint8_t)(4 + (n % 5)));
        } else {
          uint8_t t = (uint8_t)(4 + (n % 7));
          if ((n & 31) == 0) t = 12;
          putTex(BLOCK_GRASS, face, x, y, t);
        }

        if (face == FACE_XN || face == FACE_XP || face == FACE_ZN || face == FACE_ZP) {
          bool seam = ((x + ((y / 2) & 1) * 2) % 4 == 0) || (y == 3);
          uint8_t t = seam ? 2 : (uint8_t)(5 + (n % 4) + ((x / 4 + y / 4) & 1));
          putTex(BLOCK_COBBLE, face, x, y, t);
        }

        uint8_t coalCell = texNoise(x >> 1, y >> 1, 211 + face);
        if ((coalCell % 7) == 0) {
          putTex(BLOCK_COAL, face, x, y, (uint8_t)(coalCell & 3));
        } else {
          putTex(BLOCK_COAL, face, x, y, (uint8_t)(5 + (n % 6)));
        }

        if (face == FACE_XN || face == FACE_XP || face == FACE_ZN || face == FACE_ZP) {
          uint8_t t;
          if (x == 2 || x == 5) t = 2;
          else t = (uint8_t)(5 + (n % 3) + (x & 1));
          putTex(BLOCK_LOG, face, x, y, t);
        } else {
          float dx = (float)x - 3.5f;
          float dy = (float)y - 3.5f;
          float r2 = dx * dx + dy * dy;
          uint8_t t;
          if (r2 < 1.3f) t = 13;
          else if (r2 < 4.0f) t = (r2 < 2.5f) ? 4 : 10;
          else if (r2 < 9.0f) t = (r2 < 6.5f) ? 5 : 11;
          else if (r2 < 15.0f) t = 3;
          else t = 8;
          if ((n & 7) == 0) t = (uint8_t)(t > 6 ? t - 1 : t + 1);
          putTex(BLOCK_LOG, face, x, y, t);
        }

        uint8_t leafCell = texNoise(x >> 1, y >> 1, 307 + face);
        if ((leafCell % 5) == 0) putTex(BLOCK_LEAVES, face, x, y, 2);
        else {
          uint8_t t = (uint8_t)(5 + (n % 7));
          if ((n & 15) == 0) t = 13;
          putTex(BLOCK_LEAVES, face, x, y, t);
        }

        if ((n & 15) == 0) putTex(BLOCK_SAND, face, x, y, 12);
        else putTex(BLOCK_SAND, face, x, y, (uint8_t)(6 + (n % 5)));

        bool boardSeam = (y % 4) == 3;
        int board = y / 4;
        bool vertSeam = ((board == 0 && x == 3) || (board == 1 && x == 6));
        if (boardSeam) putTex(BLOCK_PLANKS, face, x, y, 2);
        else if (vertSeam) putTex(BLOCK_PLANKS, face, x, y, 3);
        else putTex(BLOCK_PLANKS, face, x, y, (uint8_t)(5 + (n % 4) + board));
      }
    }
  }
}

void buildPalettes() {
  for (int face = 0; face < FACE_COUNT; ++face) {
    float sh = FACE_SHADE[face];
    uint16_t ramp[16];

    if (face == FACE_XN || face == FACE_XP || face == FACE_ZN || face == FACE_ZP) {
      buildRamp(ramp, DIRT_BASE, sh, 0, 10, 0.55f, 1.15f);
      buildRamp(ramp, GRASS_TOP, sh, 10, 6, 0.72f, 1.12f);
      bakePalette(BLOCK_GRASS, face, ramp);
    } else if (face == FACE_YP) {
      buildRamp(ramp, GRASS_TOP, sh, 0, 16, 0.55f, 1.22f);
      bakePalette(BLOCK_GRASS, face, ramp);
    } else {
      buildRamp(ramp, DIRT_BASE, sh, 0, 16, 0.55f, 1.22f);
      bakePalette(BLOCK_GRASS, face, ramp);
    }

    buildRamp(ramp, DIRT_BASE, sh, 0, 16, 0.55f, 1.22f);
    bakePalette(BLOCK_DIRT, face, ramp);

    buildRamp(ramp, STONE_BASE, sh, 0, 16, 0.55f, 1.22f);
    bakePalette(BLOCK_STONE, face, ramp);

    buildRamp(ramp, COBBLE_BASE, sh, 0, 16, 0.50f, 1.20f);
    bakePalette(BLOCK_COBBLE, face, ramp);

    Rgb charcoal = {38, 38, 44};
    buildRamp(ramp, charcoal, sh, 0, 4, 0.55f, 1.05f);
    buildRamp(ramp, STONE_BASE, sh, 4, 12, 0.55f, 1.22f);
    bakePalette(BLOCK_COAL, face, ramp);

    if (face == FACE_XN || face == FACE_XP || face == FACE_ZN || face == FACE_ZP) {
      buildRamp(ramp, LOG_SIDE, sh, 0, 16, 0.50f, 1.20f);
    } else {
      buildRamp(ramp, LOG_TOP, sh, 0, 16, 0.55f, 1.22f);
    }
    bakePalette(BLOCK_LOG, face, ramp);

    buildRamp(ramp, LEAVES_BASE, sh, 0, 16, 0.42f, 1.20f);
    bakePalette(BLOCK_LEAVES, face, ramp);

    buildRamp(ramp, SAND_BASE, sh, 0, 16, 0.60f, 1.20f);
    bakePalette(BLOCK_SAND, face, ramp);

    buildRamp(ramp, PLANKS_BASE, sh, 0, 16, 0.55f, 1.20f);
    bakePalette(BLOCK_PLANKS, face, ramp);
  }
}

}

uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return pack565(r, g, b);
}

uint16_t brighten565(uint16_t c, uint8_t add) {
  int r = (int)(((c >> 11) & 0x1F) << 3) + add;
  int g = (int)(((c >> 5) & 0x3F) << 2) + add;
  int b = (int)((c & 0x1F) << 3) + add;
  if (r > 255) r = 255;
  if (g > 255) g = 255;
  if (b > 255) b = 255;
  return pack565((uint8_t)r, (uint8_t)g, (uint8_t)b);
}

void initBlockLook() {
  blockUiColor[BLOCK_AIR] = pack565(18, 20, 24);
  blockUiColor[BLOCK_GRASS] = pack565(92, 166, 74);
  blockUiColor[BLOCK_DIRT] = pack565(134, 96, 67);
  blockUiColor[BLOCK_STONE] = pack565(128, 132, 138);
  blockUiColor[BLOCK_COBBLE] = pack565(116, 118, 124);
  blockUiColor[BLOCK_COAL] = pack565(42, 42, 48);
  blockUiColor[BLOCK_LOG] = pack565(118, 88, 54);
  blockUiColor[BLOCK_LEAVES] = pack565(58, 136, 54);
  blockUiColor[BLOCK_SAND] = pack565(214, 198, 132);
  blockUiColor[BLOCK_PLANKS] = pack565(176, 134, 84);

  buildPalettes();
  buildTextures();
}

}
