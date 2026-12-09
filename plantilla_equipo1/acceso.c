/* Encabezado: indica de que trata este archivo y su proposito. */
/*
 * Archivo:     Acceso.c
 * Equipo:      Equipo 1 Julio Acosta Fierro, Jovany Othoniel Islas Barriga, Sergio Alexander Martinez Cordova
 * Descripcion: Pines de NUESTRA placa. Se llenan en la hora 1 con la
 *              informacion de placa.md. Un -1 significa "sin conectar".
 *              El profesor revisa este archivo antes de conectar nada.
/* Mision 2 en ESP-IDF: imprime un letrero, parpadea 3 veces el LED verde y deja el LED rojo encendido. */

#include <stdio.h>                  /* Permite usar printf() para mandar texto por el monitor serie (como Serial.print). */
#include "driver/gpio.h"            /* Incluye las funciones para configurar y controlar pines GPIO (como pinMode y digitalWrite). */
#include "freertos/FreeRTOS.h"      /* Incluye las definiciones base del sistema en tiempo real FreeRTOS que usa ESP-IDF. */
#include "freertos/task.h"          /* Incluye funciones de tareas y pausas como vTaskDelay() y pdMS_TO_TICKS(). */

#define PIN_LED_VERDE GPIO_NUM_22    /* Define el pin del LED verde como GPIO 2 (equivale a poner #define LED_VERDE 2 en Arduino). */
#define PIN_LED_ROJO  GPIO_NUM_4    /* Define el pin del LED rojo como GPIO 4 (ajusta este numero al pin real de tu placa). */

static void esperar_ms(int ms)      /* Crea una funcion auxiliar privada para pausar en milisegundos (similar a delay(ms) en Arduino). */
{
    if (ms > 0) {                   /* Verifica que la cantidad de milisegundos sea mayor que cero antes de pausar. */
        vTaskDelay(pdMS_TO_TICKS((uint32_t)ms)); /* Convierte ms a "ticks" de FreeRTOS y pausa la tarea sin bloquear el sistema. */
    }                               /* Cierra el bloque del condicional if. */
}                                   /* Cierra la funcion esperar_ms. */

void app_main(void)                 /* Funcion principal donde arranca ESP-IDF (equivale al inicio de tu programa, como setup()). */
{
    /* --- Configuracion inicial de pines (equivale a pinMode(pin, OUTPUT) en Arduino) --- */
    gpio_reset_pin(PIN_LED_VERDE);  /* Restablece el pin del LED verde a su estado por defecto para evitar configuraciones previas. */
    gpio_set_direction(PIN_LED_VERDE, GPIO_MODE_OUTPUT); /* Configura el pin del LED verde como salida digital (OUTPUT). */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde al inicio poniendo el pin en nivel bajo (0 / LOW). */

    gpio_reset_pin(PIN_LED_ROJO);   /* Restablece el pin del LED rojo a su estado por defecto. */
    gpio_set_direction(PIN_LED_ROJO, GPIO_MODE_OUTPUT); /* Configura el pin del LED rojo como salida digital (OUTPUT). */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo al inicio poniendo el pin en nivel bajo (0 / LOW). */

    /* --- Requisito 1: mostrar letrero al encender --- */
    printf("Cerradura NFC iniciada: sistema listo.\n"); /* Imprime el mensaje en el monitor serie; \n hace un salto de linea. */

    /* --- Parpadeo 1 del LED verde --- */
    gpio_set_level(PIN_LED_VERDE, 1); /* Enciende el LED verde (1 equivale a HIGH en digitalWrite). */
    esperar_ms(300);                /* Espera 300 ms (0.3 segundos) con el LED verde encendido. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde (0 equivale a LOW en digitalWrite). */
    esperar_ms(300);                /* Espera 300 ms con el LED verde apagado antes del siguiente parpadeo. */

    /* --- Parpadeo 2 del LED verde --- */
    gpio_set_level(PIN_LED_VERDE, 1); /* Enciende el LED verde por segunda vez. */
    esperar_ms(300);                /* Mantiene encendido el LED verde durante 300 ms. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    esperar_ms(300);                /* Espera 300 ms antes del tercer parpadeo. */

    /* --- Parpadeo 3 del LED verde --- */
    gpio_set_level(PIN_LED_VERDE, 1); /* Enciende el LED verde por tercera vez. */
    esperar_ms(300);                /* Mantiene encendido el LED verde durante 300 ms. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde tras completar los 3 parpadeos. */
    esperar_ms(300);                /* Espera 300 ms antes de encender el LED rojo final. */

    /* --- Estado final pedido en la mision --- */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Enciende el LED rojo (nivel alto / 1) y lo deja encendido al terminar. */
}                                   /* Al salir de app_main, la tarea principal termina pero el LED rojo queda en su estado. */
