/* Archivo: main/main.c */
/*
 * Archivo:     acceso.h
 * Equipo:      Equipo 1 Julio Acosta Fierro, Jovany Othoniel Islas Barriga, Sergio Alexander Martinez Cordova
/* Descripcion: Abre (90 deg, 1 parpadeo verde, estado 'A') y cierra (0 deg, 2 parpadeos rojos, estado 'C') con mensajes en serie. */

#include <stdio.h>                  /* Habilita printf() para enviar mensajes al monitor serie. */
#include "driver/gpio.h"            /* Controla los pines digitales (GPIO) de los LEDs verde y rojo. */
#include "driver/ledc.h"            /* Controla el modulo PWM (LEDC) para generar los pulsos del servo. */
#include "freertos/FreeRTOS.h"      /* Definiciones base del sistema en tiempo real FreeRTOS. */
#include "freertos/task.h"          /* Permite usar vTaskDelay() y pdMS_TO_TICKS() para pausas en ms. */

#define PIN_LED_VERDE GPIO_NUM_26   /* Pin GPIO del LED verde (indica puerta ABIERTA). */
#define PIN_LED_ROJO  GPIO_NUM_27   /* Pin GPIO del LED rojo (indica puerta CERRADA). */
#define PIN_SERVO     GPIO_NUM_13   /* Pin GPIO de senal PWM para el servomotor. */

static void esperar_ms(int ms)      /* Pausa la ejecucion durante "ms" milisegundos. */
{
    if (ms > 0) {                   /* Verifica que el tiempo sea positivo antes de esperar. */
        vTaskDelay(pdMS_TO_TICKS((uint32_t)ms)); /* Convierte milisegundos a ticks de FreeRTOS y pausa la tarea. */
    }                               /* Fin del condicional if. */
}                                   /* Fin de esperar_ms. */

static void iniciar_leds(void)      /* Configura los pines de los LEDs y avisa por el monitor serie. */
{
    printf("[INIT] Configurando LED verde (GPIO %d) y LED rojo (GPIO %d)...\n", (int)PIN_LED_VERDE, (int)PIN_LED_ROJO); /* Informa los pines usados. */

    gpio_reset_pin(PIN_LED_VERDE);  /* Restablece el pin del LED verde a su estado inicial. */
    gpio_set_direction(PIN_LED_VERDE, GPIO_MODE_OUTPUT); /* Configura el pin del LED verde como salida. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde al inicio (0 = LOW). */

    gpio_reset_pin(PIN_LED_ROJO);   /* Restablece el pin del LED rojo a su estado inicial. */
    gpio_set_direction(PIN_LED_ROJO, GPIO_MODE_OUTPUT); /* Configura el pin del LED rojo como salida. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo al inicio (0 = LOW). */

    printf("[INIT] LEDs listos.\n"); /* Confirma que ambos LEDs quedaron configurados. */
}                                   /* Fin de iniciar_leds. */

static void iniciar_servo(void)     /* Configura el canal PWM a 50 Hz para el servomotor. */
{
    ledc_timer_config_t timer_conf = { /* Estructura de configuracion del temporizador PWM. */
        .speed_mode = LEDC_LOW_SPEED_MODE, /* Modo de baja velocidad compatible con ESP32. */
        .duty_resolution = LEDC_TIMER_14_BIT, /* Resolucion de 14 bits (valores de 0 a 16383). */
        .timer_num = LEDC_TIMER_0,  /* Selecciona el temporizador 0. */
        .freq_hz = 50,              /* Frecuencia estandar de servomotores: 50 Hz (periodo de 20 ms). */
        .clk_cfg = LEDC_AUTO_CLK    /* Seleccion automatica de reloj. */
    };                              /* Fin de timer_conf. */
    ledc_timer_config(&timer_conf); /* Aplica la configuracion del temporizador. */

    ledc_channel_config_t canal_conf = { /* Estructura de configuracion del canal PWM. */
        .gpio_num = PIN_SERVO,      /* Asigna el pin fisico del servo al canal PWM. */
        .speed_mode = LEDC_LOW_SPEED_MODE, /* Mismo modo de velocidad que el temporizador. */
        .channel = LEDC_CHANNEL_0,  /* Usa el canal PWM 0. */
        .timer_sel = LEDC_TIMER_0,  /* Vincula el canal al temporizador 0. */
        .duty = 0,                  /* Inicia el ciclo de trabajo en 0. */
        .hpoint = 0                 /* Punto inicial del pulso en 0. */
    };                              /* Fin de canal_conf. */
    ledc_channel_config(&canal_conf); /* Aplica la configuracion del canal. */

    printf("[INIT] Servo listo en GPIO %d (PWM 50 Hz).\n", (int)PIN_SERVO); /* Informa que el servo esta listo. */
}                                   /* Fin de iniciar_servo. */

static int grados_a_us(int angulo)  /* Convierte grados (0 a 180) a pulso en microsegundos (500 a 2500 us). */
{
    return 500 + angulo * 2000 / 180; /* Multiplica antes de dividir para evitar perder precision en division entera. */
}                                   /* Fin de grados_a_us. */

static void mover_servo_grados(int angulo) /* Calcula el pulso, mueve el servo y lo muestra en monitor serie. */
{
    int pulso_us = grados_a_us(angulo); /* Calcula los microsegundos correspondientes al angulo. */
    uint32_t duty = (uint32_t)pulso_us * 16383U / 20000U; /* Convierte microsegundos a ciclo de trabajo de 14 bits. */
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty); /* Carga el nuevo ancho de pulso en el canal. */
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0); /* Aplica el pulso en el pin del servo. */
    printf("[SERVO] Movido a %d grados (%d us).\n", angulo, pulso_us); /* Muestra angulo y microsegundos en monitor serie. */
}                                   /* Fin de mover_servo_grados. */

static void parpadear_verde_una_vez(void) /* Hace un parpadeo en el LED verde al abrir la cerradura. */
{
    printf("[LED] Parpadeo 1 del LED VERDE al abrir...\n"); /* Avisa el parpadeo del LED verde. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Enciende el LED verde. */
    esperar_ms(250);                /* Mantiene encendido 250 ms. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    esperar_ms(250);                /* Pausa 250 ms antes de dejarlo fijo encendido. */
}                                   /* Fin de parpadear_verde_una_vez. */

static void parpadear_rojo_dos_veces(void) /* Hace dos parpadeos en el LED rojo al cerrar la cerradura. */
{
    printf("[LED] Parpadeo 1 del LED ROJO al cerrar...\n"); /* Avisa el primer parpadeo rojo. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Enciende el LED rojo (1er parpadeo). */
    esperar_ms(250);                /* Mantiene encendido 250 ms. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    esperar_ms(250);                /* Pausa 250 ms entre parpadeos. */

    printf("[LED] Parpadeo 2 del LED ROJO al cerrar...\n"); /* Avisa el segundo parpadeo rojo. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Enciende el LED rojo (2do parpadeo). */
    esperar_ms(250);                /* Mantiene encendido 250 ms. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo antes de dejarlo fijo. */
    esperar_ms(250);                /* Pausa 250 ms. */
}                                   /* Fin de parpadear_rojo_dos_veces. */

static void poner_abierta(void)     /* Abre la cerradura: parpadea verde 1 vez, deja verde ON y mueve servo a 90 grados. */
{
    char estado = 'A';              /* Variable de estado: 'A' = Abierta. */
    printf("[ACCION] Abriendo cerradura...\n"); /* Informa por monitor serie que inicia la apertura. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Asegura que el LED rojo este apagado al abrir. */
    parpadear_verde_una_vez();      /* Parpadea el LED verde 1 vez. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Deja el LED verde encendido indicando abierta. */
    mover_servo_grados(90);         /* Mueve el servo a 90 grados. */
    printf("[LED] LED VERDE encendido fijo | LED ROJO apagado.\n"); /* Confirma estado de LEDs en monitor serie. */
    printf("[ESTADO] Cerradura en '%c' (ABIERTA) - 90 grados.\n\n", estado); /* Muestra estado abierto en monitor serie. */
}                                   /* Fin de poner_abierta. */

static void poner_cerrada(void)     /* Cierra la cerradura: parpadea rojo 2 veces, deja rojo ON y mueve servo a 0 grados. */
{
    char estado = 'C';              /* Variable de estado: 'C' = Cerrada. */
    printf("[ACCION] Cerrando cerradura...\n"); /* Informa por monitor serie que inicia el cierre. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde al cerrar. */
    parpadear_rojo_dos_veces();     /* Parpadea el LED rojo 2 veces. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Deja el LED rojo encendido indicando cerrada. */
    mover_servo_grados(0);          /* Mueve el servo a 0 grados. */
    printf("[LED] LED ROJO encendido fijo | LED VERDE apagado.\n"); /* Confirma estado de LEDs en monitor serie. */
    printf("[ESTADO] Cerradura en '%c' (CERRADA) - 0 grados.\n\n", estado); /* Muestra estado cerrado en monitor serie. */
}                                   /* Fin de poner_cerrada. */

void app_main(void)                 /* Funcion principal donde arranca el programa en ESP-IDF. */
{
    printf("=== CERRADURA NFC: SISTEMA INICIADO ===\n"); /* Letrero inicial al encender la placa. */
    iniciar_leds();                 /* Inicializa los LEDs. */
    iniciar_servo();                /* Inicializa el servomotor. */

    poner_cerrada();                /* Estado inicial cerrado: 2 parpadeos rojos, LED rojo encendido y 0 grados. */
    esperar_ms(2000);               /* Espera 2 segundos antes de abrir. */

    poner_abierta();                /* Abre: 1 parpadeo verde, LED verde encendido y 90 grados. */
    esperar_ms(3000);               /* Espera 3 segundos con la cerradura abierta. */

    poner_cerrada();                /* Cierra: 2 parpadeos rojos, LED rojo encendido y 0 grados. */
    printf("=== PRUEBA FINALIZADA ===\n"); /* Indica en monitor serie que termino la secuencia. */
}                                   /* Fin de app_main. */
