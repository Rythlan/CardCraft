#include "World.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace cc {

uint8_t worldPacked[WORLD_PACKED_SIZE];
int worldW = WORLD_W_LARGE;
int worldD = WORLD_D_LARGE;
int maxSolidY = 0;

namespace {

const uint8_t PERM[256] = {
  151,160,137,91,90,15,131,13,201,95,96,53,194,233,7,225,
  140,36,103,30,69,142,8,99,37,240,21,10,23,190,6,148,
  247,120,234,75,0,26,197,62,94,252,219,203,117,35,11,32,
  57,177,33,88,237,149,56,87,174,20,125,136,171,168,68,175,
  74,165,71,134,139,48,27,166,77,146,158,231,83,111,229,122,
  60,211,133,230,220,105,92,41,55,46,245,40,244,102,143,54,
  65,25,63,161,1,216,80,73,209,76,132,187,208,89,18,169,
  200,196,135,130,116,188,159,86,164,100,109,198,173,186,3,64,
  52,217,226,250,124,123,5,202,38,147,118,126,255,82,85,212,
  207,206,59,227,47,16,58,17,182,189,28,42,223,183,170,213,
  119,248,152,2,44,154,163,70,221,153,101,155,167,43,172,9,
  129,22,39,253,19,98,108,110,79,113,224,232,178,185,112,104,
  218,246,97,228,251,34,242,193,238,210,144,12,191,179,162,241,
  81,51,145,235,249,14,239,107,49,192,214,31,181,199,106,157,
  184,84,204,176,115,121,50,45,127,4,150,254,138,236,205,93,
  222,114,67,29,24,72,243,141,128,195,78,66,215,61,156,180
};

uint32_t g_seed = 1;
int g_spawnY = 16;

// Generation scratch, freed after generateWorld().
uint8_t *heights = nullptr;

int cgW = 0;
int cgH = 0;
int cgD = 0;
int cgLayer = 0;
uint8_t *caveGrid = nullptr;

inline uint32_t hash32(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

inline uint32_t hashCoord(int x, int y, int z) {
  return hash32(((uint32_t)x * 73856093U) ^
                ((uint32_t)y * 19349663U) ^
                ((uint32_t)z * 83492791U) ^ g_seed);
}

inline float fade(float t) {
  return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

inline float lerp(float a, float b, float t) {
  return a + t * (b - a);
}

inline float grad2(int h, float x, float y) {
  switch (h & 7) {
    case 0: return x + y;
    case 1: return -x + y;
    case 2: return x - y;
    case 3: return -x - y;
    case 4: return x;
    case 5: return -x;
    case 6: return y;
    default: return -y;
  }
}

float perlin2(float x, float y) {
  int xi = ((int)floorf(x)) & 255;
  int yi = ((int)floorf(y)) & 255;
  float xf = x - floorf(x);
  float yf = y - floorf(y);
  float u = fade(xf);
  float v = fade(yf);
  int aa = PERM[(PERM[xi] + yi) & 255];
  int ab = PERM[(PERM[xi] + yi + 1) & 255];
  int ba = PERM[(PERM[(xi + 1) & 255] + yi) & 255];
  int bb = PERM[(PERM[(xi + 1) & 255] + yi + 1) & 255];
  float x1 = lerp(grad2(aa, xf, yf), grad2(ba, xf - 1.0f, yf), u);
  float x2 = lerp(grad2(ab, xf, yf - 1.0f), grad2(bb, xf - 1.0f, yf - 1.0f), u);
  return lerp(x1, x2, v);
}

float fbm2(float x, float y, int octaves) {
  float sum = 0.0f;
  float amp = 1.0f;
  float freq = 1.0f;
  float norm = 0.0f;
  for (int i = 0; i < octaves; ++i) {
    sum += perlin2(x * freq, y * freq) * amp;
    norm += amp;
    amp *= 0.5f;
    freq *= 2.0f;
  }
  return sum / norm;
}

inline float valueNoise3D(float x, float y, float z) {
  int xi = (int)floorf(x);
  int yi = (int)floorf(y);
  int zi = (int)floorf(z);
  float xf = x - xi;
  float yf = y - yi;
  float zf = z - zi;
  float u = fade(xf);
  float v = fade(yf);
  float w = fade(zf);
  float c000 = (hashCoord(xi,     yi,     zi    ) & 1023) * (1.0f / 1023.0f);
  float c100 = (hashCoord(xi + 1, yi,     zi    ) & 1023) * (1.0f / 1023.0f);
  float c010 = (hashCoord(xi,     yi + 1, zi    ) & 1023) * (1.0f / 1023.0f);
  float c110 = (hashCoord(xi + 1, yi + 1, zi    ) & 1023) * (1.0f / 1023.0f);
  float c001 = (hashCoord(xi,     yi,     zi + 1) & 1023) * (1.0f / 1023.0f);
  float c101 = (hashCoord(xi + 1, yi,     zi + 1) & 1023) * (1.0f / 1023.0f);
  float c011 = (hashCoord(xi,     yi + 1, zi + 1) & 1023) * (1.0f / 1023.0f);
  float c111 = (hashCoord(xi + 1, yi + 1, zi + 1) & 1023) * (1.0f / 1023.0f);
  float x00 = lerp(c000, c100, u);
  float x10 = lerp(c010, c110, u);
  float x01 = lerp(c001, c101, u);
  float x11 = lerp(c011, c111, u);
  return lerp(lerp(x00, x10, v), lerp(x01, x11, v), w);
}

float caveSample(int x, int y, int z) {
  float n1 = valueNoise3D(x * 0.100f + 13.7f, y * 0.130f + 4.2f, z * 0.100f - 7.1f);
  float n2 = valueNoise3D(x * 0.055f - 21.3f, y * 0.075f + 9.8f, z * 0.055f + 16.4f);
  return n1 * 0.68f + n2 * 0.32f;
}

inline int cgridIndex(int x, int y, int z) {
  return x + y * cgW + z * cgLayer;
}

int terrainHeightAt(int x, int z) {
  float fx = (float)x + (float)(g_seed & 255);
  float fz = (float)z + (float)((g_seed >> 8) & 255);
  float n1 = fbm2(fx * 0.035f + 17.3f, fz * 0.035f - 9.1f, 4);
  float n2 = fbm2((fx + 113.0f) * 0.085f, (fz - 71.0f) * 0.085f, 3);
  float h = 14.5f + n1 * 9.0f + n2 * 3.0f;
  int hi = (int)lroundf(h);
  if (hi < 6) hi = 6;
  if (hi > WORLD_H - 10) hi = WORLD_H - 10;
  return hi;
}

float sampleCave(int x, int y, int z) {
  float fx = x * 0.5f;
  float fy = y * 0.5f;
  float fz = z * 0.5f;
  int ix = (int)fx;
  int iy = (int)fy;
  int iz = (int)fz;
  float tx = fx - ix;
  float ty = fy - iy;
  float tz = fz - iz;

  int i000 = cgridIndex(ix,     iy,     iz    );
  int i100 = i000 + 1;
  int i010 = i000 + cgW;
  int i110 = i010 + 1;
  int i001 = i000 + cgLayer;
  int i101 = i001 + 1;
  int i011 = i001 + cgW;
  int i111 = i011 + 1;

  float x00 = lerp(caveGrid[i000], caveGrid[i100], tx);
  float x10 = lerp(caveGrid[i010], caveGrid[i110], tx);
  float x01 = lerp(caveGrid[i001], caveGrid[i101], tx);
  float x11 = lerp(caveGrid[i011], caveGrid[i111], tx);
  float y0 = lerp(x00, x10, ty);
  float y1 = lerp(x01, x11, ty);
  return lerp(y0, y1, tz) * (1.0f / 255.0f);
}

void buildCaveGrid() {
  for (int z = 0; z < cgD; ++z) {
    for (int y = 0; y < cgH; ++y) {
      for (int x = 0; x < cgW; ++x) {
        float d = caveSample(x * 2, y * 2, z * 2);
        int v = (int)(d * 255.0f);
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        caveGrid[cgridIndex(x, y, z)] = (uint8_t)v;
      }
    }
  }
}

bool isCave(int x, int y, int z, int surface) {
  if (y < 3 || y >= surface - 1) return false;
  int dx = x - worldW / 2;
  int dz = z - worldD / 2;
  if (dx * dx + dz * dz < 25) return false;
  float threshold = 0.635f + ((y >= surface - 5) ? 0.08f : 0.0f);
  return sampleCave(x, y, z) > threshold;
}

void generateTree(int cx, int cy, int cz, int trunkH) {
  int top = cy + trunkH - 1;
  for (int y = 0; y < trunkH; ++y) {
    setBlock(cx, cy + y, cz, BLOCK_LOG);
  }
  for (int dy = -2; dy <= 1; ++dy) {
    int y = top + dy;
    int radius = (dy <= -2) ? 2 : (dy == 1 ? 1 : 2);
    for (int dz = -radius; dz <= radius; ++dz) {
      for (int dx = -radius; dx <= radius; ++dx) {
        if (dx == 0 && dz == 0 && y <= top) continue;
        if (radius == 2 && abs(dx) == 2 && abs(dz) == 2) {
          if ((hashCoord(cx + dx, y, cz + dz) & 3) != 0) continue;
        }
        int bx = cx + dx;
        int by = y;
        int bz = cz + dz;
        if (inWorld(bx, by, bz) && getBlock(bx, by, bz) == BLOCK_AIR) {
          setBlock(bx, by, bz, BLOCK_LEAVES);
        }
      }
    }
  }
  if (inWorld(cx, top + 2, cz) && getBlock(cx, top + 2, cz) == BLOCK_AIR) {
    setBlock(cx, top + 2, cz, BLOCK_LEAVES);
  }
}

bool canGenerateTree(int cx, int cy, int cz) {
  if (cx < 3 || cx >= worldW - 3 || cz < 3 || cz >= worldD - 3) return false;
  if (cy < 1 || cy + 8 >= WORLD_H) return false;
  if (getBlock(cx, cy - 1, cz) != BLOCK_GRASS) return false;
  int dx = cx - worldW / 2;
  int dz = cz - worldD / 2;
  if (dx * dx + dz * dz < 36) return false;
  for (int y = 0; y < 7; ++y) {
    for (int z = -2; z <= 2; ++z) {
      for (int x = -2; x <= 2; ++x) {
        uint8_t b = getBlock(cx + x, cy + y, cz + z);
        if (b != BLOCK_AIR && b != BLOCK_LEAVES) return false;
      }
    }
  }
  return true;
}

void generateTrees() {
  for (int z = 3; z < worldD - 3; z += 5) {
    for (int x = 3; x < worldW - 3; x += 5) {
      uint32_t h = hashCoord(x, 0, z);
      if ((h & 1) != 0) continue;
      int jx = (int)((h >> 4) & 1) - (int)((h >> 5) & 1);
      int jz = (int)((h >> 6) & 1) - (int)((h >> 7) & 1);
      int tx = x + jx;
      int tz = z + jz;
      int ty = heights[tx + tz * worldW] + 1;
      if (canGenerateTree(tx, ty, tz)) {
        int trunkH = 4 + (int)((h >> 9) & 1);
        generateTree(tx, ty, tz, trunkH);
      }
    }
  }
}

void fillBorder() {
  for (int z = -1; z <= worldD; ++z) {
    for (int y = -1; y <= WORLD_H; ++y) {
      for (int x = -1; x <= worldW; ++x) {
        bool outside = x < 0 || x >= worldW || z < 0 || z >= worldD;
        if (outside || y >= WORLD_H) {
          storeWorldBlock(worldIndex(x, y, z), BLOCK_BOUNDARY);
        } else if (y < 0) {
          storeWorldBlock(worldIndex(x, y, z), BLOCK_STONE);
        }
      }
    }
  }
}

}

void generateWorld(uint32_t seed, WorldSize size) {
  g_seed = seed ? seed : 1;
  bool large = size == WorldSize::Large;
  worldW = large ? WORLD_W_LARGE : WORLD_W_LEGACY;
  worldD = large ? WORLD_D_LARGE : WORLD_D_LEGACY;
  memset(worldPacked, 0, sizeof(worldPacked));
  maxSolidY = 0;
  cgW = worldW / 2 + 1;
  cgH = WORLD_H / 2 + 1;
  cgD = worldD / 2 + 1;
  cgLayer = cgW * cgH;
  heights = (uint8_t *)malloc(worldW * worldD);
  caveGrid = (uint8_t *)malloc(cgW * cgH * cgD);
  if (!heights || !caveGrid) {
    // OOM; leave the world empty.
    free(heights);
    free(caveGrid);
    heights = nullptr;
    caveGrid = nullptr;
    return;
  }
  for (int z = 0; z < worldD; ++z) {
    for (int x = 0; x < worldW; ++x) {
      heights[x + z * worldW] = (uint8_t)terrainHeightAt(x, z);
    }
  }
  buildCaveGrid();

  for (int z = 0; z < worldD; ++z) {
    for (int x = 0; x < worldW; ++x) {
      int h = heights[x + z * worldW];
      bool sandy = h <= 12;
      for (int y = 0; y <= h; ++y) {
        uint8_t b;
        if (y == 0 || y == 1) {
          b = BLOCK_STONE;
        } else if (y < h - 3) {
          b = BLOCK_STONE;
        } else if (y < h) {
          b = sandy ? BLOCK_SAND : BLOCK_DIRT;
        } else {
          b = sandy ? BLOCK_SAND : BLOCK_GRASS;
        }
        if (b == BLOCK_STONE && y > 2 && y < h - 4) {
          if ((hashCoord(x >> 1, y >> 1, z >> 1) % 113) == 0) {
            b = BLOCK_COAL;
          }
        }
        setBlock(x, y, z, b);
      }
      for (int y = 3; y <= h; ++y) {
        if (isCave(x, y, z, h)) {
          setBlock(x, y, z, BLOCK_AIR);
        }
      }
    }
  }

  generateTrees();
  fillBorder();
  g_spawnY = heights[worldW / 2 + (worldD / 2) * worldW];
  free(heights);
  heights = nullptr;
  free(caveGrid);
  caveGrid = nullptr;
}

int getSpawnY() {
  return g_spawnY;
}

int getWorldSeed() {
  return (int)g_seed;
}

}
