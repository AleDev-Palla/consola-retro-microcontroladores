#include <Adafruit_GFX.h>
#include <Adafruit_ST7796S.h>
#include <SPI.h>

// Definición de pines para la pantalla TFT
#define TFT_CS    5
#define TFT_DC    2
#define TFT_RST   4

// Instancia del controlador de pantalla ST7796S (320x480)
Adafruit_ST7796S tft = Adafruit_ST7796S(TFT_CS, TFT_DC, TFT_RST);

#ifdef ESP32
  #define RXD2 16
  #define TXD2 17
#endif

char ultimoBoton = ' ';

void actualizarPantalla(const char* nombreBoton, uint16_t color) {
  // Limpiar únicamente el cuadro interior de texto
  tft.fillRect(20, 115, 200, 50, ST77XX_BLACK);
  
  tft.setTextColor(color);
  tft.setTextSize(3);
  tft.setCursor(30, 125);
  tft.print(nombreBoton);
}

void dibujarInterfaz() {
  tft.fillScreen(ST77XX_BLACK);
  
  // Barra superior
  tft.fillRect(0, 0, 240, 35, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(25, 10);
  tft.print("CONSOLA PIC16F");

  // Cuadro contenedor
  tft.drawRoundRect(10, 55, 220, 130, 8, ST77XX_WHITE);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setTextSize(2);
  tft.setCursor(25, 75);
  tft.print("Boton activo:");

  actualizarPantalla("NINGUNO", ST77XX_WHITE);
}

void setup() {
  // Configuración de la comunicación serie según la plataforma
  #ifdef ESP32
    // En ESP32: mapeo de pines dinámico
    Serial2.begin(9600, SERIAL_8N1, RXD2, TXD2);
  #else
    // En Arduino Mega / Simulación Proteus:
    // RX2 es el Pin 19, TX2 es el Pin 18 (pines fijos por hardware)
    Serial2.begin(9600);
  #endif

  // Inicializar pantalla ST7796S SPI (UNIT 3.5 pulgadas)
  SPI.begin(18, -1, 23, TFT_CS);
  tft.init(320, 480);
  tft.setRotation(1); // Modo horizontal (Landscape)
  
  dibujarInterfaz();
}

void loop() {
  if (Serial2.available() > 0) {
    char c = Serial2.read();

    if (c != ultimoBoton) {
      ultimoBoton = c;
      
      switch (c) {
        case 'A':
          actualizarPantalla("BOTON A", ST77XX_GREEN);
          break;
        case 'B':
          actualizarPantalla("BOTON B", ST77XX_RED);
          break;
        case 'X':
          actualizarPantalla("BOTON X", ST77XX_BLUE);
          break;
        case 'Y':
          actualizarPantalla("BOTON Y", ST77XX_ORANGE);
          break;
        case 'M':
          actualizarPantalla("MENU", ST77XX_MAGENTA);
          break;
        case 'P':
          actualizarPantalla("PAUSA", ST77XX_CYAN);
          break;
        case 'C':
          actualizarPantalla("CLICK JOY", ST77XX_WHITE);
          break;
        case '0':
          actualizarPantalla("NINGUNO", ST77XX_WHITE);
          break;
      }
    }
  }
}