/*
 * Archivo:     hardware.h
 * Version:     1.3 (2026-12-08)
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Lista de las funciones de hardware que puede usar acceso.c.
 *              Hay una version para PC (hardware_pc.c), otra para ESP32
 *              con ESP-IDF (hardware_esp32.c) y otra con Arduino (hora 20).
 *              Los alumnos NO modifican este archivo.
 */
#ifndef HARDWARE_H
#define HARDWARE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Prepara pines, servo y lector. Se llama una vez al inicio de main. */
void iniciarHardware(void);

/* LEDs: encendido = 1 prende, encendido = 0 apaga. */
void ledVerde(int encendido);
void ledRojo(int encendido);

/* Pausa el programa los milisegundos indicados. */
void esperar(int ms);

/* Milisegundos transcurridos desde que arranco el programa. */
long tiempoMs(void);

/* Boton: devuelve 1 si esta presionado, 0 si no.
   En la PC, la tecla 'b' simula una presion. */
int leerBoton(void);

/* Servo: manda un pulso de 'microsegundos' (500 a 2500) cada 20 ms.
   La conversion de angulo a pulso la escriben ustedes (hora 4). */
void servoPulso(int microsegundos);

/* Lector NFC: si hay una tarjeta nueva, copia su UID en hexadecimal
   (ej. "A1B2C3D4") en uid[] y devuelve 1; si no, devuelve 0.
   uid[] debe tener al menos 15 casillas. En la PC, la tecla 't'
   simula acercar una tarjeta. */
int leerTarjeta(char uid[]);

/* En el ESP32 el programa no arranca en main sino en app_main.
   Esta linea renombra el main de acceso.c para que la capa de
   hardware lo llame. Se explica en la hora 19. */
#ifdef ESP_PLATFORM
#define main programa_principal
int programa_principal(void);
#endif

#ifdef __cplusplus
}
#endif

#endif /* HARDWARE_H */
