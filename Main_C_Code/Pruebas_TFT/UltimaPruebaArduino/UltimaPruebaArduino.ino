#include <TFT_eSPI.h>
#include <esp_system.h>

#ifndef ST7796_DRIVER
#error "Seleccionar ST7796_DRIVER en User_Setup.h de TFT_eSPI"
#endif
static_assert(TFT_SCLK == 25 && TFT_MOSI == 26 && TFT_CS == 27 && TFT_DC == 32 && TFT_RST == 33, "La configuracion TFT_eSPI no coincide con el cableado");

TFT_eSPI tft;
uint32_t ultimoMensaje = 0;

void mostrarConfiguracion() {
  setup_t config;
  tft.getSetup(config);
  Serial.printf("TFT_eSPI %s; driver=0x%04X; panel=%ux%u\n", config.version.c_str(), config.tft_driver, config.tft_width, config.tft_height);
  Serial.printf("Pines reales: SCL=%d SDA=%d CS=%d DC=%d RST=%d\n", config.pin_tft_clk, config.pin_tft_mosi, config.pin_tft_cs, config.pin_tft_dc, config.pin_tft_rst);
  Serial.printf("SPI=%lu Hz; reset ESP32=%d\n", (unsigned long)SPI_FREQUENCY, (int)esp_reset_reason());
}

void probarColores() {
  const uint16_t colores[] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_BLACK, TFT_WHITE};
  const char* nombres[] = {"ROJO", "VERDE", "AZUL", "NEGRO", "BLANCO"};
  for (int i=0; i<5; ++i) {
    Serial.printf("PASO %d: enviar %s\n", i+1, nombres[i]);
    tft.fillScreen(colores[i]);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString(nombres[i], 20, 20, 4);
    Serial.println("Rutina de envio terminada; no confirma recepcion de la TFT.");
    delay(1500);
  }
  for (int i=0; i<5; ++i) {
    int x=i*tft.width()/5;
    int fin=(i+1)*tft.width()/5;
    tft.fillRect(x, 0, fin-x, tft.height(), colores[i]);
  }
  tft.fillRect(10, 10, 310, 85, TFT_BLACK);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.drawString("PRUEBA FINAL", 20, 20, 4);
  tft.drawString("ST7796S / TFT_eSPI", 20, 55, 2);
  Serial.println("FIN DE PRUEBA: quedan barras fijas. Falta comprobar imagen fisica.");
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("\n=== DIAGNOSTICO FINAL DESDE ARDUINO IDE ===");
  mostrarConfiguracion();
  Serial.println("Inicializando TFT...");
  tft.init();
  tft.setRotation(1);
  Serial.println("Inicializacion terminada.");
  probarColores();
}

void loop() {
  if (millis()-ultimoMensaje >= 5000) {
    Serial.printf("ESP32 sigue activo: %lu ms\n", millis());
    ultimoMensaje=millis();
  }
  if (Serial.available()) {
    char c=Serial.read();
    if (c=='r') probarColores();
    if (c=='s') mostrarConfiguracion();
  }
}
