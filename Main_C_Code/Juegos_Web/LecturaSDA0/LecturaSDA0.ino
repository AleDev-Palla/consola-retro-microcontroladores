#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <math.h>

// ==================== SONIDO RETRO 8-BIT (PAM8403 en D25) ====================
const int PIN_AUDIO = 25;

const uint8_t SFX_BIP   = 1;
const uint8_t SFX_START = 2;
const uint8_t SFX_ROT   = 3;
const uint8_t SFX_DROP  = 4;
const uint8_t SFX_LINEA = 5;
const uint8_t SFX_COMER = 6;
const uint8_t SFX_LASER = 7;
const uint8_t SFX_BOOM  = 8;
const uint8_t SFX_OVER  = 9;

struct Nota { uint16_t freq; uint16_t ms; };

const Nota SEQ_BIP[]   = {{700, 35}, {0, 0}};
const Nota SEQ_START[] = {{523, 80}, {659, 80}, {784, 120}, {1046, 160}, {0, 0}};
const Nota SEQ_ROT[]   = {{920, 28}, {0, 0}};
const Nota SEQ_DROP[]  = {{180, 55}, {0, 0}};
const Nota SEQ_LINEA[] = {{523, 60}, {659, 60}, {784, 60}, {1046, 140}, {0, 0}};
const Nota SEQ_COMER[] = {{740, 45}, {1100, 75}, {0, 0}};
const Nota SEQ_LASER[] = {{1250, 25}, {650, 35}, {0, 0}};
const Nota SEQ_BOOM[]  = {{150, 60}, {95, 95}, {0, 0}};
const Nota SEQ_OVER[]  = {{440, 120}, {370, 120}, {311, 120}, {220, 260}, {0, 0}};

const Nota*   sfxActual = nullptr;
uint8_t       sfxPaso   = 0;
unsigned long sfxFin    = 0;

void playSfx(uint8_t id) {
  switch (id) {
    case SFX_BIP:   sfxActual = SEQ_BIP;   break;
    case SFX_START: sfxActual = SEQ_START; break;
    case SFX_ROT:   sfxActual = SEQ_ROT;   break;
    case SFX_DROP:  sfxActual = SEQ_DROP;  break;
    case SFX_LINEA: sfxActual = SEQ_LINEA; break;
    case SFX_COMER: sfxActual = SEQ_COMER; break;
    case SFX_LASER: sfxActual = SEQ_LASER; break;
    case SFX_BOOM:  sfxActual = SEQ_BOOM;  break;
    case SFX_OVER:  sfxActual = SEQ_OVER;  break;
    default:        sfxActual = nullptr;   return;
  }
  sfxPaso = 0;
  sfxFin = 0;
}

void actualizarAudio() {
  if (!sfxActual) return;
  unsigned long now = millis();
  if (now < sfxFin) return;
  Nota n = sfxActual[sfxPaso++];
  if (n.ms == 0) {
    noTone(PIN_AUDIO);
    sfxActual = nullptr;
    return;
  }
  if (n.freq > 0) tone(PIN_AUDIO, n.freq);
  else            noTone(PIN_AUDIO);
  sfxFin = now + n.ms;
}

const char* SSID = "ESP32-Consola";
const char* PASS = "CAMBIAR_CLAVE_WIFI"; // Sustituir localmente antes de usar.
WebServer server(80);

// ==================== BATERÍA I2C (MAX17048 en 0x36) ====================
const uint8_t MAX17048_ADDR = 0x36;
bool  batOk   = false;
int   batPct  = 0;
float batVolt = 0.0f;
int   batChg  = 0; // 0: batería, 1: cargando, 2: cargada

uint16_t maxRead16(uint8_t reg, bool &ok) {
  Wire.beginTransmission(MAX17048_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) { ok = false; return 0; }
  if (Wire.requestFrom(MAX17048_ADDR, (uint8_t)2) != 2) { ok = false; return 0; }
  ok = true;
  return ((uint16_t)Wire.read() << 8) | Wire.read();
}

void leerBateria() {
  bool ok1 = false, ok2 = false, ok3 = false;
  uint16_t rawV = maxRead16(0x02, ok1);
  uint16_t rawS = maxRead16(0x04, ok2);
  int16_t  rawR = (int16_t)maxRead16(0x16, ok3);
  if (!ok1 || !ok2) { batOk = false; return; }
  batOk   = true;
  batVolt = rawV * 0.000078125f;
  batPct  = constrain((int)(rawS / 256.0f + 0.5f), 0, 100);
  float rate = ok3 ? (rawR * 0.208f) : 0.0f;
  if (rate > 0.5f) batChg = 1;
  else if (batPct >= 99 && rate >= -0.2f && batVolt >= 4.12f) batChg = 2;
  else batChg = 0;
}

// ==================== RECEPCIÓN UART DEL PIC16F887 ====================
uint16_t joyX = 512, joyY = 512;
uint8_t  botones = 0;
uint8_t  trama[7], idxTrama = 0;

const uint8_t BTN_Y = 1 << 0, BTN_X = 1 << 1, BTN_A = 1 << 2, BTN_B = 1 << 3;
const uint8_t BTN_M = 1 << 4, BTN_P = 1 << 5, BTN_C = 1 << 6;

uint8_t prevBotones = 0;
int8_t  dirX = 0, dirY = 0, prevDirX = 0, prevDirY = 0;

bool justPressed(uint8_t mask) { return (botones & mask) && !(prevBotones & mask); }
bool isDown(uint8_t mask)      { return (botones & mask) != 0; }

void procesarByte(uint8_t b) {
  if (idxTrama == 0) { if (b == 0xAA) trama[idxTrama++] = b; return; }
  trama[idxTrama++] = b;
  if (idxTrama == 7) {
    uint8_t chk = trama[0]^trama[1]^trama[2]^trama[3]^trama[4]^trama[5];
    if (chk == trama[6]) {
      joyX    = trama[1] | ((uint16_t)trama[2] << 8);
      joyY    = trama[3] | ((uint16_t)trama[4] << 8);
      botones = trama[5];
    }
    idxTrama = 0;
  }
}

// ==================== ESTADO GLOBAL DE LA CONSOLA ====================
const uint8_t MODO_MENU = 0, MODO_TETRIS = 1, MODO_SNAKE = 2, MODO_ASTEROIDS = 3;
uint8_t modoActual = MODO_MENU;
int8_t  menuSel = 0;
bool    pausado = false, gameOver = false;
int32_t score = 0;
int32_t bestScore[3] = {0, 0, 0};

void actualizarRecord(int idxJuego) {
  if (score > bestScore[idxJuego]) bestScore[idxJuego] = score;
}

// ==================== 1. MOTOR TETRIS (EN ESP32) ====================
const int T_COLS = 10, T_ROWS = 20;
uint8_t tBoard[T_ROWS][T_COLS];
uint8_t tCur[4][4];
int8_t  tX, tY, tType, tNext;
int32_t tLines, tLevel, tDropT, tMoveT;

const uint8_t T_PIEZAS[7][4][4] = {
  {{0,0,0,0},{1,1,1,1},{0,0,0,0},{0,0,0,0}}, // I
  {{0,0,0,0},{0,1,1,0},{0,1,1,0},{0,0,0,0}}, // O
  {{0,0,0,0},{0,1,0,0},{1,1,1,0},{0,0,0,0}}, // T
  {{0,0,0,0},{0,1,1,0},{1,1,0,0},{0,0,0,0}}, // S
  {{0,0,0,0},{1,1,0,0},{0,1,1,0},{0,0,0,0}}, // Z
  {{0,0,0,0},{1,0,0,0},{1,1,1,0},{0,0,0,0}}, // J
  {{0,0,0,0},{0,0,1,0},{1,1,1,0},{0,0,0,0}}  // L
};

bool tCollide(int nx, int ny, const uint8_t m[4][4]) {
  for (int r = 0; r < 4; r++)
    for (int c = 0; c < 4; c++)
      if (m[r][c]) {
        int bx = nx + c, by = ny + r;
        if (bx < 0 || bx >= T_COLS || by >= T_ROWS) return true;
        if (by >= 0 && tBoard[by][bx]) return true;
      }
  return false;
}

void tSpawn(int8_t tipo) {
  tType = tipo;
  memcpy(tCur, T_PIEZAS[tipo], 16);
  tX = 3; tY = -1;
}

void tInit() {
  memset(tBoard, 0, sizeof(tBoard));
  tNext = random(7);
  tSpawn(random(7));
  tLines = 0; tLevel = 1; score = 0; tDropT = 0; tMoveT = 0;
  pausado = false; gameOver = false;
}

void tRotate() {
  uint8_t rot[4][4];
  for (int r = 0; r < 4; r++)
    for (int c = 0; c < 4; c++)
      rot[c][3 - r] = tCur[r][c];
  const int kicks[5] = {0, -1, 1, -2, 2};
  for (int k : kicks) {
    if (!tCollide(tX + k, tY, rot)) {
      memcpy(tCur, rot, 16);
      tX += k;
      playSfx(SFX_ROT);
      return;
    }
  }
}

void tLock() {
  for (int r = 0; r < 4; r++)
    for (int c = 0; c < 4; c++)
      if (tCur[r][c] && tY + r >= 0 && tY + r < T_ROWS)
        tBoard[tY + r][tX + c] = tType + 1;

  int cleared = 0;
  for (int r = T_ROWS - 1; r >= 0; r--) {
    bool llena = true;
    for (int c = 0; c < T_COLS; c++) if (!tBoard[r][c]) { llena = false; break; }
    if (llena) {
      for (int rr = r; rr > 0; rr--) memcpy(tBoard[rr], tBoard[rr - 1], T_COLS);
      memset(tBoard[0], 0, T_COLS);
      cleared++; r++;
    }
  }
  if (cleared) {
    const int pts[5] = {0, 100, 300, 500, 800};
    tLines += cleared;
    score += pts[cleared] * tLevel;
    tLevel = 1 + tLines / 10;
    actualizarRecord(0);
    playSfx(SFX_LINEA);
  }
  tSpawn(tNext);
  tNext = random(7);
  if (tCollide(tX, tY, tCur)) { gameOver = true; playSfx(SFX_OVER); }
}

void tUpdate(int dt) {
  if (justPressed(BTN_A | BTN_Y | BTN_C)) tRotate();
  if (justPressed(BTN_B | BTN_X)) {
    while (!tCollide(tX, tY + 1, tCur)) { tY++; score += 2; }
    actualizarRecord(0);
    playSfx(SFX_DROP);
    tLock();
    return;
  }
  tMoveT -= dt;
  if (dirX != 0 && (dirX != prevDirX || tMoveT <= 0)) {
    if (!tCollide(tX + dirX, tY, tCur)) tX += dirX;
    tMoveT = (dirX != prevDirX) ? 180 : 75;
  }
  int speed = (dirY > 0) ? 55 : max(90, 620 - (int)(tLevel - 1) * 55);
  tDropT += dt;
  if (tDropT >= speed) {
    tDropT = 0;
    if (!tCollide(tX, tY + 1, tCur)) tY++;
    else tLock();
  }
}

// ==================== 2. MOTOR SNAKE (EN ESP32) ====================
const int S_COLS = 28, S_ROWS = 19, S_MAX = 532;
int8_t sX[S_MAX], sY[S_MAX], sDirX, sDirY, sNextX, sNextY, sFoodX, sFoodY;
int    sLen, sTimer;

void sPlaceFood() {
  for (int tries = 0; tries < 200; tries++) {
    int8_t fx = random(S_COLS), fy = random(S_ROWS);
    bool occ = false;
    for (int i = 0; i < sLen; i++) if (sX[i] == fx && sY[i] == fy) { occ = true; break; }
    if (!occ) { sFoodX = fx; sFoodY = fy; return; }
  }
}

void sInit() {
  sLen = 3;
  sX[0] = 10; sY[0] = 9; sX[1] = 9; sY[1] = 9; sX[2] = 8; sY[2] = 9;
  sDirX = 1; sDirY = 0; sNextX = 1; sNextY = 0;
  score = 0; sTimer = 0; pausado = false; gameOver = false;
  sPlaceFood();
}

void sUpdate(int dt) {
  if (dirX == -1 && sDirX != 1)       { sNextX = -1; sNextY = 0; }
  else if (dirX == 1 && sDirX != -1)  { sNextX = 1;  sNextY = 0; }
  else if (dirY == -1 && sDirY != 1)  { sNextX = 0;  sNextY = -1; }
  else if (dirY == 1 && sDirY != -1)  { sNextX = 0;  sNextY = 1; }

  int step = max(65, 145 - (int)(score / 30) * 6);
  sTimer += dt;
  if (sTimer < step) return;
  sTimer = 0;

  sDirX = sNextX; sDirY = sNextY;
  int8_t hx = sX[0] + sDirX, hy = sY[0] + sDirY;
  if (hx < 0 || hx >= S_COLS || hy < 0 || hy >= S_ROWS) { gameOver = true; playSfx(SFX_OVER); return; }
  for (int i = 0; i < sLen; i++) if (sX[i] == hx && sY[i] == hy) { gameOver = true; playSfx(SFX_OVER); return; }

  bool comio = (hx == sFoodX && hy == sFoodY);
  if (comio && sLen < S_MAX) sLen++;
  for (int i = sLen - 1; i > 0; i--) { sX[i] = sX[i - 1]; sY[i] = sY[i - 1]; }
  sX[0] = hx; sY[0] = hy;

  if (comio) { score += 10; actualizarRecord(1); sPlaceFood(); playSfx(SFX_COMER); }
}

// ==================== 3. MOTOR ASTEROIDS (EN ESP32) ====================
const float A_W = 720.0f, A_H = 480.0f;
struct Bullet { float x, y, vx, vy; int life; bool active; };
struct Rock   { float x, y, vx, vy, r; int8_t size; bool active; };

float  aShipX, aShipY, aShipVX, aShipVY, aShipA;
bool   aThrust;
int    aLives, aWave, aInvul, aFireCd;
Bullet aBullets[12];
Rock   aRocks[24];

void aSpawnRock(float x, float y, int8_t sz) {
  for (int i = 0; i < 24; i++) {
    if (!aRocks[i].active) {
      float ang = random(628) / 100.0f;
      float spd = (sz == 3 ? 1.1f : sz == 2 ? 1.8f : 2.5f) + aWave * 0.12f;
      aRocks[i] = { x, y, cosf(ang)*spd, sinf(ang)*spd, (sz == 3 ? 34.0f : sz == 2 ? 20.0f : 11.0f), sz, true };
      return;
    }
  }
}

void aNextWave() {
  aWave++;
  int n = min(8, 3 + aWave);
  for (int i = 0; i < n; i++) {
    float x, y;
    do { x = random(720); y = random(480); }
    while (hypotf(x - aShipX, y - aShipY) < 150.0f);
    aSpawnRock(x, y, 3);
  }
}

void aInit() {
  aShipX = A_W / 2; aShipY = A_H / 2; aShipVX = 0; aShipVY = 0; aShipA = -1.5708f;
  aThrust = false; aLives = 3; aWave = 0; aInvul = 2000; aFireCd = 0;
  for (auto &b : aBullets) b.active = false;
  for (auto &r : aRocks)   r.active = false;
  score = 0; pausado = false; gameOver = false;
  aNextWave();
}

void aUpdate(int dt) {
  float s = dt / 16.67f;
  if (aInvul > 0) aInvul -= dt;
  if (aFireCd > 0) aFireCd -= dt;

  if (dirX < 0) aShipA -= 0.08f * s;
  if (dirX > 0) aShipA += 0.08f * s;
  aThrust = (dirY < 0) || isDown(BTN_B);
  if (aThrust) {
    aShipVX += cosf(aShipA) * 0.16f * s;
    aShipVY += sinf(aShipA) * 0.16f * s;
  }
  float drag = powf(0.985f, s);
  aShipVX *= drag; aShipVY *= drag;
  aShipX = fmodf(aShipX + aShipVX * s + A_W, A_W);
  aShipY = fmodf(aShipY + aShipVY * s + A_H, A_H);

  if (isDown(BTN_A | BTN_C) && aFireCd <= 0) {
    for (auto &b : aBullets) {
      if (!b.active) {
        b = { aShipX + cosf(aShipA)*16, aShipY + sinf(aShipA)*16,
              cosf(aShipA)*7.5f + aShipVX*0.3f, sinf(aShipA)*7.5f + aShipVY*0.3f, 900, true };
        aFireCd = 210;
        playSfx(SFX_LASER);
        break;
      }
    }
  }
  for (auto &b : aBullets) {
    if (!b.active) continue;
    b.x = fmodf(b.x + b.vx * s + A_W, A_W);
    b.y = fmodf(b.y + b.vy * s + A_H, A_H);
    b.life -= dt;
    if (b.life <= 0) b.active = false;
  }
  int activos = 0;
  for (auto &r : aRocks) {
    if (!r.active) continue;
    r.x = fmodf(r.x + r.vx * s + A_W, A_W);
    r.y = fmodf(r.y + r.vy * s + A_H, A_H);
    bool hit = false;
    for (auto &b : aBullets) {
      if (b.active && hypotf(b.x - r.x, b.y - r.y) < r.r) {
        b.active = false; hit = true; break;
      }
    }
    if (hit) {
      score += (r.size == 3 ? 20 : r.size == 2 ? 50 : 100);
      actualizarRecord(2);
      playSfx(SFX_BOOM);
      int8_t nsz = r.size - 1;
      float rx = r.x, ry = r.y;
      r.active = false;
      if (nsz >= 1) { aSpawnRock(rx, ry, nsz); aSpawnRock(rx, ry, nsz); }
      continue;
    }
    activos++;
    if (aInvul <= 0 && hypotf(aShipX - r.x, aShipY - r.y) < r.r + 11.0f) {
      aLives--;
      playSfx(SFX_BOOM);
      if (aLives <= 0) { gameOver = true; playSfx(SFX_OVER); return; }
      aShipX = A_W / 2; aShipY = A_H / 2; aShipVX = 0; aShipVY = 0; aInvul = 2200;
    }
  }
  if (activos == 0) aNextWave();
}

// ==================== BUCLE DE LÓGICA DE CONSOLA (60 Hz) ====================
void iniciarJuego(uint8_t m) {
  modoActual = m;
  playSfx(SFX_START);
  if (modoActual == MODO_TETRIS)    tInit();
  if (modoActual == MODO_SNAKE)     sInit();
  if (modoActual == MODO_ASTEROIDS) aInit();
}

void actualizarConsola(int dt) {
  dirX = (joyX < 330) ? -1 : (joyX > 700 ? 1 : 0);
  dirY = (joyY < 330) ? -1 : (joyY > 700 ? 1 : 0);

  if (modoActual == MODO_MENU) {
    if (dirY != 0 && dirY != prevDirY) {
      menuSel = (menuSel + dirY + 3) % 3;
      playSfx(SFX_BIP);
    }
    if (justPressed(BTN_A | BTN_C)) iniciarJuego(menuSel + 1);
  } else {
    if (justPressed(BTN_M)) {
      modoActual = MODO_MENU;
      playSfx(SFX_BIP);
    } else if (gameOver) {
      if (justPressed(BTN_A | BTN_C)) iniciarJuego(modoActual);
    } else if (justPressed(BTN_P)) {
      pausado = !pausado;
      playSfx(SFX_BIP);
    } else if (!pausado) {
      if (modoActual == MODO_TETRIS)    tUpdate(dt);
      if (modoActual == MODO_SNAKE)     sUpdate(dt);
      if (modoActual == MODO_ASTEROIDS) aUpdate(dt);
    }
  }
  prevBotones = botones;
  prevDirX = dirX;
  prevDirY = dirY;
}

// ==================== SERIALIZACIÓN DE FRAME (ESP32 -> MONITOR) ====================
static char outBuf[4096];

void enviarFrame() {
  int n = 0;
  if (modoActual == MODO_MENU) {
    snprintf(outBuf, sizeof(outBuf), "{\"m\":0,\"sel\":%d,\"b0\":%ld,\"b1\":%ld,\"b2\":%ld}",
             menuSel, bestScore[0], bestScore[1], bestScore[2]);
  } else if (modoActual == MODO_TETRIS) {
    char bd[201];
    for (int r = 0; r < T_ROWS; r++)
      for (int c = 0; c < T_COLS; c++)
        bd[r * T_COLS + c] = '0' + tBoard[r][c];
    for (int r = 0; r < 4; r++)
      for (int c = 0; c < 4; c++)
        if (tCur[r][c] && tY + r >= 0 && tY + r < T_ROWS && tX + c >= 0 && tX + c < T_COLS)
          bd[(tY + r) * T_COLS + (tX + c)] = '1' + tType;
    bd[200] = '\0';
    snprintf(outBuf, sizeof(outBuf),
             "{\"m\":1,\"p\":%d,\"g\":%d,\"sc\":%ld,\"bs\":%ld,\"lv\":%ld,\"ln\":%ld,\"nx\":%d,\"bd\":\"%s\"}",
             pausado ? 1 : 0, gameOver ? 1 : 0, score, bestScore[0], tLevel, tLines, tNext, bd);
  } else if (modoActual == MODO_SNAKE) {
    n = snprintf(outBuf, sizeof(outBuf),
                 "{\"m\":2,\"p\":%d,\"g\":%d,\"sc\":%ld,\"bs\":%ld,\"fx\":%d,\"fy\":%d,\"sn\":[",
                 pausado ? 1 : 0, gameOver ? 1 : 0, score, bestScore[1], sFoodX, sFoodY);
    for (int i = 0; i < sLen && n < (int)sizeof(outBuf) - 64; i++) {
      n += snprintf(outBuf + n, sizeof(outBuf) - n, "%s[%d,%d]", i ? "," : "", sX[i], sY[i]);
    }
    snprintf(outBuf + n, sizeof(outBuf) - n, "]}");
  } else if (modoActual == MODO_ASTEROIDS) {
    int vis = (aInvul <= 0 || ((aInvul / 120) % 2 == 0)) ? 1 : 0;
    n = snprintf(outBuf, sizeof(outBuf),
                 "{\"m\":3,\"p\":%d,\"g\":%d,\"sc\":%ld,\"bs\":%ld,\"lv\":%d,\"wv\":%d,\"sh\":[%.0f,%.0f,%.2f,%d,%d],\"bl\":[",
                 pausado ? 1 : 0, gameOver ? 1 : 0, score, bestScore[2], aLives, aWave,
                 aShipX, aShipY, aShipA, aThrust ? 1 : 0, vis);
    bool first = true;
    for (auto &b : aBullets) {
      if (!b.active) continue;
      n += snprintf(outBuf + n, sizeof(outBuf) - n, "%s[%.0f,%.0f]", first ? "" : ",", b.x, b.y);
      first = false;
    }
    n += snprintf(outBuf + n, sizeof(outBuf) - n, "],\"rk\":[");
    first = true;
    for (auto &r : aRocks) {
      if (!r.active) continue;
      n += snprintf(outBuf + n, sizeof(outBuf) - n, "%s[%.0f,%.0f,%.0f]", first ? "" : ",", r.x, r.y, r.r);
      first = false;
    }
    snprintf(outBuf + n, sizeof(outBuf) - n, "]}");
  }

  int len = strlen(outBuf);
  if (len > 1 && outBuf[len - 1] == '}') {
    snprintf(outBuf + len - 1, sizeof(outBuf) - len + 1,
             ",\"bok\":%d,\"bp\":%d,\"bv\":%.2f,\"bc\":%d}",
             batOk ? 1 : 0, batPct, batVolt, batChg);
  }
  server.send(200, "application/json", outBuf);
}

// ==================== MONITOR VIRTUAL TFT (SOLO PINTA) ====================
const char MONITOR_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, user-scalable=no">
<title>Monitor TFT Virtual - ESP32</title>
<style>
  * { box-sizing:border-box; user-select:none; }
  body { margin:0; background:#090d16; color:#f8fafc; font-family:sans-serif;
         display:flex; flex-direction:column; align-items:center; justify-content:center; height:100vh; overflow:hidden; }
  #hud { width:100%; max-width:740px; display:flex; justify-content:space-between; align-items:center;
         padding:6px 14px; font-size:0.9rem; color:#94a3b8; }
  canvas { background:#020617; border:3px solid #1e293b; border-radius:14px; max-width:96vw; max-height:84vh; }
</style>
</head>
<body>
  <div id="hud">
    <div>MONITOR TFT (<b style="color:#38bdf8">ESP32</b>)</div>
    <div id="batHud">🔋 --%</div>
    <div id="st">Conectando...</div>
  </div>
  <canvas id="cv" width="720" height="480"></canvas>
<script>
const cv = document.getElementById('cv'), ctx = cv.getContext('2d');
const st = document.getElementById('st'), batHud = document.getElementById('batHud');
const TC = ['','#22d3ee','#facc15','#c084fc','#4ade80','#f87171','#60a5fa','#fb923c'];
const TN = [[[1,1,1,1]],[[1,1],[1,1]],[[0,1,0],[1,1,1]],[[0,1,1],[1,1,0]],[[1,1,0],[0,1,1]],[[1,0,0],[1,1,1]],[[0,0,1],[1,1,1]]];
const JUEGOS = [
  ['TETRIS','Encaja las piezas y completa líneas','#38bdf8'],
  ['SNAKE','Come manzanas sin chocar contigo','#4ade80'],
  ['ASTEROIDS','Destruye asteroides en el espacio','#f472b6']
];

function overlay(t, sub) {
  ctx.fillStyle = 'rgba(2,6,23,0.75)'; ctx.fillRect(0,0,720,480);
  ctx.textAlign = 'center';
  ctx.fillStyle = '#f8fafc'; ctx.font = 'bold 46px sans-serif'; ctx.fillText(t, 360, 225);
  ctx.fillStyle = '#38bdf8'; ctx.font = '20px sans-serif'; ctx.fillText(sub, 360, 270);
  ctx.textAlign = 'left';
}

function pintar(d) {
  if (!d.bok) {
    batHud.innerHTML = '<span style="color:#94a3b8">🔋 Sin sensor I2C</span>';
  } else {
    const ico = d.bc === 1 ? '⚡ Cargando' : (d.bc === 2 ? '⚡ Cargada' : '🔋');
    const col = d.bc > 0 ? '#38bdf8' : (d.bp <= 20 ? '#f87171' : '#4ade80');
    batHud.innerHTML = `<span style="color:${col};font-weight:bold">${ico} ${d.bp}% (${d.bv.toFixed(2)}V)</span>`;
  }

  ctx.fillStyle = '#020617'; ctx.fillRect(0,0,720,480);
  if (d.m === 0) {
    ctx.textAlign = 'center';
    ctx.fillStyle = '#38bdf8'; ctx.font = 'bold 36px sans-serif'; ctx.fillText('ARCADE PIC16F887 + ESP32', 360, 70);
    ctx.fillStyle = '#94a3b8'; ctx.font = '15px sans-serif'; ctx.fillText('Joystick: Elegir  |  A / Clic: Jugar', 360, 102);
    const bs = [d.b0, d.b1, d.b2];
    JUEGOS.forEach((g, i) => {
      const y = 135 + i*105, sel = (i === d.sel);
      ctx.fillStyle = sel ? '#1e293b' : '#0f172a';
      ctx.strokeStyle = sel ? g[2] : '#1e293b'; ctx.lineWidth = sel ? 4 : 2;
      ctx.beginPath(); ctx.roundRect(110, y, 500, 84, 16); ctx.fill(); ctx.stroke();
      ctx.textAlign = 'left';
      ctx.fillStyle = sel ? g[2] : '#cbd5e1'; ctx.font = 'bold 26px sans-serif';
      ctx.fillText((sel ? '▶ ' : '   ') + g[0], 138, y + 36);
      ctx.fillStyle = '#94a3b8'; ctx.font = '15px sans-serif'; ctx.fillText(g[1], 168, y + 64);
      ctx.textAlign = 'right';
      ctx.fillStyle = '#facc15'; ctx.font = 'bold 16px monospace'; ctx.fillText('RÉCORD: ' + bs[i], 585, y + 48);
    });
    ctx.textAlign = 'left';
  } else if (d.m === 1) {
    const ox = 170, oy = 20, sz = 22;
    ctx.strokeStyle = '#1e293b'; ctx.lineWidth = 1;
    for (let r=0; r<20; r++) for (let c=0; c<10; c++) {
      ctx.strokeRect(ox+c*sz, oy+r*sz, sz, sz);
      const v = d.bd.charCodeAt(r*10+c) - 48;
      if (v > 0) { ctx.fillStyle = TC[v]; ctx.fillRect(ox+c*sz+1, oy+r*sz+1, sz-2, sz-2); }
    }
    const px = ox + 255;
    ctx.fillStyle = '#38bdf8'; ctx.font = 'bold 24px sans-serif'; ctx.fillText('TETRIS', px, 55);
    ctx.fillStyle = '#e2e8f0'; ctx.font = '18px monospace';
    ctx.fillText('PUNTOS: ' + d.sc, px, 100); ctx.fillText('RÉCORD: ' + d.bs, px, 130);
    ctx.fillText('NIVEL : ' + d.lv, px, 165); ctx.fillText('LÍNEAS: ' + d.ln, px, 195);
    ctx.fillStyle = '#94a3b8'; ctx.fillText('SIGUIENTE:', px, 245);
    const nm = TN[d.nx]; ctx.fillStyle = TC[d.nx + 1];
    for (let r=0; r<nm.length; r++) for (let c=0; c<nm[r].length; c++)
      if (nm[r][c]) ctx.fillRect(px + c*22, 265 + r*22, 20, 20);
  } else if (d.m === 2) {
    const ox = 52, oy = 46, sz = 22;
    ctx.strokeStyle = '#1e293b'; ctx.strokeRect(ox, oy, 28*sz, 19*sz);
    ctx.fillStyle = '#f43f5e';
    ctx.beginPath(); ctx.arc(ox + d.fx*sz + sz/2, oy + d.fy*sz + sz/2, 9, 0, Math.PI*2); ctx.fill();
    d.sn.forEach((p, i) => {
      ctx.fillStyle = i === 0 ? '#4ade80' : '#16a34a';
      ctx.fillRect(ox + p[0]*sz + 2, oy + p[1]*sz + 2, sz-4, sz-4);
    });
    ctx.fillStyle = '#4ade80'; ctx.font = 'bold 20px monospace';
    ctx.fillText(`SNAKE   PUNTOS: ${d.sc}   RÉCORD: ${d.bs}`, ox, 30);
  } else if (d.m === 3) {
    ctx.strokeStyle = '#f472b6'; ctx.lineWidth = 2;
    d.rk.forEach(r => {
      ctx.beginPath();
      for (let i=0; i<8; i++) {
        const a = (i/8)*Math.PI*2;
        const px = r[0] + Math.cos(a)*r[2], py = r[1] + Math.sin(a)*r[2];
        i ? ctx.lineTo(px, py) : ctx.moveTo(px, py);
      }
      ctx.closePath(); ctx.stroke();
    });
    ctx.fillStyle = '#facc15';
    d.bl.forEach(b => { ctx.beginPath(); ctx.arc(b[0], b[1], 3, 0, Math.PI*2); ctx.fill(); });
    if (d.sh[4]) {
      ctx.save(); ctx.translate(d.sh[0], d.sh[1]); ctx.rotate(d.sh[2]);
      ctx.strokeStyle = '#38bdf8'; ctx.lineWidth = 2.5;
      ctx.beginPath(); ctx.moveTo(16,0); ctx.lineTo(-12,-10); ctx.lineTo(-7,0); ctx.lineTo(-12,10); ctx.closePath(); ctx.stroke();
      if (d.sh[3]) { ctx.strokeStyle = '#fb923c'; ctx.beginPath(); ctx.moveTo(-9,-4); ctx.lineTo(-20,0); ctx.lineTo(-9,4); ctx.stroke(); }
      ctx.restore();
    }
    ctx.fillStyle = '#f472b6'; ctx.font = 'bold 19px monospace';
    ctx.fillText(`ASTEROIDS   PUNTOS: ${d.sc}   RÉCORD: ${d.bs}   VIDAS: ${'▲'.repeat(d.lv)}   OLA: ${d.wv}`, 18, 28);
  }
  if (d.p) overlay('PAUSA', 'P: Continuar  |  M: Menú');
  if (d.g) overlay('GAME OVER', `Puntos: ${d.sc}  |  A/Clic: Reintentar  |  M: Menú`);
}

let busy = false;
setInterval(async () => {
  if (busy) return;
  busy = true;
  try {
    const r = await fetch('/frame');
    pintar(await r.json());
    st.innerHTML = '<span style="color:#4ade80">● Conectado</span>';
  } catch (e) {
    st.innerHTML = '<span style="color:#f87171">● Reconectando...</span>';
  }
  busy = false;
}, 40);
</script>
</body>
</html>
)rawliteral";

// ==================== SETUP Y LOOP ====================
unsigned long lastTick = 0;
unsigned long lastBat  = 0;

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  Wire.begin(21, 22);
  randomSeed(esp_random());
  leerBateria();

  WiFi.softAP(SSID, PASS);
  Serial.print("Consola lista en http://");
  Serial.println(WiFi.softAPIP());

  server.on("/",      []() { server.send_P(200, "text/html", MONITOR_HTML); });
  server.on("/frame", enviarFrame);
  server.begin();

  lastTick = millis();
  lastBat  = millis();
  playSfx(SFX_START); // Fanfarria retro al encender
}

void loop() {
  while (Serial2.available()) procesarByte(Serial2.read());

  unsigned long now = millis();
  if (now - lastTick >= 16) {
    int dt = min((int)(now - lastTick), 50);
    lastTick = now;
    actualizarConsola(dt);
  }
  if (now - lastBat >= 1000) {
    lastBat = now;
    leerBateria();
  }
  actualizarAudio();
  server.handleClient();
}
