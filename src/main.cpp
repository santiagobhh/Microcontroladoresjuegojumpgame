// src/main.cpp
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <esp_heap_caps.h>
#include <vector>
#include <algorithm>

extern "C" {
  #include "esp_system.h"
  #include "esp_log.h"
}

#include "Game.h"
#include "SoundPlayer.h"
#include "ADKeyboardReader.h"

#ifndef ADC_PIN
  #define ADC_PIN 34
#endif
#ifndef SERIAL_BAUD
  #define SERIAL_BAUD 115200
#endif
#ifndef BUZZER_PIN
  #define BUZZER_PIN 25
#endif

static const float TIME_STEP = 1.0f / 60.0f;

TFT_eSPI tft = TFT_eSPI();

// sprites por objeto 
TFT_eSprite *spriteCube = nullptr;
TFT_eSprite *spriteSpike = nullptr;
TFT_eSprite *spriteColumn = nullptr;
// sprites para orbes por tipo
TFT_eSprite *spriteOrbYellow = nullptr; // OB_ORB (nivel 1)
TFT_eSprite *spriteOrbCyan   = nullptr; // OB_TRIPLE_ORB (nivel 2)
TFT_eSprite *spriteOrbRed    = nullptr; // OB_BREAK_ORB (nivel 3)

TFT_eSprite *frameSprite = nullptr;
TFT_eSprite *menuSprite  = nullptr;
static bool spritesAvailable = false;

// tamaños
const int SPR_CUBE_W = 32;
const int SPR_CUBE_H = 32;
const int SPR_SPIKE_W = 40;
const int SPR_SPIKE_H = 40;
const int SPR_COLUMN_W = 40;
const int SPR_COLUMN_H = 120;
const int SPR_ORB_W = 24;
const int SPR_ORB_H = 24;

QueueHandle_t keyQueue = nullptr;
SemaphoreHandle_t tftMutex = nullptr;

ADKeyboardReader keyboard(ADC_PIN);
SoundPlayer soundPlayer;

TaskHandle_t g_render_task_handle = nullptr;

static bool tryCreateSprite(TFT_eSprite*& s, int w, int h, int bpp = 16) {
  s = new TFT_eSprite(&tft);
  s->setColorDepth(bpp);
  bool ok = s->createSprite(w, h);
  if (!ok) { delete s; s = nullptr; }
  return ok;
}

void readerTask(void* pv) {
  (void)pv;
  for (;;) {
    keyboard.poll();
    vTaskDelay(pdMS_TO_TICKS(15));
  }
}

void soundTask(void* pv) {
  (void)pv;
  for (;;) {
    soundPlayer.poll();
    vTaskDelay(pdMS_TO_TICKS(30));
  }
}

void renderTask(void* pv) {
  (void)pv;

  static bool menuMainDrawn = false;
  static int prevMenuSel = -1;
  static bool menuEndDrawn = false;
  static int prevEndSel = -1;
  static GameState prevState = MAIN_MENU;
  static int lastDispW = -1, lastDispH = -1;

  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(200));
    if (!(tftMutex && xSemaphoreTake(tftMutex, pdMS_TO_TICKS(50)) == pdTRUE)) continue;

    GameState s = game.getState();

    if (s != prevState) {
      menuMainDrawn = false; prevMenuSel = -1;
      menuEndDrawn = false; prevEndSel = -1;
      prevState = s;
      lastDispW = -1; lastDispH = -1;
    }

    int DISP_W = tft.width();
    int DISP_H = tft.height();

    if (DISP_W != lastDispW || DISP_H != lastDispH) {
      tft.fillScreen(TFT_BLACK);
      lastDispW = DISP_W; lastDispH = DISP_H;
      menuMainDrawn = false; prevMenuSel = -1;
      menuEndDrawn = false; prevEndSel = -1;
    }

    // ---------- MAIN MENU ----------
    if (s == MAIN_MENU) {
      int sel = game.getMenuSelMain();
      int yOpt = DISP_H/2;
      int gap = 120;
      int x0 = DISP_W/2 - gap;
      int x1 = DISP_W/2;
      int x2 = DISP_W/2 + gap;

      if (menuSprite) {
        if (!menuMainDrawn) {
          menuSprite->fillSprite(TFT_BLACK);
          menuSprite->setTextDatum(TC_DATUM);
          menuSprite->setTextColor(TFT_WHITE);
          menuSprite->drawString("SELECT LEVEL", DISP_W/2, DISP_H/6);
          const char* labels[3] = { "NIVEL 1", "NIVEL 2", "NIVEL 3" };
          menuSprite->setTextDatum(TL_DATUM);
          menuSprite->setTextColor(TFT_LIGHTGREY);
          menuSprite->drawString("Izq/Dch: seleccionar  Abajo: confirmar", 8, DISP_H - 24);
          for (int i = 0; i < 3; ++i) {
            int x = (i==0)?x0:(i==1)?x1:x2;
            menuSprite->setTextDatum(TC_DATUM);
            menuSprite->setTextColor(TFT_WHITE);
            menuSprite->drawString(labels[i], x, yOpt);
          }
          menuMainDrawn = true;
          prevMenuSel = -1;
        }

        if (sel != prevMenuSel) {
          if (prevMenuSel >= 0) {
            int px = (prevMenuSel==0)?x0:(prevMenuSel==1)?x1:x2;
            menuSprite->fillRect(px-50, yOpt-24, 100, 48, TFT_BLACK);
            menuSprite->setTextDatum(TC_DATUM); menuSprite->setTextColor(TFT_WHITE);
            const char* labels[3] = { "NIVEL 1", "NIVEL 2", "NIVEL 3" };
            menuSprite->drawString(labels[prevMenuSel], px, yOpt);
          }
          int nx = (sel==0)?x0:(sel==1)?x1:x2;
          menuSprite->fillRect(nx-50, yOpt-24, 100, 48, TFT_WHITE);
          menuSprite->setTextDatum(TC_DATUM); menuSprite->setTextColor(TFT_BLACK);
          const char* labels[3] = { "NIVEL 1", "NIVEL 2", "NIVEL 3" };
          menuSprite->drawString(labels[sel], nx, yOpt);
          prevMenuSel = sel;
        }
        static bool printed_menu = false;
        if (!printed_menu) {
          Serial.println("render: usando menuSprite");
          printed_menu = true;
        }
        menuSprite->pushSprite(0,0);
      } else {
        if (!menuMainDrawn) {
          tft.fillScreen(TFT_BLACK);
          tft.setTextDatum(TC_DATUM);
          tft.setTextColor(TFT_WHITE);
          tft.drawString("SELECT LEVEL", DISP_W/2, DISP_H/6);
          const char* labels[3] = { "NIVEL 1", "NIVEL 2", "NIVEL 3" };
          tft.setTextDatum(TL_DATUM);
          tft.setTextColor(TFT_LIGHTGREY);
          tft.drawString("Izq/Dch: seleccionar  Abajo: confirmar", 8, DISP_H - 24);
          for (int i = 0; i < 3; ++i) {
            int x = (i==0)?x0:(i==1)?x1:x2;
            tft.setTextDatum(TC_DATUM);
            tft.setTextColor(TFT_WHITE);
            tft.drawString(labels[i], x, yOpt);
          }
          menuMainDrawn = true;
          prevMenuSel = -1;
        }
        if (sel != prevMenuSel) {
          if (prevMenuSel >= 0) {
            int px = (prevMenuSel==0)?x0:(prevMenuSel==1)?x1:x2;
            tft.fillRect(px-50, yOpt-24, 100, 48, TFT_BLACK);
            tft.setTextDatum(TC_DATUM); tft.setTextColor(TFT_WHITE);
            const char* labels[3] = { "NIVEL 1", "NIVEL 2", "NIVEL 3" };
            tft.drawString(labels[prevMenuSel], px, yOpt);
          }
          int nx = (sel==0)?x0:(sel==1)?x1:x2;
          tft.fillRect(nx-50, yOpt-24, 100, 48, TFT_WHITE);
          tft.setTextDatum(TC_DATUM); tft.setTextColor(TFT_BLACK);
          const char* labels[3] = { "NIVEL 1", "NIVEL 2", "NIVEL 3" };
          tft.drawString(labels[sel], nx, yOpt);
          prevMenuSel = sel;
        }
        static bool printed_menu_fallback = false;
        if (!printed_menu_fallback) {
          Serial.println("render: usando fallback menu (tft)");
          printed_menu_fallback = true;
        }
      }

    // ---------- RUNNING ----------
    } else if (s == RUNNING) {
      int GROUND_Y_PIX = game.getGroundPix();

      // fondo y suelo dibujados directamente
      tft.fillRect(0, 0, DISP_W, GROUND_Y_PIX, TFT_BLACK);
      tft.fillRect(0, GROUND_Y_PIX, DISP_W, DISP_H - GROUND_Y_PIX, TFT_DARKGREY);

      // cubo
      int cubeW = game.getCubeW();
      int cubeX = (int)round(game.getCubeX());
      int cubeY = GROUND_Y_PIX - (int)round(game.getY()) - cubeW;
      cubeY = constrain(cubeY, 0, GROUND_Y_PIX - cubeW);

      if (spriteCube) {
        int sx = cubeX - (SPR_CUBE_W - cubeW) / 2;
        int sy = cubeY - (SPR_CUBE_H - cubeW) / 2;
        sx = max(0, min(sx, DISP_W - SPR_CUBE_W));
        sy = max(0, min(sy, DISP_H - SPR_CUBE_H));
        spriteCube->pushSprite(sx, sy);
      } else {
        tft.fillRect(cubeX, cubeY, cubeW, cubeW, TFT_RED);
      }

      // obstáculos: agrupado por posición X para pinchos
      Obstacle* obs = game.getObstacles();
      int maxObs = game.getMaxObs();

      // 1)  lista temporal de pinchos activos
      struct SpikeItem { int x; int w; int h; };
      std::vector<SpikeItem> spikes;
      for (int i = 0; i < maxObs; ++i) {
        if (!obs[i].isActive()) continue;
        if (obs[i].getType() == OB_SPIKE) {
          SpikeItem it;
          it.x = (int)round(obs[i].getX());
          it.w = (int)round(obs[i].getW());
          it.h = (int)round(obs[i].getH());
          spikes.push_back(it);
        }
      }

      // 2) ordena por X y dibuja grupos contiguos
      if (!spikes.empty()) {
        std::sort(spikes.begin(), spikes.end(), [](const SpikeItem &a, const SpikeItem &b){
          return a.x < b.x;
        });

        const int GAP_THRESHOLD = 4; 
        int idx = 0;
        while (idx < (int)spikes.size()) {
          int k = idx;
          int curXEnd = spikes[k].x + spikes[k].w;
          // dibuja el primer pincho del grupo
          int sx0 = spikes[k].x;
          int sw0 = spikes[k].w;
          int oy0 = GROUND_Y_PIX - spikes[k].h;
          int x0 = sx0, y0 = GROUND_Y_PIX;
          int x1 = sx0 + sw0, y1 = GROUND_Y_PIX;
          int xm = sx0 + sw0/2, ym = oy0;
          tft.fillTriangle(x0,y0,x1,y1,xm,ym,TFT_YELLOW);
          tft.drawLine(x0,y0,xm,ym,TFT_WHITE);
          tft.drawLine(x1,y1,xm,ym,TFT_WHITE);
          curXEnd = sx0 + sw0;
          k++;

          // añadir pinchos siguientes al grupo si están lo suficientemente cerca
          while (k < (int)spikes.size()) {
            int sx = spikes[k].x;
            int sw = spikes[k].w;
            // si el siguiente pincho empieza demasiado lejos, terminar el grupo
            if (sx > curXEnd + GAP_THRESHOLD) break;
            int oy = GROUND_Y_PIX - spikes[k].h;
            int x0n = sx, y0n = GROUND_Y_PIX;
            int x1n = sx + sw, y1n = GROUND_Y_PIX;
            int xmn = sx + sw/2, ymn = oy;
            tft.fillTriangle(x0n,y0n,x1n,y1n,xmn,ymn,TFT_YELLOW);
            tft.drawLine(x0n,y0n,xmn,ymn,TFT_WHITE);
            tft.drawLine(x1n,y1n,xmn,ymn,TFT_WHITE);
            curXEnd = max(curXEnd, sx + sw);
            k++;
          }
          idx = k;
        }
      }

      // 3) dibuja el resto de obstáculos (orbes, columnas, plataformas)
      for (int i = 0; i < maxObs; ++i) {
        if (!obs[i].isActive()) continue;
        if (obs[i].getType() == OB_SPIKE) continue;

        int ox = (int)round(obs[i].getX());
        int ow = (int)round(obs[i].getW());
        int oh = (int)round(obs[i].getH());
        int oy = GROUND_Y_PIX - oh;

        if (obs[i].getType() == OB_ORB || obs[i].getType() == OB_TRIPLE_ORB || obs[i].getType() == OB_BREAK_ORB) {
          // elegir sprite según tipo, si existe; si no, fallback a dibujo directo con color
          if (obs[i].getType() == OB_ORB) {
            if (spriteOrbYellow) {
              int sx = ox + (ow - SPR_ORB_W)/2;
              int sy = oy + (oh - SPR_ORB_H)/2;
              sx = max(0, min(sx, DISP_W - SPR_ORB_W));
              sy = max(0, min(sy, DISP_H - SPR_ORB_H));
              spriteOrbYellow->pushSprite(sx, sy);
            } else {
              int cx = ox + ow/2; int cy = oy + oh/2;
              tft.fillCircle(cx, cy, ow/2, TFT_YELLOW);
              tft.drawCircle(cx, cy, ow/2, TFT_WHITE);
            }
          } else if (obs[i].getType() == OB_TRIPLE_ORB) {
            if (spriteOrbCyan) {
              int sx = ox + (ow - SPR_ORB_W)/2;
              int sy = oy + (oh - SPR_ORB_H)/2;
              sx = max(0, min(sx, DISP_W - SPR_ORB_W));
              sy = max(0, min(sy, DISP_H - SPR_ORB_H));
              spriteOrbCyan->pushSprite(sx, sy);
            } else {
              int cx = ox + ow/2; int cy = oy + oh/2;
              tft.fillCircle(cx, cy, ow/2, TFT_CYAN);
              tft.drawCircle(cx, cy, ow/2, TFT_WHITE);
              tft.drawPixel(cx, cy - (ow/4), TFT_WHITE);
            }
          } else { // OB_BREAK_ORB
            if (spriteOrbRed) {
              int sx = ox + (ow - SPR_ORB_W)/2;
              int sy = oy + (oh - SPR_ORB_H)/2;
              sx = max(0, min(sx, DISP_W - SPR_ORB_W));
              sy = max(0, min(sy, DISP_H - SPR_ORB_H));
              spriteOrbRed->pushSprite(sx, sy);
            } else {
              int cx = ox + ow/2; int cy = oy + oh/2;
              tft.fillCircle(cx, cy, ow/2, TFT_RED);
              tft.drawCircle(cx, cy, ow/2, TFT_WHITE);
              tft.drawLine(cx-3, cy, cx+3, cy, TFT_WHITE);
            }
          }

        } else if (obs[i].getType() == OB_COLUMN_FULL) {
          if (spriteColumn) {
            int sx = ox;
            int sy = oy + (oh - SPR_COLUMN_H);
            sx = max(0, min(sx, DISP_W - SPR_COLUMN_W));
            sy = max(0, min(sy, DISP_H - SPR_COLUMN_H));
            spriteColumn->pushSprite(sx, sy);
          } else {
            tft.fillRect(ox, oy, ow, oh, TFT_DARKGREY);
            tft.drawRect(ox, oy, ow, oh, TFT_WHITE);
          }
        } else if (obs[i].getType() == OB_PLATFORM) {
          tft.fillRect(ox, oy, ow, oh, TFT_BLUE);
          tft.drawRect(ox, oy, ow, oh, TFT_WHITE);
          tft.fillRect(ox, oy, ow, 4, TFT_LIGHTGREY);
        }
      }

      // indicadores
      int maxAir = game.getMaxAirJumps();
      int remAir = game.getRemainingAirJumps();
      if (maxAir > 0) {
        tft.setTextDatum(TR_DATUM);
        tft.setTextColor(TFT_YELLOW);
        char buf[32]; sprintf(buf, "max:%d rem:%d", maxAir+1, remAir);
        tft.drawString(buf, DISP_W - 6 - 40, 6);
      }

    // ---------- GAME OVER ----------
    } else if (s == GAME_OVER) {
      int sel = game.getMenuSelGameOver();
      int yOpt = DISP_H/2;
      int gap = 120;
      int x0 = DISP_W/2 - gap/2;
      int x1 = DISP_W/2 + gap/2;

      if (menuSprite) {
        if (!menuEndDrawn) {
          menuSprite->fillSprite(TFT_BLACK);
          menuSprite->setTextDatum(TC_DATUM);
          menuSprite->setTextColor(TFT_WHITE);
          menuSprite->drawString("GAME OVER", DISP_W/2, DISP_H/4);
          menuSprite->setTextDatum(TL_DATUM);
          menuSprite->setTextColor(TFT_LIGHTGREY);
          menuSprite->drawString("Izq/Dch: selec  Abajo: confirma", 8, DISP_H - 24);
          menuSprite->setTextDatum(TC_DATUM);
          menuSprite->setTextColor(TFT_WHITE);
          menuSprite->drawString("REINICIAR", x0, yOpt);
          menuSprite->drawString("MENU", x1, yOpt);
          menuEndDrawn = true;
          prevEndSel = -1;
        }
        if (sel != prevEndSel) {
          if (prevEndSel >= 0) {
            int px = (prevEndSel==0)?x0:x1;
            menuSprite->fillRect(px-50, yOpt-20, 100, 40, TFT_BLACK);
            menuSprite->setTextDatum(TC_DATUM); menuSprite->setTextColor(TFT_WHITE);
            if (prevEndSel == 0) menuSprite->drawString("REINICIAR", x0, yOpt);
            else menuSprite->drawString("MENU", x1, yOpt);
          }
          int nx = (sel==0)?x0:x1;
          menuSprite->fillRect(nx-50, yOpt-20, 100, 40, TFT_WHITE);
          menuSprite->setTextDatum(TC_DATUM); menuSprite->setTextColor(TFT_BLACK);
          if (sel == 0) menuSprite->drawString("REINICIAR", x0, yOpt);
          else menuSprite->drawString("MENU", x1, yOpt);
          prevEndSel = sel;
        }
        menuSprite->pushSprite(0,0);
      } else {
        if (!menuEndDrawn) {
          tft.fillScreen(TFT_BLACK);
          tft.setTextDatum(TC_DATUM);
          tft.setTextColor(TFT_WHITE);
          tft.drawString("GAME OVER", DISP_W/2, DISP_H/4);
          tft.setTextDatum(TL_DATUM);
          tft.setTextColor(TFT_LIGHTGREY);
          tft.drawString("Izq/Dch: selec  Abajo: confirma", 8, DISP_H - 24);
          tft.setTextDatum(TC_DATUM);
          tft.setTextColor(TFT_WHITE);
          tft.drawString("REINICIAR", x0, yOpt);
          tft.drawString("MENU", x1, yOpt);
          menuEndDrawn = true;
          prevEndSel = -1;
        }
        if (sel != prevEndSel) {
          if (prevEndSel >= 0) {
            int px = (prevEndSel==0)?x0:x1;
            tft.fillRect(px-50, yOpt-20, 100, 40, TFT_BLACK);
            tft.setTextDatum(TC_DATUM); tft.setTextColor(TFT_WHITE);
            if (prevEndSel == 0) tft.drawString("REINICIAR", x0, yOpt);
            else tft.drawString("MENU", x1, yOpt);
          }
          int nx = (sel==0)?x0:x1;
          tft.fillRect(nx-50, yOpt-20, 100, 40, TFT_WHITE);
          tft.setTextDatum(TC_DATUM); tft.setTextColor(TFT_BLACK);
          if (sel == 0) tft.drawString("REINICIAR", x0, yOpt);
          else tft.drawString("MENU", x1, yOpt);
          prevEndSel = sel;
        }
      }

    // ---------- LEVEL COMPLETE ----------
    } else if (s == LEVEL_COMPLETE) {
      int sel = game.getMenuSelGameOver();
      int yOpt = DISP_H/2;
      int gap = 120;
      int x0 = DISP_W/2 - gap/2;
      int x1 = DISP_W/2 + gap/2;

      if (menuSprite) {
        if (!menuEndDrawn) {
          menuSprite->fillSprite(TFT_BLACK);
          menuSprite->setTextDatum(TC_DATUM);
          menuSprite->setTextColor(TFT_WHITE);
          menuSprite->drawString("NIVEL COMPLETADO", DISP_W/2, DISP_H/4);
          menuSprite->setTextDatum(TL_DATUM);
          menuSprite->setTextColor(TFT_LIGHTGREY);
          menuSprite->drawString("Izq/Dch: selec  Abajo: confirma", 8, DISP_H - 24);
          menuSprite->setTextDatum(TC_DATUM);
          menuSprite->setTextColor(TFT_WHITE);
          menuSprite->drawString("REINICIAR", x0, yOpt);
          menuSprite->drawString("MENU", x1, yOpt);
          menuEndDrawn = true;
          prevEndSel = -1;
        }
        if (sel != prevEndSel) {
          if (prevEndSel >= 0) {
            int px = (prevEndSel==0)?x0:x1;
            menuSprite->fillRect(px-50, yOpt-20, 100, 40, TFT_BLACK);
            menuSprite->setTextDatum(TC_DATUM); menuSprite->setTextColor(TFT_WHITE);
            if (prevEndSel == 0) menuSprite->drawString("REINICIAR", x0, yOpt);
            else menuSprite->drawString("MENU", x1, yOpt);
          }
          int nx = (sel==0)?x0:x1;
          menuSprite->fillRect(nx-50, yOpt-20, 100, 40, TFT_WHITE);
          menuSprite->setTextDatum(TC_DATUM); menuSprite->setTextColor(TFT_BLACK);
          if (sel == 0) menuSprite->drawString("REINICIAR", x0, yOpt);
          else menuSprite->drawString("MENU", x1, yOpt);
          prevEndSel = sel;
        }
        menuSprite->pushSprite(0,0);
      } else {
        if (!menuEndDrawn) {
          tft.fillScreen(TFT_BLACK);
          tft.setTextDatum(TC_DATUM);
          tft.setTextColor(TFT_WHITE);
          tft.drawString("NIVEL COMPLETADO", DISP_W/2, DISP_H/4);
          tft.setTextDatum(TL_DATUM);
          tft.setTextColor(TFT_LIGHTGREY);
          tft.drawString("Izq/Dch: selec  Abajo: confirma", 8, DISP_H - 24);
          tft.setTextDatum(TC_DATUM);
          tft.setTextColor(TFT_WHITE);
          tft.drawString("REINICIAR", x0, yOpt);
          tft.drawString("MENU", x1, yOpt);
          menuEndDrawn = true;
          prevEndSel = -1;
        }
        if (sel != prevEndSel) {
          if (prevEndSel >= 0) {
            int px = (prevEndSel==0)?x0:x1;
            tft.fillRect(px-50, yOpt-20, 100, 40, TFT_BLACK);
            tft.setTextDatum(TC_DATUM); tft.setTextColor(TFT_WHITE);
            if (prevEndSel == 0) tft.drawString("REINICIAR", x0, yOpt);
            else tft.drawString("MENU", x1, yOpt);
          }
          int nx = (sel==0)?x0:x1;
          tft.fillRect(nx-50, yOpt-20, 100, 40, TFT_WHITE);
          tft.setTextDatum(TC_DATUM); tft.setTextColor(TFT_BLACK);
          if (sel == 0) tft.drawString("REINICIAR", x0, yOpt);
          else tft.drawString("MENU", x1, yOpt);
          prevEndSel = sel;
        }
      }
    }

    xSemaphoreGive(tftMutex);
  }
}

void gameTask(void* pv) {
  (void)pv;
  TickType_t lastWake = xTaskGetTickCount();
  static TickType_t soundLevelStart = 0;
  uint64_t lastUs = esp_timer_get_time();

  for (;;) {
    KeyEvent ev;
    while (xQueueReceive(keyQueue, &ev, 0) == pdTRUE) {
      if (game.getState() == RUNNING) {
        if (ev.index == 1) game.tryJump();
      } else if (game.getState() == GAME_OVER || game.getState() == LEVEL_COMPLETE) {
        if (ev.index == 0) game.menuLeft();
        else if (ev.index == 3) game.menuRight();
        else if (ev.index == 2) game.menuConfirm();
      } else if (game.getState() == MAIN_MENU) {
        if (ev.index == 0) game.mainMenuLeft();
        else if (ev.index == 3) game.mainMenuRight();
        else if (ev.index == 2) game.mainMenuConfirm();
      }
    }

    uint64_t nowUs = esp_timer_get_time();
    uint64_t deltaUs = nowUs - lastUs;
    lastUs = nowUs;
    float dt = (float)deltaUs / 1e6f;
    if (dt > 0.05f) dt = 0.05f;

    game.update(dt);

    GameState curState = game.getState();
    if (curState == RUNNING && soundLevelStart == 0) {
      soundLevelStart = xTaskGetTickCount();
      soundPlayer.start(game.getCurrentLevel());
    }
    if (curState == RUNNING && soundLevelStart != 0) {
      TickType_t now = xTaskGetTickCount();
      if ((now - soundLevelStart) >= pdMS_TO_TICKS(15000)) {
        soundPlayer.stop();
        soundLevelStart = 0;
        game.completeLevel();
      }
    }
    if (curState == GAME_OVER) { soundPlayer.stop(); soundLevelStart = 0; }
    if (curState == MAIN_MENU) soundLevelStart = 0;

    if (g_render_task_handle) xTaskNotifyGive(g_render_task_handle);
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS((uint32_t)(TIME_STEP * 1000.0f)));
  }
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(50);
  esp_log_level_set("*", ESP_LOG_NONE);
  esp_log_level_set("NimBLE", ESP_LOG_NONE);
  Serial.println("Inicializando JumpGame - orbes por tipo (amarilla/cian/roja) debug");

  keyQueue = xQueueCreate(16, sizeof(KeyEvent));
  if (!keyQueue) { Serial.println("Error creando cola"); while (1) delay(1000); }
  tftMutex = xSemaphoreCreateMutex();
  if (!tftMutex) { Serial.println("Error creando mutex"); while (1) delay(1000); }

  tft.init();
  tft.setRotation(1);

  Serial.printf("heap 8bit libre:   %u bytes\n", heap_caps_get_free_size(MALLOC_CAP_8BIT));
  Serial.printf("heap DMA libre:    %u bytes\n", heap_caps_get_free_size(MALLOC_CAP_DMA));
  Serial.printf("heap SPIRAM libre: %u bytes\n", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  Serial.printf("largest free block (8bit): %u bytes\n", heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

  Serial.println("Intentando crear sprites por objeto...");
  bool ok;

  ok = tryCreateSprite(spriteCube, SPR_CUBE_W, SPR_CUBE_H, 16);
  if (!ok) ok = tryCreateSprite(spriteCube, SPR_CUBE_W, SPR_CUBE_H, 8);
  Serial.printf("spriteCube ok=%d\n", spriteCube ? 1 : 0);

  ok = tryCreateSprite(spriteSpike, SPR_SPIKE_W, SPR_SPIKE_H, 16);
  if (!ok) ok = tryCreateSprite(spriteSpike, SPR_SPIKE_W, SPR_SPIKE_H, 8);
  Serial.printf("spriteSpike ok=%d\n", spriteSpike ? 1 : 0);

  ok = tryCreateSprite(spriteColumn, SPR_COLUMN_W, SPR_COLUMN_H, 16);
  if (!ok) ok = tryCreateSprite(spriteColumn, SPR_COLUMN_W, SPR_COLUMN_H, 8);
  Serial.printf("spriteColumn ok=%d\n", spriteColumn ? 1 : 0);

  // crear sprites para cada tipo de orbe 
  bool okY = tryCreateSprite(spriteOrbYellow, SPR_ORB_W, SPR_ORB_H, 16);
  if (!okY) okY = tryCreateSprite(spriteOrbYellow, SPR_ORB_W, SPR_ORB_H, 8);
  Serial.printf("spriteOrbYellow ok=%d\n", spriteOrbYellow ? 1 : 0);

  bool okC = tryCreateSprite(spriteOrbCyan, SPR_ORB_W, SPR_ORB_H, 16);
  if (!okC) okC = tryCreateSprite(spriteOrbCyan, SPR_ORB_W, SPR_ORB_H, 8);
  Serial.printf("spriteOrbCyan ok=%d\n", spriteOrbCyan ? 1 : 0);

  bool okR = tryCreateSprite(spriteOrbRed, SPR_ORB_W, SPR_ORB_H, 16);
  if (!okR) okR = tryCreateSprite(spriteOrbRed, SPR_ORB_W, SPR_ORB_H, 8);
  Serial.printf("spriteOrbRed ok=%d\n", spriteOrbRed ? 1 : 0);

  // dibujar cada sprite si se creó
  if (spriteCube) {
    spriteCube->fillSprite(TFT_BLACK);
    spriteCube->fillRect(0, 0, SPR_CUBE_W, SPR_CUBE_H, TFT_RED);
    spriteCube->drawRect(0, 0, SPR_CUBE_W, SPR_CUBE_H, TFT_WHITE);
  }
  if (spriteSpike) {
    spriteSpike->fillSprite(TFT_DARKGREY);
    int x0 = 0, y0 = SPR_SPIKE_H-1;
    int x1 = SPR_SPIKE_W-1, y1 = SPR_SPIKE_H-1;
    int xm = SPR_SPIKE_W/2, ym = 4;
    spriteSpike->fillTriangle(x0,y0,x1,y1,xm,ym,TFT_YELLOW);
    spriteSpike->drawLine(x0,y0,xm,ym,TFT_WHITE);
    spriteSpike->drawLine(x1,y1,xm,ym,TFT_WHITE);
  }
  if (spriteColumn) {
    spriteColumn->fillSprite(TFT_DARKGREY);
    spriteColumn->fillRect(0, SPR_COLUMN_H - 40, SPR_COLUMN_W, 40, TFT_DARKGREY);
    spriteColumn->drawRect(0, SPR_COLUMN_H - 40, SPR_COLUMN_W, 40, TFT_WHITE);
  }
  if (spriteOrbYellow) {
    spriteOrbYellow->fillSprite(TFT_BLACK);
    spriteOrbYellow->fillCircle(SPR_ORB_W/2, SPR_ORB_H/2, SPR_ORB_W/2, TFT_YELLOW);
    spriteOrbYellow->drawCircle(SPR_ORB_W/2, SPR_ORB_H/2, SPR_ORB_W/2, TFT_WHITE);
  }
  if (spriteOrbCyan) {
    spriteOrbCyan->fillSprite(TFT_BLACK);
    spriteOrbCyan->fillCircle(SPR_ORB_W/2, SPR_ORB_H/2, SPR_ORB_W/2, TFT_CYAN);
    spriteOrbCyan->drawCircle(SPR_ORB_W/2, SPR_ORB_H/2, SPR_ORB_W/2, TFT_WHITE);
  }
  if (spriteOrbRed) {
    spriteOrbRed->fillSprite(TFT_BLACK);
    spriteOrbRed->fillCircle(SPR_ORB_W/2, SPR_ORB_H/2, SPR_ORB_W/2, TFT_RED);
    spriteOrbRed->drawCircle(SPR_ORB_W/2, SPR_ORB_H/2, SPR_ORB_W/2, TFT_WHITE);
  }

  spritesAvailable = (spriteCube != nullptr) || (spriteSpike != nullptr) || (spriteColumn != nullptr)
                     || (spriteOrbYellow != nullptr) || (spriteOrbCyan != nullptr) || (spriteOrbRed != nullptr);

  Serial.printf("spritesAvailable=%d (cube=%d spike=%d column=%d orbY=%d orbC=%d orbR=%d)\n",
                spritesAvailable ? 1 : 0,
                spriteCube ? 1 : 0,
                spriteSpike ? 1 : 0,
                spriteColumn ? 1 : 0,
                spriteOrbYellow ? 1 : 0,
                spriteOrbCyan ? 1 : 0,
                spriteOrbRed ? 1 : 0);
  size_t freeHeap = heap_caps_get_free_size(MALLOC_CAP_8BIT);
  Serial.printf("heap libre tras crear sprites: %u bytes\n", (unsigned)freeHeap);

  game.setDisplaySize(tft.width(), tft.height());

  if (xSemaphoreTake(tftMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
    tft.fillScreen(TFT_BLACK);
    tft.setTextDatum(TC_DATUM);
    tft.setTextColor(TFT_WHITE);
    tft.drawString("JumpGame", tft.width()/2, 10);
    tft.drawString("Selecciona NIVEL en el menu", tft.width()/2, 30);
    xSemaphoreGive(tftMutex);
  }

  keyboard.begin();
  soundPlayer.begin();

  xTaskCreatePinnedToCore(soundTask, "soundTask", 2048, nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(readerTask, "readerTask", 2048, nullptr, 3, nullptr, 1);
  xTaskCreatePinnedToCore(renderTask, "renderTask", 8192, nullptr, 1, &g_render_task_handle, 1);
  xTaskCreatePinnedToCore(gameTask, "gameTask", 4096, nullptr, 2, nullptr, 1);

  Serial.println("Tareas creadas.");
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}