#pragma once

#include "Config.h"

namespace cc {

static constexpr int PAD = 1;
static constexpr int PW = WORLD_W + PAD * 2;
static constexpr int PH = WORLD_H + PAD * 2;
static constexpr int PD = WORLD_D + PAD * 2;
static constexpr int WORLD_LAYER = PW * PH;
static constexpr int WORLD_SIZE = PW * PH * PD;

extern uint8_t worldData[WORLD_SIZE];
// Upper bound on solid block y; stale-high after breaking is safe.
extern int maxSolidY;

void generateWorld(uint32_t seed);
int getSpawnY();
int getWorldSeed();

inline int worldIndex(int x, int y, int z) {
  return (x + PAD) + (y + PAD) * PW + (z + PAD) * WORLD_LAYER;
}

inline bool inWorld(int x, int y, int z) {
  return x >= 0 && x < WORLD_W && y >= 0 && y < WORLD_H && z >= 0 && z < WORLD_D;
}

inline uint8_t getBlock(int x, int y, int z) {
  if (y < 0) return BLOCK_STONE;
  if (y >= WORLD_H) return BLOCK_AIR;
  if (x < 0 || x >= WORLD_W || z < 0 || z >= WORLD_D) return BLOCK_STONE;
  return worldData[worldIndex(x, y, z)];
}

inline bool isSolid(uint8_t b) {
  return b != BLOCK_AIR;
}

inline void setBlock(int x, int y, int z, uint8_t b) {
  if (!inWorld(x, y, z)) return;
  int idx = worldIndex(x, y, z);
  uint8_t old = worldData[idx];
  if (old == b) return;
  worldData[idx] = b;
  if (old == BLOCK_AIR && y > maxSolidY) maxSolidY = y;
}

}
