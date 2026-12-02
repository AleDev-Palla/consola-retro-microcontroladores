#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>

// ESP32 DevKit V1 (TEP Proteus). SPI: SCK18, MOSI23, CS5, DC2, RST4.
// UART2: RX16/TX17. PIC: AN0=VRx (arriba/abajo), AN1=VRy (izquierda/derecha).
Adafruit_ST7789 tft(5, 2, 4);
const uint16_t GRIS = 0x4208;
const int CX = 73, CY = 147, RADIO = 45;
uint8_t ventana[7] = {};
uint16_t ejeX = 512, ejeY = 512;
uint8_t botones = 0, botonesDibujados = 255;
int8_t vertical = 0, horizontal = 0, dirDibujada = -1;
int puntoX = CX, puntoY = CY;
uint16_t xDibujado = 65535, yDibujado = 65535;
bool hayDatos = false;
unsigned long ultimoPaquete = 0, ultimoDibujo = 0, ultimoLog = 0;

int8_t clasificarEje(uint16_t valor, int8_t anterior) {
  // Histeresis: el ruido del centro no cambia la direccion.
  if (valor < 360) return -1;
  if (valor > 664) return 1;
  if (valor > 432 && valor < 592) return 0;
  return anterior;
}
const char* direccion() {
  if (vertical > 0) {
    if (horizontal > 0) return "ARRIBA-DERECHA";
    if (horizontal < 0) return "ARRIBA-IZQUIERDA";
    return "ARRIBA";
  }
  if (vertical < 0) {
    if (horizontal > 0) return "ABAJO-DERECHA";
    if (horizontal < 0) return "ABAJO-IZQUIERDA";
    return "ABAJO";
  }
  if (horizontal > 0) return "DERECHA";
  if (horizontal < 0) return "IZQUIERDA";
  return "CENTRO";
}
void dibujarBotones() {
  const char* nombre = "NINGUNO";
  uint16_t color = ST77XX_WHITE;
  if (botones & 1) { nombre = "BOTON Y"; color = ST77XX_ORANGE; }
  if (botones & 2) { nombre = "BOTON X"; color = ST77XX_BLUE; }
  if (botones & 4) { nombre = "BOTON A"; color = ST77XX_GREEN; }
  if (botones & 8) { nombre = "BOTON B"; color = ST77XX_RED; }
  if (botones & 16) { nombre = "MENU"; color = ST77XX_MAGENTA; }
  if (botones & 32) { nombre = "PAUSA"; color = ST77XX_CYAN; }
  if (botones & 64) { nombre = "CLICK JOY"; color = ST77XX_WHITE; }
  tft.fillRect(12, 52, 216, 19, ST77XX_BLACK);
  tft.setTextSize(2); tft.setTextColor(color);
  tft.setCursor(16, 53); tft.print(nombre);
  botonesDibujados = botones;
}
void guias() {
  tft.drawCircle(CX, CY, RADIO, GRIS);
  tft.drawFastHLine(CX - RADIO, CY, RADIO * 2 + 1, GRIS);
  tft.drawFastVLine(CX, CY - RADIO, RADIO * 2 + 1, GRIS);
}
void interfaz() {
  tft.fillScreen(ST77XX_BLACK);
  tft.fillRect(0, 0, 240, 29, ST77XX_BLUE);
  tft.setTextSize(2); tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(24, 7); tft.print(F("CONSOLA PIC16F"));
  tft.drawRoundRect(8, 36, 224, 41, 5, GRIS);
  tft.setTextSize(1); tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(16, 40); tft.print(F("BOTON ACTIVO"));
  dibujarBotones();
  tft.setTextSize(1); tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(15, 86); tft.print(F("JOYSTICK EN VIVO"));
  tft.drawRoundRect(8, 98, 130, 103, 5, GRIS);
  guias(); tft.fillCircle(CX, CY, 3, ST77XX_CYAN);
  tft.setCursor(148, 105); tft.print(F("ADC 10 bits"));
  tft.setCursor(148, 164); tft.print(F("X: arriba"));
  tft.setCursor(148, 177); tft.print(F("Y: derecha"));
  tft.setCursor(20, 222); tft.print(F("Esperando PIC..."));
}
void recibir() {
  // Ventana deslizante: se resincroniza incluso si AA aparece en los datos.
  while (Serial2.available()) {
    for (uint8_t i = 0; i < 6; ++i) ventana[i] = ventana[i + 1];
    ventana[6] = (uint8_t)Serial2.read();
    if (ventana[0] != 0xAA || ventana[2] > 3 || ventana[4] > 3 || ventana[5] > 127) continue;
    uint8_t suma = 0;
    for (uint8_t i = 0; i < 6; ++i) suma ^= ventana[i];
    if (suma != ventana[6]) continue;
    ejeX = ventana[1] | ((uint16_t)ventana[2] << 8);
    ejeY = ventana[3] | ((uint16_t)ventana[4] << 8);
    botones = ventana[5];
    vertical = clasificarEje(ejeX, vertical);
    horizontal = clasificarEje(ejeY, horizontal);
    ultimoPaquete = millis(); hayDatos = true;
  }
}
void actualizar() {
  if (botones != botonesDibujados) dibujarBotones();
  int px = CX + ((long)ejeY - 512) * RADIO / 512;
  int py = CY - ((long)ejeX - 512) * RADIO / 512;
  if (px != puntoX || py != puntoY) {
    tft.fillCircle(puntoX, puntoY, 4, ST77XX_BLACK);
    guias(); tft.fillCircle(px, py, 3, ST77XX_CYAN);
    puntoX = px; puntoY = py;
  }
  if (ejeX != xDibujado || ejeY != yDibujado) {
    tft.fillRect(148, 120, 85, 31, ST77XX_BLACK);
    tft.setTextSize(1); tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(148, 121); tft.print(F("X: ")); tft.print(ejeX);
    tft.setCursor(148, 138); tft.print(F("Y: ")); tft.print(ejeY);
    xDibujado = ejeX; yDibujado = ejeY;
  }
  int8_t dir = (vertical + 1) * 3 + horizontal + 1;
  if (dir != dirDibujada) {
    tft.fillRect(4, 212, 232, 26, ST77XX_BLACK);
    tft.setTextSize(2); tft.setTextColor(ST77XX_CYAN);
    const char* texto = direccion();
    tft.setCursor((240 - strlen(texto) * 12) / 2, 219); tft.print(texto);
    dirDibujada = dir;
  }
  if (millis() - ultimoLog >= 1000) {
    Serial.print(F("PIC X=")); Serial.print(ejeX);
    Serial.print(F(" Y=")); Serial.print(ejeY);
    Serial.print(F(" botones=")); Serial.print(botones);
    Serial.print(F(" -> ")); Serial.println(direccion());
    ultimoLog = millis();
  }
}
void setup() {
  Serial.begin(115200);
#ifdef ESP32
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
#else
  Serial2.begin(9600); // Core TEP: RX2=GPIO16, TX2=GPIO17.
#endif
  tft.init(240, 240); tft.setRotation(0); tft.setTextWrap(false);
  interfaz();
  Serial.println(F("ConsolaRetro: ejes AN0/AN1 + botones, UART2 9600"));
}
void loop() {
  recibir();
  if (hayDatos && millis() - ultimoDibujo >= 100) {
    actualizar(); ultimoDibujo = millis();
  }
  if (hayDatos && millis() - ultimoPaquete > 1500) {
    hayDatos = false; dirDibujada = -1;
    tft.fillRect(4, 212, 232, 26, ST77XX_BLACK);
    tft.setTextSize(1); tft.setTextColor(ST77XX_RED);
    tft.setCursor(20, 222); tft.print(F("Sin datos del PIC"));
  }
}
