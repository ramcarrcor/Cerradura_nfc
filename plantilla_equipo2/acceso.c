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

//Definir los puertos del esp32
#define LED_VERDE_GPIO   GPIO_NUM_25
#define LED_ROJO_GPIO    GPIO_NUM_26
#define BOTON_GPIO       GPIO_NUM_4
#define SERVO_GPIO       GPIO_NUM_27

#define SERVO_TIMER      LEDC_TIMER_0
#define SERVO_MODE       LEDC_LOW_SPEED_MODE
#define SERVO_CHANNEL    LEDC_CHANNEL_0
#define SERVO_FREQ_HZ    50
#define SERVO_RES        LEDC_TIMER_14_BIT
#define SERVO_PERIODO_US 20000

static void configurar_hardware(void)
{
    gpio_config_t btn_conf = {0};
    ledc_timer_config_t timer_conf = {0};
    ledc_channel_config_t ch_conf = {0};
//Declarar el led Verde como salida 
    gpio_reset_pin(LED_VERDE_GPIO);
    gpio_set_direction(LED_VERDE_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_VERDE_GPIO, 0);
//Declarar el led Rojo como salida 
    gpio_reset_pin(LED_ROJO_GPIO);
    gpio_set_direction(LED_ROJO_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_ROJO_GPIO, 0);

    /* Configuracion segura del boton: entrada con pull-up interno hacia GND */
    btn_conf.pin_bit_mask = (1ULL << BOTON_GPIO);
    btn_conf.mode = GPIO_MODE_INPUT;
    btn_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    btn_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    btn_conf.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&btn_conf);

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

static int leer_boton(void)
{
    /* Con PULLUP habilitado y boton a GND: 0 = presionado (1), 1 = sin pulsar (0) */
    return (gpio_get_level(BOTON_GPIO) == 0) ? 1 : 0;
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

static void apagar_servo(void)
{
    /* Corta pulsos PWM (duty = 0) y detiene la salida del canal LEDC */
    ledc_set_duty(SERVO_MODE, SERVO_CHANNEL, 0);
    ledc_update_duty(SERVO_MODE, SERVO_CHANNEL);
    ledc_stop(SERVO_MODE, SERVO_CHANNEL, 0);
}

static int esperar_y_detectar_boton_3s(void)
{
    int elapsed_ms;
    int detectado;

    elapsed_ms = 0;
    detectado = 0;

    while (elapsed_ms < 3000)
    {
        if (leer_boton())
        {
            detectado = 1;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
        elapsed_ms += 50;
    }

    return detectado;
}

void app_main(void)
{
    /* 1. Declaraciones al inicio (estilo C89) */
    int version;
    int ms_encendido;
    int ms_apagado;
    int ms_paso_servo;
    int ms_abierta;
    int angulo;
    int pulso_us;
    int intentos;
    int negados;
    int presionado;
    int sistemaActivo;
    int enHorario;
    int acceso;
    int horaSimulada;
    float seg_apertura;
    float pct_negados;
    char estado;
    char inicial_equipo;

    /* 2. Valores iniciales */
    version = 5;
    ms_encendido = 500;
    ms_apagado = 500;
    ms_paso_servo = 1000;
    seg_apertura = 3.5f;
    estado = 'C';
    inicial_equipo = 'E';
    intentos = 8;
    negados = 3;
    horaSimulada = 9;
    sistemaActivo = 1;

    configurar_hardware();
    apagar_servo();

    ms_abierta = (int)(seg_apertura * 1000.0f);
    pct_negados = ((float)negados / (float)intentos) * 100.0f;

    /* 3. Letrero inicial */
    printf("=== CERRADURA NFC v0.%d - EQUIPO %c ===\n", version, inicial_equipo);
    printf("Estado actual       : %c\n", estado);
    printf("Tiempo de apertura  : %.1f segundos (%d ms)\n", seg_apertura, ms_abierta);
    printf("Ritmo de parpadeo   : %d ms ON / %d ms OFF\n", ms_encendido, ms_apagado);
    printf("Intentos negados    : %.1f %%\n", pct_negados);
    printf("Tamano de int       : %d bytes\n", (int)sizeof(int));
    printf("Inicial equipo      : %c (Codigo ASCII: %d)\n", inicial_equipo, inicial_equipo);
    printf("======================================\n\n");

    /* 4. Bucle continuo */
    while (1)
    {
        printf("Ventana de 3 segundos: presiona el boton para acceso...\n");
        presionado = esperar_y_detectar_boton_3s();

        enHorario = (horaSimulada >= 7 && horaSimulada < 21);
        acceso = (presionado && sistemaActivo && enHorario);

        printf("presionado    = %d\n", presionado);
        printf("enHorario     = %d\n", enHorario);
        printf("acceso        = %d\n", acceso);
        printf("!acceso       = %d\n", !acceso);

        if (acceso)
        {
            gpio_set_level(LED_ROJO_GPIO, 0);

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

            /* Secuencia del servo: 0 -> 90 -> 0 grados (1 segundo cada movimiento) */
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

            /* Apaga senal del servo al terminar la secuencia */
            apagar_servo();
        }
        else
        {
            gpio_set_level(LED_VERDE_GPIO, 0);
            gpio_set_level(LED_ROJO_GPIO, 1);
            apagar_servo();
            printf("Acceso denegado (no se presiono en 3s): LED rojo ON y servo apagado | Estado: %c\n", estado);
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
