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

/* Prototipos de funciones sin parametros */
static void configurar_hardware(void);
static int leer_boton(void);
static long tiempo_ms(void);
static void servo_pulso(int pulso_us);
static void esperar_soltar_boton(void);
static void mostrar_letrero(void);
static void esperar_primera_pulsacion(void);
static void contar_pulsos(void);
static void evaluar_clave(void);
static void abrir_puerta(void);
static void negar_acceso(void);
static void bloquear(void);

static int g_pulsos = 0;
static int g_fallidos = 0;
static int g_angulo_abierto = 90;

/* Ficha: configurar_hardware | Inicializa LEDs, boton y PWM del servo. */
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

/* Ficha: leer_boton | Lee el boton pull-up (1 presionado, 0 libre). */
static int leer_boton(void)
{
    return (gpio_get_level(BOTON_GPIO) == 0) ? 1 : 0;
}

/* Ficha: tiempo_ms | Devuelve milisegundos transcurridos desde el arranque. */
static long tiempo_ms(void)
{
    return (long)(esp_timer_get_time() / 1000LL);
}

/* Ficha: servo_pulso | Envia ancho de pulso en us al servo por LEDC. */
static void servo_pulso(int pulso_us)
{
    uint32_t max_duty = (1U << 14) - 1U;
    uint32_t duty = (uint32_t)(((long)pulso_us * (long)max_duty) / SERVO_PERIODO_US);
    ledc_set_duty(SERVO_MODE, SERVO_CHANNEL, duty);
    ledc_update_duty(SERVO_MODE, SERVO_CHANNEL);
}

/* Ficha: esperar_soltar_boton | Evita lecturas repetidas mientras se suelta. */
static void esperar_soltar_boton(void)
{
    while (leer_boton()) { vTaskDelay(pdMS_TO_TICKS(10)); }
}

/* Ficha: mostrar_letrero | Imprime encabezado y cierra el servo. */
static void mostrar_letrero(void)
{
    printf("=== CERRADURA NFC v1.1 ===\n");
    servo_pulso(500);
}

/* Ficha: esperar_primera_pulsacion | Espera la primera presion y suelta. */
static void esperar_primera_pulsacion(void)
{
    printf("\nEsperando clave de pulsos...\n");
    do { vTaskDelay(pdMS_TO_TICKS(20)); } while (!leer_boton());
    esperar_soltar_boton();
}

/* Ficha: contar_pulsos | Cuenta pulsaciones dentro de VENTANA_MS. */
static void contar_pulsos(void)
{
    long inicio = tiempo_ms();
    g_pulsos = 1;
    while ((tiempo_ms() - inicio) < VENTANA_MS) {
        if (leer_boton()) {
            g_pulsos++;
            esperar_soltar_boton();
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    printf("Pulsos: %d\n", g_pulsos);
}

/* Ficha: abrir_puerta | Abre y cierra suavemente con LED verde. */
static void abrir_puerta(void)
{
    int ang, k;
    g_fallidos = 0;
    gpio_set_level(LED_VERDE_GPIO, 1);

    for (ang = 0; ang <= g_angulo_abierto; ang += 10) {
        servo_pulso(500 + ang * 2000 / 180);
        printf("Abriendo (%d deg): ", ang);
        for (k = 0; k < (ang / 10); k++) { printf("#"); }
        printf(" %d%%\n", (ang * 100) / g_angulo_abierto);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    vTaskDelay(pdMS_TO_TICKS(3000));
    for (ang = g_angulo_abierto; ang >= 0; ang -= 10) {
        servo_pulso(500 + ang * 2000 / 180);
        printf("Cerrando (%d deg)\n", ang);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    gpio_set_level(LED_VERDE_GPIO, 0);
}

/* Ficha: bloquear | Alarma de destellos y cuenta regresiva de 10 a 1. */
static void bloquear(void)
{
    int r, d, c;
    printf("ALARMA: 3 rondas de 3 destellos rapidos\n");
    for (r = 0; r < 3; r++) {
        for (d = 0; d < 3; d++) {
            gpio_set_level(LED_ROJO_GPIO, 1);
            vTaskDelay(pdMS_TO_TICKS(70));
            gpio_set_level(LED_ROJO_GPIO, 0);
            vTaskDelay(pdMS_TO_TICKS(70));
        }
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    printf("BLOQUEADA: ");
    for (c = 10; c >= 1; c--) {
        printf("%d ", c);
        fflush(stdout);
        gpio_set_level(LED_ROJO_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(500));
        gpio_set_level(LED_ROJO_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    printf("\n");
    g_fallidos = 0;
}

/* Ficha: negar_acceso | Suma fallo y activa bloqueo al llegar al limite. */
static void negar_acceso(void)
{
    g_fallidos++;
    printf("Clave incorrecta (%d de %d)\n", g_fallidos, MAX_FALLIDOS);
    gpio_set_level(LED_ROJO_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(1000));
    gpio_set_level(LED_ROJO_GPIO, 0);
    if (g_fallidos >= MAX_FALLIDOS) { bloquear(); }
}

/* Ficha: evaluar_clave | Abre si coincide CLAVE_PULSOS o niega acceso. */
static void evaluar_clave(void)
{
    if (g_pulsos == CLAVE_PULSOS) { abrir_puerta(); }
    else { negar_acceso(); }
}

/* Ficha: app_main | Indice principal de la cerradura. */
void app_main(void)
{
    configurar_hardware();
    mostrar_letrero();
    while (1) {
        esperar_primera_pulsacion();
        contar_pulsos();
        evaluar_clave();
    }
}
