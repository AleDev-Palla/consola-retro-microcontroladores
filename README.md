# Consola retro con PIC16F887 y ESP32

Proyecto de Microcontroladores, grupo 1809. Este repositorio reúne los archivos encontrados del controlador, las pruebas en Proteus y el programa posterior de juegos. Los documentos describen lo que está comprobado y lo que falta integrar.

## Carpetas

- `Controller_ASM_Code/`: código del PIC16F887 en ensamblador.
- `Main_C_Code/Simulacion_Control/`: programa C++/Arduino usado en la prueba de controles de Proteus con ST7789.
- `Main_C_Code/Juegos_Web/`: versión posterior con Tetris, Snake y Asteroids y pantalla virtual en un navegador.
- `Main_C_Code/Pruebas_TFT/`: bocetos de diagnóstico y configuraciones de la pantalla que se probaron antes de pasar a Wi-Fi.
- `Simulacion/`: proyecto de Proteus y sus dos archivos HEX de la prueba de controles.
- `Evidencias/`: capturas de la prueba y del esquema.
- `Documentacion/`: los cinco documentos del proyecto.

## Cómo leer las versiones

La simulación verifica una interfaz de diagnóstico de controles; no muestra una partida completa. El programa de juegos dibuja mediante una página web y no está integrado con esa pantalla TFT simulada. El modelo TEP de ESP32 utilizado por Proteus se apoya en un núcleo AVR simulado, por lo que su HEX no sirve para cargar un ESP32 físico.

El PIC transmite por UART una trama de siete bytes sin esperar una solicitud. Por ello todavía no existe el intercambio maestro-esclavo solicitado. El archivo de juegos contiene tres opciones; para la entrega hace falta escoger una sola de las autorizadas. No se comprobó en esta revisión el funcionamiento autónomo del prototipo físico.

## Comunicación actual

`AA Xlo Xhi Ylo Yhi botones XOR` a 9600 baudios, 8N1. `X` y `Y` son valores de 10 bits; los botones corresponden a Y, X, A, B, menú, pausa y clic del joystick. El byte final es el XOR de los seis primeros.

## Abrir y compilar

1. Abrir `Simulacion/ConsolaRetro_corregida.pdsprj` en Proteus con los modelos TEP de joystick, ESP32 y TFT instalados. Si el proyecto conserva rutas de otra computadora, seleccionar los HEX que están en `Simulacion/` en las propiedades de los microcontroladores. Los componentes externos de TEP no se redistribuyen aquí.
2. Compilar `Controller_ASM_Code/ConsolaPIC.asm` para PIC16F887 con `pic-as` y el paquete de dispositivo correspondiente. En la revisión se ensambló con XC8 PIC Assembler 3.10.
3. Para la prueba simulada, abrir `sketch_nov4a.ino` en Arduino IDE con la placa TEP correspondiente y las bibliotecas Adafruit GFX y Adafruit ST7735/ST7789. El HEX simulado se genera para el modelo TEP, no para la placa física.
4. Para la versión de juegos, abrir `LecturaSDA0.ino`, seleccionar la placa ESP32 Dev Module y sus bibliotecas WiFi, WebServer y Wire. Sustituir localmente `CAMBIAR_CLAVE_WIFI` por una clave propia antes de usar el punto de acceso. La clave encontrada en el archivo original fue sustituida en esta copia para no guardarla en el repositorio.

## Montaje de la entrega

La carcasa se armó con cartón reciclado y pulsadores recuperados. El circuito se montó en una PCB perforada. El cargador UNIT tomó energía de una pila 18650 y su salida de 5 V alimentó el PIC y la placa ESP32 por dos ramales. El ESP32 leyó el monitor de batería por I²C (GPIO21/22, MAX17048 en 0x36) para mostrar el porcentaje y el voltaje en el navegador.

La TFT física dejó de funcionar después de varias pruebas y la salida del juego pasó a Wi-Fi. En la entrega hubo reinicios por conexiones que se tocaban cerca de la bocina. La revisión posterior encontró también el cableado invertido de la bocina. Los informes de Arquitectura, Integración y Reporte documentan estos puntos.

Para reproducir el montaje, comprobar tierra común y niveles de la línea PIC TX a ESP32 RX. Una señal de 5 V requiere adaptación para el GPIO del ESP32.

## Historial

Los cambios de Git se hicieron al organizar las copias y la documentación en esta revisión. Los commits no pretenden reconstruir la fecha ni la autoría de cada cambio anterior. Los originales se conservan fuera de esta carpeta.
