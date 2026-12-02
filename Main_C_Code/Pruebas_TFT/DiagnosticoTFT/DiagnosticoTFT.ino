#include <SPI.h>
// ST7796S: inicializacion de referencia TFT_eSPI (Bodmer).
// Ver licencia TFT_eSPI en esta carpeta. Resto: diagnostico del cableado.
constexpr int CLK=25, MOSI_PIN=26, MISO_PIN=34, CS=27, DC=32, RST=33;
SPISettings settings(1000000, MSBFIRST, SPI_MODE0);
bool modoPines=false;
void cmd(uint8_t c, std::initializer_list<uint8_t> data={}) {
  SPI.beginTransaction(settings); digitalWrite(CS,LOW); digitalWrite(DC,LOW);
  SPI.transfer(c); digitalWrite(DC,HIGH);
  for(uint8_t d:data) SPI.transfer(d);
  digitalWrite(CS,HIGH); SPI.endTransaction();
}
void inicializar() {
  pinMode(CS,OUTPUT); pinMode(DC,OUTPUT); pinMode(RST,OUTPUT);
  digitalWrite(CS,HIGH); digitalWrite(DC,HIGH); digitalWrite(RST,HIGH);
  SPI.begin(CLK,MISO_PIN,MOSI_PIN,CS);
  digitalWrite(RST,LOW); delay(100); digitalWrite(RST,HIGH); delay(150);
  cmd(0x01); delay(120); cmd(0x11); delay(120);
  cmd(0xF0,{0xC3}); cmd(0xF0,{0x96}); cmd(0x36,{0x48}); cmd(0x3A,{0x55});
  cmd(0xB4,{0x01}); cmd(0xB6,{0x80,0x02,0x3B});
  cmd(0xE8,{0x40,0x8A,0x00,0x00,0x29,0x19,0xA5,0x33});
  cmd(0xC1,{0x06}); cmd(0xC2,{0xA7}); cmd(0xC5,{0x18}); delay(120);
  cmd(0xE0,{0xF0,0x09,0x0B,0x06,0x04,0x15,0x2F,0x54,0x42,0x3C,0x17,0x14,0x18,0x1B});
  cmd(0xE1,{0xE0,0x09,0x0B,0x06,0x04,0x03,0x2B,0x43,0x42,0x3B,0x16,0x14,0x17,0x1B});
  delay(120); cmd(0xF0,{0x3C}); cmd(0xF0,{0x69}); delay(120);
  cmd(0x20); cmd(0x13); cmd(0x29); delay(100);
  modoPines=false;
  Serial.println("INIT ST7796S terminado, SPI modo 0, 1 MHz. No confirma respuesta de TFT.");
}
void dibujar(bool barras,uint16_t color=0) {
  cmd(0x2A,{0,0,1,0x3F}); cmd(0x2B,{0,0,1,0xDF});
  SPI.beginTransaction(settings); digitalWrite(CS,LOW); digitalWrite(DC,LOW);
  SPI.transfer(0x2C); digitalWrite(DC,HIGH);
  const uint16_t colores[]={0xF800,0x07E0,0x001F,0xFFFF,0};
  for(int y=0;y<480;y++) {
    uint16_t c=barras?colores[y/96]:color;
    for(int x=0;x<320;x++){SPI.transfer(c>>8);SPI.transfer(c&255);}
    if((y&15)==0) yield();
  }
  digitalWrite(CS,HIGH); SPI.endTransaction();
  Serial.println("Imagen fija enviada. No se vuelve a escribir hasta recibir un comando.");
}
void lectura(uint8_t reg) {
  SPI.beginTransaction(SPISettings(100000,MSBFIRST,SPI_MODE0));
  digitalWrite(CS,LOW);digitalWrite(DC,LOW);SPI.transfer(reg);digitalWrite(DC,HIGH);
  Serial.printf("Registro 0x%02X (requiere SDO de TFT conectado a GPIO34):",reg);
  for(int i=0;i<5;i++) Serial.printf(" %02X",SPI.transfer(0));
  digitalWrite(CS,HIGH);SPI.endTransaction();Serial.println();
  Serial.println("00 o FF sin cable SDO no permiten diagnosticar el controlador.");
}
void probarPin(String linea) {
  int sep=linea.lastIndexOf(' '); String nombre=linea.substring(4,sep); nombre.toLowerCase();
  int pin=-1;
  if(nombre=="scl"||nombre=="sck")pin=CLK;
  if(nombre=="sda"||nombre=="mosi")pin=MOSI_PIN;
  if(nombre=="cs")pin=CS;if(nombre=="dc")pin=DC;if(nombre=="rst")pin=RST;
  String nivel=linea.substring(sep+1);
  if(pin<0||(nivel!="0"&&nivel!="1")){Serial.println("Uso: pin scl|sda|cs|dc|rst 0|1");return;}
  SPI.end();
  for(int p:{CLK,MOSI_PIN,CS,DC,RST}){pinMode(p,OUTPUT);digitalWrite(p,LOW);}
  digitalWrite(CS,HIGH);digitalWrite(pin,nivel=="1"?HIGH:LOW);modoPines=true;
  Serial.printf("PRUEBA ESTATICA: %s GPIO%d = %s; medir respecto a GND en el pad de la TFT.\n",nombre.c_str(),pin,nivel.c_str());
  Serial.println("Pantalla en reset durante prueba de senales; init restaura la imagen.");
}
void procesar(String linea) {
  linea.trim();linea.toLowerCase();if(!linea.length())return;
  if(linea.startsWith("pin ")){probarPin(linea);return;}
  if(linea=="init"){inicializar();dibujar(true);return;}
  if(modoPines){Serial.println("Usar init para salir de la prueba de pines.");return;}
  if(linea=="barras")dibujar(true);
  else if(linea=="rojo")dibujar(false,0xF800);
  else if(linea=="verde")dibujar(false,0x07E0);
  else if(linea=="azul")dibujar(false,0x001F);
  else if(linea=="negro")dibujar(false,0);
  else if(linea=="inversion"){cmd(0x21);Serial.println("Inversion activada");}
  else if(linea=="id"){lectura(0x04);lectura(0xD3);lectura(0x09);}
  else Serial.println("Comandos: init barras rojo verde azul negro inversion id; pin scl|sda|cs|dc|rst 0|1");
}
uint32_t ultimoLatido = 0;
void setup() {
  Serial.begin(115200);
  Serial.setTimeout(100);
  delay(1800);
  Serial.println("\nTFT DIAGNOSTICO V3 - GPIO25/26/27/32/33");
  inicializar();
  dibujar(true);
}
void loop() {
  if (Serial.available()) procesar(Serial.readStringUntil('\n'));
  if (millis() - ultimoLatido > 5000) {
    Serial.printf("ESP32 activo: %lu ms; modo=%s\n",millis(),modoPines?"pines":"imagen fija");
    ultimoLatido=millis();
  }
}