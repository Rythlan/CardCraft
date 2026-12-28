#include "Player.h"

#include "World.h"

#include <math.h>

namespace cc {

namespace {

bool aabbHitsWorld(float x, float footY, float z) {
  float minX = x - PLAYER_RADIUS;
  float maxX = x + PLAYER_RADIUS;
  float minY = footY;
  float maxY = footY + PLAYER_HEIGHT;
  float minZ = z - PLAYER_RADIUS;
  float maxZ = z + PLAYER_RADIUS;

  int x0 = (int)floorf(minX);
  int x1 = (int)floorf(maxX);
  int y0 = (int)floorf(minY);
  int y1 = (int)floorf(maxY);
  int z0 = (int)floorf(minZ);
  int z1 = (int)floorf(maxZ);

  for (int yy = y0; yy <= y1; ++yy) {
    for (int zz = z0; zz <= z1; ++zz) {
      for (int xx = x0; xx <= x1; ++xx) {
        if (isSolid(getBlock(xx, yy, zz))) return true;
      }
    }
  }
  return false;
}

void applyGroundFriction(Player &p, float dt) {
  float speed = sqrtf(p.vx * p.vx + p.vz * p.vz);
  if (speed < 0.0001f) {
    p.vx = 0.0f;
    p.vz = 0.0f;
    return;
  }
  float newSpeed = speed - GROUND_FRICTION * dt;
  if (newSpeed < 0.0f) newSpeed = 0.0f;
  float scale = newSpeed / speed;
  p.vx *= scale;
  p.vz *= scale;
}

void accelerateHorizontal(Player &p, float wx, float wz, float wishSpeed, float accel, float dt) {
  float current = p.vx * wx + p.vz * wz;
  float add = wishSpeed - current;
  if (add <= 0.0f) return;
  float step = accel * dt;
  if (step > add) step = add;
  p.vx += step * wx;
  p.vz += step * wz;
}

void solveCollisions(Player &p, float dt) {
  p.grounded = false;

  float nx = p.x + p.vx * dt;
  if (!aabbHitsWorld(nx, p.y, p.z)) p.x = nx;
  else p.vx = 0.0f;

  float nz = p.z + p.vz * dt;
  if (!aabbHitsWorld(p.x, p.y, nz)) p.z = nz;
  else p.vz = 0.0f;

  float ny = p.y + p.vy * dt;
  if (!aabbHitsWorld(p.x, ny, p.z)) {
    p.y = ny;
  } else {
    if (p.vy < 0.0f) p.grounded = true;
    p.vy = 0.0f;
  }

  if (p.x < 1.0f) p.x = 1.0f;
  if (p.z < 1.0f) p.z = 1.0f;
  if (p.x > WORLD_W - 1.0f) p.x = WORLD_W - 1.0f;
  if (p.z > WORLD_D - 1.0f) p.z = WORLD_D - 1.0f;

  if (p.y < 1.0f) {
    p.y = 1.0f;
    p.vy = 0.0f;
    p.grounded = true;
  }
  float top = WORLD_H - PLAYER_HEIGHT - 1.0f;
  if (p.y > top) {
    p.y = top;
    p.vy = 0.0f;
  }
}

}

void initPlayer(Player &p) {
  p.x = WORLD_W * 0.5f + 0.5f;
  p.z = WORLD_D * 0.5f + 0.5f;
  p.y = (float)getSpawnY() + 1.0f;
  p.vx = p.vy = p.vz = 0.0f;
  p.yaw = 0.0f;
  p.pitch = 0.0f;
  p.grounded = false;
  p.prevJump = false;
}

void getLookDir(const Player &p, float &dx, float &dy, float &dz) {
  float cp = cosf(p.pitch);
  float sp = sinf(p.pitch);
  float sy = sinf(p.yaw);
  float cy = cosf(p.yaw);
  dx = sy * cp;
  dy = sp;
  dz = cy * cp;
}

void updatePlayer(Player &p, const Input &in, float dt) {
  if (in.lookLeft) p.yaw -= YAW_SPEED * dt;
  if (in.lookRight) p.yaw += YAW_SPEED * dt;
  if (in.lookUp) p.pitch += PITCH_SPEED * dt;
  if (in.lookDown) p.pitch -= PITCH_SPEED * dt;
  if (p.pitch > MAX_PITCH) p.pitch = MAX_PITCH;
  if (p.pitch < -MAX_PITCH) p.pitch = -MAX_PITCH;

  if (p.yaw > 6.2831853f) p.yaw -= 6.2831853f;
  if (p.yaw < 0.0f) p.yaw += 6.2831853f;

  float sy = sinf(p.yaw);
  float cy = cosf(p.yaw);
  float fx = (in.fwd ? 1.0f : 0.0f) - (in.back ? 1.0f : 0.0f);
  float sx = (in.right ? 1.0f : 0.0f) - (in.left ? 1.0f : 0.0f);

  float wishX = sy * fx + cy * sx;
  float wishZ = cy * fx - sy * sx;
  float wishLen = sqrtf(wishX * wishX + wishZ * wishZ);
  if (wishLen > 0.0001f) {
    wishX /= wishLen;
    wishZ /= wishLen;
  }

  float maxSpeed = in.sprint ? SPRINT_SPEED : WALK_SPEED;

  if (p.grounded) {
    applyGroundFriction(p, dt);
    if (wishLen > 0.0001f) {
      accelerateHorizontal(p, wishX, wishZ, maxSpeed, GROUND_ACCEL, dt);
      float hs = sqrtf(p.vx * p.vx + p.vz * p.vz);
      if (hs > maxSpeed) {
        float k = maxSpeed / hs;
        p.vx *= k;
        p.vz *= k;
      }
    }
  } else if (wishLen > 0.0001f) {
    accelerateHorizontal(p, wishX, wishZ, AIR_SPEED_LIMIT, AIR_ACCEL, dt);
  }

  bool jumpNow = in.jump;
  if (jumpNow && !p.prevJump && p.grounded) {
    p.vy = JUMP_SPEED;
    p.grounded = false;
  }
  p.prevJump = jumpNow;

  p.vy -= GRAVITY * dt;
  if (p.vy < -MAX_FALL_SPEED) p.vy = -MAX_FALL_SPEED;

  solveCollisions(p, dt);
}

bool playerOverlapsCell(const Player &p, int bx, int by, int bz) {
  float minX = p.x - PLAYER_RADIUS;
  float maxX = p.x + PLAYER_RADIUS;
  float minY = p.y;
  float maxY = p.y + PLAYER_HEIGHT;
  float minZ = p.z - PLAYER_RADIUS;
  float maxZ = p.z + PLAYER_RADIUS;
  return !((float)bx + 1.0f <= minX || (float)bx >= maxX ||
           (float)by + 1.0f <= minY || (float)by >= maxY ||
           (float)bz + 1.0f <= minZ || (float)bz >= maxZ);
}

}
