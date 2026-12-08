/*
- Archivo:     acceso.c
- Equipo:      (Kevin Martin De la Rosa Dominguez
                Fernada Castillo Lopez
                Enrique Candia Herrera)
- Fecha:       (2026-12-08)
- Descripcion: Cerradura inteligente NFC. Este es el UNICO archivo que
-              escribe el equipo; se prueba en Dev-C++ y se carga en
-              el ESP32 sin cambiar una coma.
 */
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

#define LED_VERDE_GPIO GPIO_NUM_25
#define LED_ROJO_GPIO  GPIO_NUM_26

static void configurar_leds(void)
{
    gpio_reset_pin(LED_VERDE_GPIO);
    gpio_set_direction(LED_VERDE_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_VERDE_GPIO, 0);

    gpio_reset_pin(LED_ROJO_GPIO);
    gpio_set_direction(LED_ROJO_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_ROJO_GPIO, 0);
}

void app_main(void)
{
    int version;
    int ms_encendido;
    int ms_apagado;
    char estado;
    float seg_apertura;
    char inicial_equipo;

    version = 3;
    ms_encendido = 500;
    ms_apagado = 500;
    estado = 'C';
    seg_apertura = 3.5f;
    inicial_equipo = 'E';

    configurar_leds();

    printf("=== CERRADURA NFC - EQUIPO 3 ===\n");
    printf("Version del sistema : %d\n", version);
    printf("Estado actual       : %c\n", estado);
    printf("Tiempo de apertura  : %.1f segundos\n", seg_apertura);
    printf("Ritmo de parpadeo   : %d ms ON / %d ms OFF\n", ms_encendido, ms_apagado);
    printf("Tamano de int       : %d bytes\n", (int)sizeof(int));
    printf("Inicial equipo      : %c (Codigo ASCII: %d)\n", inicial_equipo, inicial_equipo);
    printf("=================================\n\n");

    /* 1er parpadeo verde */
    gpio_set_level(LED_VERDE_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(ms_encendido));
    gpio_set_level(LED_VERDE_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(ms_apagado));

    /* 2do parpadeo verde */
    gpio_set_level(LED_VERDE_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(ms_encendido));
    gpio_set_level(LED_VERDE_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(ms_apagado));

    /* 3er parpadeo verde */
    gpio_set_level(LED_VERDE_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(ms_encendido));
    gpio_set_level(LED_VERDE_GPIO, 0);

    estado = 'A';
    printf("Estado actual       : %c\n", estado);

    /* El LED rojo queda encendido al final */
    gpio_set_level(LED_ROJO_GPIO, 1);
    printf("Fin del programa\n");
}
