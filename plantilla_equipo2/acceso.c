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
    configurar_leds();
    printf("=== CERRADURA NFC v0.2 ===\n");

    gpio_set_level(LED_VERDE_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(500));
    gpio_set_level(LED_VERDE_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(500));

    gpio_set_level(LED_VERDE_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(500));
    gpio_set_level(LED_VERDE_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(500));

    gpio_set_level(LED_VERDE_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(500));
    gpio_set_level(LED_VERDE_GPIO, 0);

    gpio_set_level(LED_ROJO_GPIO, 1);
    printf("Fin del programa\n");
}
