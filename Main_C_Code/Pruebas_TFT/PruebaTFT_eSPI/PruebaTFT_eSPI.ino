#include <TFT_eSPI.h>
TFT_eSPI tft;
uint32_t ultimoLog=0;
void dibujarBarras() {
  const uint16_t colores[]={TFT_RED,TFT_GREEN,TFT_BLUE,TFT_WHITE,TFT_BLACK};
  for(int i=0;i<5;i++){
    int x=i*tft.width()/5;
    int fin=(i+1)*tft.width()/5;
    tft.fillRect(x,0,fin-x,tft.height(),colores[i]);
  }
  tft.fillRect(10,10,300,65,TFT_BLACK);
  tft.setTextColor(TFT_YELLOW,TFT_BLACK);
  tft.drawString("PRUEBA TFT_eSPI",20,18,4);
  tft.drawString("ST7796S 320x480",20,50,2);
  Serial.println("Barras y texto enviados mediante TFT_eSPI; falta confirmacion visual.");
}
void setup() {
  Serial.begin(115200);
  delay(1800);
  Serial.println("\nPRUEBA TFT_eSPI ST7796S");
  Serial.printf("Setup: SCL=%d MOSI=%d CS=%d DC=%d RST=%d SPI=%d Hz\n",TFT_SCLK,TFT_MOSI,TFT_CS,TFT_DC,TFT_RST,SPI_FREQUENCY);
  Serial.println("Inicializando biblioteca TFT_eSPI...");
  tft.init();
  tft.setRotation(1);
  dibujarBarras();
}
void loop() {
  if(millis()-ultimoLog>5000){Serial.printf("TFT_eSPI activo: %lu ms\n",millis());ultimoLog=millis();}
  if(Serial.available()){
    char c=Serial.read();
    if(c=='r')dibujarBarras();
    if(c=='n'){tft.fillScreen(TFT_BLACK);Serial.println("Negro enviado");}
    if(c=='i'){tft.invertDisplay(true);Serial.println("Inversion activada");}
  }
}