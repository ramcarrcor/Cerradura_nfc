/*
 * Archivo:     acceso.c
 * Equipo:      (Manuel Alejandro Ibarra Flores -  David Alejandro Gomez Perez )
 * Fecha:       (2026-12-08)
 * Descripcion: Cerradura inteligente NFC. Este es el UNICO archivo que
 *              escribe el equipo; se prueba en Dev-C++ y se carga en
 *              el ESP32 sin cambiar una coma.
 */
/*
 * Archivo:      acceso.c
 * Equipo:       (Manuel Alejandro Ibarra Flores - David Alejandro Gomez Perez)
 * Fecha:        (2026-12-08)
 * Descripcion:  Secuencia alternada de LED verde y LED rojo.
 */

#include <stdio.h>

static int led_Verde = 25;
static int led_Rojo  = 26;

#ifdef ESP_PLATFORM
    #include "freertos/FreeRTOS.h"
    #include "freertos/task.h"
    #include "driver/gpio.h"

    static void iniciarHardware(void) {
        gpio_reset_pin(led_Verde);
        gpio_set_direction(led_Verde, GPIO_MODE_OUTPUT);
        gpio_set_level(led_Verde, 0);

        gpio_reset_pin(led_Rojo);
        gpio_set_direction(led_Rojo, GPIO_MODE_OUTPUT);
        gpio_set_level(led_Rojo, 0);
    }

    static void prender(int pin) {
        gpio_set_level(pin, 1);
    }

    static void apagar(int pin) {
        gpio_set_level(pin, 0);
    }

    static void esperar_ms(int ms) {
        vTaskDelay(pdMS_TO_TICKS(ms));
    }
#else
    #ifdef _WIN32
        #include <windows.h>
        static void esperar_ms(int ms) { Sleep(ms); }
    #else
        #include <unistd.h>
        static void esperar_ms(int ms) { usleep(ms * 1000); }
    #endif

    static void iniciarHardware(void) {
        printf("[SIMULACION] Pines listos: Verde=%d, Rojo=%d\n", led_Verde, led_Rojo);
    }

    static void prender(int pin) {
        printf("[SIMULACION] Prende pin %d\n", pin);
    }

    static void apagar(int pin) {
        printf("[SIMULACION] Apaga pin %d\n", pin);
    }
#endif

static void secuencia_leds(void) {
    /* 1. LED verde prende y apaga */
    apagar(led_Rojo);
    prender(led_Verde);
    esperar_ms(500);
    apagar(led_Verde);
    esperar_ms(250);

    /* 2. LED rojo prende y apaga */
    apagar(led_Verde);
    prender(led_Rojo);
    esperar_ms(500);
    apagar(led_Rojo);
    esperar_ms(250);
}

#ifdef ESP_PLATFORM
void app_main(void) {
    iniciarHardware();
    while (1) {
        secuencia_leds();
    }
}
#else
int main(void) {
    iniciarHardware();
    for (int i = 0; i < 5; i++) {
        secuencia_leds();
    }
    return 0;
}
#endif
