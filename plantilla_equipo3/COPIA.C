#define _DEFAULT_SOURCE   /* necesario para usleep con -std=c99 en Linux/Mac */

#include <stdio.h>
#include <stdint.h>
#include <math.h>

static int led_Verde = 25;
static int led_Rojo  = 26;
static int pin_Servo = 18;
static int pin_Boton = 4;

#define US_MIN 500        /* 0 grados   */
#define US_MAX 2500       /* 180 grados */
#define PERIODO_US 20000  /* 20 ms = 50 Hz */

#define CLAVE_PULSOS   3    /* pulsos que abren */
#define VENTANA_MS     3000 /* tiempo para contar pulsos */
#define MAX_FALLIDOS   3    /* fallos seguidos para bloquear */
#define BLOQUEO_S      10   /* segundos de bloqueo */
#define ANTIRREBOTE_MS 50   /* filtro de rebote del boton */

/* Requisito 6: barrido suave del servo */
#define ANGULO_ABIERTO 90   /* grados con la puerta abierta */
#define PASO_GRADOS    10   /* de cuantos grados en cuantos */
#define PULSOS_PASO    5    /* pulsos PWM por paso (5 x 20 ms = 100 ms) */
#define PAUSA_PASO_MS  50   /* pausa extra entre pasos (probar 30, 50, 100) */
#define PULSOS_FIJO    25   /* pulsos para mover y sostener (~500 ms) */

/* Estado del sistema y hora simulada (cambiar a 22 para probar fuera de horario) */
static int sistemaActivo = 1;
static int horaSimulada  = 10;

/* Fallos seguidos (un acierto lo reinicia) */
static int fallidos = 0;

#ifdef ESP_PLATFORM
    #include "freertos/FreeRTOS.h"
    #include "freertos/task.h"
    #include "driver/gpio.h"
    #include "esp_timer.h"

    /* Casteo a gpio_num_t: necesario si el archivo es .cpp */
    #define PIN(p) ((gpio_num_t)(p))

    static void iniciarHardware(void) {
        gpio_reset_pin(PIN(led_Verde));
        gpio_set_direction(PIN(led_Verde), GPIO_MODE_OUTPUT);
        gpio_set_level(PIN(led_Verde), 0);

        gpio_reset_pin(PIN(led_Rojo));
        gpio_set_direction(PIN(led_Rojo), GPIO_MODE_OUTPUT);
        gpio_set_level(PIN(led_Rojo), 0);

        gpio_reset_pin(PIN(pin_Servo));
        gpio_set_direction(PIN(pin_Servo),
