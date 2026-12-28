#pragma once

#include "World.h"

#include <math.h>

namespace cc {

struct RayHit {
  bool hit;
  uint8_t block;
  uint8_t face;
  int16_t bx, by, bz;
  float dist;
};

inline bool traceRay(float ox, float oy, float oz,
                     float dx, float dy, float dz,
                     float maxDist, RayHit &out) {
  int x = (int)floorf(ox);
  int y = (int)floorf(oy);
  int z = (int)floorf(oz);

  int stepX = (dx >= 0.0f) ? 1 : -1;
  int stepY = (dy >= 0.0f) ? 1 : -1;
  int stepZ = (dz >= 0.0f) ? 1 : -1;

  float tDeltaX = (fabsf(dx) > 1e-6f) ? fabsf(1.0f / dx) : 1e30f;
  float tDeltaY = (fabsf(dy) > 1e-6f) ? fabsf(1.0f / dy) : 1e30f;
  float tDeltaZ = (fabsf(dz) > 1e-6f) ? fabsf(1.0f / dz) : 1e30f;

  float tMaxX = ((dx > 0.0f) ? ((float)x + 1.0f - ox) : (ox - (float)x)) * tDeltaX;
  float tMaxY = ((dy > 0.0f) ? ((float)y + 1.0f - oy) : (oy - (float)y)) * tDeltaY;
  float tMaxZ = ((dz > 0.0f) ? ((float)z + 1.0f - oz) : (oz - (float)z)) * tDeltaZ;

  int idx = worldIndex(x, y, z);
  int idxStepX = stepX;
  int idxStepY = stepY * PW;
  int idxStepZ = stepZ * WORLD_LAYER;

  uint8_t face = FACE_ZP;
  float t = 0.0f;

  for (int i = 0; i < 160; ++i) {
    if ((unsigned)x >= (unsigned)WORLD_W || (unsigned)z >= (unsigned)WORLD_D ||
        y >= WORLD_H) {
      return false;
    }
    uint8_t b = worldData[idx];
    if (b != BLOCK_AIR) {
      out.hit = true;
      out.block = b;
      out.face = face;
      out.bx = (int16_t)x;
      out.by = (int16_t)y;
      out.bz = (int16_t)z;
      out.dist = t;
      return true;
    }

    if (tMaxX < tMaxY) {
      if (tMaxX < tMaxZ) {
        x += stepX;
        idx += idxStepX;
        t = tMaxX;
        tMaxX += tDeltaX;
        face = (stepX > 0) ? FACE_XN : FACE_XP;
      } else {
        z += stepZ;
        idx += idxStepZ;
        t = tMaxZ;
        tMaxZ += tDeltaZ;
        face = (stepZ > 0) ? FACE_ZN : FACE_ZP;
      }
    } else {
      if (tMaxY < tMaxZ) {
        y += stepY;
        idx += idxStepY;
        t = tMaxY;
        tMaxY += tDeltaY;
        face = (stepY > 0) ? FACE_YN : FACE_YP;
      } else {
        z += stepZ;
        idx += idxStepZ;
        t = tMaxZ;
        tMaxZ += tDeltaZ;
        face = (stepZ > 0) ? FACE_ZN : FACE_ZP;
      }
    }

    if (t > maxDist) break;
  }

  out.hit = false;
  return false;
}

inline void previousCell(const RayHit &h, int &px, int &py, int &pz) {
  px = h.bx;
  py = h.by;
  pz = h.bz;
  switch (h.face) {
    case FACE_XN: --px; break;
    case FACE_XP: ++px; break;
    case FACE_YN: --py; break;
    case FACE_YP: ++py; break;
    case FACE_ZN: --pz; break;
    default: ++pz; break;
  }
}

}
