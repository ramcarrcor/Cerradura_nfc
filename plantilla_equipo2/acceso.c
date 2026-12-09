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
#include "esp_timer.h"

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

#define CLAVE_PULSOS     3
#define VENTANA_MS       3000
#define MAX_FALLIDOS     3
#define PASO_GRADOS      10
#define PAUSA_ABRIR_MS   100
#define PAUSA_CERRAR_MS  180

static void configurar_hardware(void)
{
    gpio_config_t btn_conf = {0};
    ledc_timer_config_t timer_conf = {0};
    ledc_channel_config_t ch_conf = {0};

    gpio_reset_pin(LED_VERDE_GPIO);
    gpio_set_direction(LED_VERDE_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_VERDE_GPIO, 0);

    gpio_reset_pin(LED_ROJO_GPIO);
    gpio_set_direction(LED_ROJO_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_ROJO_GPIO, 0);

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
    ch_conf.timer_sel = SERVO_TIMER;
    ch_conf.duty = 0;
    ch_conf.hpoint = 0;
    ledc_channel_config(&ch_conf);
}

static int leer_boton(void)
{
    return (gpio_get_level(BOTON_GPIO) == 0) ? 1 : 0;
}

static long tiempo_ms(void)
{
    return (long)(esp_timer_get_time() / 1000LL);
}

static void servo_pulso(int pulso_us)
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
    int pulsos;
    int fallidos;
    int angulo;
    int i;
    long inicio;
    int anguloAbierto;

    fallidos = 0;
    anguloAbierto = 90;

    configurar_hardware();
    printf("=== CERRADURA NFC v0.9 ===\n");
    servo_pulso(500);

    while (1)
    {
        printf("\nEsperando clave de pulsos...\n");
        do
        {
            vTaskDelay(pdMS_TO_TICKS(20));
        } while (!leer_boton());

        while (leer_boton())
        {
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        pulsos = 1;
        inicio = tiempo_ms();

        while ((tiempo_ms() - inicio) < VENTANA_MS)
        {
            if (leer_boton())
            {
                pulsos = pulsos + 1;
                while (leer_boton())
                {
                    vTaskDelay(pdMS_TO_TICKS(10));
                }
            }
            vTaskDelay(pdMS_TO_TICKS(20));
        }

        printf("Pulsos: %d\n", pulsos);

        if (pulsos == CLAVE_PULSOS)
        {
            fallidos = 0;
            gpio_set_level(LED_VERDE_GPIO, 1);

            /* Abre de 0 a 90 grados de 10 en 10 */
            for (angulo = 0; angulo <= anguloAbierto; angulo += PASO_GRADOS)
            {
                servo_pulso(500 + angulo * 2000 / 180);
                vTaskDelay(pdMS_TO_TICKS(PAUSA_ABRIR_MS));
            }

            vTaskDelay(pdMS_TO_TICKS(3000));

            /* Cierra de 90 a 0 grados mas lento que la apertura */
            for (angulo = anguloAbierto; angulo >= 0; angulo -= PASO_GRADOS)
            {
                servo_pulso(500 + angulo * 2000 / 180);
                vTaskDelay(pdMS_TO_TICKS(PAUSA_CERRAR_MS));
            }

            gpio_set_level(LED_VERDE_GPIO, 0);
        }
        else
        {
            fallidos = fallidos + 1;
            printf("Clave incorrecta (%d de %d)\n", fallidos, MAX_FALLIDOS);
            gpio_set_level(LED_ROJO_GPIO, 1);
            vTaskDelay(pdMS_TO_TICKS(1000));
            gpio_set_level(LED_ROJO_GPIO, 0);

            if (fallidos >= MAX_FALLIDOS)
            {
                printf("BLOQUEADA: ");
                for (i = 10; i > 0; i--)
                {
                    printf("%d ", i);
                    fflush(stdout);
                    gpio_set_level(LED_ROJO_GPIO, 1);
                    vTaskDelay(pdMS_TO_TICKS(500));
                    gpio_set_level(LED_ROJO_GPIO, 0);
                    vTaskDelay(pdMS_TO_TICKS(500));
                }
                printf("\nDesbloqueada\n");
                fallidos = 0;
            }
        }
    }
}
