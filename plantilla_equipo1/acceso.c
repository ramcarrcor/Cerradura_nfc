/* Archivo: main/main.c */
/*
 * Archivo:     acceso.c
 * Equipo:      Equipo 1 Julio Acosta Fierro, Jovany Othoniel Islas Barriga, Sergio Alexander Martinez Cordova
 * Descripcion: Pines de NUESTRA placa. Se llenan en la hora 1 con la
 *              informacion de placa.md. Un -1 significa "sin conectar".
 *              El profesor revisa este archivo antes de conectar nada.
 */
/* Descripcion: Mision 3 en ESP-IDF : datos en variables, letrero y parpadeo. */

#include <stdio.h>                  /* Habilita printf() para enviar texto por el monitor serie (como Serial.print en Arduino). */
#include "driver/gpio.h"            /* Habilita el control de pines GPIO en ESP-IDF (como pinMode y digitalWrite). */
#include "freertos/FreeRTOS.h"      /* Incluye las definiciones base del sistema operativo FreeRTOS. */
#include "freertos/task.h"          /* Incluye vTaskDelay() y pdMS_TO_TICKS() para hacer pausas en milisegundos. */

#define PIN_LED_VERDE GPIO_NUM_26   /* Define el pin del LED verde como GPIO 25 (cambia el numero si usas otro pin). */
#define PIN_LED_ROJO  GPIO_NUM_27   /* Define el pin del LED rojo como GPIO 32 (cambia el numero si usas otro pin). */

static void esperar_ms(int ms)      /* Funcion auxiliar para pausar ms milisegundos (similar a delay(ms) en Arduino). */
{
    if (ms > 0) {                   /* Comprueba que el tiempo sea positivo antes de esperar. */
        vTaskDelay(pdMS_TO_TICKS((uint32_t)ms)); /* Convierte milisegundos a ticks de FreeRTOS y pausa la tarea. */
    }                               /* Fin del condicional if. */
}                                   /* Fin de esperar_ms. */

void app_main(void)                 /* Punto de entrada principal de un programa en ESP-IDF. */
{
    /* --- 1. Declaracion de variables al inicio del bloque (regla C89) --- */
    int version = 1;                /* Numero de version del programa de la cerradura. */
    int ms_encendido = 500;         /* Milisegundos que el LED permanece encendido en cada ciclo. */
    int ms_apagado = 500;           /* Milisegundos que el LED permanece apagado en cada ciclo. */
    char estado = 'C';              /* Estado inicial de la cerradura: 'C' = Cerrada, 'A' = Abierta. */
    float seg_apertura = 3.5f;      /* Segundos que la puerta permanece abierta (tipo flotante). */

    /* --- 2. Configuracion de pines y letrero inicial --- */
    gpio_reset_pin(PIN_LED_VERDE);  /* Reinicia la configuracion previa del pin del LED verde. */
    gpio_set_direction(PIN_LED_VERDE, GPIO_MODE_OUTPUT); /* Configura el pin del LED verde como salida digital. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Asegura que el LED verde inicie apagado (0 = LOW). */

    gpio_reset_pin(PIN_LED_ROJO);   /* Reinicia la configuracion previa del pin del LED rojo. */
    gpio_set_direction(PIN_LED_ROJO, GPIO_MODE_OUTPUT); /* Configura el pin del LED rojo como salida digital. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Asegura que el LED rojo inicie apagado (0 = LOW). */

    printf("=== CERRADURA NFC ===\n"); /* Imprime el encabezado del letrero en el monitor serie. */
    printf("Version: %d\n", version); /* Imprime la version entera usando %d. */
    printf("Estado: %c\n", estado); /* Imprime el caracter de estado ('C' o 'A') usando %c. */
    printf("Tiempo de apertura: %.1f s\n", seg_apertura); /* Imprime el float con 1 decimal usando %.1f. */
    printf("Ritmo: %d ms ON / %d ms OFF\n", ms_encendido, ms_apagado); /* Muestra los tiempos de parpadeo configurados. */
    printf("Tamano de int en ESP32: %d bytes\n", (int)sizeof(int)); /* Imprime cuantos bytes ocupa un int en la placa. */

    /* --- 3. Parpadeo usando las variables de tiempo --- */
    while (1) {                     /* Bucle infinito (equivalente a loop() en Arduino). */
        gpio_set_level(PIN_LED_VERDE, 1); /* Enciende el LED verde (1 = HIGH). */
        esperar_ms(ms_encendido);   /* Espera los milisegundos guardados en ms_encendido. */
        gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde (0 = LOW). */
        esperar_ms(ms_apagado);     /* Espera los milisegundos guardados en ms_apagado. */
    }                               /* Fin del bucle while. */
}                                   /* Fin de app_main. */
