#include <Adafruit_GFX.h>
#include <Adafruit_ST7796S.h>
#include <esp_system.h>

// SPI por software: mantiene el cableado y evita depender del bus SPI.
Adafruit_ST7796S tft(5, 2, 23, 18, 4);
const uint16_t colores[] = {ST77XX_RED, ST77XX_GREEN, ST77XX_BLUE, ST77XX_BLACK};
const char* nombres[] = {"ROJO", "VERDE", "AZUL", "NEGRO"};
uint32_t paso = 0;
void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("\nDIAGNOSTICO TFT: ESP32 ARRANCO");
  Serial.printf("Reset=%d; heap=%u\n", (int)esp_reset_reason(), ESP.getFreeHeap());
  Serial.println("Pines GPIO: SCL=18 SDA=23 CS=5 DC=2 RST=4");
  Serial.println("SPI SOFTWARE. Iniciando ST7796S 320x480...");
  Serial.flush();
  tft.init(320, 480);
  tft.setRotation(1);
  Serial.println("Init termino: esto NO confirma respuesta de la TFT.");
}
void loop() {
  uint8_t i = paso % 4;
  Serial.printf("Paso %lu: enviando %s; tiempo=%lu ms\n", (unsigned long)paso, nombres[i], millis());
  Serial.flush();
  tft.fillScreen(colores[i]);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(3);
  tft.setCursor(20, 30);
  tft.print("PRUEBA TFT "); tft.print(nombres[i]);
  Serial.println("Envio termino; esperando siguiente color.");
  paso++;
  delay(2500);
}