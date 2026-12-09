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
#include "driver/ledc.h"

#define LED_VERDE_GPIO   GPIO_NUM_25
#define LED_ROJO_GPIO    GPIO_NUM_26
#define SERVO_GPIO       GPIO_NUM_27   /* Cambia al pin PWM donde conectes el servo */

#define SERVO_TIMER      LEDC_TIMER_0
#define SERVO_MODE       LEDC_LOW_SPEED_MODE
#define SERVO_CHANNEL    LEDC_CHANNEL_0
#define SERVO_FREQ_HZ    50            /* 50 Hz = 20,000 us de periodo */
#define SERVO_RES        LEDC_TIMER_14_BIT
#define SERVO_PERIODO_US 20000

static void configurar_hardware(void)
{
    ledc_timer_config_t timer_conf = {0};
    ledc_channel_config_t ch_conf = {0};

    gpio_reset_pin(LED_VERDE_GPIO);
    gpio_set_direction(LED_VERDE_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_VERDE_GPIO, 0);

    gpio_reset_pin(LED_ROJO_GPIO);
    gpio_set_direction(LED_ROJO_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_ROJO_GPIO, 0);

    timer_conf.speed_mode = SERVO_MODE;
    timer_conf.duty_resolution = SERVO_RES;
    timer_conf.timer_num = SERVO_TIMER;
    timer_conf.freq_hz = SERVO_FREQ_HZ;
    timer_conf.clk_cfg = LEDC_AUTO_CLK;
    ledc_timer_config(&timer_conf);

    ch_conf.gpio_num = SERVO_GPIO;
    ch_conf.speed_mode = SERVO_MODE;
    ch_conf.channel = SERVO_CHANNEL;
    ch_conf.intr_type = LEDC_INTR_DISABLE;
    ch_conf.timer_sel = SERVO_TIMER;
    ch_conf.duty = 0;
    ch_conf.hpoint = 0;
    ledc_channel_config(&ch_conf);
}

static void mover_servo_us(int pulso_us)
{
    uint32_t max_duty;
    uint32_t duty;

    max_duty = (1U << 14) - 1U;
    duty = (uint32_t)(((long)pulso_us * (long)max_duty) / SERVO_PERIODO_US);
    ledc_set_duty(SERVO_MODE, SERVO_CHANNEL, duty);
    ledc_update_duty(SERVO_MODE, SERVO_CHANNEL);
}

void app_main(void)
{
    /* Declaraciones al inicio (estilo C89) */
    int version;
    int ms_encendido;
    int ms_apagado;
    int ms_paso_servo;
    int angulo;
    int pulso_us;
    int ms_abierta;
    int intentos;
    int negados;
    float seg_apertura;
    float pct_negados;
    char estado;

    /* Valores iniciales */
    version = 3;
    ms_encendido = 500;
    ms_apagado = 500;
    ms_paso_servo = 1000;
    seg_apertura = 3.5f;
    estado = 'C';
    intentos = 8;
    negados = 3;

    configurar_hardware();

    /* Casteo aplicado a la logica de la cerradura */
    ms_abierta = (int)(seg_apertura * 1000.0f);
    pct_negados = ((float)negados / (float)intentos) * 100.0f;

    printf("=== CERRADURA NFC v%d ===\n", version);
    printf("Estado inicial: %c | Apertura: %.1f s (%d ms)\n", estado, seg_apertura, ms_abierta);
    printf("Intentos negados: %.1f %% | sizeof(int): %d bytes\n", pct_negados, (int)sizeof(int));

    /* 3 parpadeos del LED verde */
    gpio_set_level(LED_VERDE_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(ms_encendido));
    gpio_set_level(LED_VERDE_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(ms_apagado));

    gpio_set_level(LED_VERDE_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(ms_encendido));
    gpio_set_level(LED_VERDE_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(ms_apagado));

    gpio_set_level(LED_VERDE_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(ms_encendido));
    gpio_set_level(LED_VERDE_GPIO, 0);

    /* Secuencia del servo: 0° -> 90° -> 0° (1 segundo cada movimiento) */
    angulo = 0;
    pulso_us = 500 + (angulo * 2000) / 180;
    mover_servo_us(pulso_us);
    printf("Servo a %d deg -> %d us\n", angulo, pulso_us);
    vTaskDelay(pdMS_TO_TICKS(ms_paso_servo));

    angulo = 90;
    pulso_us = 500 + (angulo * 2000) / 180;
    mover_servo_us(pulso_us);
    estado = 'A';
    printf("Servo a %d deg -> %d us | Estado: %c\n", angulo, pulso_us, estado);
    vTaskDelay(pdMS_TO_TICKS(ms_paso_servo));

    angulo = 0;
    pulso_us = 500 + (angulo * 2000) / 180;
    mover_servo_us(pulso_us);
    estado = 'C';
    printf("Servo regreso a %d deg -> %d us | Estado: %c\n", angulo, pulso_us, estado);
    vTaskDelay(pdMS_TO_TICKS(ms_paso_servo));

    /* LED rojo encendido al final */
    gpio_set_level(LED_ROJO_GPIO, 1);
    printf("Fin del programa\n");
}
