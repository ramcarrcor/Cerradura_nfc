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
#define PULSOS_BITACORA  5
#define VENTANA_MS       3000
#define MAX_FALLIDOS     3
#define CAP_BITACORA     10

/* Requisito 2 */
#define ESPERA_BOTON_MS  3000
#define HORA_INICIO      7
#define HORA_FIN         21

/* Prototipos antes de app_main */
static void configurar_hardware(void);
static int leer_boton(void);
static long tiempo_ms(void);
static void servo_pulso(int pulso_us);

static int pulsoDesdeAngulo(int angulo);
static void moverMotor(int angulo);
static void parpadearRojo(int veces, int ms);
static int contarPulsos(int ventanaMs);
static void imprimirHora(long ms);

static void mostrar_letrero(void);
static void esperar_primera_pulsacion(void);
static void abrirPuerta(int segundos);
static void negar_acceso(void);
static void bloquear(int segundos, int rondasAlarma);

static int verificarCondiciones(void);

static void registrarIntento(long horas[], int resultados[], int total, long horaMs, int resultado);
static void mostrarBitacora(long horas[], int resultados[], int total, int exitosos);

/* Estado compartido del modulo */
static int fallidos = 0;
static int anguloAbierto = 90;
static long horas_bitacora[CAP_BITACORA];
static int resultados_bitacora[CAP_BITACORA];
static int total_intentos = 0;
static int total_exitosos = 0;

/* Requisito 2: estado del sistema y hora simulada (cambiar a 22 para probar acceso = 0) */
static int sistemaActivo = 1;
static int horaSimulada = 10;

/*
- Ficha: configurar_hardware
- Proposito: Configura LEDs (GPIO 25, 26), boton (GPIO 4) y PWM del servo (GPIO 27).
 */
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

/*
- Ficha: leer_boton
- Proposito: Devuelve 1 si el boton esta presionado (nivel bajo), 0 si no.
 */
static int leer_boton(void)
{
    return (gpio_get_level(BOTON_GPIO) == 0) ? 1 : 0;
}

/*
- Ficha: tiempo_ms
- Proposito: Devuelve el tiempo transcurrido del sistema en milisegundos.
 */
static long tiempo_ms(void)
{
    return (long)(esp_timer_get_time() / 1000LL);
}

/*
- Ficha: servo_pulso
- Proposito: Envia un pulso en microsegundos al servomotor mediante LEDC.
 */
static void servo_pulso(int pulso_us)
{
    uint32_t max_duty;
    uint32_t duty;

    max_duty = (1U << 14) - 1U;
    duty = (uint32_t)(((long)pulso_us * (long)max_duty) / SERVO_PERIODO_US);
    ledc_set_duty(SERVO_MODE, SERVO_CHANNEL, duty);
    ledc_update_duty(SERVO_MODE, SERVO_CHANNEL);
}

/*
- Ficha: pulsoDesdeAngulo
- Proposito: Calcula el pulso en microsegundos correspondiente a un angulo.
 */
static int pulsoDesdeAngulo(int angulo)
{
    return 500 + angulo * 2000 / 180;
}

/*
- Ficha: moverMotor
- Proposito: Mueve el servomotor al angulo indicado usando pulsoDesdeAngulo.
 */
static void moverMotor(int angulo)
{
    servo_pulso(pulsoDesdeAngulo(angulo));
}

/*
- Ficha: parpadearRojo
- Proposito: Parpadea el LED rojo una cantidad de veces con pausa ms.
 */
static void parpadearRojo(int veces, int ms)
{
    int i;

    for (i = 0; i < veces; i++)
    {
        gpio_set_level(LED_ROJO_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(ms));
        gpio_set_level(LED_ROJO_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(ms));
    }
}

/*
- Ficha: contarPulsos
- Proposito: Cuenta las pulsaciones dentro de ventanaMs tras la primera presion.
 */
static int contarPulsos(int ventanaMs)
{
    int pulsos;
    long inicio;

    esperar_primera_pulsacion();
    pulsos = 1;
    inicio = tiempo_ms();
    while ((tiempo_ms() - inicio) < ventanaMs)
    {
        if (leer_boton())
        {
            pulsos = pulsos + 1;
            while (leer_boton()) { vTaskDelay(pdMS_TO_TICKS(10)); }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }

    return pulsos;
}

/*
- Ficha: imprimirHora
- Proposito: Imprime el tiempo en formato [hh:mm:ss] a partir de milisegundos.
 */
static void imprimirHora(long ms)
{
