#pragma once

#include "Config.h"

namespace cc {

struct Input {
  bool fwd = false;
  bool back = false;
  bool left = false;
  bool right = false;
  bool jump = false;
  bool sprint = false;
  bool lookLeft = false;
  bool lookRight = false;
  bool lookUp = false;
  bool lookDown = false;
  bool breakBlock = false;
  bool placeBlock = false;
  bool respawn = false;
  bool toggleHelp = false;
  bool toggleDebug = false;
  bool toggleWorld = false;
  bool selectLarge = false;
  bool selectLegacy = false;
  int hotbarSelect = -1;
  int hotbarStep = 0;
};

struct Player {
  float x, y, z;
  float vx, vy, vz;
  float yaw, pitch;
  bool grounded;
  bool prevJump;
};

void initPlayer(Player &p);
void updatePlayer(Player &p, const Input &in, float dt);
void getLookDir(const Player &p, float &dx, float &dy, float &dz);
bool playerOverlapsCell(const Player &p, int bx, int by, int bz);

}
