#pragma once

#include "Config.h"

namespace cc {

enum class WorldSize : uint8_t { Legacy, Large };

static constexpr int PAD = 1;
static constexpr int PW = WORLD_MAX_W + PAD * 2;
static constexpr int PH = WORLD_H + PAD * 2;
static constexpr int PD = WORLD_MAX_D + PAD * 2;
static constexpr int WORLD_LAYER = PW * PH;
static constexpr int WORLD_VOXELS = WORLD_LAYER * PD;
static constexpr int WORLD_PACKED_SIZE = WORLD_VOXELS / 2;

extern uint8_t worldPacked[WORLD_PACKED_SIZE];
extern int worldW;
extern int worldD;
// Upper bound on solid block y; stale-high after breaking is safe.
extern int maxSolidY;

void generateWorld(uint32_t seed, WorldSize size);
int getSpawnY();
int getWorldSeed();

inline int worldIndex(int x, int y, int z) {
  return (x + PAD) + (y + PAD) * PW + (z + PAD) * WORLD_LAYER;
}

inline uint8_t worldBlockAt(int idx) {
  return (uint8_t)((worldPacked[idx >> 1] >> ((idx & 1) << 2)) & 0x0F);
}

inline bool solidBlockAt(int idx, uint8_t &b) {
  uint8_t byte = worldPacked[idx >> 1];
  if (byte == 0) return false;
  if (idx & 1) b = (uint8_t)(byte >> 4);
  else b = (uint8_t)(byte & 0x0F);
  return b != BLOCK_AIR;
}

inline void storeWorldBlock(int idx, uint8_t b) {
  uint8_t &byte = worldPacked[idx >> 1];
  uint8_t shift = (uint8_t)((idx & 1) << 2);
  byte = (uint8_t)((byte & ~(0x0F << shift)) | ((b & 0x0F) << shift));
}

inline bool inWorld(int x, int y, int z) {
  return x >= 0 && x < worldW && y >= 0 && y < WORLD_H && z >= 0 && z < worldD;
}

inline uint8_t getBlock(int x, int y, int z) {
  if (y < 0) return BLOCK_STONE;
  if (y >= WORLD_H) return BLOCK_AIR;
  if (x < 0 || x >= worldW || z < 0 || z >= worldD) return BLOCK_STONE;
  return worldBlockAt(worldIndex(x, y, z));
}

inline bool isSolid(uint8_t b) {
  return b != BLOCK_AIR;
}

inline void setBlock(int x, int y, int z, uint8_t b) {
  if (!inWorld(x, y, z)) return;
  int idx = worldIndex(x, y, z);
  uint8_t old = worldBlockAt(idx);
  if (old == b) return;
  storeWorldBlock(idx, b);
  if (old == BLOCK_AIR && y > maxSolidY) maxSolidY = y;
}

}
