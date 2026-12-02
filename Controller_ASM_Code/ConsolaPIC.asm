; PIC16F887, 4 MHz. VRx -> RA0/AN0, VRy -> RA1/AN1.
; RB0..RB6: Y, X, A, B, MENU, PAUSA, SW joystick (activos en bajo).
; RC6/TX -> ESP32 GPIO16/RX2, 9600 baud, 8N1.
; Trama: AA Xlo Xhi Ylo Yhi botones XOR(de los seis bytes previos).
PROCESSOR 16F887
#include <xc.inc>
CONFIG FOSC = INTRC_NOCLKOUT, WDTE = OFF, PWRTE = ON, MCLRE = ON
CONFIG CP = OFF, CPD = OFF, BOREN = ON, IESO = OFF, FCMEN = OFF, LVP = OFF
CONFIG BOR4V = BOR40V, WRT = OFF

PSECT udata_shr
MUESTRA: DS 1
ESTABLE: DS 1
BOTONES: DS 1
XLO: DS 1
XHI: DS 1
YLO: DS 1
YHI: DS 1
SUMA: DS 1
BYTE_TX: DS 1
RET1: DS 1
RET2: DS 1
TACQ: DS 1

PSECT resetVec,class=CODE,delta=2
resetVec:
    PAGESEL INICIO
    goto INICIO
PSECT code,delta=2
INICIO:
    BANKSEL OSCCON
    movlw 0x60
    movwf BANKMASK(OSCCON)
    BANKSEL ANSEL
    movlw 0x03
    movwf BANKMASK(ANSEL)
    clrf BANKMASK(ANSELH)
    BANKSEL CM1CON0
    clrf BANKMASK(CM1CON0)
    clrf BANKMASK(CM2CON0)
    BANKSEL TRISA
    movlw 0x03
    movwf BANKMASK(TRISA)
    movlw 0x7F
    movwf BANKMASK(TRISB)
    bcf BANKMASK(TRISC), 6
    bsf BANKMASK(TRISC), 7
    clrf BANKMASK(TRISD)
    BANKSEL OPTION_REG
    bcf BANKMASK(OPTION_REG), 7
    BANKSEL WPUB
    movlw 0x7F
    movwf BANKMASK(WPUB)
    BANKSEL ADCON1
    movlw 0x80                 ; Resultado a la derecha, Vref = VDD/VSS.
    movwf BANKMASK(ADCON1)
    BANKSEL ADCON0
    movlw 0x81                 ; AN0, Fosc/32, ADON.
    movwf BANKMASK(ADCON0)
    BANKSEL SPBRG
    movlw 25
    movwf BANKMASK(SPBRG)
    clrf BANKMASK(SPBRGH)
    BANKSEL BAUDCTL
    clrf BANKMASK(BAUDCTL)
    BANKSEL TXSTA
    movlw 0x24
    movwf BANKMASK(TXSTA)
    BANKSEL RCSTA
    movlw 0x80
    movwf BANKMASK(RCSTA)
    BANKSEL PORTD
    clrf BANKMASK(PORTD)
    movlw 0x7F
    movwf ESTABLE
BUCLE:
    call RETARDO_20MS
    BANKSEL PORTB
    movf BANKMASK(PORTB), w
    andlw 0x7F
    movwf MUESTRA
    call RETARDO_20MS
    BANKSEL PORTB
    movf BANKMASK(PORTB), w
    andlw 0x7F
    xorwf MUESTRA, w
    btfss STATUS, 2
    goto LEER_EJES
    movf MUESTRA, w
    movwf ESTABLE
LEER_EJES:
    comf ESTABLE, w
    andlw 0x7F
    movwf BOTONES
    BANKSEL PORTD
    movwf BANKMASK(PORTD)
    BANKSEL ADCON0
    movlw 0x81
    movwf BANKMASK(ADCON0)
    call CONVERTIR
    BANKSEL ADRESL
    movf BANKMASK(ADRESL), w
    movwf XLO
    BANKSEL ADRESH
    movf BANKMASK(ADRESH), w
    movwf XHI
    BANKSEL ADCON0
    movlw 0x85                 ; AN1 = RA1 / VRy.
    movwf BANKMASK(ADCON0)
    call CONVERTIR
    BANKSEL ADRESL
    movf BANKMASK(ADRESL), w
    movwf YLO
    BANKSEL ADRESH
    movf BANKMASK(ADRESH), w
    movwf YHI
    clrf SUMA
    movlw 0xAA
    call TX_CON_XOR
    movf XLO, w
    call TX_CON_XOR
    movf XHI, w
    call TX_CON_XOR
    movf YLO, w
    call TX_CON_XOR
    movf YHI, w
    call TX_CON_XOR
    movf BOTONES, w
    call TX_CON_XOR
    movf SUMA, w
    call TX_BYTE
    goto BUCLE
CONVERTIR:
    movlw 8
    movwf TACQ
ADQUIRIR:
    decfsz TACQ, f             ; >= 20 us tras cambiar canal.
    goto ADQUIRIR
    BANKSEL ADCON0
    bsf BANKMASK(ADCON0), 1
ESPERAR_ADC:
    btfsc BANKMASK(ADCON0), 1
    goto ESPERAR_ADC
    return
TX_CON_XOR:
    xorwf SUMA, f
TX_BYTE:
    movwf BYTE_TX
    BANKSEL PIR1
ESPERAR_TX:
    btfss BANKMASK(PIR1), 4
    goto ESPERAR_TX
    BANKSEL TXREG
    movf BYTE_TX, w
    movwf BANKMASK(TXREG)
    return
RETARDO_20MS:
    movlw 26
    movwf RET1
RET_EXT:
    movlw 255
    movwf RET2
RET_INT:
    decfsz RET2, f
    goto RET_INT
    decfsz RET1, f
    goto RET_EXT
    return
END resetVec
