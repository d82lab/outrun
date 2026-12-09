/*
  =====================================================================
   .D82 SUNSET RUN  -  OutRun-hangulatú pszeudo-3D autós játék
   M5Stack Cardputer / Cardputer ADV (ESP32-S3, 240x135 kijelző)
   (c) 2026 Dudik László - d82lab.hu  |  Ingyenes, nem üzleti célú alkotás
  =====================================================================
   CÉL
     5 szakaszon át érj el a CÉLIG, mielőtt lejár az idő!
     Minden kapu előtt útelágazás: BALRA = KÖNNYŰ, JOBBRA = NEHÉZ út.
     A nehéz úton rosszabb az idő (eső, köd, hó, homokvihar), csúszósabb
     az út, sűrűbb a forgalom – de 1,5x pont és több plusz idő jár érte.
     A célban: idő, előzések, érmék, rang (S / A / B / C).
   POWER-UPOK
     Érme = pont, Óra = +5 mp, NITRO = turbó, PAJZS = sérthetetlenség
   IRÁNYÍTÁS
     Z  (vagy , / A) = balra      /  (vagy D) = jobbra
     ;  (vagy W) = gáz            .  (vagy S) = fék
     G = automata gáz be/ki  (alapból BE: elég csak kormányozni!)
     M = hang   P = szünet   R = kép forgatása 180°   L = nyelv (EN/HU)
     ENTER vagy G0 gomb = start      ` (ESC) = vissza a menübe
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
constexpr int HZ = SH / 2 + 1;
M5Canvas cv(&M5Cardputer.Display);
Preferences prefs;

#define C565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
constexpr uint16_t C_BLK = C565(0, 0, 0),       C_WHT = C565(255, 255, 255);
constexpr uint16_t C_YEL = C565(255, 225, 40),  C_RED = C565(255, 40, 40);
constexpr uint16_t C_CYN = C565(0, 230, 255),   C_PNK = C565(255, 80, 200);
constexpr uint16_t C_GRN = C565(60, 230, 90),   C_GRY = C565(120, 120, 130);
constexpr uint16_t C_DGR = C565(40, 40, 46),    C_ORG = C565(255, 140, 0);
constexpr uint16_t C_BLU = C565(40, 120, 255),  C_GLD = C565(255, 200, 0);

// ------------------------------------------------------------------ pálya / fizika
constexpr float SEG_L     = 200.0f;
constexpr int   NSTAGES   = 5;
constexpr int   CP_SEGS   = 900;                 // egy szakasz hossza (szegmens)
constexpr int   N_SEG     = NSTAGES * CP_SEGS;
constexpr int   FORK_LEN  = 110;                 // ennyi szegmensen át kettéválik az út
constexpr int   FORK_RAMP = 50;                  // szétválás hossza
constexpr int   FORK_SEG  = CP_SEGS - FORK_LEN;  // elágazás-tábla helye
constexpr float SPLIT     = 1.8f;                // a két ág közepének távolsága
constexpr int   RUMBLE    = 3;
constexpr float ROAD_W    = 2000.0f;
constexpr float CAM_H     = 1000.0f;
constexpr float CAM_DEPTH = 0.84f;
constexpr float PLAYER_Z  = CAM_H * CAM_DEPTH;
constexpr int   DRAW      = 62;                  // látótáv (szegmens)
constexpr float TRACK_LEN = N_SEG * SEG_L;
constexpr float MAXSPD    = SEG_L * 60.0f;
constexpr float NITRO_MUL = 1.3f;
constexpr float ACCEL     =  MAXSPD / 5.0f;
constexpr float BRAKE     = -MAXSPD;
constexpr float DECEL     = -MAXSPD / 5.0f;
constexpr float OFF_DECEL = -MAXSPD / 2.0f;
constexpr float OFF_LIMIT =  MAXSPD / 4.0f;
constexpr float CENTRIF   = 0.18f;
constexpr float STEER     = 1.9f;
constexpr float CAR_W     = 560.0f;
constexpr int   NCARS     = 18;
constexpr float START_TIME = 50.0f;
constexpr int   NPICK     = 160;
constexpr int   NPT       = 70;

struct Seg { float curve; float y; int8_t decoL, decoR; uint8_t kindL, kindR; };
Seg seg[N_SEG];
int nSeg = 0;

struct Car { float z, off, spd; uint16_t col; bool ahead; };
Car cars[NCARS];
const uint16_t CARCOL[] = { C565(255,220,0), C565(0,170,255), C565(250,250,250), C565(60,220,80),
                            C565(255,120,0), C565(180,60,255), C565(255,60,130) };
const float LANES[3] = { -0.66f, 0.0f, 0.66f };

// ------------------------------------------------------------------ témák
enum { D_PALM, D_CACTUS, D_LAMP, D_PINE };
enum { SKY_SUN, SKY_SYNTH, SKY_NIGHT, SKY_SNOW };
struct Theme {
  const char* name;
  const char* nameEn;
  uint16_t skyTop, skyBot, sun, mtnFar, mtnNear;
  uint16_t grass1, grass2, rumble1, rumble2, road1, road2, lane;
  uint16_t deco1, deco2;
  uint8_t decoType, skyType;
};
const Theme THEMES[] = {
  {"NAPFENYES PART", "SUNNY BEACH", C565(30,110,255), C565(150,215,255), C565(255,240,120), C565(120,160,220), C565(60,140,90),
    C565(60,200,70), C565(45,175,60), C565(250,250,250), C565(230,40,40), C565(115,115,125), C565(105,105,115), C565(250,250,250),
    C565(140,90,40), C565(40,170,60), D_PALM, SKY_SUN},
  {"NAPLEMENTE", "SUNSET BLVD", C565(40,10,90), C565(255,110,80), C565(255,210,60), C565(150,50,130), C565(90,30,100),
    C565(110,40,130), C565(90,30,110), C565(255,60,170), C565(250,240,250), C565(70,60,90), C565(62,54,82), C565(255,220,80),
    C565(40,10,50), C565(60,15,70), D_PALM, SKY_SYNTH},
  {"SIVATAG", "DESERT", C565(240,140,50), C565(255,225,150), C565(255,255,210), C565(210,120,70), C565(180,90,50),
    C565(235,195,115), C565(220,175,100), C565(210,60,30), C565(250,240,220), C565(150,125,100), C565(140,115,92), C565(250,240,220),
    C565(40,150,60), C565(110,210,110), D_CACTUS, SKY_SUN},
  {"NEON VAROS", "NEON CITY", C565(5,5,25), C565(60,20,100), C565(230,230,255), C565(40,30,90), C565(20,15,50),
    C565(25,20,50), C565(18,14,38), C565(0,240,255), C565(255,0,200), C565(45,45,60), C565(38,38,52), C565(0,240,255),
    C565(120,120,140), C565(0,255,255), D_LAMP, SKY_NIGHT},
  {"HAVAS HEGYEK", "SNOWY PEAKS", C565(80,150,240), C565(215,235,255), C565(255,255,230), C565(150,170,210), C565(90,110,150),
    C565(240,245,255), C565(215,225,245), C565(30,90,210), C565(250,250,250), C565(95,100,115), C565(85,90,105), C565(250,250,250),
    C565(20,90,50), C565(250,250,255), D_PINE, SKY_SNOW},
};
constexpr int NT = sizeof(THEMES) / sizeof(THEMES[0]);

// ------------------------------------------------------------------ időjárás
enum { W_CLEAR, W_RAIN, W_SNOW, W_FOG, W_SAND };
struct WeatherInfo {
  const char* hu; const char* en;
  float centrif, steer, accel;   // tapadás-szorzók
  float fogAmt, heavy, skyAmt;   // köd színe, köd sűrűsége, ég színezése
  uint16_t tint;
};
const WeatherInfo WEATHER[] = {
  {"DERULT",     "CLEAR",     1.00f, 1.00f, 1.00f, 0.00f, 0.00f, 0.00f, C565(0,0,0)},
  {"ESO",        "RAIN",      1.50f, 0.90f, 0.90f, 0.45f, 0.35f, 0.55f, C565(80,90,110)},
  {"HO",         "SNOW",      1.70f, 0.85f, 0.80f, 0.40f, 0.40f, 0.50f, C565(235,240,250)},
  {"KOD",        "FOG",       1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 0.70f, C565(175,175,185)},
  {"HOMOKVIHAR", "SANDSTORM", 1.20f, 0.95f, 0.90f, 0.90f, 0.85f, 0.70f, C565(205,150,90)},
};

// ------------------------------------------------------------------ power-upok, részecskék
enum { P_COIN, P_TIME, P_NITRO, P_SHIELD };
struct Pick { int16_t seg; int8_t off10; uint8_t type; bool taken; };
Pick picks[NPICK];
int nPick = 0;
uint8_t pickAt[N_SEG];                     // index+1, 0 = nincs

struct Pt { float x, y; uint16_t c; };
Pt pts[NPT];

struct Pop { char t[20]; float life; uint16_t c; };
Pop pops[3];

struct Proj { float scale, camZ; int x, y, w; };
Proj P1[DRAW], P2[DRAW];
int clipY[DRAW], segOf[DRAW];
uint8_t thOf[DRAW];

struct Btn { bool prev = false; bool fire(bool now) { bool r = now && !prev; prev = now; return r; } };
Btn bEnter, bG, bM, bP, bEsc, bR, bL;

// ------------------------------------------------------------------ állapot
enum State { ST_TITLE, ST_PLAY, ST_PAUSE, ST_OVER, ST_GOAL };
State state = ST_TITLE;
float position = 0, playerX = 0, speed = 0, timeLeft = START_TIME, bgOff = 0;
float skyT = 1, msgT = 0, shakeT = 0, overT = 0, crashCd = 0, scoreF = 0, engineF = 0;
float raceTime = 0, nitroT = 0, shieldT = 0, spinT = 0, spinA = 0, weatherT = 1;
float flashT = 0, lightCd = 5, animT = 0, dtSmooth = 0.03f;
float fogS = 30, fogE = 62, fogMax = 0.9f;
int stage = 0, curTheme = 0, prevTheme = 0, lastBlock = 0, steerDir = 0, lastSec = 99;
int spinDir = 1, curWeather = W_CLEAR, passes = 0, coins = 0, aiSide = 1;
bool forkMsgDone = false;
bool stageHard = false;
uint32_t score = 0, hiScore = 0, bestTime = 0, lastMs = 0, engMs = 0;
bool autoGas = true, sound = true, offroad = false, braking = false, newRecord = false, newBest = false;
bool flip = false, en = true;
uint8_t landRot[2] = {1, 3};
bool kLeft, kRight, kGas, kBrake;
char msg[32] = "", msg2[32] = "";
uint16_t fogColor = 0;
uint8_t mtnFar[512], mtnNear[512], bld[64];
uint8_t starX[40], starY[40];

#define TR(hu, eng) (en ? (eng) : (hu))

// ------------------------------------------------------------------ segédek
static uint16_t mix(uint16_t a, uint16_t b, float t) {
  if (t <= 0.f) return a;
  if (t >= 1.f) return b;
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
  int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  int r = ar + (int)((br - ar) * t), g = ag + (int)((bg - ag) * t), bl = ab + (int)((bb - ab) * t);
  return (uint16_t)((r << 11) | (g << 5) | bl);
}
static uint32_t rs = 0xD82D82u;
static uint32_t rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int rndi(int a, int b) { return a + (int)(rnd() % (uint32_t)(b - a + 1)); }
static float rndf() { return (rnd() & 0xFFFF) / 65535.0f; }

static inline float wrapPos(float p) { while (p >= TRACK_LEN) p -= TRACK_LEN; while (p < 0) p += TRACK_LEN; return p; }
static inline int segIndex(float z) { int i = (int)(z / SEG_L) % N_SEG; return i < 0 ? i + N_SEG : i; }
static inline float y1Of(int i) { return seg[(i + N_SEG - 1) % N_SEG].y; }
static inline float wrapDz(float dz) { if (dz < -TRACK_LEN / 2) dz += TRACK_LEN; if (dz > TRACK_LEN / 2) dz -= TRACK_LEN; return dz; }
static const char* stageName(int th) { return en ? THEMES[th].nameEn : THEMES[th].name; }
static const char* weatherName(int w) { return en ? WEATHER[w].en : WEATHER[w].hu; }
static int easyNext(int th) { return (th + 1) % NT; }
static int hardNext(int th) { return (th + 2) % NT; }
static bool playing() { return state == ST_PLAY || state == ST_PAUSE; }
static float trafficMul() { return stageHard ? 0.82f : 1.0f; }
static float scoreMul() { return stageHard ? 1.5f : 1.0f; }
static char rankOf(uint32_t s) { return s >= 18000 ? 'S' : (s >= 13000 ? 'A' : (s >= 9000 ? 'B' : 'C')); }

// ---- útelágazás: hány út van az adott szegmensen, és hol a közepük
static bool forkActive() { return state == ST_TITLE || (playing() && stage < NSTAGES - 1); }
static int roadsAt(int i, float* c) {
  c[0] = 0; c[1] = 0;
  if (!forkActive()) return 1;
  int b = i / CP_SEGS, m = i % CP_SEGS;
  if (b == lastBlock && m >= CP_SEGS - FORK_LEN) {
    float t = (m - (CP_SEGS - FORK_LEN)) / (float)FORK_RAMP;
    if (t > 1) t = 1;
    t = t * t * (3 - 2 * t);
    if (t < 0.03f) return 1;
    c[0] = -t * SPLIT; c[1] = t * SPLIT;
    return 2;
  }
  if (b == (lastBlock + 1) % NSTAGES) {
    if (m <= 1) { c[0] = -SPLIT; c[1] = SPLIT; return 2; }
    c[0] = (playerX > 0 ? 1 : -1) * SPLIT;
  }
  return 1;
}
// tárgyak (autók, díszletek, power-upok) oldalirányú helye az elágazásban
static float shiftAt(int i, float off, int salt) {
  float c[2];
  if (roadsAt(i, c) == 2) {
    float side = off < -0.2f ? -1.f : (off > 0.2f ? 1.f : ((salt & 1) ? 1.f : -1.f));
    return off + side * c[1];
  }
  return off + c[0];
}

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
  bool want = sound && (state == ST_PLAY || state == ST_OVER || state == ST_GOAL) && speed > 30;
  if (want) {
    float sp = speed / MAXSPD; if (sp > NITRO_MUL) sp = NITRO_MUL;
    float f = 55 + sp * 200.0f;
    uint32_t now = millis();
    // ritkább újrahangolás = nincs akadozás
    if ((fabsf(f - engineF) > 10 && now - engMs > 120) || now - engMs > 800) {
      M5Cardputer.Speaker.tone(f, 1000, 0, true);
      engineF = f; engMs = now;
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
  rs = 0xD82D82u;
  addRoad(10, 50, 10, 0, 0);
  while (nSeg < N_SEG - 300) {
    int e = rndi(15, 30), h = rndi(20, 60), l = rndi(15, 30);
    int ct = rndi(0, 4);
    float curve = (ct == 0) ? 0 : (rndi(0, 1) ? 1.f : -1.f) * (ct <= 2 ? 2.f : (ct == 3 ? 3.f : 4.f));
    float hill = 0;
    int hv = rndi(0, 4);
    if (hv >= 2) {
      float m = hv == 2 ? 10 : (hv == 3 ? 20 : 30);
      int dir = rndi(0, 1) ? 1 : -1;
      if (lastY() > 6000) dir = -1;
      if (lastY() < -6000) dir = 1;
      hill = m * dir;
    }
    if (rndi(0, 5) == 0) {
      float c = curve != 0 ? curve : 3;
      addRoad(e, h / 2, l, c, hill / 2);
      addRoad(e, h / 2, l, -c, hill / 2);
    } else {
      addRoad(e, h, l, curve, hill);
    }
  }
  int rem = N_SEG - nSeg, a = rem / 3;
  addRoad(a, a, rem - 2 * a, 0, -lastY() / SEG_L);
  while (nSeg < N_SEG) addSegment(0, 0);
  seg[N_SEG - 1].y = 0;

  for (int i = 0; i < N_SEG; i++) {
    Seg& s = seg[i];
    int m = i % CP_SEGS;
    if (m < 4 || m > CP_SEGS - 3 || (m > FORK_SEG - 10 && m < FORK_SEG - 2)) continue;
    if (i % 150 == 70)       { s.kindR = 2; s.decoR = 17; }
    else if (i % 150 == 145) { s.kindL = 2; s.decoL = -17; }
    if (i % 6 == 0 && rndi(0, 3) && !s.kindL) { s.kindL = 1; s.decoL = -(int8_t)rndi(13, 22); }
    if (i % 6 == 3 && rndi(0, 3) && !s.kindR) { s.kindR = 1; s.decoR = (int8_t)rndi(13, 22); }
    if (!s.kindL && rndi(0, 9) == 0) { s.kindL = 3; s.decoL = -(int8_t)rndi(12, 30); }
    if (!s.kindR && rndi(0, 9) == 0) { s.kindR = 3; s.decoR = (int8_t)rndi(12, 30); }
  }

  // power-upok az úton
  memset(pickAt, 0, sizeof(pickAt));
  nPick = 0;
  for (int i = 60; i < N_SEG && nPick < NPICK; i += rndi(30, 60)) {
    int m = i % CP_SEGS;
    if (m < 8 || m > FORK_SEG - 25) continue;
    int r = rndi(0, 99);
    uint8_t t = r < 50 ? P_COIN : (r < 66 ? P_TIME : (r < 85 ? P_NITRO : P_SHIELD));
    picks[nPick] = { (int16_t)i, (int8_t)(LANES[rndi(0, 2)] * 10), t, false };
    pickAt[i] = (uint8_t)(nPick + 1);
    nPick++;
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
  for (int i = 0; i < NPT; i++) { pts[i].x = rndi(0, SW); pts[i].y = rndi(0, SH); pts[i].c = C_WHT; }
}

static void initCars() {
  for (int k = 0; k < NCARS; k++) {
    cars[k].z   = (40 + rndi(0, N_SEG - 60)) * SEG_L;
    cars[k].off = LANES[rndi(0, 2)] + (rndf() - 0.5f) * 0.1f;
    cars[k].spd = MAXSPD * (0.25f + 0.3f * rndf());
    cars[k].col = CARCOL[rndi(0, 6)];
    cars[k].ahead = wrapDz(cars[k].z - (position + PLAYER_Z)) > 0;
  }
}

// ------------------------------------------------------------------ játékmenet
static void showMsg(const char* a, const char* b, float t) {
  strncpy(msg, a, sizeof(msg) - 1); msg[sizeof(msg) - 1] = 0;
  strncpy(msg2, b, sizeof(msg2) - 1); msg2[sizeof(msg2) - 1] = 0;
  msgT = t;
}
static void addPop(const char* t, uint16_t c) {
  int k = 0;
  for (int i = 1; i < 3; i++) if (pops[i].life < pops[k].life) k = i;
  strncpy(pops[k].t, t, sizeof(pops[k].t) - 1); pops[k].t[sizeof(pops[k].t) - 1] = 0;
  pops[k].life = 1.0f; pops[k].c = c;
}
static int pickWeather(int th, bool hard) {
  if (!hard) return W_CLEAR;
  switch (th) {
    case 0: return W_RAIN;
    case 1: return W_FOG;
    case 2: return W_SAND;
    case 3: return W_RAIN;
    default: return W_SNOW;
  }
}
static void enterStage(bool hard) {
  prevTheme = curTheme;
  curTheme = hard ? hardNext(curTheme) : easyNext(curTheme);
  stageHard = hard;
  curWeather = pickWeather(curTheme, hard);
  weatherT = 0; skyT = 0;
  stage++;
}
static void resetRun() {
  position = 0; playerX = 0; speed = 0; stage = 0; curTheme = 0; prevTheme = 0; skyT = 1; lastBlock = 0;
  bgOff = 0; timeLeft = START_TIME; scoreF = 0; score = 0; crashCd = 0; newRecord = newBest = false; lastSec = 99;
  nitroT = shieldT = spinT = spinA = 0; curWeather = W_CLEAR; weatherT = 1; passes = coins = 0; raceTime = 0;
  stageHard = false; flashT = 0; lightCd = 5;
  for (int i = 0; i < nPick; i++) picks[i].taken = false;
  for (int i = 0; i < 3; i++) pops[i].life = 0;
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
static void goalReached() {
  state = ST_GOAL; overT = 0;
  scoreF += (int)timeLeft * 100;
  score = (uint32_t)scoreF;
  if (score > hiScore) { hiScore = score; newRecord = true; prefs.putUInt("hi", hiScore); }
  uint32_t ms = (uint32_t)(raceTime * 1000);
  if (bestTime == 0 || ms < bestTime) { bestTime = ms; newBest = true; prefs.putUInt("best", bestTime); }
  const uint16_t cc[] = { C_YEL, C_PNK, C_CYN, C_GRN, C_ORG, C_WHT };
  for (int i = 0; i < NPT; i++) { pts[i].x = rndi(0, SW); pts[i].y = rndi(-SH, 0); pts[i].c = cc[i % 6]; }
  sfx(523, 120); sfx(659, 120, true); sfx(784, 120, true); sfx(1046, 400, true);
}
static void crash(bool heavy) {
  crashCd = 0.8f; shakeT = 0.4f;
  if (heavy && spinT <= 0) {
    spinT = 1.3f; spinDir = (rnd() & 1) ? 1 : -1;
    sfx(110, 120); sfx(70, 300, true);
  } else {
    sfx(90, 180);
  }
}
static void collect(uint8_t type) {
  char b[20];
  switch (type) {
    case P_COIN:
      coins++; scoreF += 250 * scoreMul();
      snprintf(b, sizeof(b), "+%d", (int)(250 * scoreMul()));
      addPop(b, C_GLD); break;
    case P_TIME:
      timeLeft += 5; addPop(TR("+5 MP", "+5 SEC"), C_GRN); break;
    case P_NITRO:
      nitroT = 3.0f; addPop("NITRO!", C_BLU); break;
    case P_SHIELD:
      shieldT = 6.0f; addPop(TR("PAJZS!", "SHIELD!"), C_CYN); break;
  }
}

static void updateGame(float dt, bool ai, bool control) {
  int pi = segIndex(position + PLAYER_Z);
  const WeatherInfo& w = WEATHER[curWeather];
  float wc = 1 + (w.centrif - 1) * weatherT, ws = 1 + (w.steer - 1) * weatherT, wa = 1 + (w.accel - 1) * weatherT;
  float spct = speed / MAXSPD;
  bool L = false, R = false, G = false, B = false;

  if (ai) {
    float pz = position + PLAYER_Z, target = 0;
    for (int k = 0; k < NCARS; k++) {
      float dz = wrapDz(cars[k].z - pz);
      if (dz > 0 && dz < 4000 && fabsf(cars[k].off - target) < 0.45f) target = cars[k].off > 0 ? -0.66f : 0.66f;
    }
    float rc[2];
    int nr = roadsAt(pi, rc);
    target += (nr == 2) ? (aiSide > 0 ? rc[1] : rc[0]) : rc[0];
    L = playerX > target + 0.08f;
    R = playerX < target - 0.08f;
    G = speed < MAXSPD * 0.8f;
  } else if (control) {
    L = kLeft; R = kRight; B = kBrake;
    G = autoGas ? !B : kGas;
  }

  if (spinT > 0) {                               // kipörgés: nincs irányítás
    spinT -= dt;
    spinA += dt * 13.0f * spinDir;
    L = R = G = B = false;
    speed += BRAKE * 0.45f * dt;
    playerX += spinDir * dt * 0.5f;
    if (spinT <= 0) { spinT = 0; spinA = 0; }
  }
  steerDir = L ? -1 : (R ? 1 : 0);
  braking = B;

  float sc = spct > 1 ? 1 : spct;
  float steer = dt * STEER * ws * fmaxf(sc, 0.3f) * (speed > 50 ? 1.f : 0.f);
  if (L) playerX -= steer;
  if (R) playerX += steer;
  playerX -= dt * 2.0f * sc * spct * seg[pi].curve * CENTRIF * wc;

  if (nitroT > 0) nitroT -= dt;
  if (shieldT > 0) shieldT -= dt;
  float maxNow = nitroT > 0 ? MAXSPD * NITRO_MUL : MAXSPD;
  if (B) speed += BRAKE * dt;
  else if (G) speed += (speed < maxNow ? (nitroT > 0 ? ACCEL * 3 : ACCEL * wa) : DECEL) * dt;
  else speed += DECEL * dt;

  {
    float rc[2];
    int nr = roadsAt(pi, rc);
    offroad = true;
    for (int j = 0; j < nr; j++) if (fabsf(playerX - rc[j]) <= 1.0f) offroad = false;
  }
  if (offroad && speed > OFF_LIMIT) speed += OFF_DECEL * dt;

  if (crashCd > 0) crashCd -= dt;
  float tm = trafficMul();
  if (!ai) {
    float pz = position + PLAYER_Z;
    for (int k = 0; k < NCARS; k++) {
      Car& c = cars[k];
      float dz = wrapDz(c.z - pz);
      float coff = shiftAt(segIndex(c.z), c.off, k);
      if (spinT <= 0 && dz > -60 && dz < 160 && fabsf(coff - playerX) < 0.36f && speed > c.spd * tm) {
        if (shieldT > 0) {
          c.off += (c.off >= playerX ? 0.7f : -0.7f);
          c.off = constrain(c.off, -1.2f, 1.2f);
          if (state == ST_PLAY) { scoreF += 200 * scoreMul(); addPop(TR("TORES +200", "SMASH +200"), C_CYN); }
          sfx(1200, 60);
        } else {
          bool heavy = speed > MAXSPD * 0.35f;
          speed = c.spd * tm * (heavy ? 0.4f : 0.6f);
          crash(heavy);
        }
        break;
      }
    }
    if (offroad && crashCd <= 0 && shieldT <= 0) {
      for (int k = 0; k < 2 && crashCd <= 0; k++) {
        int idx = (pi - k + N_SEG) % N_SEG;
        const Seg& s = seg[idx];
        bool hit = false;
        if ((s.kindL == 1 || s.kindL == 2) && fabsf(playerX - shiftAt(idx, s.decoL / 10.f, 0)) < (s.kindL == 2 ? 0.45f : 0.25f)) hit = true;
        if ((s.kindR == 1 || s.kindR == 2) && fabsf(playerX - shiftAt(idx, s.decoR / 10.f, 0)) < (s.kindR == 2 ? 0.45f : 0.25f)) hit = true;
        if (idx % CP_SEGS == 0) {
          float rc[2];
          if (roadsAt(idx, rc) == 2) {
            const float posts[4] = { -SPLIT - 1.3f, -SPLIT + 1.3f, SPLIT - 1.3f, SPLIT + 1.3f };
            for (int q = 0; q < 4; q++) if (fabsf(playerX - posts[q]) < 0.15f) hit = true;
          } else if (fabsf(fabsf(playerX - rc[0]) - 1.3f) < 0.15f) hit = true;
        }
        if (hit) {
          bool heavy = speed > MAXSPD * 0.35f;
          if (speed > MAXSPD / 6) speed = MAXSPD / 6;
          crash(heavy);
        }
      }
    }
    if (state == ST_PLAY) {
      for (int k = 0; k < 2; k++) {
        int idx = (pi - k + N_SEG) % N_SEG;
        uint8_t p = pickAt[idx];
        if (p && !picks[p - 1].taken && fabsf(playerX - shiftAt(idx, picks[p - 1].off10 / 10.f, p)) < 0.4f) {
          picks[p - 1].taken = true;
          collect(picks[p - 1].type);
        }
      }
    }
  }

  playerX = constrain(playerX, -3.2f, 3.2f);
  speed = constrain(speed, 0.f, MAXSPD * NITRO_MUL);
  position = wrapPos(position + speed * dt);
  bgOff += seg[pi].curve * (sc) * dt * 25.0f;

  float pz2 = position + PLAYER_Z;
  for (int k = 0; k < NCARS; k++) {
    Car& c = cars[k];
    c.z = wrapPos(c.z + c.spd * tm * dt);
    float dz = wrapDz(c.z - pz2);
    bool ah = dz > 0;
    if (c.ahead && !ah && dz > -1500 && state == ST_PLAY) {
      passes++;
      scoreF += 100 * scoreMul();
      addPop(TR("ELOZES +100", "PASS +100"), C_WHT);
    }
    c.ahead = ah;
  }

  // szakaszhatár (csak előre)
  int block = segIndex(position) / CP_SEGS;
  if (block != lastBlock) {
    bool forward = block == (lastBlock + 1) % NSTAGES;
    lastBlock = block;
    if (forward) {
      bool wasFork = forkActive();
      float side = playerX > 0 ? 1.f : -1.f;
      forkMsgDone = false;
      if (state == ST_PLAY && block == 0) {
        goalReached();
      } else if (state == ST_PLAY) {
        bool hard = playerX > 0;
        enterStage(hard);
        if (wasFork) playerX -= side * SPLIT;      // a választott ág lesz a főút
        int bonus = (hard ? 30 : 25) - 2 * stage;
        timeLeft += bonus;
        scoreF += 1000 * scoreMul();
        char b[32];
        snprintf(b, sizeof(b), "%s +%d", hard ? TR("NEHEZ UT", "HARD ROUTE") : TR("KONNYU UT", "EASY ROUTE"), bonus);
        char b2[32];
        if (curWeather != W_CLEAR) snprintf(b2, sizeof(b2), "%s - %s", stageName(curTheme), weatherName(curWeather));
        else snprintf(b2, sizeof(b2), "%s", stageName(curTheme));
        showMsg(b, b2, 2.5f);
        sfx(880, 100); sfx(1320, 180, true);
      } else if (state == ST_TITLE) {
        enterStage(playerX > 0);
        if (wasFork) playerX -= side * SPLIT;
        aiSide = rndi(0, 1) ? 1 : -1;
      }
    }
  }
  if (skyT < 1) { skyT += dt / 1.5f; if (skyT > 1) skyT = 1; }
  if (weatherT < 1) { weatherT += dt / 2.0f; if (weatherT > 1) weatherT = 1; }

  // villámlás esőben
  if (curWeather == W_RAIN && weatherT > 0.5f) {
    lightCd -= dt;
    if (lightCd <= 0) { flashT = 0.15f; lightCd = 4 + rndf() * 6; sfx(55, 350); }
  }
  if (flashT > 0) flashT -= dt;

  if (state == ST_PLAY && !forkMsgDone && stage < NSTAGES - 1 && (pi % CP_SEGS) >= CP_SEGS - FORK_LEN - 25 && (pi / CP_SEGS) == lastBlock) {
    forkMsgDone = true;
    showMsg(TR("VALASSZ UTAT!", "CHOOSE ROUTE!"), TR("Z < KONNYU   |   NEHEZ > /", "Z < EASY   |   HARD > /"), 2.5f);
    sfx(700, 90); sfx(700, 90, true);
  }
  if (state == ST_PLAY) {
    raceTime += dt;
    timeLeft -= dt;
    scoreF += speed * dt * 0.005f * scoreMul();
    score = (uint32_t)scoreF;
    int sec = (int)ceilf(timeLeft);
    if (timeLeft < 10 && sec != lastSec && sec > 0) { lastSec = sec; sfx(1500, 40); }
    if (timeLeft <= 0) { timeLeft = 0; gameOver(); }
  }
}

static void updateParticles(float dt) {
  int pi = segIndex(position + PLAYER_Z);
  float drift = -seg[pi].curve * (speed / MAXSPD) * 25.0f - steerDir * 40.0f;
  for (int i = 0; i < NPT; i++) {
    Pt& p = pts[i];
    if (state == ST_GOAL) {
      p.y += 45 * dt * (1 + (i % 3));
      p.x += sinf(animT * 3 + i) * 20 * dt;
    } else {
      switch (curWeather) {
        case W_RAIN: p.y += 320 * dt; p.x += (-70 + drift) * dt; break;
        case W_SNOW: p.y += (30 + (i % 5) * 8) * dt; p.x += (sinf(animT * 2 + i) * 20 + drift) * dt; break;
        case W_SAND: p.x += (-260 - (i % 4) * 40 + drift) * dt; p.y += sinf(animT * 4 + i) * 15 * dt; break;
        default: break;
      }
    }
    if (p.y > SH) { p.y -= SH + 8; p.x = rndi(0, SW); }
    if (p.y < -SH) p.y += SH;
    if (p.x < -10) p.x += SW + 20;
    if (p.x > SW + 10) p.x -= SW + 20;
  }
}

// ------------------------------------------------------------------ vetítés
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
  const WeatherInfo& w = WEATHER[curWeather];
  float wa = w.skyAmt * weatherT;
  uint16_t top = mix(A.skyTop, B.skyTop, t), bot = mix(A.skyBot, B.skyBot, t);
  top = mix(top, w.tint, wa);
  bot = mix(bot, w.tint, wa * 0.8f);
  if (flashT > 0) { top = mix(top, C_WHT, 0.7f); bot = mix(bot, C_WHT, 0.5f); }
  for (int y = 0; y < HZ; y++) cv.drawFastHLine(0, y, SW, mix(top, bot, (float)y / HZ));
  uint8_t sky = t < 0.5f ? A.skyType : B.skyType;
  uint16_t sun = mix(mix(A.sun, B.sun, t), bot, wa);
  int sx = (((int)(170 - bgOff * 0.15f)) % 320 + 320) % 320 - 40;

  if (wa < 0.5f) {
    if (sky == SKY_NIGHT) {
      for (int i = 0; i < 40; i++) cv.drawPixel(starX[i], starY[i], (i & 3) ? C565(200, 200, 255) : C_WHT);
      cv.fillCircle(sx, 20, 9, sun);
      cv.fillCircle(sx + 4, 17, 8, mix(top, bot, 17.0f / HZ));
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
  }

  uint16_t mf = mix(mix(A.mtnFar, B.mtnFar, t), fogColor, wa * 0.9f);
  uint16_t mn = mix(mix(A.mtnNear, B.mtnNear, t), fogColor, wa * 0.7f);
  int of = (int)(bgOff * 0.5f), on = (int)bgOff;
  for (int x = 0; x < SW; x++) {
    int h = mtnFar[(x + of) & 511];
    cv.drawFastVLine(x, HZ - h, h, mf);
    if (sky == SKY_SNOW && h > 25) cv.drawFastVLine(x, HZ - h, (h - 25) / 2 + 1, mix(C_WHT, fogColor, wa));
  }
  if (sky == SKY_NIGHT) {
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
  cv.fillRect(0, HZ, SW, SH - HZ, mix(mix(A.grass2, B.grass2, t), fogColor, wa * 0.5f));
}

// ------------------------------------------------------------------ rajzolás: út
static void drawSegment(int n, int i, const Theme& t, float fog, int maxy) {
  const Proj& a = P1[n];
  const Proj& b = P2[n];
  bool alt = (i / RUMBLE) & 1;
  uint16_t road = alt ? t.road1 : t.road2;
  if (curWeather == W_RAIN) road = mix(road, C565(35, 40, 55), 0.35f * weatherT);
  else if (curWeather == W_SNOW) road = mix(road, C_WHT, 0.12f * weatherT);
  uint16_t grass  = mix(alt ? t.grass1 : t.grass2, fogColor, fog);
  uint16_t rumble = mix(alt ? t.rumble1 : t.rumble2, fogColor, fog);
  road = mix(road, fogColor, fog);

  float ca[2], cb[2];
  int nr = roadsAt(i, ca);
  int nb = roadsAt((i + 1) % N_SEG, cb);
  if (nb != nr) { cb[0] = ca[0]; cb[1] = ca[1]; }
  const float hw = SW * 0.5f * ROAD_W;

  cv.setClipRect(0, 0, SW, maxy);
  cv.fillRect(0, b.y, SW, a.y - b.y, grass);
  int m = i % CP_SEGS;
  for (int r = 0; r < nr; r++) {
    int ax = a.x + (int)(a.scale * ca[r] * hw), bx = b.x + (int)(b.scale * cb[r] * hw);
    trap(ax, a.y, a.w + a.w / 6, bx, b.y, b.w + b.w / 6, rumble);
    trap(ax, a.y, a.w, bx, b.y, b.w, road);
    if (m <= 1) {
      for (int k = 0; k < 8; k++) {
        uint16_t c = mix(((k + m) & 1) ? C_BLK : C_WHT, fogColor, fog);
        float f = -1.0f + (2 * k + 1) / 8.0f;
        trap(ax + (int)(a.w * f), a.y, a.w / 8, bx + (int)(b.w * f), b.y, b.w / 8, c);
      }
    } else if (!alt && a.w > 24) {
      uint16_t lane = mix(t.lane, fogColor, fog);
      int lw1 = a.w / 28 > 0 ? a.w / 28 : 1, lw2 = b.w / 28;
      trap(ax - a.w / 3, a.y, lw1, bx - b.w / 3, b.y, lw2, lane);
      trap(ax + a.w / 3, a.y, lw1, bx + b.w / 3, b.y, lw2, lane);
    }
  }
  cv.clearClipRect();
}

static int previewTheme() {
  if (state == ST_OVER || state == ST_GOAL) return curTheme;
  if (playing() && stage >= NSTAGES - 1) return curTheme;
  return playerX > 0 ? hardNext(curTheme) : easyNext(curTheme);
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
  int nxt = previewTheme(), bm = bi % CP_SEGS;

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
    thOf[n] = (bm + n >= CP_SEGS) ? nxt : curTheme;
    if (P1[n].camZ <= CAM_DEPTH || P2[n].y >= P1[n].y || P2[n].y >= maxy) continue;
    float fog = n < fogS ? 0 : fminf(1.0f, (n - fogS) / (fogE - fogS)) * fogMax;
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
  int nf = h > 20 ? 8 : 4;
  for (int k = 0; k < nf; k++) {
    int ex = tx + FR[k][0] * L / 10, ey = ty + FR[k][1] * L * 6 / 100;
    cv.fillTriangle(tx, ty - th, tx, ty + th, ex, ey, leaf);
    if (h > 20) cv.fillTriangle(tx - th, ty, tx + th, ty, ex, ey, leaf);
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
static void drawSign(int x, int y, float s, uint16_t col, const char* t) {
  int bw = (int)(1400 * s), bh = (int)(650 * s), ph = (int)(700 * s);
  if (bw < 4) return;
  int pw = (int)(80 * s); if (pw < 1) pw = 1;
  cv.fillRect(x - pw / 2, y - ph, pw, ph, C_GRY);
  int top = y - ph - bh;
  rrect(x - bw / 2, top, bw, bh, bw / 12, C_WHT);
  int bd = bw / 30 > 0 ? bw / 30 : 1;
  rrect(x - bw / 2 + bd, top + bd, bw - 2 * bd, bh - 2 * bd, bw / 14, col);
  if (bw >= 30) {
    cv.setTextSize(bw * 0.78f / (strlen(t) * 6.0f));
    cv.setTextDatum(middle_center);
    cv.setTextColor(C_WHT);
    cv.drawString(t, x, top + bh / 2);
  }
}
static void drawGate(const Proj& a, float s, float coff, const char* t, uint16_t col) {
  int cx = a.x + (int)(coff * ROAD_W * s);
  int half = (int)(1.3f * ROAD_W * s);
  int xl = cx - half, xr = cx + half;
  int h = (int)(2600 * s);
  if (h < 4) return;
  int pw = (int)(120 * s); if (pw < 1) pw = 1;
  int bh = (int)(450 * s); if (bh < 2) bh = 2;
  cv.fillRect(xl - pw / 2, a.y - h, pw, h, C565(230, 230, 240));
  cv.fillRect(xr - pw / 2, a.y - h, pw, h, C565(230, 230, 240));
  cv.fillRect(xl - pw / 2, a.y - h - bh, xr - xl + pw, bh, col);
  if (bh >= 6) {
    float ts = (xr - xl) * 0.7f / (strlen(t) * 6.0f), tmax = bh / 9.0f;
    cv.setTextSize(ts < tmax ? ts : tmax);
    cv.setTextDatum(middle_center);
    cv.setTextColor(C_WHT);
    cv.drawString(t, cx, a.y - h - bh / 2);
  }
}
// nagy útjelző híd az elágazás előtt: bal fele zöld (könnyű), jobb fele piros (nehéz)
static void drawForkGantry(const Proj& a, float s) {
  int half = (int)(1.5f * ROAD_W * s);
  int xl = a.x - half, xr = a.x + half;
  int h = (int)(2700 * s);
  if (h < 4) return;
  int pw = (int)(120 * s); if (pw < 1) pw = 1;
  int bh = (int)(700 * s); if (bh < 3) bh = 3;
  cv.fillRect(xl - pw / 2, a.y - h, pw, h, C_GRY);
  cv.fillRect(xr - pw / 2, a.y - h, pw, h, C_GRY);
  int top = a.y - h - bh;
  cv.fillRect(xl, top, a.x - xl, bh, C565(20, 150, 60));
  cv.fillRect(a.x, top, xr - a.x, bh, C565(200, 30, 40));
  cv.drawRect(xl, top, xr - xl, bh, C_WHT);
  if (bh >= 8) {
    const char* l = TR("< KONNYU", "< EASY");
    const char* r = TR("NEHEZ >", "HARD >");
    float ts = (a.x - xl) * 0.75f / (8 * 6.0f), tmax = bh / 9.0f;
    cv.setTextSize(ts < tmax ? ts : tmax);
    cv.setTextDatum(middle_center);
    cv.setTextColor(C_WHT);
    cv.drawString(l, (xl + a.x) / 2, top + bh / 2);
    cv.drawString(r, (a.x + xr) / 2, top + bh / 2);
  }
}
static void drawPickup(int x, int y, float s, uint8_t type) {
  int sz = (int)(330 * s);
  if (sz < 2) return;
  int r = sz / 2 > 0 ? sz / 2 : 1;
  int lift = (int)(380 * s + sinf(animT * 5) * 70 * s);
  int cy = y - lift - r;
  cv.fillEllipse(x, y - 1, r, r / 4 > 0 ? r / 4 : 1, C565(25, 25, 30));
  switch (type) {
    case P_COIN: {
      int w = (int)(r * fabsf(cosf(animT * 5))); if (w < 1) w = 1;
      cv.fillEllipse(x, cy, w, r, C_GLD);
      if (w > 2 && r > 3) cv.fillEllipse(x, cy, w * 2 / 3, r * 2 / 3, C565(255, 235, 90));
      break;
    }
    case P_TIME:
      cv.fillCircle(x, cy, r, C565(30, 200, 80));
      if (r > 3) { cv.fillCircle(x, cy, r * 2 / 3, C_WHT); cv.drawLine(x, cy, x, cy - r / 2, C_BLK); cv.drawLine(x, cy, x + r / 3, cy, C_BLK); }
      break;
    case P_NITRO:
      cv.fillCircle(x, cy, r, C565(30, 90, 255));
      if (r > 3) {
        cv.fillTriangle(x, cy - r * 2 / 3, x - r / 2, cy + r / 2, x + r / 2, cy + r / 2, C_ORG);
        cv.fillTriangle(x, cy - r / 4, x - r / 4, cy + r / 2, x + r / 4, cy + r / 2, C_YEL);
      }
      break;
    case P_SHIELD:
      cv.fillCircle(x, cy, r, C565(0, 160, 200));
      if (r > 3) cv.fillTriangle(x - r / 2, cy - r / 2, x + r / 2, cy - r / 2, x, cy + r * 2 / 3, C_WHT);
      break;
  }
  if (type != P_COIN && r > 4) cv.drawCircle(x, cy, r, C_WHT);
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
  bool showFork = state == ST_TITLE || (playing() && stage < NSTAGES - 1);
  int maxN = DRAW - 1;
  if (WEATHER[curWeather].heavy * weatherT > 0.5f) { int lim = (int)fogE + 2; if (lim < maxN) maxN = lim; }
  for (int n = maxN; n >= 1; n--) {
    const Proj& a = P1[n];
    const Proj& b = P2[n];
    if (a.camZ <= CAM_DEPTH || clipY[n] <= 0) continue;
    int i = segOf[n];
    const Theme& t = THEMES[thOf[n]];
    float s = a.scale * SW * 0.5f;
    cv.setClipRect(0, 0, SW, clipY[n]);
    const Seg& sg = seg[i];
    if (sg.kindL) drawDeco(sg.kindL, t, a.x + (int)(s * shiftAt(i, sg.decoL / 10.0f, 0) * ROAD_W), a.y, s, true);
    if (sg.kindR) drawDeco(sg.kindR, t, a.x + (int)(s * shiftAt(i, sg.decoR / 10.0f, 0) * ROAD_W), a.y, s, false);
    if (i % CP_SEGS == 0) {
      float rc[2];
      if (roadsAt(i, rc) == 2) {
        drawGate(a, s, rc[0], stageName(easyNext(curTheme)), C565(20, 150, 60));
        drawGate(a, s, rc[1], stageName(hardNext(curTheme)), C565(200, 30, 40));
      } else if (i == 0 && state != ST_OVER) {
        drawGate(a, s, rc[0], state == ST_TITLE ? "START" : TR("CEL", "GOAL"), C565(30, 60, 220));
      } else {
        drawGate(a, s, rc[0], "CHECKPOINT", C565(220, 20, 40));
      }
    }
    if (showFork && i % CP_SEGS == FORK_SEG - 6) drawForkGantry(a, s);
    uint8_t p = pickAt[i];
    if (p && !picks[p - 1].taken) drawPickup(a.x + (int)(s * shiftAt(i, picks[p - 1].off10 / 10.0f, p) * ROAD_W), a.y, s, picks[p - 1].type);
    for (int k = 0; k < NCARS; k++) {
      if (carSeg[k] != i) continue;
      float pct = fmodf(cars[k].z, SEG_L) / SEG_L;
      float sc = (a.scale + (b.scale - a.scale) * pct) * SW * 0.5f;
      int cx = a.x + (int)((b.x - a.x) * pct + sc * shiftAt(i, cars[k].off, k) * ROAD_W);
      int cy = a.y + (int)((b.y - a.y) * pct);
      drawCar(cx, cy, sc, cars[k].col);
    }
    cv.clearClipRect();
  }
}

// ------------------------------------------------------------------ rajzolás: játékos autó
static void drawCarRear(int cx, int by, int tilt, bool front) {
  uint16_t red = C565(230, 20, 30), redD = C565(150, 10, 20), redL = C565(255, 110, 110);
  cv.fillEllipse(cx, by, 36, 4, C565(15, 15, 15));
  rrect(cx - 34, by - 11, 12, 11, 2, C_BLK);
  rrect(cx + 22, by - 11, 12, 11, 2, C_BLK);
  rrect(cx - 33, by - 22, 66, 16, 5, red);
  rrect(cx - 29 + tilt, by - 28, 58, 8, 3, redD);
  cv.drawFastHLine(cx - 26 + tilt, by - 28, 52, redL);
  if (!front) cv.fillRect(cx - 22 + tilt * 2, by - 33, 44, 5, C565(60, 80, 110));
  cv.fillCircle(cx - 9 + tilt * 2, by - 33, 4, front ? C565(70, 40, 20) : C565(255, 210, 80));
  cv.fillCircle(cx + 9 + tilt * 2, by - 33, 4, front ? C565(255, 210, 80) : C565(70, 40, 20));
  if (front) { cv.drawRect(cx - 24, by - 39, 48, 11, C565(40, 40, 50)); cv.drawFastHLine(cx - 23, by - 35, 46, C565(150, 190, 230)); }
  cv.fillRect(cx - 25, by - 19, 50, 7, C_BLK);
  for (int k = 0; k < 3; k++) cv.drawFastHLine(cx - 24, by - 18 + k * 2, 48, front ? C565(160, 160, 170) : redD);
  uint16_t tl = front ? C565(255, 250, 200) : (braking ? C565(255, 120, 120) : C565(200, 30, 30));
  rrect(cx - 32, by - 20, 8, 5, 1, tl);
  rrect(cx + 24, by - 20, 8, 5, 1, tl);
  cv.fillRect(cx - 11, by - 11, 22, 8, C_WHT);
  cv.setTextSize(1);
  cv.setTextDatum(middle_center);
  cv.setTextColor(C_BLK);
  cv.drawString("D82", cx, by - 7);
  if (!front) { cv.fillRect(cx - 20, by - 6, 4, 3, C_GRY); cv.fillRect(cx + 16, by - 6, 4, 3, C_GRY); }
}
static void drawCarSide(int cx, int by, int dir) {
  uint16_t red = C565(230, 20, 30), redD = C565(150, 10, 20), redL = C565(255, 110, 110);
  cv.fillEllipse(cx, by, 42, 4, C565(15, 15, 15));
  rrect(cx - 38, by - 17, 76, 11, 4, red);
  int nx = cx + dir * 38;
  cv.fillTriangle(nx, by - 7, nx, by - 15, nx + dir * 6, by - 9, red);
  int cb = cx - dir * 4;
  rrect(cb - 13, by - 25, 26, 9, 3, redD);
  cv.fillRect(cb - 10, by - 24, 20, 5, C565(60, 80, 110));
  cv.fillCircle(cb - dir * 5, by - 26, 3, C565(70, 40, 20));
  cv.fillCircle(cb + dir * 5, by - 26, 3, C565(255, 210, 80));
  cv.drawFastHLine(cx - 34, by - 12, 68, redL);
  cv.fillRect(nx - (dir > 0 ? 3 : 0), by - 14, 3, 3, C565(255, 250, 200));
  cv.fillRect(cx - dir * 38 - (dir > 0 ? 0 : 3), by - 14, 3, 3, C_RED);
  cv.fillCircle(cx - 23, by - 5, 6, C_BLK); cv.fillCircle(cx + 23, by - 5, 6, C_BLK);
  cv.fillCircle(cx - 23, by - 5, 2, C_GRY); cv.fillCircle(cx + 23, by - 5, 2, C_GRY);
}
static void drawPlayer() {
  int cx = SW / 2, by = SH - 2;
  if (offroad && speed > 100 && spinT <= 0) by -= (rnd() & 1);
  if (shakeT > 0) cx += rndi(-2, 2);
  int view = 0;
  if (spinT > 0) {
    float a = fmodf(fabsf(spinA), 2 * PI);
    view = ((int)((a + PI / 4) / (PI / 2))) % 4;
    if (spinA < 0 && (view == 1 || view == 3)) view = 4 - view;
    cx += (int)(sinf(spinA) * 6);
  }
  if (view == 0) drawCarRear(cx, by, steerDir * 2, false);
  else if (view == 2) drawCarRear(cx, by, 0, true);
  else drawCarSide(cx, by, view == 1 ? 1 : -1);

  if (nitroT > 0 && view == 0) {
    for (int sx = -18; sx <= 18; sx += 36) {
      int r = 3 + rndi(0, 3);
      cv.fillCircle(cx + sx, by - 4, r, C_ORG);
      cv.fillCircle(cx + sx, by - 4, r / 2 + 1, C_YEL);
    }
  }
  if (shieldT > 0 && (shieldT > 1.5f || ((millis() / 120) & 1))) {
    cv.drawEllipse(cx, by - 17, 44, 24, C_CYN);
    cv.drawEllipse(cx, by - 17, 46, 26, mix(C_CYN, C_BLK, 0.4f));
  }
  if (spinT > 0) {
    for (int k = 0; k < 6; k++) cv.fillCircle(cx + rndi(-40, 40), by - rndi(0, 12), rndi(2, 5), C565(200, 200, 205));
  } else if (offroad && speed > 200) {
    uint16_t dust = C565(190, 170, 140);
    for (int k = 0; k < 3; k++) {
      cv.fillCircle(cx - 30 + rndi(-5, 5), by - rndi(0, 6), rndi(1, 3), dust);
      cv.fillCircle(cx + 30 + rndi(-5, 5), by - rndi(0, 6), rndi(1, 3), dust);
    }
  } else if (curWeather == W_RAIN && speed > 2000) {
    for (int k = 0; k < 4; k++) {
      cv.drawPixel(cx - 28 + rndi(-4, 4), by - rndi(0, 5), C565(170, 180, 200));
      cv.drawPixel(cx + 28 + rndi(-4, 4), by - rndi(0, 5), C565(170, 180, 200));
    }
  }
}

// ------------------------------------------------------------------ rajzolás: időjárás, HUD, menük
static void drawWeather() {
  if (state == ST_GOAL) {
    for (int i = 0; i < NPT; i++) if (pts[i].y >= 0) cv.fillRect((int)pts[i].x, (int)pts[i].y, 2, 2, pts[i].c);
    return;
  }
  int cnt = (int)(NPT * weatherT);
  switch (curWeather) {
    case W_RAIN:
      for (int i = 0; i < cnt; i++) cv.drawLine((int)pts[i].x, (int)pts[i].y, (int)pts[i].x - 3, (int)pts[i].y + 7, C565(170, 190, 230));
      break;
    case W_SNOW:
      for (int i = 0; i < cnt; i++) { int sz = (i % 3 == 0) ? 2 : 1; cv.fillRect((int)pts[i].x, (int)pts[i].y, sz, sz, C_WHT); }
      break;
    default: break;
  }
}
static void drawHUD() {
  char b[24];
  txt("SCORE", 3, 2, 1, C_CYN, top_left);
  snprintf(b, sizeof(b), "%lu", (unsigned long)score);
  txt(b, 3, 11, 1, C_WHT, top_left);
  if (nitroT > 0) { txt("NITRO", 3, 21, 1, C_BLU, top_left); cv.fillRect(36, 22, (int)(nitroT / 3.0f * 30), 5, C_BLU); }
  if (shieldT > 0) { txt(TR("PAJZS", "SHIELD"), 3, 30, 1, C_CYN, top_left); cv.fillRect(42, 31, (int)(shieldT / 6.0f * 30), 5, C_CYN); }

  txt("TIME", SW / 2, 1, 1, C_YEL, top_center);
  bool warn = timeLeft < 10 && ((millis() / 250) & 1);
  snprintf(b, sizeof(b), "%d", (int)ceilf(timeLeft));
  txt(b, SW / 2, 10, 3, warn ? C_RED : C_WHT, top_center);

  txt("STAGE", SW - 3, 2, 1, C_PNK, top_right);
  snprintf(b, sizeof(b), "%d/%d", stage + 1, NSTAGES);
  txt(b, SW - 3, 11, 1, stageHard ? C_RED : C_WHT, top_right);
  if (curWeather != W_CLEAR) txt(weatherName(curWeather), SW - 3, 21, 1, C565(180, 200, 255), top_right);
  if (autoGas) txt("AUTO", SW - 3, 30, 1, C_GRN, top_right);

  float sp = speed / MAXSPD;
  int lit = (int)(sp * 12 + 0.5f); if (lit > 12) lit = 12;
  for (int k = 0; k < 12; k++) {
    uint16_t c = k < lit ? (nitroT > 0 ? C_BLU : (k < 7 ? C_GRN : (k < 10 ? C_YEL : C_RED))) : C_DGR;
    cv.fillRect(3 + k * 6, SH - 9, 5, 7, c);
  }
  snprintf(b, sizeof(b), "%d", (int)(sp * 290));
  txt(b, SW - 3, SH - 11, 2, nitroT > 0 ? C_CYN : C_WHT, bottom_right);
  txt("KM/H", SW - 3, SH - 1, 1, C_YEL, bottom_right);

  // útelágazás-választó
  if (state == ST_PLAY && stage < NSTAGES - 1) {
    int toGate = CP_SEGS - (segIndex(position) % CP_SEGS);
    if (toGate < FORK_LEN + 60) {
      bool hard = playerX > 0, blink = (millis() / 200) & 1;
      txt(TR("< KONNYU", "< EASY"), 3, 42, 1, hard ? C565(40, 110, 60) : (blink ? C_GRN : C565(170, 255, 170)), top_left);
      txt(stageName(easyNext(curTheme)), 3, 51, 1, hard ? C_GRY : C_WHT, top_left);
      txt(TR("NEHEZ >", "HARD >"), SW - 3, 42, 1, !hard ? C565(120, 40, 40) : (blink ? C_RED : C565(255, 160, 160)), top_right);
      txt(stageName(hardNext(curTheme)), SW - 3, 51, 1, !hard ? C_GRY : C_WHT, top_right);
    }
  }
}
static void drawMsg() {
  if (msgT > 0 && (msgT > 1.0f || ((int)(msgT * 8) & 1))) {
    txt(msg, SW / 2, 48, 2, C_YEL, middle_center);
    if (msg2[0]) txt(msg2, SW / 2, 64, 1, C_WHT, middle_center);
  }
  for (int k = 0; k < 3; k++) {
    if (pops[k].life <= 0) continue;
    int y = 86 - k * 9 - (int)((1 - pops[k].life) * 10);
    txt(pops[k].t, SW / 2, y, 1, pops[k].c, middle_center);
  }
}
static void panel(int x, int y, int w, int h) {
  cv.fillRoundRect(x, y, w, h, 6, C565(10, 8, 30));
  cv.drawRoundRect(x, y, w, h, 6, C_PNK);
  cv.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 5, C_CYN);
}
static void fmtTime(char* b, size_t n, uint32_t ms) {
  snprintf(b, n, "%lu:%02lu.%lu", (unsigned long)(ms / 60000), (unsigned long)((ms / 1000) % 60), (unsigned long)((ms / 100) % 10));
}
static void drawTitle() {
  char b[40], t[16];
  txt(".D82", SW / 2, 4, 2, C_CYN, top_center);
  txt("SUNSET RUN", SW / 2 + 2, 23, 3, C_PNK, top_center);
  txt("SUNSET RUN", SW / 2, 21, 3, C565(255, 200, 40), top_center);
  if (bestTime) { fmtTime(t, sizeof(t), bestTime); snprintf(b, sizeof(b), "HI %lu   BEST %s", (unsigned long)hiScore, t); }
  else snprintf(b, sizeof(b), "HI-SCORE %lu", (unsigned long)hiScore);
  txt(b, SW / 2, 47, 1, C_WHT, top_center);
  if ((millis() / 400) & 1) txt("ENTER = START", SW / 2, 59, 2, C_YEL, top_center);
  panel(12, 77, SW - 24, 47);
  txt(TR("Z  /  KORMANY    ;  GAZ    .  FEK", "Z  /  STEER    ;  GAS    .  BRAKE"), SW / 2, 81, 1, C_WHT, top_center);
  txt(TR("G AUTOGAZ M HANG P SZUNET R FORDIT", "G AUTOGAS M SOUND P PAUSE R ROTATE"), SW / 2, 91, 1, C_WHT, top_center);
  if (en) snprintf(b, sizeof(b), "AUTO-GAS:%s SOUND:%s  L:ENG", autoGas ? "ON" : "OFF", sound ? "ON" : "OFF");
  else    snprintf(b, sizeof(b), "AUTO-GAZ:%s HANG:%s  L:MAGYAR", autoGas ? "BE" : "KI", sound ? "BE" : "KI");
  txt(b, SW / 2, 101, 1, C_GRN, top_center);
  txt(TR("5 SZAKASZ A CELIG - VALASSZ UTAT!", "5 STAGES TO GOAL - CHOOSE ROUTE!"), SW / 2, 111, 1, C_YEL, top_center);
  txt("(c) 2026 Dudik Laszlo - d82lab.hu", SW / 2, SH - 1, 1, C565(200, 200, 220), bottom_center);
}
static void drawGameOver() {
  char b[32];
  panel(30, 26, SW - 60, 84);
  txt("GAME OVER", SW / 2, 32, 3, C_RED, top_center);
  snprintf(b, sizeof(b), "SCORE %lu   STAGE %d/%d", (unsigned long)score, stage + 1, NSTAGES);
  txt(b, SW / 2, 60, 1, C_WHT, top_center);
  if (newRecord) { if ((millis() / 300) & 1) txt(TR("UJ REKORD!", "NEW RECORD!"), SW / 2, 72, 1, C_YEL, top_center); }
  else { snprintf(b, sizeof(b), "HI  %lu", (unsigned long)hiScore); txt(b, SW / 2, 72, 1, C_CYN, top_center); }
  if (overT > 1.2f) {
    txt(TR("ENTER = UJ JATEK", "ENTER = PLAY AGAIN"), SW / 2, 88, 1, C_GRN, top_center);
    txt("ESC = MENU", SW / 2, 98, 1, C_GRY, top_center);
  }
}
static void drawGoal() {
  char b[40], t[16];
  panel(24, 16, SW - 48, 104);
  txt(TR("CEL!", "GOAL!"), SW / 2, 21, 3, C_YEL, top_center);
  fmtTime(t, sizeof(t), (uint32_t)(raceTime * 1000));
  snprintf(b, sizeof(b), "%s %s", TR("IDO", "TIME"), t);
  txt(b, SW / 2, 48, 1, C_WHT, top_center);
  snprintf(b, sizeof(b), "%s %lu", TR("PONT", "SCORE"), (unsigned long)score);
  txt(b, SW / 2, 58, 1, C_WHT, top_center);
  snprintf(b, sizeof(b), en ? "PASSES %d  COINS %d" : "ELOZES %d  ERME %d", passes, coins);
  txt(b, SW / 2, 68, 1, C565(200, 200, 220), top_center);
  char rk = rankOf(score);
  uint16_t rc = rk == 'S' ? C_YEL : (rk == 'A' ? C_GRN : (rk == 'B' ? C_CYN : C_GRY));
  snprintf(b, sizeof(b), "%s %c", TR("RANG", "RANK"), rk);
  txt(b, SW / 2, 80, 2, rc, top_center);
  if ((newRecord || newBest) && ((millis() / 300) & 1)) txt(TR("UJ REKORD!", "NEW RECORD!"), SW / 2, 99, 1, C_PNK, top_center);
  if (overT > 2.0f) txt(TR("ENTER = UJ JATEK", "ENTER = PLAY AGAIN"), SW / 2, 109, 1, C_GRN, top_center);
}

static void render() {
  const Theme& A = THEMES[prevTheme];
  const Theme& B = THEMES[curTheme];
  const WeatherInfo& w = WEATHER[curWeather];
  fogColor = mix(mix(A.skyBot, B.skyBot, skyT), w.tint, w.fogAmt * weatherT);
  float hv = w.heavy * weatherT;
  fogS = DRAW * 0.45f * (1 - hv) + 6 * hv;
  fogE = DRAW * (1 - hv) + 36 * hv;
  fogMax = 0.9f + 0.1f * hv;

  drawBackground(A, B, skyT);
  renderRoad();
  renderSprites();
  if (state == ST_TITLE) {
    drawWeather();
    drawTitle();
  } else {
    drawPlayer();
    drawWeather();
    drawHUD();
    if (state == ST_PAUSE) {
      panel(60, 40, SW - 120, 50);
      txt(TR("SZUNET", "PAUSED"), SW / 2, 47, 3, C_YEL, top_center);
      txt(TR("P = TOVABB", "P = RESUME"), SW / 2, 76, 1, C_WHT, top_center);
    } else if (state == ST_OVER) {
      drawGameOver();
    } else if (state == ST_GOAL) {
      drawGoal();
    }
  }
  if (state != ST_GOAL) drawMsg();
  cv.pushSprite(0, 0);
}

// ------------------------------------------------------------------ tájolás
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
  cv.setTextWrap(false);

  prefs.begin("d82run", false);
  hiScore  = prefs.getUInt("hi", 0);
  bestTime = prefs.getUInt("best", 0);
  sound    = prefs.getBool("snd", true);
  autoGas  = prefs.getBool("auto", true);
  flip     = prefs.getBool("flip", false);
  en       = prefs.getBool("en", true);
  findLandscape();
  applyRotation();

  buildTrack();
  buildBackground();
  rs = esp_random() | 1;
  resetRun();
  initCars();
  state = ST_TITLE;
  lastMs = millis();
}

void loop() {
  M5Cardputer.update();
  uint32_t now = millis();
  float raw = (now - lastMs) * 0.001f;
  lastMs = now;
  if (raw > 0.05f) raw = 0.05f;
  dtSmooth += (raw - dtSmooth) * 0.3f;          // egyenletesebb mozgás
  float dt = dtSmooth;
  animT += dt;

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

  if (kr) { flip = !flip; prefs.putBool("flip", flip); applyRotation(); }
  if (kl) { en = !en; prefs.putBool("en", en); showMsg(en ? "ENGLISH" : "MAGYAR", "", 1.2f); }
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
    case ST_GOAL:
      overT += dt;
      updateGame(dt, false, false);
      if (overT > 2.0f && enter) startGame();
      else if (ke) { state = ST_TITLE; resetRun(); }
      break;
  }
  if (state != ST_PAUSE) updateParticles(dt);
  if (msgT > 0) msgT -= dt;
  if (shakeT > 0) shakeT -= dt;
  for (int k = 0; k < 3; k++) if (pops[k].life > 0) pops[k].life -= dt * 0.8f;
  if (state == ST_PAUSE && engineF != 0) { M5Cardputer.Speaker.stop(0); engineF = 0; }
  else updateSound();

  render();
}
