#pragma once

#include <stdint.h>

namespace cc {

static constexpr const char *BUILD_TAG = "0.3.0b";

static constexpr int SCREEN_W = 240;
static constexpr int SCREEN_H = 135;

static constexpr int RENDER_W = 120;
static constexpr int RENDER_H = 67;
static constexpr int PIXEL_SCALE = 2;

static constexpr int WORLD_H = 40;
static constexpr int WORLD_W_LEGACY = 48;
static constexpr int WORLD_D_LEGACY = 48;
static constexpr int WORLD_W_LARGE = 64;
static constexpr int WORLD_D_LARGE = 64;
static constexpr int WORLD_MAX_W = WORLD_W_LARGE;
static constexpr int WORLD_MAX_D = WORLD_D_LARGE;

static constexpr int FOG_LEVELS = 8;
static constexpr float MAX_RAY_DIST = 34.0f;
static constexpr float FOG_START = 11.0f;
static constexpr float PLACE_REACH = 6.0f;
static constexpr float FOV_X_DEG = 68.0f;

static constexpr float PLAYER_RADIUS = 0.30f;
static constexpr float PLAYER_HEIGHT = 1.80f;
static constexpr float EYE_HEIGHT = 1.62f;

static constexpr float WALK_SPEED = 4.35f;
static constexpr float SPRINT_SPEED = 6.00f;
static constexpr float AIR_SPEED_LIMIT = 1.10f;
static constexpr float GROUND_FRICTION = 42.0f;
static constexpr float GROUND_ACCEL = 48.0f;
static constexpr float AIR_ACCEL = 3.2f;
static constexpr float GRAVITY = 24.0f;
static constexpr float JUMP_SPEED = 8.70f;
static constexpr float MAX_FALL_SPEED = 20.0f;

static constexpr float YAW_SPEED = 2.50f;
static constexpr float PITCH_SPEED = 1.90f;
static constexpr float MAX_PITCH = 1.52f;

static constexpr uint32_t FRAME_MS = 16;

enum Block : uint8_t {
  BLOCK_AIR = 0,
  BLOCK_GRASS,
  BLOCK_DIRT,
  BLOCK_STONE,
  BLOCK_COBBLE,
  BLOCK_COAL,
  BLOCK_LOG,
  BLOCK_LEAVES,
  BLOCK_SAND,
  BLOCK_PLANKS,
  BLOCK_COUNT
};

static constexpr uint8_t BLOCK_BOUNDARY = 15;

enum Face : uint8_t {
  FACE_XN = 0,
  FACE_XP,
  FACE_YN,
  FACE_YP,
  FACE_ZN,
  FACE_ZP,
  FACE_COUNT
};

static constexpr int HOTBAR_SLOTS = 8;
static constexpr uint8_t HOTBAR_BLOCKS[HOTBAR_SLOTS] = {
    BLOCK_GRASS, BLOCK_DIRT,   BLOCK_STONE, BLOCK_COBBLE,
    BLOCK_LOG,   BLOCK_LEAVES, BLOCK_SAND,  BLOCK_PLANKS};

} // namespace cc
