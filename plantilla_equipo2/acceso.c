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
#define PULSOS_BITACORA  5
#define VENTANA_MS       3000
#define MAX_FALLIDOS     3
#define CAP_BITACORA     10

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

static void registrarIntento(long horas[], int resultados[], int total, long horaMs, int resultado);
static void mostrarBitacora(long horas[], int resultados[], int total, int exitosos);

/* Estado compartido del modulo */
static int fallidos = 0;
static int anguloAbierto = 90;
static long horas_bitacora[CAP_BITACORA];
static int resultados_bitacora[CAP_BITACORA];
static int total_intentos = 0;
static int total_exitosos = 0;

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
    long total_seg;
    long horas;
    long minutos;
    long segundos;

    total_seg = ms / 1000L;
    horas = (total_seg / 3600L) % 24L;
    minutos = (total_seg / 60L) % 60L;
    segundos = total_seg % 60L;

    printf("[%02ld:%02ld:%02ld] ", horas, minutos, segundos);
    fflush(stdout);
}

/*
- Ficha: mostrar_letrero
- Proposito: Muestra el encabezado inicial y coloca el servo cerrado en 500 us.
 */
static void mostrar_letrero(void)
{
    printf("=== CERRADURA NFC v1.3 ===\n");
    fflush(stdout);
    moverMotor(0);
}

/*
- Ficha: esperar_primera_pulsacion
- Proposito: Espera a que se presione el boton por primera vez y a que se suelte.
 */
static void esperar_primera_pulsacion(void)
{
    printf("\nEsperando clave de pulsos...\n");
    fflush(stdout);
    do
    {
        vTaskDelay(pdMS_TO_TICKS(20));
    } while (!leer_boton());

    while (leer_boton())
    {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

/*
- Ficha: abrirPuerta
- Proposito: Enciende LED verde, abre y cierra suavemente con barra de progreso.
 */
static void abrirPuerta(int segundos)
{
    int angulo;
    int hash_idx;

    fallidos = 0;
    gpio_set_level(LED_VERDE_GPIO, 1);

    for (angulo = 0; angulo <= anguloAbierto; angulo += 10)
    {
        moverMotor(angulo);
        printf("Abriendo (%d deg): ", angulo);
        for (hash_idx = 0; hash_idx < (angulo / 10); hash_idx++)
        {
            printf("#");
        }
        printf(" %d%%\n", (angulo * 100) / anguloAbierto);
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(50));
    }

    vTaskDelay(pdMS_TO_TICKS(segundos * 1000));

    for (angulo = anguloAbierto; angulo >= 0; angulo -= 10)
    {
        moverMotor(angulo);
        printf("Cerrando (%d deg)\n", angulo);
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    gpio_set_level(LED_VERDE_GPIO, 0);
}

/*
- Ficha: bloquear
- Proposito: Ejecuta rondas de alarma y cuenta regresiva en LED rojo.
 */
static void bloquear(int segundos, int rondasAlarma)
{
    int ronda;
    int cuenta;

    printf("ALARMA: %d rondas de 3 destellos rapidos\n", rondasAlarma);
    fflush(stdout);
    for (ronda = 0; ronda < rondasAlarma; ronda++)
    {
        parpadearRojo(3, 70);
        vTaskDelay(pdMS_TO_TICKS(200));
    }

    printf("BLOQUEADA: ");
    for (cuenta = segundos; cuenta >= 1; cuenta--)
    {
        printf("%d ", cuenta);
        fflush(stdout);
        parpadearRojo(1, 500);
    }
    printf("\n");
    fflush(stdout);
    fallidos = 0;
}

/*
- Ficha: negar_acceso
- Proposito: Suma un fallo, destella el LED rojo y llama a bloquear si llega a 3.
 */
static void negar_acceso(void)
{
    fallidos = fallidos + 1;
    printf("Clave incorrecta (%d de %d)\n", fallidos, MAX_FALLIDOS);
    fflush(stdout);
    parpadearRojo(1, 500);

    if (fallidos >= MAX_FALLIDOS)
    {
        bloquear(10, 3);
    }
}

/*
- Ficha: registrarIntento
- Proposito: Guarda hora y resultado (1 exito, 0 fallo) en posicion total % 10.
 */
static void registrarIntento(long horas[], int resultados[], int total, long horaMs, int resultado)
{
    int idx;

    idx = total % CAP_BITACORA;
    horas[idx] = horaMs;
    resultados[idx] = resultado;
}

/*
- Ficha: mostrarBitacora
- Proposito: Imprime en orden los ultimos intentos (hasta 10) y total de exitosos.
 */
static void mostrarBitacora(long horas[], int resultados[], int total, int exitosos)
{
    int cantidad;
    int inicio_logico;
    int k;
    int idx;

    printf("\n=== BITACORA (ULTIMOS %d INTENTOS) ===\n", CAP_BITACORA);
    if (total <= 0)
    {
        printf("Sin intentos registrados.\n");
    }
    else
    {
        cantidad = (total < CAP_BITACORA) ? total : CAP_BITACORA;
        inicio_logico = total - cantidad;

        for (k = 0; k < cantidad; k++)
        {
            idx = (inicio_logico + k) % CAP_BITACORA;
            printf("#%d -> ", inicio_logico + k + 1);
            imprimirHora(horas[idx]);
            printf("%s\n", (resultados[idx] == 1) ? "EXITO" : "FALLO");
        }
    }
    printf("Total de intentos exitosos: %d\n", exitosos);
    fflush(stdout);
}

void app_main(void)
{
    int pulsos;
    long ahora_ms;

    configurar_hardware();
    mostrar_letrero();

    while (1)
    {
        pulsos = contarPulsos(VENTANA_MS);
        ahora_ms = tiempo_ms();
        imprimirHora(ahora_ms);
        printf("Pulsos: %d\n", pulsos);
        fflush(stdout);

        if (pulsos == PULSOS_BITACORA)
        {
            mostrarBitacora(horas_bitacora, resultados_bitacora, total_intentos, total_exitosos);
        }
        else if (pulsos == CLAVE_PULSOS)
        {
            registrarIntento(horas_bitacora, resultados_bitacora, total_intentos, ahora_ms, 1);
            total_intentos = total_intentos + 1;
            total_exitosos = total_exitosos + 1;
            abrirPuerta(3);
        }
        else
        {
            registrarIntento(horas_bitacora, resultados_bitacora, total_intentos, ahora_ms, 0);
            total_intentos = total_intentos + 1;
            negar_acceso();
        }
    }
}
        if (pulsos == CLAVE_PULSOS) { abrirPuerta(3); }
        else { negar_acceso(); }
    }
}
