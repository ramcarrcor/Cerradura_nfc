/*
 * Archivo:     pines.h
 * Equipo:      Equipo 1 Julio Acosta Fierro, Jovany Othoniel Islas Barriga, Sergio Alexander Martinez Cordova
 * Descripcion: Pines de NUESTRA placa. Se llenan en la hora 1 con la
 *              informacion de placa.md. Un -1 significa "sin conectar".
 *              El profesor revisa este archivo antes de conectar nada.
 */
#ifndef PINES_H
#define PINES_H

#define PIN_LED_VERDE   -1   /* hora 2  */
#define PIN_LED_ROJO    -1   /* hora 2  */
#define PIN_BOTON       -1   /* hora 5: el boton BOOT de la placa */
#define PIN_SERVO       -1   /* hora 4  */

/* Lector RC522 (hora 14), bus SPI */
#define PIN_SPI_SCK     -1
#define PIN_SPI_MOSI    -1
#define PIN_SPI_MISO    -1
#define PIN_RC522_SS    -1   /* el pin SDA del modulo */
#define PIN_RC522_RST   -1

#endif /* PINES_H */
