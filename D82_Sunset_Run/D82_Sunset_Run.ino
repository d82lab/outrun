/*
  =====================================================================
   .D82 SUNSET RUN  -  OutRun-hangulatú pszeudo-3D autós játék
   M5Stack Cardputer (ESP32-S3, 240x135 kijelző)
   (c) 2026 Dudik László - d82lab.hu  |  Ingyenes, nem üzleti célú alkotás
  =====================================================================
   IRÁNYÍTÁS
     Z  (vagy , / A) = balra      /  (vagy D) = jobbra
     ;  (vagy W) = gáz            .  (vagy S) = fék
     G = automata gáz be/ki  (alapból BE: elég csak kormányozni!)
     M = hang be/ki     P = szünet     ENTER vagy G0 gomb = start
     R = kép megfordítása 180 fokkal (ha fejjel lefelé lenne)
     L = nyelv: magyar / English
     ` (ESC) = vissza a címképernyőre
   JÁTÉK
     Érj el a következő CHECKPOINT kapuig, mielőtt lejár az idő!
     Minden kapu: plusz idő, új pálya-téma (part, naplemente,
     sivatag, neon város, havas hegyek). Kerüld a forgalmat és a fákat.
   FORDÍTÁS
     Arduino IDE + "M5Stack" board csomag, alaplap: M5Cardputer
     Könyvtár: M5Cardputer (a M5Unified/M5GFX-et magával hozza)
  =====================================================================
*/
#include <M5Cardputer.h>
#include <Preferences.h>
#include <math.h>

// ------------------------------------------------------------------ kijelző
constexpr int SW = 240, SH = 135;
constexpr int HZ = SH / 2 + 1;              // háttér-horizont
M5Canvas cv(&M5Cardputer.Display);
Preferences prefs;

#define C565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
constexpr uint16_t C_BLK = C565(0, 0, 0),       C_WHT = C565(255, 255, 255);
constexpr uint16_t C_YEL = C565(255, 225, 40),  C_RED = C565(255, 40, 40);
constexpr uint16_t C_CYN = C565(0, 230, 255),   C_PNK = C565(255, 80, 200);
constexpr uint16_t C_GRN = C565(60, 230, 90),   C_GRY = C565(120, 120, 130);
constexpr uint16_t C_DGR = C565(40, 40, 46);


// ------------------------------------------------------------------ pálya / fizika
constexpr float SEG_L     = 200.0f;
constexpr int   N_SEG     = 2700;
constexpr int   CP_SEGS   = 900;            // checkpointok távolsága (szegmens)
constexpr int   RUMBLE    = 3;
constexpr float ROAD_W    = 2000.0f;
constexpr float CAM_H     = 1000.0f;
constexpr float CAM_DEPTH = 0.84f;          // ~100 fokos látószög
constexpr float PLAYER_Z  = CAM_H * CAM_DEPTH;
constexpr int   DRAW      = 70;             // látótáv (szegmens)
constexpr float TRACK_LEN = N_SEG * SEG_L;
constexpr float MAXSPD    = SEG_L * 60.0f;
constexpr float ACCEL     =  MAXSPD / 5.0f;
constexpr float BRAKE     = -MAXSPD;
constexpr float DECEL     = -MAXSPD / 5.0f;
constexpr float OFF_DECEL = -MAXSPD / 2.0f;
constexpr float OFF_LIMIT =  MAXSPD / 4.0f;
constexpr float CENTRIF   = 0.18f;          // kicsi => könnyen bevehető kanyarok
constexpr float STEER     = 1.9f;
constexpr float CAR_W     = 560.0f;
constexpr int   NCARS     = 16;
constexpr float START_TIME = 50.0f;

struct Seg { float curve; float y; int8_t decoL, decoR; uint8_t kindL, kindR; };
Seg seg[N_SEG];
int nSeg = 0;

struct Car { float z, off, spd; uint16_t col; };
Car cars[NCARS];
const uint16_t CARCOL[] = { C565(255,220,0), C565(0,170,255), C565(250,250,250), C565(60,220,80),
                            C565(255,120,0), C565(180,60,255), C565(255,60,130) };
const float LANES[3] = { -0.66f, 0.0f, 0.66f };

// ------------------------------------------------------------------ témák
enum { D_PALM, D_CACTUS, D_LAMP, D_PINE };
enum { SKY_SUN, SKY_SYNTH, SKY_NIGHT, SKY_SNOW };
struct Theme {
  const char* name;
  uint16_t skyTop, skyBot, sun, mtnFar, mtnNear;
  uint16_t grass1, grass2, rumble1, rumble2, road1, road2, lane;
  uint16_t deco1, deco2;
  uint8_t decoType, skyType;
};
const Theme THEMES[] = {
  {"NAPFENYES PART", C565(30,110,255), C565(150,215,255), C565(255,240,120), C565(120,160,220), C565(60,140,90),
    C565(60,200,70), C565(45,175,60), C565(250,250,250), C565(230,40,40), C565(115,115,125), C565(105,105,115), C565(250,250,250),
    C565(140,90,40), C565(40,170,60), D_PALM, SKY_SUN},
  {"NAPLEMENTE", C565(40,10,90), C565(255,110,80), C565(255,210,60), C565(150,50,130), C565(90,30,100),
    C565(110,40,130), C565(90,30,110), C565(255,60,170), C565(250,240,250), C565(70,60,90), C565(62,54,82), C565(255,220,80),
    C565(40,10,50), C565(60,15,70), D_PALM, SKY_SYNTH},
  {"SIVATAG", C565(240,140,50), C565(255,225,150), C565(255,255,210), C565(210,120,70), C565(180,90,50),
    C565(235,195,115), C565(220,175,100), C565(210,60,30), C565(250,240,220), C565(150,125,100), C565(140,115,92), C565(250,240,220),
    C565(40,150,60), C565(110,210,110), D_CACTUS, SKY_SUN},
  {"NEON VAROS", C565(5,5,25), C565(60,20,100), C565(230,230,255), C565(40,30,90), C565(20,15,50),
    C565(25,20,50), C565(18,14,38), C565(0,240,255), C565(255,0,200), C565(45,45,60), C565(38,38,52), C565(0,240,255),
    C565(120,120,140), C565(0,255,255), D_LAMP, SKY_NIGHT},
  {"HAVAS HEGYEK", C565(80,150,240), C565(215,235,255), C565(255,255,230), C565(150,170,210), C565(90,110,150),
    C565(240,245,255), C565(215,225,245), C565(30,90,210), C565(250,250,250), C565(95,100,115), C565(85,90,105), C565(250,250,250),
    C565(20,90,50), C565(250,250,255), D_PINE, SKY_SNOW},
};
constexpr int NT = sizeof(THEMES) / sizeof(THEMES[0]);
const char* const STAGE_EN[] = {"SUNNY BEACH", "SUNSET BLVD", "DESERT", "NEON CITY", "SNOWY PEAKS"};
struct Proj { float scale, camZ; int x, y, w; };

static uint16_t mix(uint16_t a, uint16_t b, float t) {
  if (t <= 0.f) return a;
  if (t >= 1.f) return b;
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
  int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  int r = ar + (int)((br - ar) * t), g = ag + (int)((bg - ag) * t), bl = ab + (int)((bb - ab) * t);
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

// ------------------------------------------------------------------ állapot
enum State { ST_TITLE, ST_PLAY, ST_PAUSE, ST_OVER };
State state = ST_TITLE;
float position = 0, playerX = 0, speed = 0, timeLeft = START_TIME, bgOff = 0;
float skyT = 1, msgT = 0, shakeT = 0, overT = 0, crashCd = 0, scoreF = 0, engineF = 0;
int stage = 0, prevTheme = 0, lastBlock = 0, steerDir = 0, lastSec = 99;
uint32_t score = 0, hiScore = 0, lastMs = 0, engMs = 0;
bool flip = false;
bool en = true;                             // nyelv: true = English, false = magyar
#define TR(hu, eng) (en ? (eng) : (hu))
uint8_t landRot[2] = {1, 3};
bool autoGas = true, sound = true, offroad = false, braking = false, newRecord = false;
bool kLeft, kRight, kGas, kBrake;
char msg[32] = "", msg2[32] = "";
uint16_t fogColor = 0;

uint8_t mtnFar[512], mtnNear[512], bld[64];
uint8_t starX[40], starY[40];

struct Btn { bool prev = false; bool fire(bool now) { bool r = now && !prev; prev = now; return r; } };
Btn bEnter, bG, bM, bP, bEsc, bR, bL;

// ------------------------------------------------------------------ véletlen
static uint32_t rs = 0xD82D82u;
static uint32_t rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int rndi(int a, int b) { return a + (int)(rnd() % (uint32_t)(b - a + 1)); }
static float rndf() { return (rnd() & 0xFFFF) / 65535.0f; }

// ------------------------------------------------------------------ segédek
static const char* stageName(int i) { return en ? STAGE_EN[i] : THEMES[i].name; }
static inline float wrapPos(float p) { while (p >= TRACK_LEN) p -= TRACK_LEN; while (p < 0) p += TRACK_LEN; return p; }
static inline int segIndex(float z) { int i = (int)(z / SEG_L) % N_SEG; return i < 0 ? i + N_SEG : i; }
static inline float y1Of(int i) { return seg[(i + N_SEG - 1) % N_SEG].y; }

static void rrect(int x, int y, int w, int h, int r, uint16_t c) {
  if (w <= 0 || h <= 0) return;
  int m = (w < h ? w : h) / 2;
  if (r > m) r = m;
  if (r < 1) cv.fillRect(x, y, w, h, c); else cv.fillRoundRect(x, y, w, h, r, c);
}
static void trap(int x1, int y1, int w1, int x2, int y2, int w2, uint16_t c) {
  cv.fillTriangle(x1 - w1, y1, x1 + w1, y1, x2 + w2, y2, c);
  cv.fillTriangle(x1 - w1, y1, x2 + w2, y2, x2 - w2, y2, c);
}
static void txt(const char* s, int x, int y, float size, uint16_t c, uint8_t d) {
  cv.setTextSize(size);
  cv.setTextDatum(d);
  cv.setTextColor(C_BLK);
  cv.drawString(s, x + 1, y + 1);
  cv.setTextColor(c);
  cv.drawString(s, x, y);
}

// ------------------------------------------------------------------ hang
static void sfx(float f, uint32_t ms, bool queue = false) {
  if (sound) M5Cardputer.Speaker.tone(f, ms, 1, !queue);
}
static void updateSound() {
  bool want = sound && (state == ST_PLAY || state == ST_OVER) && speed > 30;
  if (want) {
    float f = 55 + speed / MAXSPD * 200.0f;
    if (fabsf(f - engineF) > 4 || millis() - engMs > 700) {
      M5Cardputer.Speaker.tone(f, 1000, 0, true);
      engineF = f; engMs = millis();
    }
  } else if (engineF != 0) {
    M5Cardputer.Speaker.stop(0);
    engineF = 0;
  }
}

// ------------------------------------------------------------------ pályaépítés
static float lastY() { return nSeg ? seg[nSeg - 1].y : 0; }
static void addSegment(float curve, float y) {
  if (nSeg >= N_SEG) return;
  seg[nSeg++] = { curve, y, 0, 0, 0, 0 };
}
static float easeIn(float a, float b, float p) { return a + (b - a) * p * p; }
static float easeInOut(float a, float b, float p) { return a + (b - a) * ((-cosf(p * PI) / 2) + 0.5f); }
static void addRoad(int enter, int hold, int leave, float curve, float hill) {
  float sy = lastY(), ey = sy + hill * SEG_L;
  int total = enter + hold + leave;
  if (total <= 0) return;
  for (int n = 0; n < enter; n++) addSegment(easeIn(0, curve, (float)n / enter), easeInOut(sy, ey, (float)n / total));
  for (int n = 0; n < hold; n++)  addSegment(curve, easeInOut(sy, ey, (float)(enter + n) / total));
  for (int n = 0; n < leave; n++) addSegment(easeInOut(curve, 0, (float)n / leave), easeInOut(sy, ey, (float)(enter + hold + n) / total));
}

static void buildTrack() {
  nSeg = 0;
  rs = 0xD82D82u;                       // mindig ugyanaz a pálya
  addRoad(10, 50, 10, 0, 0);            // rajtegyenes
  while (nSeg < N_SEG - 300) {
    int e = rndi(15, 30), h = rndi(20, 60), l = rndi(15, 30);
    int cv_ = rndi(0, 4);
    float curve = (cv_ == 0) ? 0 : (rndi(0, 1) ? 1.f : -1.f) * (cv_ <= 2 ? 2.f : (cv_ == 3 ? 3.f : 4.f));
    float hill = 0;
    int hv = rndi(0, 4);
    if (hv >= 2) {
      float m = hv == 2 ? 10 : (hv == 3 ? 20 : 30);
      int dir = rndi(0, 1) ? 1 : -1;
      if (lastY() > 6000) dir = -1;
      if (lastY() < -6000) dir = 1;
      hill = m * dir;
    }
    if (rndi(0, 5) == 0) {              // S-kanyar
      float c = curve != 0 ? curve : 3;
      addRoad(e, h / 2, l, c, hill / 2);
      addRoad(e, h / 2, l, -c, hill / 2);
    } else {
      addRoad(e, h, l, curve, hill);
    }
  }
  int rem = N_SEG - nSeg, a = rem / 3;
  addRoad(a, a, rem - 2 * a, 0, -lastY() / SEG_L);   // vissza nulla magasságra
  while (nSeg < N_SEG) addSegment(0, 0);
  seg[N_SEG - 1].y = 0;

  // díszletek: fák/kaktuszok/lámpák, bokrok, D82 reklámtáblák
  for (int i = 0; i < N_SEG; i++) {
    Seg& s = seg[i];
    int m = i % CP_SEGS;
    if (m < 4 || m > CP_SEGS - 3) continue;
    if (i % 150 == 70)       { s.kindR = 2; s.decoR = 17; }
    else if (i % 150 == 145) { s.kindL = 2; s.decoL = -17; }
    if (i % 6 == 0 && rndi(0, 3) && !s.kindL) { s.kindL = 1; s.decoL = -(int8_t)rndi(13, 22); }
    if (i % 6 == 3 && rndi(0, 3) && !s.kindR) { s.kindR = 1; s.decoR = (int8_t)rndi(13, 22); }
    if (!s.kindL && rndi(0, 9) == 0) { s.kindL = 3; s.decoL = -(int8_t)rndi(12, 30); }
    if (!s.kindR && rndi(0, 9) == 0) { s.kindR = 3; s.decoR = (int8_t)rndi(12, 30); }
  }
}

static void buildBackground() {
  for (int x = 0; x < 512; x++) {
    float a = x * 2.0f * PI / 512.0f;
    mtnFar[x]  = (uint8_t)(20 + 9 * sinf(a * 3) + 6 * sinf(a * 7 + 1) + 3 * sinf(a * 17 + 2));
    mtnNear[x] = (uint8_t)(11 + 7 * sinf(a * 5 + 2) + 4 * sinf(a * 11) + 2 * sinf(a * 23 + 1));
  }
  for (int i = 0; i < 64; i++) bld[i] = (uint8_t)rndi(10, 40);
  for (int i = 0; i < 40; i++) { starX[i] = (uint8_t)rndi(0, SW - 1); starY[i] = (uint8_t)rndi(0, HZ - 25); }
}

static void initCars() {
  for (int k = 0; k < NCARS; k++) {
    cars[k].z   = (40 + rndi(0, N_SEG - 60)) * SEG_L;
    cars[k].off = LANES[rndi(0, 2)] + (rndf() - 0.5f) * 0.1f;
    cars[k].spd = MAXSPD * (0.25f + 0.3f * rndf());
    cars[k].col = CARCOL[rndi(0, 6)];
  }
}

// ------------------------------------------------------------------ játékmenet
static void resetRun() {
  position = 0; playerX = 0; speed = 0; stage = 0; prevTheme = 0; skyT = 1; lastBlock = 0;
  bgOff = 0; timeLeft = START_TIME; scoreF = 0; score = 0; crashCd = 0; newRecord = false; lastSec = 99;
}
static void showMsg(const char* a, const char* b, float t) {
  strncpy(msg, a, sizeof(msg) - 1); msg[sizeof(msg) - 1] = 0;
  strncpy(msg2, b, sizeof(msg2) - 1); msg2[sizeof(msg2) - 1] = 0;
  msgT = t;
}
static void startGame() {
  resetRun();
  initCars();
  state = ST_PLAY;
  showMsg("GO!", stageName(0), 2.0f);
  sfx(660, 120); sfx(990, 200, true);
}
static void gameOver() {
  state = ST_OVER; overT = 0;
  score = (uint32_t)scoreF;
  if (score > hiScore) { hiScore = score; newRecord = true; prefs.putUInt("hi", hiScore); }
  sfx(400, 200); sfx(300, 200, true); sfx(200, 400, true);
}
static void crash() {
  crashCd = 0.6f; shakeT = 0.35f;
  sfx(90, 180);
}

static void updateGame(float dt, bool ai, bool control) {
  int pi = segIndex(position + PLAYER_Z);
  float spct = speed / MAXSPD;
  bool L = false, R = false, G = false, B = false;

  if (ai) {                                 // demó-sofőr a címképernyőn
    float pz = position + PLAYER_Z, target = 0;
    for (int k = 0; k < NCARS; k++) {
      float dz = cars[k].z - pz;
      if (dz < -TRACK_LEN / 2) dz += TRACK_LEN;
      if (dz > TRACK_LEN / 2) dz -= TRACK_LEN;
      if (dz > 0 && dz < 4000 && fabsf(cars[k].off - target) < 0.45f) target = cars[k].off > 0 ? -0.66f : 0.66f;
    }
    L = playerX > target + 0.08f;
    R = playerX < target - 0.08f;
    G = speed < MAXSPD * 0.8f;
  } else if (control) {
    L = kLeft; R = kRight; B = kBrake;
    G = autoGas ? !B : kGas;
  }
  steerDir = L ? -1 : (R ? 1 : 0);
  braking = B;

  float steer = dt * STEER * fmaxf(spct, 0.3f) * (speed > 50 ? 1.f : 0.f);
  if (L) playerX -= steer;
  if (R) playerX += steer;
  playerX -= dt * 2.0f * spct * spct * seg[pi].curve * CENTRIF;

  if (B) speed += BRAKE * dt;
  else if (G) speed += ACCEL * dt;
  else speed += DECEL * dt;

  offroad = fabsf(playerX) > 1.0f;
  if (offroad && speed > OFF_LIMIT) speed += OFF_DECEL * dt;

  if (crashCd > 0) crashCd -= dt;
  if (!ai) {
    float pz = position + PLAYER_Z;
    for (int k = 0; k < NCARS; k++) {           // forgalom
      float dz = cars[k].z - pz;
      if (dz < -TRACK_LEN / 2) dz += TRACK_LEN;
      if (dz > TRACK_LEN / 2) dz -= TRACK_LEN;
      if (dz > -60 && dz < 160 && fabsf(cars[k].off - playerX) < 0.36f && speed > cars[k].spd) {
        speed = cars[k].spd * 0.6f;
        position = wrapPos(cars[k].z - PLAYER_Z - 170);
        crash();
        break;
      }
    }
    if (offroad && crashCd <= 0) {              // fák, táblák, kapuoszlopok
      for (int k = 0; k < 2 && crashCd <= 0; k++) {
        int idx = (pi - k + N_SEG) % N_SEG;
        const Seg& s = seg[idx];
        bool hit = false;
        if ((s.kindL == 1 || s.kindL == 2) && fabsf(playerX - s.decoL / 10.f) < (s.kindL == 2 ? 0.45f : 0.25f)) hit = true;
        if ((s.kindR == 1 || s.kindR == 2) && fabsf(playerX - s.decoR / 10.f) < (s.kindR == 2 ? 0.45f : 0.25f)) hit = true;
        if (idx % CP_SEGS == 0 && fabsf(fabsf(playerX) - 1.3f) < 0.15f) hit = true;
        if (hit) { if (speed > MAXSPD / 6) speed = MAXSPD / 6; crash(); }
      }
    }
  }

  playerX = constrain(playerX, -2.2f, 2.2f);
  speed = constrain(speed, 0.f, MAXSPD);
  position = wrapPos(position + speed * dt);
  bgOff += seg[pi].curve * spct * dt * 25.0f;
  for (int k = 0; k < NCARS; k++) cars[k].z = wrapPos(cars[k].z + cars[k].spd * dt);

  // checkpoint átlépés -> új téma, plusz idő
  int block = segIndex(position) / CP_SEGS;
  if (block != lastBlock) {
    lastBlock = block;
    prevTheme = stage % NT;
    stage++;
    skyT = 0;
    if (state == ST_PLAY) {
      int bonus = 27 - 2 * stage;
      if (bonus < 12) bonus = 12;
      timeLeft += bonus;
      scoreF += 1000;
      char b[32];
      snprintf(b, sizeof(b), "CHECKPOINT +%d", bonus);
      showMsg(b, stageName(stage % NT), 2.5f);
      sfx(880, 100); sfx(1320, 180, true);
    }
  }
  if (skyT < 1) { skyT += dt / 1.5f; if (skyT > 1) skyT = 1; }

  if (state == ST_PLAY) {
    timeLeft -= dt;
    scoreF += speed * dt * 0.005f;
    score = (uint32_t)scoreF;
    int sec = (int)ceilf(timeLeft);
    if (timeLeft < 10 && sec != lastSec && sec > 0) { lastSec = sec; sfx(1500, 40); }
    if (timeLeft <= 0) { timeLeft = 0; gameOver(); }
  }
}

// ------------------------------------------------------------------ vetítés
Proj P1[DRAW], P2[DRAW];
int clipY[DRAW], segOf[DRAW];
uint8_t thOf[DRAW];

static inline void project(Proj& p, float wy, float wz, float camX, float camY, float camZ) {
  p.camZ = wz - camZ;
  if (p.camZ <= CAM_DEPTH) { p.scale = 0; p.x = SW / 2; p.y = SH * 4; p.w = 0; return; }
  p.scale = CAM_DEPTH / p.camZ;
  const float hw = SW * 0.5f, hh = SH * 0.5f;
  p.x = (int)lroundf(hw + p.scale * (-camX) * hw);
  p.y = (int)lroundf(hh - p.scale * (wy - camY) * hh);
  p.w = (int)lroundf(p.scale * ROAD_W * hw);
}

// ------------------------------------------------------------------ rajzolás: háttér
static void drawBackground(const Theme& A, const Theme& B, float t) {
  uint16_t top = mix(A.skyTop, B.skyTop, t), bot = mix(A.skyBot, B.skyBot, t);
  for (int y = 0; y < HZ; y++) cv.drawFastHLine(0, y, SW, mix(top, bot, (float)y / HZ));
  uint8_t sky = t < 0.5f ? A.skyType : B.skyType;
  uint16_t sun = mix(A.sun, B.sun, t);
  int sx = (((int)(170 - bgOff * 0.15f)) % 320 + 320) % 320 - 40;

  if (sky == SKY_NIGHT) {
    for (int i = 0; i < 40; i++) cv.drawPixel(starX[i], starY[i], (i & 3) ? C565(200, 200, 255) : C_WHT);
    cv.fillCircle(sx, 20, 9, sun);
    cv.fillCircle(sx + 4, 17, 8, mix(top, bot, 17.0f / HZ));   // holdsarló
  } else {
    int sy = HZ - 22, r = sky == SKY_SYNTH ? 20 : 14;
    cv.fillCircle(sx, sy, r, sun);
    if (sky == SKY_SYNTH) {
      cv.fillCircle(sx, sy + 6, r - 6, mix(sun, C_PNK, 0.45f));
      for (int k = 0; k < 6; k++) {
        int ly = sy + 2 + k * 3;
        if (ly < sy + r) cv.fillRect(sx - r - 1, ly, 2 * r + 3, 1 + k / 2, mix(top, bot, (float)ly / HZ));
      }
    }
  }

  uint16_t mf = mix(A.mtnFar, B.mtnFar, t), mn = mix(A.mtnNear, B.mtnNear, t);
  int of = (int)(bgOff * 0.5f), on = (int)bgOff;
  for (int x = 0; x < SW; x++) {
    int h = mtnFar[(x + of) & 511];
    cv.drawFastVLine(x, HZ - h, h, mf);
    if (sky == SKY_SNOW && h > 25) cv.drawFastVLine(x, HZ - h, (h - 25) / 2 + 1, C_WHT);
  }
  if (sky == SKY_NIGHT) {                     // városi sziluett ablakokkal
    for (int x = 0; x < SW; x++) {
      int gx = x + on, idx = (gx >> 3) & 63, h = bld[idx];
      if ((gx & 7) == 7) continue;
      cv.drawFastVLine(x, HZ - h, h, mn);
      if ((gx & 3) == 1)
        for (int wy = HZ - h + 3; wy < HZ - 3; wy += 4)
          if (((idx * 7 + wy * 13) & 5) == 1) cv.drawPixel(x, wy, C_YEL);
    }
  } else {
    for (int x = 0; x < SW; x++) {
      int h = mtnNear[(x + on) & 511];
      cv.drawFastVLine(x, HZ - h, h, mn);
    }
  }
  cv.fillRect(0, HZ, SW, SH - HZ, mix(A.grass2, B.grass2, t));
}

// ------------------------------------------------------------------ rajzolás: út
static void drawSegment(int n, int i, const Theme& t, float fog, int maxy) {
  const Proj& a = P1[n];
  const Proj& b = P2[n];
  bool alt = (i / RUMBLE) & 1;
  uint16_t grass  = mix(alt ? t.grass1 : t.grass2, fogColor, fog);
  uint16_t rumble = mix(alt ? t.rumble1 : t.rumble2, fogColor, fog);
  uint16_t road   = mix(alt ? t.road1 : t.road2, fogColor, fog);

  cv.setClipRect(0, 0, SW, maxy);
  cv.fillRect(0, b.y, SW, a.y - b.y, grass);
  trap(a.x, a.y, a.w + a.w / 6, b.x, b.y, b.w + b.w / 6, rumble);
  trap(a.x, a.y, a.w, b.x, b.y, b.w, road);

  int m = i % CP_SEGS;
  if (m <= 1) {                               // sakktábla rajt/checkpoint csík
    for (int k = 0; k < 8; k++) {
      uint16_t c = ((k + m) & 1) ? C_BLK : C_WHT;
      float f = -1.0f + (2 * k + 1) / 8.0f;
      trap(a.x + (int)(a.w * f), a.y, a.w / 8, b.x + (int)(b.w * f), b.y, b.w / 8, c);
    }
  } else if (!alt && a.w > 24) {
    uint16_t lane = mix(t.lane, fogColor, fog);
    int lw1 = a.w / 28 > 0 ? a.w / 28 : 1, lw2 = b.w / 28;
    trap(a.x - a.w / 3, a.y, lw1, b.x - b.w / 3, b.y, lw2, lane);
    trap(a.x + a.w / 3, a.y, lw1, b.x + b.w / 3, b.y, lw2, lane);
  }
  cv.clearClipRect();
}

static void renderRoad() {
  int bi = segIndex(position);
  float bpct = fmodf(position, SEG_L) / SEG_L;
  int pi = segIndex(position + PLAYER_Z);
  float ppct = fmodf(position + PLAYER_Z, SEG_L) / SEG_L;
  float playerY = y1Of(pi) + (seg[pi].y - y1Of(pi)) * ppct;
  float camY = playerY + CAM_H, camX = playerX * ROAD_W;
  float x = 0, dx = -(seg[bi].curve * bpct);
  int maxy = SH;
  int cur = stage % NT, nxt = (stage + 1) % NT, bm = bi % CP_SEGS;

  for (int n = 0; n < DRAW; n++) {
    int i = (bi + n) % N_SEG;
    bool looped = (bi + n) >= N_SEG;
    float camZ = position - (looped ? TRACK_LEN : 0);
    project(P1[n], y1Of(i), i * SEG_L, camX - x, camY, camZ);
    project(P2[n], seg[i].y, (i + 1) * SEG_L, camX - x - dx, camY, camZ);
    x += dx;
    dx += seg[i].curve;
    segOf[n] = i;
    clipY[n] = maxy;
    thOf[n] = (bm + n >= CP_SEGS) ? nxt : cur;
    if (P1[n].camZ <= CAM_DEPTH || P2[n].y >= P1[n].y || P2[n].y >= maxy) continue;
    float fog = n < DRAW * 0.45f ? 0 : (n - DRAW * 0.45f) / (DRAW * 0.55f) * 0.9f;
    drawSegment(n, i, THEMES[thOf[n]], fog, maxy);
    maxy = P2[n].y;
  }
}

// ------------------------------------------------------------------ rajzolás: díszletek
static void drawPalm(int x, int y, float s, uint16_t trunk, uint16_t leaf) {
  int h = (int)(2400 * s);
  if (h < 4) return;
  int tw = (int)(120 * s); if (tw < 1) tw = 1;
  int bend = h / 10, pieces = h > 30 ? 6 : 3;
  for (int k = 0; k < pieces; k++) {
    float f0 = (float)k / pieces;
    int yy = y - (int)(h * (f0 + 1.0f / pieces));
    int ox = (int)(bend * f0 * f0);
    cv.fillRect(x + ox - tw / 2, yy, tw, h / pieces + 1, trunk);
  }
  int tx = x + bend, ty = y - h;
  int L = (int)(h * 0.42f), th = L / 7 > 0 ? L / 7 : 1;
  static const int8_t FR[8][2] = { {-10, 4}, {-9, -2}, {-5, -7}, {5, -7}, {9, -2}, {10, 4}, {-6, 9}, {6, 9} };
  for (int k = 0; k < 8; k++) {
    int ex = tx + FR[k][0] * L / 10, ey = ty + FR[k][1] * L * 6 / 100;
    cv.fillTriangle(tx, ty - th, tx, ty + th, ex, ey, leaf);
    cv.fillTriangle(tx - th, ty, tx + th, ty, ex, ey, leaf);
  }
  if (L > 6) cv.fillCircle(tx, ty + th, L / 10 > 0 ? L / 10 : 1, C565(110, 70, 30));
}
static void drawCactus(int x, int y, float s, uint16_t c, uint16_t hl) {
  int h = (int)(1800 * s);
  if (h < 4) return;
  int w = (int)(240 * s); if (w < 2) w = 2;
  int aw = w * 2 / 3; if (aw < 1) aw = 1;
  rrect(x - w / 2, y - h, w, h, w / 2, c);
  cv.fillRect(x - w / 2 - w, y - h * 55 / 100, w, aw, c);
  rrect(x - w / 2 - w, y - h * 85 / 100, aw, h * 30 / 100 + aw, aw / 2, c);
  cv.fillRect(x + w / 2, y - h * 45 / 100, w, aw, c);
  rrect(x + w / 2 + w - aw, y - h * 70 / 100, aw, h * 25 / 100 + aw, aw / 2, c);
  if (w >= 4) cv.drawFastVLine(x - w / 4, y - h + w / 2, h - w / 2, hl);
}
static void drawLamp(int x, int y, float s, uint16_t pole, uint16_t light, bool left) {
  int h = (int)(2600 * s);
  if (h < 4) return;
  int pw = (int)(70 * s); if (pw < 1) pw = 1;
  int arm = (int)(500 * s), dir = left ? 1 : -1;
  cv.fillRect(x - pw / 2, y - h, pw, h, pole);
  cv.fillRect(dir > 0 ? x : x - arm, y - h, arm, pw, pole);
  int lx = x + dir * arm, r = (int)(110 * s); if (r < 1) r = 1;
  int ly = y - h + pw + r / 2;
  cv.fillCircle(lx, ly, r + (r / 2 > 0 ? r / 2 : 1), mix(light, C_BLK, 0.6f));
  cv.fillCircle(lx, ly, r, light);
}
static void drawPine(int x, int y, float s, uint16_t c, uint16_t snow) {
  int h = (int)(2300 * s);
  if (h < 4) return;
  int w = (int)(900 * s);
  int tw = w / 6 > 0 ? w / 6 : 1;
  cv.fillRect(x - tw / 2, y - h / 5, tw, h / 5, C565(90, 60, 30));
  for (int k = 0; k < 3; k++) {
    int top = y - h + k * h / 4, bot = top + h / 2, hw = w / 2 * (k + 2) / 4;
    cv.fillTriangle(x, top, x - hw, bot, x + hw, bot, c);
  }
  int hw0 = w / 4;
  cv.fillTriangle(x, y - h, x - hw0 / 4, y - h + h / 8, x + hw0 / 4, y - h + h / 8, snow);
}
static void drawBush(int x, int y, float s, uint16_t c) {
  int w = (int)(1000 * s), h = (int)(450 * s);
  if (w < 3 || h < 2) return;
  cv.fillEllipse(x, y - h / 2, w / 2, h / 2, c);
}
static void drawBillboard(int x, int y, float s) {
  int bw = (int)(1700 * s), bh = (int)(800 * s), ph = (int)(900 * s);
  if (bw < 4) return;
  int pw = (int)(70 * s); if (pw < 1) pw = 1;
  cv.fillRect(x - bw / 3, y - ph, pw, ph, C_GRY);
  cv.fillRect(x + bw / 3 - pw, y - ph, pw, ph, C_GRY);
  int top = y - ph - bh, bdr = bw / 40 > 0 ? bw / 40 : 1;
  cv.fillRect(x - bw / 2, top, bw, bh, C565(20, 20, 30));
  cv.fillRect(x - bw / 2 + bdr, top + bdr, bw - 2 * bdr, bh / 2 - bdr, C565(255, 40, 160));
  cv.fillRect(x - bw / 2 + bdr, top + bh / 2, bw - 2 * bdr, bh / 2 - bdr, C565(0, 200, 255));
  if (bw >= 40) {
    cv.setTextSize(bw * 0.7f / 42.0f);
    cv.setTextDatum(middle_center);
    cv.setTextColor(C_WHT);
    cv.drawString(".D82LAB", x, top + bh / 2);
  }
}
static void drawGate(const Proj& a, float s) {
  int half = (int)(1.3f * ROAD_W * s);
  int xl = a.x - half, xr = a.x + half;
  int h = (int)(2600 * s);
  if (h < 4) return;
  int pw = (int)(120 * s); if (pw < 1) pw = 1;
  int bh = (int)(450 * s); if (bh < 2) bh = 2;
  cv.fillRect(xl - pw / 2, a.y - h, pw, h, C565(230, 230, 240));
  cv.fillRect(xr - pw / 2, a.y - h, pw, h, C565(230, 230, 240));
  cv.fillRect(xl - pw / 2, a.y - h - bh, xr - xl + pw, bh, C565(220, 20, 40));
  if (bh >= 6) {
    float ts = (xr - xl) * 0.6f / 60.0f, tmax = bh / 9.0f;
    cv.setTextSize(ts < tmax ? ts : tmax);
    cv.setTextDatum(middle_center);
    cv.setTextColor(C_WHT);
    cv.drawString("CHECKPOINT", a.x, a.y - h - bh / 2);
  }
}
static void drawDeco(uint8_t kind, const Theme& t, int x, int y, float s, bool left) {
  if (kind == 2) { drawBillboard(x, y, s); return; }
  if (kind == 3) { drawBush(x, y, s, mix(t.grass2, C_BLK, 0.35f)); return; }
  switch (t.decoType) {
    case D_PALM:   drawPalm(x, y, s, t.deco1, t.deco2); break;
    case D_CACTUS: drawCactus(x, y, s, t.deco1, t.deco2); break;
    case D_LAMP:   drawLamp(x, y, s, t.deco1, t.deco2, left); break;
    case D_PINE:   drawPine(x, y, s, t.deco1, t.deco2); break;
  }
}
static void drawCar(int x, int y, float s, uint16_t col) {
  int w = (int)(CAR_W * s);
  if (w < 2) return;
  if (w < 6) { cv.fillRect(x - w / 2, y - w / 2, w, w / 2 + 1, col); return; }
  int h = w * 55 / 100, x0 = x - w / 2;
  uint16_t dark = mix(col, C_BLK, 0.45f);
  int r = w / 12;
  cv.fillRect(x0 + 1, y - h / 10, w - 2, h / 10 + 1, C565(20, 20, 20));
  cv.fillRect(x0 + w / 20, y - h * 3 / 10, w * 2 / 10, h * 3 / 10, C_BLK);
  cv.fillRect(x0 + w - w / 20 - w * 2 / 10, y - h * 3 / 10, w * 2 / 10, h * 3 / 10, C_BLK);
  rrect(x0, y - h * 8 / 10, w, h * 5 / 10, r, col);
  rrect(x0 + w * 16 / 100, y - h, w * 68 / 100, h * 36 / 100, r, dark);
  cv.fillRect(x0 + w * 22 / 100, y - h + h * 8 / 100, w * 56 / 100, h * 20 / 100, C565(60, 80, 120));
  int lh = h * 12 / 100 > 0 ? h * 12 / 100 : 1;
  cv.fillRect(x0 + w * 5 / 100, y - h * 65 / 100, w * 20 / 100, lh, C_RED);
  cv.fillRect(x0 + w * 75 / 100, y - h * 65 / 100, w * 20 / 100, lh, C_RED);
  cv.fillRect(x - w / 10, y - h * 45 / 100, w / 5, h / 10 > 0 ? h / 10 : 1, C_WHT);
}

static void renderSprites() {
  int carSeg[NCARS];
  for (int k = 0; k < NCARS; k++) carSeg[k] = segIndex(cars[k].z);
  for (int n = DRAW - 1; n >= 1; n--) {
    const Proj& a = P1[n];
    const Proj& b = P2[n];
    if (a.camZ <= CAM_DEPTH || clipY[n] <= 0) continue;
    int i = segOf[n];
    const Theme& t = THEMES[thOf[n]];
    float s = a.scale * SW * 0.5f;
    cv.setClipRect(0, 0, SW, clipY[n]);
    const Seg& sg = seg[i];
    if (sg.kindL) drawDeco(sg.kindL, t, a.x + (int)(s * sg.decoL / 10.0f * ROAD_W), a.y, s, true);
    if (sg.kindR) drawDeco(sg.kindR, t, a.x + (int)(s * sg.decoR / 10.0f * ROAD_W), a.y, s, false);
    if (i % CP_SEGS == 0) drawGate(a, s);
    for (int k = 0; k < NCARS; k++) {
      if (carSeg[k] != i) continue;
      float pct = fmodf(cars[k].z, SEG_L) / SEG_L;
      float sc = (a.scale + (b.scale - a.scale) * pct) * SW * 0.5f;
      int cx = a.x + (int)((b.x - a.x) * pct + sc * cars[k].off * ROAD_W);
      int cy = a.y + (int)((b.y - a.y) * pct);
      drawCar(cx, cy, sc, cars[k].col);
    }
    cv.clearClipRect();
  }
}

// ------------------------------------------------------------------ rajzolás: játékos autó
static void drawPlayer() {
  int cx = SW / 2, by = SH - 2;
  if (offroad && speed > 100) by -= (rnd() & 1);
  if (shakeT > 0) cx += rndi(-2, 2);
  int tilt = steerDir * 2;
  uint16_t red = C565(230, 20, 30), redD = C565(150, 10, 20), redL = C565(255, 110, 110);

  cv.fillEllipse(cx, by, 36, 4, C565(15, 15, 15));
  rrect(cx - 34, by - 11, 12, 11, 2, C_BLK);
  rrect(cx + 22, by - 11, 12, 11, 2, C_BLK);
  rrect(cx - 33, by - 22, 66, 16, 5, red);
  rrect(cx - 29 + tilt, by - 28, 58, 8, 3, redD);
  cv.drawFastHLine(cx - 26 + tilt, by - 28, 52, redL);
  cv.fillRect(cx - 22 + tilt * 2, by - 33, 44, 5, C565(60, 80, 110));
  cv.fillCircle(cx - 9 + tilt * 2, by - 33, 4, C565(255, 210, 80));   // szőke utas
  cv.fillCircle(cx + 9 + tilt * 2, by - 33, 4, C565(70, 40, 20));     // sofőr
  cv.fillRect(cx - 25, by - 19, 50, 7, C_BLK);
  for (int k = 0; k < 3; k++) cv.drawFastHLine(cx - 24, by - 18 + k * 2, 48, redD);
  uint16_t tl = braking ? C565(255, 120, 120) : C565(200, 30, 30);
  rrect(cx - 32, by - 20, 8, 5, 1, tl);
  rrect(cx + 24, by - 20, 8, 5, 1, tl);
  cv.fillRect(cx - 11, by - 11, 22, 8, C_WHT);
  cv.setTextSize(1);
  cv.setTextDatum(middle_center);
  cv.setTextColor(C_BLK);
  cv.drawString("D82", cx, by - 7);
  cv.fillRect(cx - 20, by - 6, 4, 3, C_GRY);
  cv.fillRect(cx + 16, by - 6, 4, 3, C_GRY);
  if (offroad && speed > 200) {
    uint16_t dust = C565(190, 170, 140);
    for (int k = 0; k < 3; k++) {
      cv.fillCircle(cx - 30 + rndi(-5, 5), by - rndi(0, 6), rndi(1, 3), dust);
      cv.fillCircle(cx + 30 + rndi(-5, 5), by - rndi(0, 6), rndi(1, 3), dust);
    }
  }
}

// ------------------------------------------------------------------ rajzolás: HUD és menük
static void drawHUD() {
  char b[24];
  txt("SCORE", 3, 2, 1, C_CYN, top_left);
  snprintf(b, sizeof(b), "%lu", (unsigned long)score);
  txt(b, 3, 11, 1, C_WHT, top_left);

  txt("TIME", SW / 2, 1, 1, C_YEL, top_center);
  bool warn = timeLeft < 10 && ((millis() / 250) & 1);
  snprintf(b, sizeof(b), "%d", (int)ceilf(timeLeft));
  txt(b, SW / 2, 10, 3, warn ? C_RED : C_WHT, top_center);

  txt("STAGE", SW - 3, 2, 1, C_PNK, top_right);
  snprintf(b, sizeof(b), "%d", stage + 1);
  txt(b, SW - 3, 11, 1, C_WHT, top_right);
  if (autoGas) txt("AUTO", SW - 3, 21, 1, C_GRN, top_right);

  int lit = (int)(speed / MAXSPD * 12 + 0.5f);
  for (int k = 0; k < 12; k++) {
    uint16_t c = k < lit ? (k < 7 ? C_GRN : (k < 10 ? C_YEL : C_RED)) : C_DGR;
    cv.fillRect(3 + k * 6, SH - 9, 5, 7, c);
  }
  snprintf(b, sizeof(b), "%d", (int)(speed / MAXSPD * 290));
  txt(b, SW - 3, SH - 11, 2, C_WHT, bottom_right);
  txt("KM/H", SW - 3, SH - 1, 1, C_YEL, bottom_right);
}
static void drawMsg() {
  if (msgT <= 0) return;
  if (msgT > 1.0f || ((int)(msgT * 8) & 1)) {
    txt(msg, SW / 2, 48, 2, C_YEL, middle_center);
    if (msg2[0]) txt(msg2, SW / 2, 64, 1, C_WHT, middle_center);
  }
}
static void panel(int x, int y, int w, int h) {
  cv.fillRoundRect(x, y, w, h, 6, C565(10, 8, 30));
  cv.drawRoundRect(x, y, w, h, 6, C_PNK);
  cv.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 5, C_CYN);
}
static void drawTitle() {
  char b[32];
  txt(".D82", SW / 2, 4, 2, C_CYN, top_center);
  txt("SUNSET RUN", SW / 2 + 2, 23, 3, C_PNK, top_center);
  txt("SUNSET RUN", SW / 2, 21, 3, C565(255, 200, 40), top_center);
  snprintf(b, sizeof(b), "HI-SCORE %lu", (unsigned long)hiScore);
  txt(b, SW / 2, 47, 1, C_WHT, top_center);
  if ((millis() / 400) & 1) txt("ENTER = START", SW / 2, 60, 2, C_YEL, top_center);
  panel(14, 80, SW - 28, 38);
  txt(TR("Z  /  KORMANY    ;  GAZ    .  FEK", "Z  /  STEER    ;  GAS    .  BRAKE"), SW / 2, 85, 1, C_WHT, top_center);
  txt(TR("G AUTOGAZ M HANG P SZUNET R FORDIT", "G AUTOGAS M SOUND P PAUSE R ROTATE"), SW / 2, 96, 1, C_WHT, top_center);
  if (en) snprintf(b, sizeof(b), "AUTO-GAS:%s SOUND:%s  L:ENG", autoGas ? "ON" : "OFF", sound ? "ON" : "OFF");
  else    snprintf(b, sizeof(b), "AUTO-GAZ:%s HANG:%s  L:MAGYAR", autoGas ? "BE" : "KI", sound ? "BE" : "KI");
  txt(b, SW / 2, 107, 1, C_GRN, top_center);
  txt("(c) 2026 Dudik Laszlo - d82lab.hu", SW / 2, SH - 2, 1, C565(200, 200, 220), bottom_center);
}
static void drawGameOver() {
  char b[32];
  panel(30, 26, SW - 60, 84);
  txt("GAME OVER", SW / 2, 32, 3, C_RED, top_center);
  snprintf(b, sizeof(b), "SCORE  %lu", (unsigned long)score);
  txt(b, SW / 2, 60, 1, C_WHT, top_center);
  if (newRecord) { if ((millis() / 300) & 1) txt(TR("UJ REKORD!", "NEW RECORD!"), SW / 2, 72, 1, C_YEL, top_center); }
  else { snprintf(b, sizeof(b), "HI  %lu", (unsigned long)hiScore); txt(b, SW / 2, 72, 1, C_CYN, top_center); }
  if (overT > 1.2f) {
    txt(TR("ENTER = UJ JATEK", "ENTER = PLAY AGAIN"), SW / 2, 88, 1, C_GRN, top_center);
    txt("ESC = MENU", SW / 2, 98, 1, C_GRY, top_center);
  }
}

static void render() {
  const Theme& A = THEMES[prevTheme];
  const Theme& B = THEMES[stage % NT];
  fogColor = mix(A.skyBot, B.skyBot, skyT);
  drawBackground(A, B, skyT);
  renderRoad();
  renderSprites();
  if (state == ST_TITLE) {
    drawTitle();
  } else {
    drawPlayer();
    drawHUD();
    if (state == ST_PAUSE) {
      panel(60, 40, SW - 120, 50);
      txt(TR("SZUNET", "PAUSED"), SW / 2, 47, 3, C_YEL, top_center);
      txt(TR("P = TOVABB", "P = RESUME"), SW / 2, 76, 1, C_WHT, top_center);
    } else if (state == ST_OVER) {
      drawGameOver();
    }
  }
  drawMsg();
  cv.pushSprite(0, 0);
}

// ------------------------------------------------------------------ tájolás
// A Cardputer ADV kijelzője más alap-tájolással indulhat, ezért nem vakon
// setRotation(1): megkeressük, melyik forgatásnál széles a kép (240x135).
static void findLandscape() {
  auto& d = M5Cardputer.Display;
  int n = 0;
  uint8_t found[4];
  for (uint8_t r = 0; r < 4; r++) { d.setRotation(r); if (d.width() > d.height()) found[n++] = r; }
  if (n >= 2) {
    if (found[1] == 1) { landRot[0] = found[1]; landRot[1] = found[0]; }
    else { landRot[0] = found[0]; landRot[1] = found[1]; }
  }
}
static void applyRotation() { M5Cardputer.Display.setRotation(landRot[flip ? 1 : 0]); }

// ------------------------------------------------------------------ setup / loop
void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  M5Cardputer.Speaker.setVolume(90);

  cv.setColorDepth(16);
  if (!cv.createSprite(SW, SH)) {
    M5Cardputer.Display.println("Memoria hiba!");
    while (true) delay(1000);
  }
  cv.setFont(&fonts::Font0);

  prefs.begin("d82run", false);
  hiScore = prefs.getUInt("hi", 0);
  sound   = prefs.getBool("snd", true);
  autoGas = prefs.getBool("auto", true);
  flip    = prefs.getBool("flip", false);
  en      = prefs.getBool("en", true);
  findLandscape();
  applyRotation();

  buildTrack();
  buildBackground();
  rs = esp_random() | 1;
  initCars();
  resetRun();
  state = ST_TITLE;
  lastMs = millis();
}

void loop() {
  M5Cardputer.update();
  uint32_t now = millis();
  float dt = (now - lastMs) * 0.001f;
  lastMs = now;
  if (dt > 0.05f) dt = 0.05f;

  auto& kb = M5Cardputer.Keyboard;
  kLeft  = kb.isKeyPressed('z') || kb.isKeyPressed(',') || kb.isKeyPressed('a');
  kRight = kb.isKeyPressed('/') || kb.isKeyPressed('d');
  kGas   = kb.isKeyPressed(';') || kb.isKeyPressed('w');
  kBrake = kb.isKeyPressed('.') || kb.isKeyPressed('s');
  bool enter = bEnter.fire(kb.keysState().enter || M5Cardputer.BtnA.isPressed());
  bool kg = bG.fire(kb.isKeyPressed('g'));
  bool km = bM.fire(kb.isKeyPressed('m'));
  bool kp = bP.fire(kb.isKeyPressed('p'));
  bool ke = bEsc.fire(kb.isKeyPressed('`'));
  bool kr = bR.fire(kb.isKeyPressed('r'));
  bool kl = bL.fire(kb.isKeyPressed('l'));
  if (kl) { en = !en; prefs.putBool("en", en); showMsg(en ? "ENGLISH" : "MAGYAR", "", 1.2f); }
  if (kr) { flip = !flip; prefs.putBool("flip", flip); applyRotation(); }

  if (kg) {
    autoGas = !autoGas;
    prefs.putBool("auto", autoGas);
    if (en) showMsg(autoGas ? "AUTO-GAS ON" : "AUTO-GAS OFF", autoGas ? "just steer!" : "; = gas", 1.5f);
    else    showMsg(autoGas ? "AUTO-GAZ BE" : "AUTO-GAZ KI", autoGas ? "csak kormanyozz!" : "; = gaz", 1.5f);
  }
  if (km) {
    sound = !sound;
    prefs.putBool("snd", sound);
    if (!sound) { M5Cardputer.Speaker.stop(); engineF = 0; }
    showMsg(en ? (sound ? "SOUND ON" : "SOUND OFF") : (sound ? "HANG BE" : "HANG KI"), "", 1.2f);
  }

  switch (state) {
    case ST_TITLE:
      updateGame(dt, true, false);
      if (enter) startGame();
      break;
    case ST_PLAY:
      if (kp) { state = ST_PAUSE; break; }
      if (ke) { state = ST_TITLE; resetRun(); break; }
      updateGame(dt, false, true);
      break;
    case ST_PAUSE:
      if (kp || enter) state = ST_PLAY;
      else if (ke) { state = ST_TITLE; resetRun(); }
      break;
    case ST_OVER:
      overT += dt;
      updateGame(dt, false, false);
      if (overT > 1.2f && enter) startGame();
      else if (ke) { state = ST_TITLE; resetRun(); }
      break;
  }
  if (msgT > 0) msgT -= dt;
  if (shakeT > 0) shakeT -= dt;
  if (state == ST_PAUSE && engineF != 0) { M5Cardputer.Speaker.stop(0); engineF = 0; }
  else updateSound();

  render();
}
