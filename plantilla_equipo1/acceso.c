/* Archivo: main/main.c */
/* Descripcion: Boton activo en nivel alto (1 = presionado para abrir, 0 = no presionado), delay extra de 3 s para leer y logica completa de cerradura. */

#include <stdio.h>                  /* Permite usar printf() para enviar mensajes por el monitor serie. */
#include "driver/gpio.h"            /* Controla los pines digitales (GPIO) de los LEDs y del boton. */
#include "driver/ledc.h"            /* Controla el modulo PWM (LEDC) para mover el servomotor. */
#include "freertos/FreeRTOS.h"      /* Definiciones base del sistema en tiempo real FreeRTOS. */
#include "freertos/task.h"          /* Permite usar vTaskDelay() y pdMS_TO_TICKS() para pausas en ms. */

#define PIN_LED_VERDE GPIO_NUM_26   /* Pin GPIO del LED verde (indica puerta ABIERTA). */
#define PIN_LED_ROJO  GPIO_NUM_27   /* Pin GPIO del LED rojo (indica puerta CERRADA). */
#define PIN_SERVO     GPIO_NUM_13   /* Pin GPIO de senal PWM para el servomotor. */
#define PIN_BOTON     GPIO_NUM_4   /* Pin GPIO del boton (cambia este numero si usas otro pin). */

static void esperar_ms(int ms)      /* Pausa la ejecucion durante "ms" milisegundos. */
{
    if (ms > 0) {                   /* Comprueba que el tiempo sea positivo antes de esperar. */
        vTaskDelay(pdMS_TO_TICKS((uint32_t)ms)); /* Convierte milisegundos a ticks de FreeRTOS y pausa la tarea. */
    }                               /* Fin del condicional if. */
}                                   /* Fin de esperar_ms. */

static void iniciar_leds(void)      /* Configura los pines del LED verde y del LED rojo como salidas. */
{
    printf("[INIT] Configurando LED verde (GPIO %d) y LED rojo (GPIO %d)...\n", (int)PIN_LED_VERDE, (int)PIN_LED_ROJO); /* Informa los pines de los LEDs. */

    gpio_reset_pin(PIN_LED_VERDE);  /* Restablece el pin del LED verde a su estado inicial. */
    gpio_set_direction(PIN_LED_VERDE, GPIO_MODE_OUTPUT); /* Configura el LED verde como salida digital. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde al inicio (0 = apagado). */

    gpio_reset_pin(PIN_LED_ROJO);   /* Restablece el pin del LED rojo a su estado inicial. */
    gpio_set_direction(PIN_LED_ROJO, GPIO_MODE_OUTPUT); /* Configura el LED rojo como salida digital. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo al inicio (0 = apagado). */

    printf("[INIT] LEDs listos.\n"); /* Confirma por monitor serie que los LEDs estan listos. */
}                                   /* Fin de iniciar_leds. */

static void iniciar_boton(void)     /* Configura el boton como entrada con pull-down para leer 1 al presionar (VCC). */
{
    gpio_reset_pin(PIN_BOTON);      /* Limpia configuracion previa del pin del boton. */
    gpio_set_direction(PIN_BOTON, GPIO_MODE_INPUT); /* Configura el pin del boton como entrada digital. */
    gpio_pullup_dis(PIN_BOTON);     /* Desactiva pull-up para que el pin no quede forzado en 1. */
    gpio_pulldown_en(PIN_BOTON);    /* Activa pull-down interna: sin presionar lee 0, al presionar a VCC lee 1. */
    printf("[INIT] Boton listo en GPIO %d (sin presionar = 0, presionado/VCC = 1).\n", (int)PIN_BOTON); /* Muestra la logica activa del boton. */
}                                   /* Fin de iniciar_boton. */

static int leer_boton(void)         /* Lee el boton: devuelve 1 si esta presionado (nivel alto) y 0 si no lo esta. */
{
    if (gpio_get_level(PIN_BOTON) == 1) { /* Al presionar el boton hacia VCC, el pin lee nivel alto (1). */
        return 1;                   /* Devuelve 1 (verdadero) cuando el boton esta presionado. */
    }                               /* Fin del if. */
    return 0;                       /* Devuelve 0 (falso) cuando el boton no esta presionado. */
}                                   /* Fin de leer_boton. */

static void iniciar_servo(void)     /* Configura el temporizador y canal PWM a 50 Hz para el servomotor. */
{
    ledc_timer_config_t timer_conf = { /* Estructura de configuracion del temporizador PWM. */
        .speed_mode = LEDC_LOW_SPEED_MODE, /* Modo de baja velocidad compatible con ESP32. */
        .duty_resolution = LEDC_TIMER_14_BIT, /* Resolucion de 14 bits (0 a 16383). */
        .timer_num = LEDC_TIMER_0,  /* Selecciona el temporizador 0. */
        .freq_hz = 50,              /* Frecuencia estandar de 50 Hz (periodo de 20 ms). */
        .clk_cfg = LEDC_AUTO_CLK    /* Seleccion automatica de reloj. */
    };                              /* Fin de timer_conf. */
    ledc_timer_config(&timer_conf); /* Aplica la configuracion del temporizador. */

    ledc_channel_config_t canal_conf = { /* Estructura de configuracion del canal PWM. */
        .gpio_num = PIN_SERVO,      /* Asigna el pin fisico del servo al canal PWM. */
        .speed_mode = LEDC_LOW_SPEED_MODE, /* Mismo modo de velocidad que el temporizador. */
        .channel = LEDC_CHANNEL_0,  /* Usa el canal PWM 0. */
        .timer_sel = LEDC_TIMER_0,  /* Vincula el canal al temporizador 0. */
        .duty = 0,                  /* Ciclo de trabajo inicial en 0. */
        .hpoint = 0                 /* Punto inicial del pulso en 0. */
    };                              /* Fin de canal_conf. */
    ledc_channel_config(&canal_conf); /* Aplica la configuracion del canal. */

    printf("[INIT] Servo listo en GPIO %d (PWM 50 Hz).\n", (int)PIN_SERVO); /* Informa que el servo quedo listo. */
}                                   /* Fin de iniciar_servo. */

static int grados_a_us(int angulo)  /* Convierte grados (0 a 180) a pulso en microsegundos (500 a 2500 us). */
{
    return 500 + angulo * 2000 / 180; /* Multiplica antes de dividir para evitar truncar a 0 en division entera. */
}                                   /* Fin de grados_a_us. */

static void mover_servo_grados(int angulo) /* Calcula los microsegundos, mueve el servo y lo imprime en serie. */
{
    int pulso_us = grados_a_us(angulo); /* Convierte los grados indicados a microsegundos. */
    uint32_t duty = (uint32_t)pulso_us * 16383U / 20000U; /* Convierte microsegundos a ciclo de trabajo de 14 bits. */
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty); /* Carga el ancho de pulso en el canal PWM. */
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0); /* Aplica el pulso en el pin del servo. */
    printf("[SERVO] Movido a %d grados (%d us).\n", angulo, pulso_us); /* Muestra angulo y pulso en monitor serie. */
}                                   /* Fin de mover_servo_grados. */

static void parpadear_verde_una_vez(void) /* Parpadea una vez el LED verde al abrir la cerradura. */
{
    printf("[LED] Parpadeo 1 del LED VERDE al abrir...\n"); /* Avisa el parpadeo del LED verde. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Enciende el LED verde. */
    esperar_ms(250);                /* Mantiene encendido 250 ms. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    esperar_ms(250);                /* Pausa 250 ms. */
}                                   /* Fin de parpadear_verde_una_vez. */

static void parpadear_rojo_dos_veces(void) /* Parpadea dos veces el LED rojo al cerrar la cerradura. */
{
    printf("[LED] Parpadeo 1 del LED ROJO al cerrar...\n"); /* Avisa primer parpadeo rojo. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Enciende el LED rojo (1er parpadeo). */
    esperar_ms(250);                /* Mantiene encendido 250 ms. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    esperar_ms(250);                /* Pausa 250 ms entre parpadeos. */

    printf("[LED] Parpadeo 2 del LED ROJO al cerrar...\n"); /* Avisa segundo parpadeo rojo. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Enciende el LED rojo (2do parpadeo). */
    esperar_ms(250);                /* Mantiene encendido 250 ms. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    esperar_ms(250);                /* Pausa 250 ms. */
}                                   /* Fin de parpadear_rojo_dos_veces. */

static void poner_abierta(void)     /* Abre: 1 parpadeo verde, deja verde ON y mueve servo a 90 grados ('A'). */
{
    char estado = 'A';              /* Estado de cerradura abierta ('A'). */
    printf("[ACCION] Abriendo cerradura...\n"); /* Informa por monitor serie que se abre la puerta. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    parpadear_verde_una_vez();      /* Parpadea el LED verde 1 vez. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Deja el LED verde encendido fijo. */
    mover_servo_grados(90);         /* Mueve el servo a 90 grados. */
    printf("[LED] LED VERDE encendido fijo | LED ROJO apagado.\n"); /* Confirma estado de LEDs. */
    printf("[ESTADO] Cerradura en '%c' (ABIERTA) - 90 grados.\n\n", estado); /* Muestra estado abierto. */
}                                   /* Fin de poner_abierta. */

static void poner_cerrada(void)     /* Cierra: 2 parpadeos rojos, deja rojo ON y mueve servo a 0 grados ('C'). */
{
    char estado = 'C';              /* Estado de cerradura cerrada ('C'). */
    printf("[ACCION] Cerrando cerradura...\n"); /* Informa por monitor serie que se cierra la puerta. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    parpadear_rojo_dos_veces();     /* Parpadea el LED rojo 2 veces. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Deja el LED rojo encendido fijo. */
    mover_servo_grados(0);          /* Mueve el servo a 0 grados. */
    printf("[LED] LED ROJO encendido fijo | LED VERDE apagado.\n"); /* Confirma estado de LEDs. */
    printf("[ESTADO] Cerradura en '%c' (CERRADA) - 0 grados.\n\n", estado); /* Muestra estado cerrado. */
}                                   /* Fin de poner_cerrada. */

void app_main(void)                 /* Funcion principal donde arranca el programa en ESP-IDF. */
{
    /* --- Declaracion de variables al inicio del bloque (regla C89) --- */
    int sistema_activo = 1;         /* 1 = sistema activo, 0 = sistema inactivo. */
    int hora_simulada = 14;         /* Hora simulada del dia (0 a 23); en horario valido de 7 a 21. */
    int en_horario = 0;             /* 1 si hora_simulada esta entre 7 y 21, 0 si esta fuera. */
    int boton_presionado = 0;       /* 1 si el boton esta presionado (nivel 1), 0 si no lo esta. */
    int acceso = 0;                 /* 1 solo si sistema_activo, en_horario y boton_presionado valen 1. */

    printf("=== CERRADURA NFC: MISION 5 ===\n"); /* Letrero inicial al encender la placa. */
    iniciar_leds();                 /* Configura LED verde y LED rojo. */
    iniciar_boton();                /* Configura el boton con pull-down (1 = presionado). */
    iniciar_servo();                /* Configura el servo PWM. */

    /* --- Delay extra de 3 segundos para leer el mensaje antes de poder activar el boton --- */
    printf("[AVISO] Lee este mensaje: el boton solo abrira si esta PRESIONADO (nivel 1).\n"); /* Instruccion clara en serie. */
    printf("[LECTURA] Esperando 3 segundos extra para que leas antes de habilitar el boton...\n"); /* Avisa la pausa de lectura. */
    esperar_ms(3000);               /* Pausa de 3 segundos (3000 ms) para leer el mensaje. */

    /* --- Ventana de 3 segundos para presionar el boton --- */
    printf("[MISION 5] Boton habilitado: tienes 3 segundos para presionar y mantener presionado el boton...\n"); /* Avisa ventana de activacion. */
    esperar_ms(3000);               /* Pausa de 3 segundos (3000 ms) para que el usuario presione el boton. */

    /* --- Lectura del boton y evaluacion de condiciones --- */
    boton_presionado = leer_boton(); /* Lee 1 si esta presionado o 0 si no esta presionado. */
    en_horario = (hora_simulada >= 7 && hora_simulada <= 21) ? 1 : 0; /* Evalua si esta entre las 7 y las 21 horas. */
    acceso = (sistema_activo == 1 && en_horario == 1 && boton_presionado == 1) ? 1 : 0; /* Requiere boton presionado (1) y demas condiciones. */

    printf("[DATOS] sistemaActivo    = %d\n", sistema_activo); /* Imprime estado del sistema. */
    printf("[DATOS] hora_simulada    = %d\n", hora_simulada); /* Imprime hora simulada. */
    printf("[DATOS] enHorario        = %d\n", en_horario); /* Imprime si esta en horario. */
    printf("[DATOS] botonPresionado  = %d\n", boton_presionado); /* Imprime 1 si se presiono, 0 si no. */
    printf("[RESULTADO] acceso       = %d\n\n", acceso); /* Imprime el valor final de acceso (1 o 0). */

    /* --- Accion segun el resultado de acceso --- */
    if (acceso == 1) {              /* Si el boton fue presionado y se cumplen las condiciones: */
        printf("[ACCESO] Boton presionado y condiciones validas: ABRIENDO cerradura.\n"); /* Informa apertura en serie. */
        poner_abierta();            /* Parpadea verde 1 vez, deja verde ON y mueve servo a 90 grados. */
        esperar_ms(3000);           /* Mantiene abierta 3 segundos. */
        poner_cerrada();            /* Parpadea rojo 2 veces, deja rojo ON y regresa servo a 0 grados. */
    } else {                        /* Si el boton NO se presiono (0) o no se cumplio alguna condicion: */
        printf("[ACCESO] No presionado o condicion no cumplida: SE MANTIENE CERRADA.\n"); /* Informa que sigue cerrada. */
        poner_cerrada();            /* Asegura estado cerrado (2 parpadeos rojos, rojo ON y servo a 0 grados). */
    }                               /* Fin del condicional if / else. */

    printf("=== FIN DE LA EJECUCION ===\n"); /* Mensaje final en el monitor serie. */
}                                   /* Fin de app_main. */
