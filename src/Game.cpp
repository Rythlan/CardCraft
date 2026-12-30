#include "Game.h"

#include "BlockLook.h"
#include "Config.h"
#include "Player.h"
#include "Raycast.h"
#include "Renderer.h"
#include "World.h"

#include <M5Cardputer.h>
#include <esp_heap_caps.h>
#include <math.h>

namespace cc {

namespace {

enum Overlay : uint8_t {
  OVERLAY_NONE = 0,
  OVERLAY_HELP,
  OVERLAY_DEBUG,
  OVERLAY_WORLD
};

// Ping-pong canvases: render one while the other transfers over SPI.
M5Canvas canvasA(&M5Cardputer.Display);
M5Canvas canvasB(&M5Cardputer.Display);
M5Canvas *canvas = &canvasA;   // draw target; swapped after push
M5Canvas *backBuf = &canvasB;  // in flight after push
bool pipeline = true;          // false if second canvas alloc failed
bool displayTxOpen = false;    // SPI transaction held open across frames
Player player;
RayHit targetHit;
WorldSize worldMode = WorldSize::Large;
uint32_t worldSeed = 0x43415244U;

int hotbarIndex = 0;
uint8_t selectedBlock = BLOCK_GRASS;

bool prevBreak = false;
bool prevPlace = false;
bool prevHelpKey = false;
bool prevDebugKey = false;
bool prevWorldKey = false;
bool prevLargeKey = false;
bool prevLegacyKey = false;

uint32_t lastFrameMs = 0;
uint32_t fpsTimerMs = 0;
uint16_t frameCounter = 0;
uint16_t shownFps = 0;
float workMsAvg = 0.0f;

uint8_t overlayMode = OVERLAY_NONE;
uint32_t lastOverlayDrawMs = 0;

int batteryLevel = -1;
int batteryMv = 0;
char batteryPct[8] = "--%";
uint32_t batteryLastMs = 0;
bool batteryPolledOnce = false;

void refreshBattery(uint32_t now) {
  batteryLastMs = now;
  int32_t lvl = M5Cardputer.Power.getBatteryLevel();
  if (lvl < 0) {
    batteryLevel = -1;
    snprintf(batteryPct, sizeof(batteryPct), "--%%");
  } else {
    if (lvl > 100) lvl = 100;
    batteryLevel = (int)lvl;
    snprintf(batteryPct, sizeof(batteryPct), "%3d%%", batteryLevel);
  }
  int16_t mv = M5Cardputer.Power.getBatteryVoltage();
  batteryMv = mv > 0 ? mv : 0;
}

void drawBatteryCorner(uint16_t barBg) {
  uint16_t col;
  if (batteryLevel < 0) col = rgb565(150, 156, 164);
  else if (batteryLevel <= 15) col = rgb565(235, 70, 70);
  else if (batteryLevel <= 35) col = rgb565(240, 200, 70);
  else col = rgb565(120, 220, 140);

  const int bx = 196;
  const int by = 2;
  const int bw = 12;
  const int bh = 7;
  canvas->drawRect(bx, by, bw, bh, col);
  canvas->fillRect(bx + bw, by + 2, 2, 3, col);
  if (batteryLevel > 0) {
    int fillW = (batteryLevel * (bw - 2) + 50) / 100;
    if (fillW < 1) fillW = 1;
    canvas->fillRect(bx + 1, by + 1, fillW, bh - 2, col);
  }

  canvas->setTextSize(1);
  canvas->setTextColor(col, barBg);
  canvas->setCursor(SCREEN_W - 4 - 24, 2);
  canvas->print(batteryPct);
}

void drawBootScreen() {
  auto &d = M5Cardputer.Display;
  d.fillScreen(rgb565(8, 12, 18));
  d.setTextSize(2);
  d.setTextColor(rgb565(120, 210, 140), rgb565(8, 12, 18));
  d.setCursor(14, 18);
  d.print("CardCraft");
  d.setTextSize(1);
  d.setTextColor(rgb565(150, 200, 170), rgb565(8, 12, 18));
  d.setCursor(14, 38);
  d.print("by Rythlan  ");
  d.print(BUILD_TAG);
  d.setTextColor(rgb565(220, 228, 236), rgb565(8, 12, 18));
  d.setCursor(14, 54);
  d.print("a tiny voxel sandbox");
  d.setTextColor(rgb565(150, 164, 178), rgb565(8, 12, 18));
  d.setCursor(14, 72);
  d.print("generating world...");
  d.setCursor(14, 100);
  d.setTextColor(rgb565(110, 124, 140), rgb565(8, 12, 18));
  d.print("E/S/A/D move SPACE jump FN/OPT sprint");
  d.setCursor(14, 112);
  d.print("X break  C place  , / ; . look  1-8 hotbar");
  d.setCursor(14, 124);
  d.print("H help  G debug  R respawn  M world");
}

Input readInput() {
  Input in;
  bool helpDown = false;
  bool debugDown = false;
  bool worldDown = false;
  bool largeDown = false;
  bool legacyDown = false;
  auto &ks = M5Cardputer.Keyboard.keysState();
  for (char raw : ks.word) {
    char c = raw;
    if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
    switch (c) {
      case 'e': case 'w': in.fwd = true; break;
      case 's': in.back = true; break;
      case 'a': in.left = true; break;
      case 'd': in.right = true; break;
      case ' ':
      case 'j': in.jump = true; break;
      case ',': in.lookLeft = true; break;
      case '/': in.lookRight = true; break;
      case ';': in.lookUp = true; break;
      case '.': in.lookDown = true; break;
      case 'x': in.breakBlock = true; break;
      case 'c': in.placeBlock = true; break;
      case 'r': in.respawn = true; break;
      case 'h': helpDown = true; break;
      case 'g': debugDown = true; break;
      case 'm': worldDown = true; break;
      case '-': case '[': in.hotbarStep = -1; break;
      case '=': case '+': case ']': in.hotbarStep = 1; break;
      case '1': in.hotbarSelect = 0; largeDown = true; break;
      case '2': in.hotbarSelect = 1; legacyDown = true; break;
      default:
        if (c >= '3' && c <= '8') {
          in.hotbarSelect = c - '1';
        }
        break;
    }
  }
  if (ks.space) in.jump = true;
  // Fn/Opt sprint, Shift fallback.
  in.sprint = ks.fn || ks.opt || ks.shift;
  in.toggleHelp = helpDown && !prevHelpKey;
  in.toggleDebug = debugDown && !prevDebugKey;
  in.toggleWorld = worldDown && !prevWorldKey;
  in.selectLarge = largeDown && !prevLargeKey;
  in.selectLegacy = legacyDown && !prevLegacyKey;
  prevHelpKey = helpDown;
  prevDebugKey = debugDown;
  prevWorldKey = worldDown;
  prevLargeKey = largeDown;
  prevLegacyKey = legacyDown;
  return in;
}

void updateTarget() {
  float dx, dy, dz;
  getLookDir(player, dx, dy, dz);
  float ox = player.x;
  float oy = player.y + EYE_HEIGHT;
  float oz = player.z;
  targetHit.hit = traceRay(ox, oy, oz, dx, dy, dz, PLACE_REACH, targetHit);
}

void handleBuildActions(const Input &in) {
  if (targetHit.hit && in.breakBlock && !prevBreak) {
    setBlock(targetHit.bx, targetHit.by, targetHit.bz, BLOCK_AIR);
  }
  if (targetHit.hit && in.placeBlock && !prevPlace) {
    int px, py, pz;
    previousCell(targetHit, px, py, pz);
    if (inWorld(px, py, pz) && getBlock(px, py, pz) == BLOCK_AIR &&
        !playerOverlapsCell(player, px, py, pz)) {
      setBlock(px, py, pz, selectedBlock);
    }
  }
  prevBreak = in.breakBlock;
  prevPlace = in.placeBlock;
}

void drawTopBar() {
  uint16_t barBg = rgb565(12, 16, 21);
  canvas->fillRect(0, 0, SCREEN_W, 11, barBg);
  canvas->setTextSize(1);
  canvas->setTextColor(rgb565(232, 238, 244), barBg);
  canvas->setCursor(3, 2);
  char buf[48];
  snprintf(buf, sizeof(buf), "CARDCRAFT %2u FPS  %s", (unsigned)shownFps,
           blockNames[selectedBlock]);
  canvas->print(buf);
  drawBatteryCorner(barBg);
}

void drawInfoRow(int y, const char* label, const char* value,
                 uint16_t bg, uint16_t labelCol, uint16_t valueCol) {
  canvas->setTextColor(labelCol, bg);
  canvas->setCursor(8, y);
  canvas->print(label);
  canvas->setTextColor(valueCol, bg);
  canvas->setCursor(86, y);
  canvas->print(value);
}

void drawDebugOverlay() {
  uint16_t bg = rgb565(8, 12, 18);
  uint16_t barBg = rgb565(12, 16, 21);
  uint16_t labelCol = rgb565(132, 150, 168);
  uint16_t valueCol = rgb565(224, 232, 240);
  uint16_t accent = rgb565(120, 220, 140);

  canvas->fillRect(0, 0, SCREEN_W, SCREEN_H, bg);
  canvas->fillRect(0, 0, SCREEN_W, 11, barBg);
  canvas->drawFastHLine(0, 11, SCREEN_W, rgb565(40, 48, 58));
  canvas->setTextSize(1);
  canvas->setTextColor(accent, barBg);
  canvas->setCursor(4, 2);
  canvas->print("DEBUG  G: close  ");
  canvas->print(BUILD_TAG);
  drawBatteryCorner(barBg);

  char val[32];
  int y = 17;
  const int step = 10;

  snprintf(val, sizeof(val), "%u   CPU %uMHz", (unsigned)shownFps,
           (unsigned)getCpuFrequencyMhz());
  drawInfoRow(y, "FPS", val, bg, labelCol, valueCol);
  y += step;

  snprintf(val, sizeof(val), "%.1f ms", (double)workMsAvg);
  drawInfoRow(y, "FRAME", val, bg, labelCol, valueCol);
  y += step;

  snprintf(val, sizeof(val), "%u / %u KB",
           (unsigned)(ESP.getFreeHeap() / 1024),
           (unsigned)(ESP.getHeapSize() / 1024));
  drawInfoRow(y, "SRAM FREE", val, bg, labelCol, valueCol);
  y += step;

  snprintf(val, sizeof(val), "%u KB", (unsigned)(ESP.getMinFreeHeap() / 1024));
  drawInfoRow(y, "SRAM MIN", val, bg, labelCol, valueCol);
  y += step;

  snprintf(val, sizeof(val), "%u KB",
           (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024));
  drawInfoRow(y, "LARGEST", val, bg, labelCol, valueCol);
  y += step;

  snprintf(val, sizeof(val), "%u KB",
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_DMA) / 1024));
  drawInfoRow(y, "DMA FREE", val, bg, labelCol, valueCol);
  y += step;

  size_t psram = ESP.getPsramSize();
  if (psram == 0) snprintf(val, sizeof(val), "none");
  else snprintf(val, sizeof(val), "%u KB", (unsigned)(psram / 1024));
  drawInfoRow(y, "PSRAM", val, bg, labelCol, valueCol);
  y += step;

  snprintf(val, sizeof(val), "%u KB", (unsigned)(ESP.getFreeSketchSpace() / 1024));
  drawInfoRow(y, "FLASH FREE", val, bg, labelCol, valueCol);
  y += step;

  if (batteryLevel < 0) {
    snprintf(val, sizeof(val), "--%%  %.2fV", (double)(batteryMv * 0.001f));
  } else {
    snprintf(val, sizeof(val), "%d%%  %.2fV", batteryLevel,
             (double)(batteryMv * 0.001f));
  }
  drawInfoRow(y, "BATTERY", val, bg, labelCol, valueCol);
  y += step;

  snprintf(val, sizeof(val), "%.1f %.1f %.1f", (double)player.x,
           (double)player.y, (double)player.z);
  drawInfoRow(y, "POS", val, bg, labelCol, valueCol);
  y += step;

  snprintf(val, sizeof(val), "%dx%dx%d  %dx%d  %s%s", worldW, WORLD_H, worldD,
           RENDER_W, RENDER_H, pipeline ? "PIPE" : "SYNC",
           rendererDualCore() ? " C2" : "");
  drawInfoRow(y, "WORLD", val, bg, labelCol, valueCol);
}

void drawWorldMenuOverlay() {
  uint16_t bg = rgb565(8, 12, 18);
  uint16_t barBg = rgb565(12, 16, 21);
  uint16_t labelCol = rgb565(132, 150, 168);
  uint16_t valueCol = rgb565(224, 232, 240);
  uint16_t accent = rgb565(120, 220, 140);

  canvas->fillRect(0, 0, SCREEN_W, SCREEN_H, bg);
  canvas->fillRect(0, 0, SCREEN_W, 11, barBg);
  canvas->drawFastHLine(0, 11, SCREEN_W, rgb565(40, 48, 58));
  canvas->setTextSize(1);
  canvas->setTextColor(accent, barBg);
  canvas->setCursor(4, 2);
  canvas->print("WORLD MENU  M: close");
  drawBatteryCorner(barBg);

  char val[40];
  int y = 22;
  bool largeActive = worldMode == WorldSize::Large;
  bool legacyActive = !largeActive;
  snprintf(val, sizeof(val), "ACTIVE %s", largeActive ? "LARGE" : "LEGACY");
  canvas->setTextColor(labelCol, bg);
  canvas->setCursor(8, y);
  canvas->print(val);

  y += 18;
  snprintf(val, sizeof(val), "1  LARGE    %dx%dx%d%s", WORLD_W_LARGE, WORLD_H,
           WORLD_D_LARGE, largeActive ? "  <" : "");
  canvas->setTextColor(largeActive ? accent : valueCol, bg);
  canvas->setCursor(8, y);
  canvas->print(val);

  y += 16;
  snprintf(val, sizeof(val), "2  LEGACY   %dx%dx%d%s", WORLD_W_LEGACY, WORLD_H,
           WORLD_D_LEGACY, legacyActive ? "  <" : "");
  canvas->setTextColor(legacyActive ? accent : valueCol, bg);
  canvas->setCursor(8, y);
  canvas->print(val);

  canvas->setTextColor(labelCol, bg);
  canvas->setCursor(8, 78);
  canvas->print("Press 1 or 2 to switch and regenerate.");
  canvas->setCursor(8, 92);
  canvas->print("World edits are not saved.");
  canvas->setCursor(8, 106);
  canvas->print("Switching resets the player position.");
}

void drawHelpOverlay() {
  struct Entry { const char* key; const char* desc; };
  static const Entry left[] = {
    {"E/W", "forward"},
    {"S", "back"},
    {"A/D", "strafe"},
    {"SPACE", "jump"},
    {"FN/OPT", "sprint"},
    {", / /", "turn L/R"},
    {"; / .", "look up/down"},
  };
  static const Entry right[] = {
    {"X", "break block"},
    {"C", "place block"},
    {"1-8", "select slot"},
    {"[/]/=", "cycle slot"},
    {"R", "respawn"},
    {"H", "help menu"},
    {"G", "debug menu"},
    {"M", "world menu"},
  };

  uint16_t bg = rgb565(8, 12, 18);
  uint16_t barBg = rgb565(12, 16, 21);
  uint16_t keyCol = rgb565(120, 220, 140);
  uint16_t txtCol = rgb565(224, 232, 240);
  uint16_t dimCol = rgb565(120, 132, 146);

  canvas->fillRect(0, 0, SCREEN_W, SCREEN_H, bg);
  canvas->fillRect(0, 0, SCREEN_W, 11, barBg);
  canvas->drawFastHLine(0, 11, SCREEN_W, rgb565(40, 48, 58));
  canvas->setTextSize(1);
  canvas->setTextColor(txtCol, barBg);
  canvas->setCursor(4, 2);
  canvas->print("KEYBINDINGS  H: close  ");
  canvas->print(BUILD_TAG);
  drawBatteryCorner(barBg);

  int y = 22;
  for (const Entry &e : left) {
    canvas->setTextColor(keyCol, bg);
    canvas->setCursor(8, y);
    canvas->print(e.key);
    canvas->setTextColor(txtCol, bg);
    canvas->setCursor(50, y);
    canvas->print(e.desc);
    y += 12;
  }
  y = 22;
  for (const Entry &e : right) {
    canvas->setTextColor(keyCol, bg);
    canvas->setCursor(132, y);
    canvas->print(e.key);
    canvas->setTextColor(txtCol, bg);
    canvas->setCursor(170, y);
    canvas->print(e.desc);
    y += 12;
  }

  canvas->setTextColor(dimCol, bg);
  canvas->setCursor(8, 118);
  canvas->print("W = forward   J = jump   Game paused");
}

void drawOverlay() {
  if (overlayMode == OVERLAY_HELP) drawHelpOverlay();
  else if (overlayMode == OVERLAY_DEBUG) drawDebugOverlay();
  else if (overlayMode == OVERLAY_WORLD) drawWorldMenuOverlay();
}

void drawHud() {
  drawTopBar();

  int cx = SCREEN_W / 2;
  int cy = (RENDER_H * PIXEL_SCALE) / 2;
  canvas->drawFastHLine(cx - 4, cy, 9, rgb565(10, 12, 14));
  canvas->drawFastVLine(cx, cy - 4, 9, rgb565(10, 12, 14));
  canvas->drawFastHLine(cx - 3, cy, 7, rgb565(250, 250, 250));
  canvas->drawFastVLine(cx, cy - 3, 7, rgb565(250, 250, 250));

  const int slotW = 22;
  const int slotH = 18;
  const int gap = 2;
  const int totalW = HOTBAR_SLOTS * slotW + (HOTBAR_SLOTS - 1) * gap;
  const int startX = (SCREEN_W - totalW) / 2;
  const int y = SCREEN_H - slotH - 3;

  for (int i = 0; i < HOTBAR_SLOTS; ++i) {
    int x = startX + i * (slotW + gap);
    bool sel = (i == hotbarIndex);
    uint16_t fill = sel ? rgb565(54, 58, 64) : rgb565(18, 20, 24);
    uint16_t border = sel ? rgb565(250, 250, 250) : rgb565(92, 98, 106);
    canvas->fillRect(x, y, slotW, slotH, fill);
    canvas->drawRect(x, y, slotW, slotH, border);

    uint16_t numColor = sel ? rgb565(255, 255, 255) : rgb565(172, 178, 186);
    canvas->setTextColor(numColor, fill);
    canvas->setCursor(x + 3, y + 2);
    canvas->print((char)('1' + i));

    canvas->fillRect(x + 5, y + 10, 12, 6, blockUiColor[HOTBAR_BLOCKS[i]]);
  }
}

void updateFps(uint32_t now) {
  ++frameCounter;
  if (now - fpsTimerMs >= 1000) {
    shownFps = frameCounter;
    frameCounter = 0;
    fpsTimerMs = now;
  }
}

}

void setupGame() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  auto &display = M5Cardputer.Display;
  display.setRotation(0);
  if (display.width() < display.height()) display.setRotation(1);
  display.fillScreen(rgb565(8, 12, 18));
  Serial.begin(115200);

  initBlockLook();
  initRenderer();
  drawBootScreen();
  generateWorld(worldSeed, worldMode);
  initPlayer(player);

  hotbarIndex = 0;
  selectedBlock = HOTBAR_BLOCKS[hotbarIndex];

  canvas->setPsram(false);
  canvas->setColorDepth(16);
  if (!canvas->createSprite(SCREEN_W, SCREEN_H)) {
    M5Cardputer.Display.fillScreen(rgb565(60, 8, 8));
    M5Cardputer.Display.setTextSize(1);
    M5Cardputer.Display.setTextColor(rgb565(255, 220, 220), rgb565(60, 8, 8));
    M5Cardputer.Display.setCursor(12, 52);
    M5Cardputer.Display.print("Sprite allocation failed");
    while (true) delay(1000);
  }

  backBuf->setPsram(false);
  backBuf->setColorDepth(16);
  pipeline = backBuf->createSprite(SCREEN_W, SCREEN_H);

  fpsTimerMs = millis();
  lastFrameMs = fpsTimerMs;
  frameCounter = 0;
  shownFps = 0;
  workMsAvg = 0.0f;
  overlayMode = OVERLAY_NONE;
  prevHelpKey = false;
  prevDebugKey = false;
  prevWorldKey = false;
  prevLargeKey = false;
  prevLegacyKey = false;
  refreshBattery(fpsTimerMs);
  batteryPolledOnce = true;
}

void loopGame() {
  M5Cardputer.update();

  uint32_t now = millis();
  uint32_t elapsed = now - lastFrameMs;
  if (elapsed < FRAME_MS) {
    delay(1);
    return;
  }
  lastFrameMs = now;

  bool batteryUpdated = false;
  if (!batteryPolledOnce || now - batteryLastMs >= 2000) {
    refreshBattery(now);
    batteryPolledOnce = true;
    batteryUpdated = true;
  }

  Input in = readInput();

  bool overlayChanged = false;
  if (in.toggleHelp) {
    overlayMode = (overlayMode == OVERLAY_HELP) ? OVERLAY_NONE : OVERLAY_HELP;
    overlayChanged = true;
  } else if (in.toggleDebug) {
    overlayMode = (overlayMode == OVERLAY_DEBUG) ? OVERLAY_NONE : OVERLAY_DEBUG;
    overlayChanged = true;
  } else if (in.toggleWorld) {
    overlayMode = (overlayMode == OVERLAY_WORLD) ? OVERLAY_NONE : OVERLAY_WORLD;
    overlayChanged = true;
  }

  if (overlayMode == OVERLAY_WORLD) {
    WorldSize requested = worldMode;
    if (in.selectLarge) requested = WorldSize::Large;
    else if (in.selectLegacy) requested = WorldSize::Legacy;
    if (requested != worldMode) {
      worldMode = requested;
      generateWorld(worldSeed, worldMode);
      initPlayer(player);
      prevBreak = false;
      prevPlace = false;
      overlayMode = OVERLAY_NONE;
      return;
    }
  }

  if (overlayMode != OVERLAY_NONE) {
    prevBreak = in.breakBlock;
    prevPlace = in.placeBlock;
    player.prevJump = in.jump;
    bool redraw = overlayChanged || batteryUpdated ||
                  (overlayMode == OVERLAY_DEBUG && now - lastOverlayDrawMs >= 500);
    if (redraw) {
      // Wait for any in-flight frame before redrawing.
      M5Cardputer.Display.waitDMA();
      canvas->startWrite();
      drawOverlay();
      canvas->endWrite();
      canvas->pushSprite(0, 0);
      M5Cardputer.Display.waitDMA();
      lastOverlayDrawMs = now;
    }
    return;
  }

  float dt = elapsed * 0.001f;
  if (dt > 0.05f) dt = 0.05f;

  if (in.hotbarSelect >= 0) {
    hotbarIndex = in.hotbarSelect;
  } else if (in.hotbarStep != 0) {
    hotbarIndex = (hotbarIndex + in.hotbarStep + HOTBAR_SLOTS) % HOTBAR_SLOTS;
  }
  selectedBlock = HOTBAR_BLOCKS[hotbarIndex];

  if (in.respawn) {
    initPlayer(player);
    prevBreak = false;
    prevPlace = false;
  }

  uint32_t workStart = micros();
  updatePlayer(player, in, dt);
  updateTarget();
  handleBuildActions(in);

  canvas->startWrite();
  renderScene(player, targetHit, (uint16_t *)canvas->getBuffer());
  drawHud();
  canvas->endWrite();

  if (pipeline) {
    // One SPI transaction stays open: pushSprite() queues and returns, and
    // the next push waits on the bus before reusing the buffer.
    if (!displayTxOpen) {
      M5Cardputer.Display.startWrite();
      displayTxOpen = true;
    }
    canvas->pushSprite(0, 0);
    M5Canvas *swap = canvas;
    canvas = backBuf;
    backBuf = swap;
  } else {
    canvas->pushSprite(0, 0);
    M5Cardputer.Display.waitDMA();
  }

  float workMs = (micros() - workStart) * 0.001f;
  workMsAvg += (workMs - workMsAvg) * 0.1f;

  updateFps(now);
}

}
