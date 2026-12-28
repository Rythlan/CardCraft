#include "Renderer.h"

#include "BlockLook.h"
#include "World.h"

#include <math.h>
#include <string.h>

namespace cc {

namespace {

float g_tanHalfX;
float g_tanHalfY;
float g_colStep;
float g_fogScale;

inline uint16_t mixRgb565(uint16_t a, uint16_t b, float t) {
  float ar = (float)((a >> 11) & 0x1F);
  float ag = (float)((a >> 5) & 0x3F);
  float ab = (float)(a & 0x1F);
  float br = (float)((b >> 11) & 0x1F);
  float bg = (float)((b >> 5) & 0x3F);
  float bb = (float)(b & 0x1F);
  int r = (int)(ar + (br - ar) * t + 0.5f);
  int g = (int)(ag + (bg - ag) * t + 0.5f);
  int bl = (int)(ab + (bb - ab) * t + 0.5f);
  if (r < 0) r = 0;
  if (r > 31) r = 31;
  if (g < 0) g = 0;
  if (g > 63) g = 63;
  if (bl < 0) bl = 0;
  if (bl > 31) bl = 31;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

uint16_t shadeHit(const RayHit &h, float ox, float oy, float oz,
                  float dx, float dy, float dz, const RayHit &target) {
  uint8_t f = h.face;
  float t = h.dist;
  int tx, ty;

  if (f <= FACE_XP) {
    float hz = oz + dz * t;
    float hy = oy + dy * t;
    tx = ((int)(hz * 8.0f)) & 7;
    ty = 7 - (((int)(hy * 8.0f)) & 7);
  } else if (f <= FACE_YP) {
    float hx = ox + dx * t;
    float hz = oz + dz * t;
    tx = ((int)(hx * 8.0f)) & 7;
    ty = ((int)(hz * 8.0f)) & 7;
  } else {
    float hx = ox + dx * t;
    float hy = oy + dy * t;
    tx = ((int)(hx * 8.0f)) & 7;
    ty = 7 - (((int)(hy * 8.0f)) & 7);
  }

  int fog = 0;
  if (t > FOG_START) {
    fog = (int)((t - FOG_START) * g_fogScale);
    if (fog >= FOG_LEVELS) fog = FOG_LEVELS - 1;
  }

  uint8_t tone = blockTextures[h.block][f][ty * 8 + tx];
  uint16_t c = blockPalettes[h.block][f][fog][tone];

  if (target.hit && h.bx == target.bx && h.by == target.by &&
      h.bz == target.bz && h.face == target.face) {
    c = fb565(brighten565(fb565(c), 36));
  }
  return c;
}

}

void initRenderer() {
  float fov = FOV_X_DEG * 0.01745329252f;
  g_tanHalfX = tanf(fov * 0.5f);
  float aspect = (float)RENDER_W / (float)RENDER_H;
  g_tanHalfY = g_tanHalfX / aspect;
  g_colStep = (2.0f * g_tanHalfX) / (float)RENDER_W;
  g_fogScale = (float)(FOG_LEVELS - 1) / (MAX_RAY_DIST - FOG_START);
}

uint16_t skyColorForDirY(float dy) {
  uint16_t horizon = rgb565(132, 184, 224);
  if (dy >= 0.0f) {
    uint16_t zenith = rgb565(58, 112, 184);
    float k = dy;
    if (k > 1.0f) k = 1.0f;
    k = sqrtf(k);
    return mixRgb565(horizon, zenith, k);
  }
  uint16_t voidColor = rgb565(30, 32, 34);
  float k = -dy * 3.0f;
  if (k > 1.0f) k = 1.0f;
  return mixRgb565(horizon, voidColor, k);
}

void renderScene(const Player &p, const RayHit &target, uint16_t *fb) {
  float ox = p.x;
  float oy = p.y + EYE_HEIGHT;
  float oz = p.z;

  float cp = cosf(p.pitch);
  float sp = sinf(p.pitch);
  float sy = sinf(p.yaw);
  float cy = cosf(p.yaw);

  float fx = sy * cp;
  float fy = sp;
  float fz = cy * cp;

  float rx = cy;
  float rz = -sy;

  float ux = -sy * sp;
  float uy = cp;
  float uz = -cy * sp;

  float xStepX = rx * g_colStep;
  float xStepZ = rz * g_colStep;
  float tanY = g_tanHalfY;

  for (int py = 0; py < RENDER_H; ++py) {
    float ny = 1.0f - (2.0f * ((float)py + 0.5f) / (float)RENDER_H);
    float dirY = fy + uy * tanY * ny;
    uint16_t bg = fb565(skyColorForDirY(dirY));
    uint32_t bg32 = (uint32_t)bg | ((uint32_t)bg << 16);

    uint32_t *row0 = (uint32_t *)(fb + (py * 2) * SCREEN_W);
    uint32_t *row1 = row0 + (SCREEN_W / 2);
    for (int i = 0; i < SCREEN_W / 2; ++i) {
      row0[i] = bg32;
      row1[i] = bg32;
    }

    float baseX = fx - rx * g_tanHalfX + rx * (0.5f * g_colStep) + ux * tanY * ny;
    float baseY = fy + uy * tanY * ny;
    float baseZ = fz - rz * g_tanHalfX + rz * (0.5f * g_colStep) + uz * tanY * ny;

    float dx = baseX;
    float dz = baseZ;

    for (int px = 0; px < RENDER_W; ++px) {
      RayHit h;
      if (traceRay(ox, oy, oz, dx, baseY, dz, MAX_RAY_DIST, h)) {
        uint16_t c = shadeHit(h, ox, oy, oz, dx, baseY, dz, target);
        uint32_t cc = (uint32_t)c | ((uint32_t)c << 16);
        row0[px] = cc;
        row1[px] = cc;
      }
      dx += xStepX;
      dz += xStepZ;
    }
  }
  memset(fb + (SCREEN_H - 1) * SCREEN_W, 0, SCREEN_W * sizeof(uint16_t));
}

}
