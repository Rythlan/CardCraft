#pragma once

#include "Config.h"
#include "Player.h"
#include "Raycast.h"

namespace cc {

void initRenderer();
void renderScene(const Player &p, const RayHit &target, uint16_t *fb);
uint16_t skyColorForDirY(float dy);
bool rendererDualCore();

}
