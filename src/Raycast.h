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

// Eye cell and per-axis boundary distances; constant for all rays in a frame.
struct RayOrigin {
  int x, y, z;
  int idx;
  float toNegX, toPosX;
  float toNegY, toPosY;
  float toNegZ, toPosZ;
};

// Per-axis DDA state. X/Z axes change per pixel; the Y axis is shared by a row.
struct RayAxis {
  float tDelta;
  float tMax;
  int step;
  int idxStep;
};

inline RayOrigin makeRayOrigin(float ox, float oy, float oz) {
  RayOrigin o;
  o.x = (int)floorf(ox);
  o.y = (int)floorf(oy);
  o.z = (int)floorf(oz);
  o.idx = worldIndex(o.x, o.y, o.z);

  float fx = ox - (float)o.x;
  float fy = oy - (float)o.y;
  float fz = oz - (float)o.z;
  o.toNegX = fx;
  o.toPosX = 1.0f - fx;
  o.toNegY = fy;
  o.toPosY = 1.0f - fy;
  o.toNegZ = fz;
  o.toPosZ = 1.0f - fz;
  return o;
}

inline RayAxis makeRayAxis(float dir, float toNeg, float toPos, int idxUnit) {
  RayAxis a;
  a.step = (dir >= 0.0f) ? 1 : -1;
  a.idxStep = a.step * idxUnit;
  float ad = fabsf(dir);
  a.tDelta = (ad > 1e-6f) ? (1.0f / ad) : 1e30f;
  a.tMax = ((dir > 0.0f) ? toPos : toNeg) * a.tDelta;
  return a;
}

inline bool traceRay(const RayOrigin &o,
                     const RayAxis &ax, const RayAxis &ay, const RayAxis &az,
                     float maxDist, RayHit &out) {
  int x = o.x;
  int y = o.y;
  int z = o.z;
  int idx = o.idx;

  // Check the starting cell too; the eye is virtually always in air.
  if ((unsigned)x >= (unsigned)WORLD_W || (unsigned)z >= (unsigned)WORLD_D ||
      y >= WORLD_H) {
    out.hit = false;
    return false;
  }
  uint8_t b = worldData[idx];
  if (b != BLOCK_AIR) {
    out.hit = true;
    out.block = b;
    out.face = FACE_ZP;
    out.bx = (int16_t)x;
    out.by = (int16_t)y;
    out.bz = (int16_t)z;
    out.dist = 0.0f;
    return true;
  }

  const int stepX = ax.step;
  const int stepY = ay.step;
  const int stepZ = az.step;
  const int idxStepX = ax.idxStep;
  const int idxStepY = ay.idxStep;
  const int idxStepZ = az.idxStep;
  const uint8_t faceX = (stepX > 0) ? FACE_XN : FACE_XP;
  const uint8_t faceY = (stepY > 0) ? FACE_YN : FACE_YP;
  const uint8_t faceZ = (stepZ > 0) ? FACE_ZN : FACE_ZP;
  const float tDeltaX = ax.tDelta;
  const float tDeltaY = ay.tDelta;
  const float tDeltaZ = az.tDelta;
  float tMaxX = ax.tMax;
  float tMaxY = ay.tMax;
  float tMaxZ = az.tMax;

  // Each branch steps one axis, bounds-checks it, and tests the new cell at
  // once; the stepped axis' tMax is the hit distance. Termination: the
  // smallest tMax always grows by its tDelta, so maxDist is always passed.
  for (;;) {
    if (tMaxX < tMaxY) {
      if (tMaxX < tMaxZ) {
        if (tMaxX > maxDist) break;
        x += stepX;
        if ((unsigned)x >= (unsigned)WORLD_W) break;
        idx += idxStepX;
        b = worldData[idx];
        if (b != BLOCK_AIR) {
          out.hit = true;
          out.block = b;
          out.face = faceX;
          out.bx = (int16_t)x;
          out.by = (int16_t)y;
          out.bz = (int16_t)z;
          out.dist = tMaxX;
          return true;
        }
        tMaxX += tDeltaX;
      } else {
        if (tMaxZ > maxDist) break;
        z += stepZ;
        if ((unsigned)z >= (unsigned)WORLD_D) break;
        idx += idxStepZ;
        b = worldData[idx];
        if (b != BLOCK_AIR) {
          out.hit = true;
          out.block = b;
          out.face = faceZ;
          out.bx = (int16_t)x;
          out.by = (int16_t)y;
          out.bz = (int16_t)z;
          out.dist = tMaxZ;
          return true;
        }
        tMaxZ += tDeltaZ;
      }
    } else {
      if (tMaxY < tMaxZ) {
        if (tMaxY > maxDist) break;
        y += stepY;
        // y < 0 lands in the stone border fillBorder() leaves at the bottom.
        if (y >= WORLD_H) break;
        idx += idxStepY;
        b = worldData[idx];
        if (b != BLOCK_AIR) {
          out.hit = true;
          out.block = b;
          out.face = faceY;
          out.bx = (int16_t)x;
          out.by = (int16_t)y;
          out.bz = (int16_t)z;
          out.dist = tMaxY;
          return true;
        }
        tMaxY += tDeltaY;
      } else {
        if (tMaxZ > maxDist) break;
        z += stepZ;
        if ((unsigned)z >= (unsigned)WORLD_D) break;
        idx += idxStepZ;
        b = worldData[idx];
        if (b != BLOCK_AIR) {
          out.hit = true;
          out.block = b;
          out.face = faceZ;
          out.bx = (int16_t)x;
          out.by = (int16_t)y;
          out.bz = (int16_t)z;
          out.dist = tMaxZ;
          return true;
        }
        tMaxZ += tDeltaZ;
      }
    }
  }

  out.hit = false;
  return false;
}

inline bool traceRay(float ox, float oy, float oz,
                     float dx, float dy, float dz,
                     float maxDist, RayHit &out) {
  RayOrigin o = makeRayOrigin(ox, oy, oz);
  RayAxis ax = makeRayAxis(dx, o.toNegX, o.toPosX, 1);
  RayAxis ay = makeRayAxis(dy, o.toNegY, o.toPosY, PW);
  RayAxis az = makeRayAxis(dz, o.toNegZ, o.toPosZ, WORLD_LAYER);
  return traceRay(o, ax, ay, az, maxDist, out);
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
