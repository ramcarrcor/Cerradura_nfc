/* Archivo: main/main.c */
/*
 * Archivo:     acceso.c
 * Equipo:      Equipo 1 Julio Acosta Fierro, Jovany Othoniel Islas Barriga, Sergio Alexander Martinez Cordova
 */
/* Descripcion: Mision 8 en ESP-IDF: clave de pulsos en 3 s con while y do-while, bloqueo de 10 s tras 3 fallos, LEDs y servo. */

#include <stdio.h>                  /* Permite usar printf() para mostrar mensajes en el monitor serie. */
#include "driver/gpio.h"            /* Controla pines digitales (GPIO) para LEDs y boton. */
#include "driver/ledc.h"            /* Controla el modulo PWM (LEDC) para mover el servomotor. */
#include "esp_timer.h"              /* Permite obtener el tiempo transcurrido en microsegundos (equivalente a tiempoMs()). */
#include "freertos/FreeRTOS.h"      /* Definiciones base del sistema operativo FreeRTOS. */
#include "freertos/task.h"          /* Permite usar vTaskDelay() y pdMS_TO_TICKS() para pausas en ms. */

#define PIN_LED_VERDE GPIO_NUM_26   /* Pin GPIO del LED verde (indica puerta ABIERTA). */
#define PIN_LED_ROJO  GPIO_NUM_27   /* Pin GPIO del LED rojo (indica puerta CERRADA / fallo / bloqueo). */
#define PIN_SERVO     GPIO_NUM_13   /* Pin GPIO de senal PWM para el servomotor. */
#define PIN_BOTON     GPIO_NUM_4   /* Pin GPIO del boton (activo en nivel alto: 1 = presionado, 0 = suelto). */

#define CLAVE_PULSOS       3        /* Reto opcional: cantidad de pulsaciones requeridas (cambia aqui para usar 4). */
#define VENTANA_CLAVE_MS   3000L    /* Duracion de la ventana en milisegundos para completar la clave (3 segundos). */
#define TIEMPO_BLOQUEO_MS  10000L   /* Duracion del bloqueo en milisegundos tras 3 fallos seguidos (10 segundos). */

static void esperar_ms(int ms)      /* Pausa la tarea actual durante "ms" milisegundos. */
{
    if (ms > 0) {                   /* Comprueba que el tiempo sea positivo antes de esperar. */
        vTaskDelay(pdMS_TO_TICKS((uint32_t)ms)); /* Convierte milisegundos a ticks de FreeRTOS y pausa. */
    }                               /* Fin del condicional if. */
}                                   /* Fin de esperar_ms. */

static long tiempo_ms(void)         /* Equivale a tiempoMs(): devuelve los milisegundos desde que arranco el ESP32. */
{
    return (long)(esp_timer_get_time() / 1000LL); /* Divide microsegundos entre 1000 para obtener milisegundos. */
}                                   /* Fin de tiempo_ms. */

static void iniciar_leds(void)      /* Configura los pines del LED verde y del LED rojo como salidas. */
{
    printf("[INIT] Configurando LED verde (GPIO %d) y LED rojo (GPIO %d)...\n", (int)PIN_LED_VERDE, (int)PIN_LED_ROJO); /* Avisa pines de LEDs. */

    gpio_reset_pin(PIN_LED_VERDE);  /* Restablece configuracion previa del pin del LED verde. */
    gpio_set_direction(PIN_LED_VERDE, GPIO_MODE_OUTPUT); /* Configura el LED verde como salida digital. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde al inicio (0 = apagado). */

    gpio_reset_pin(PIN_LED_ROJO);   /* Restablece configuracion previa del pin del LED rojo. */
    gpio_set_direction(PIN_LED_ROJO, GPIO_MODE_OUTPUT); /* Configura el LED rojo como salida digital. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo al inicio (0 = apagado). */

    printf("[INIT] LEDs listos.\n"); /* Confirma que los LEDs estan listos. */
}                                   /* Fin de iniciar_leds. */

static void iniciar_boton(void)     /* Configura el boton con pull-down interna (1 = presionado a VCC, 0 = suelto). */
{
    gpio_reset_pin(PIN_BOTON);      /* Limpia configuracion previa del pin del boton. */
    gpio_set_direction(PIN_BOTON, GPIO_MODE_INPUT); /* Configura el boton como entrada digital. */
    gpio_pullup_dis(PIN_BOTON);     /* Desactiva pull-up interna. */
    gpio_pulldown_en(PIN_BOTON);    /* Activa pull-down interna para leer 0 en reposo y 1 al presionar. */
    printf("[INIT] Boton listo en GPIO %d (1 = presionado, 0 = suelto).\n", (int)PIN_BOTON); /* Muestra estado del boton. */
}                                   /* Fin de iniciar_boton. */

static int leer_boton(void)         /* Lee el boton: devuelve 1 si esta presionado o 0 si esta suelto. */
{
    if (gpio_get_level(PIN_BOTON) == 1) { /* Nivel alto (1) indica boton presionado. */
        return 1;                   /* Devuelve 1 cuando esta presionado. */
    }                               /* Fin del if. */
    return 0;                       /* Devuelve 0 cuando esta suelto. */
}                                   /* Fin de leer_boton. */

static void iniciar_servo(void)     /* Configura el canal PWM a 50 Hz para el servomotor. */
{
    ledc_timer_config_t timer_conf = { /* Estructura de configuracion del temporizador PWM. */
        .speed_mode = LEDC_LOW_SPEED_MODE, /* Modo de baja velocidad compatible con ESP32. */
        .duty_resolution = LEDC_TIMER_14_BIT, /* Resolucion de 14 bits (0 a 16383). */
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
        .duty = 0,                  /* Ciclo de trabajo inicial en 0. */
        .hpoint = 0                 /* Punto inicial del pulso en 0. */
    };                              /* Fin de canal_conf. */
    ledc_channel_config(&canal_conf); /* Aplica la configuracion del canal. */

    printf("[INIT] Servo listo en GPIO %d (PWM 50 Hz).\n", (int)PIN_SERVO); /* Informa que el servo esta listo. */
}                                   /* Fin de iniciar_servo. */

static int grados_a_us(int angulo)  /* Convierte grados (0 a 180) a pulso en microsegundos (500 a 2500 us). */
{
    return 500 + angulo * 2000 / 180; /* Multiplica antes de dividir para evitar perder precision en division entera. */
}                                   /* Fin de grados_a_us. */

static void mover_servo_grados(int angulo) /* Mueve el servo al angulo dado y lo muestra en monitor serie. */
{
    int pulso_us = grados_a_us(angulo); /* Calcula microsegundos correspondientes al angulo. */
    uint32_t duty = (uint32_t)pulso_us * 16383U / 20000U; /* Convierte microsegundos a ciclo de trabajo de 14 bits. */
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty); /* Carga el ancho de pulso en el canal PWM. */
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0); /* Aplica el pulso en el pin del servo. */
    printf("[SERVO] Movido a %d grados (%d us).\n", angulo, pulso_us); /* Muestra angulo y pulso en serie. */
}                                   /* Fin de mover_servo_grados. */

static void parpadear_verde_una_vez(void) /* Parpadea una vez el LED verde al abrir la cerradura. */
{
    printf("[LED] Parpadeo 1 del LED VERDE al abrir...\n"); /* Avisa el parpadeo verde. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Enciende el LED verde. */
    esperar_ms(250);                /* Espera 250 ms encendido. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    esperar_ms(250);                /* Espera 250 ms apagado. */
}                                   /* Fin de parpadear_verde_una_vez. */

static void parpadear_rojo_dos_veces(void) /* Parpadea dos veces el LED rojo al cerrar la cerradura. */
{
    printf("[LED] Parpadeo 1 del LED ROJO al cerrar...\n"); /* Avisa primer parpadeo rojo. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Enciende el LED rojo (1er parpadeo). */
    esperar_ms(250);                /* Espera 250 ms encendido. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    esperar_ms(250);                /* Espera 250 ms entre parpadeos. */

    printf("[LED] Parpadeo 2 del LED ROJO al cerrar...\n"); /* Avisa segundo parpadeo rojo. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Enciende el LED rojo (2do parpadeo). */
    esperar_ms(250);                /* Espera 250 ms encendido. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    esperar_ms(250);                /* Espera 250 ms apagado. */
}                                   /* Fin de parpadear_rojo_dos_veces. */

static void poner_abierta(void)     /* Abre: 1 parpadeo verde, deja verde ON y mueve servo a 90 grados ('A'). */
{
    char estado = 'A';              /* Estado de cerradura abierta ('A'). */
    printf("[ACCION] Abriendo cerradura...\n"); /* Informa apertura. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    parpadear_verde_una_vez();      /* Parpadea el LED verde 1 vez. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Deja el LED verde encendido fijo. */
    mover_servo_grados(90);         /* Mueve el servo a 90 grados. */
    printf("[ESTADO] Cerradura en '%c' (ABIERTA) - 90 grados.\n\n", estado); /* Muestra estado abierto. */
}                                   /* Fin de poner_abierta. */

static void poner_cerrada(void)     /* Cierra: 2 parpadeos rojos, deja rojo ON y mueve servo a 0 grados ('C'). */
{
    char estado = 'C';              /* Estado de cerradura cerrada ('C'). */
    printf("[ACCION] Cerrando cerradura...\n"); /* Informa cierre. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    parpadear_rojo_dos_veces();     /* Parpadea el LED rojo 2 veces. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Deja el LED rojo encendido fijo. */
    mover_servo_grados(0);          /* Mueve el servo a 0 grados. */
    printf("[ESTADO] Cerradura en '%c' (CERRADA) - 0 grados.\n\n", estado); /* Muestra estado cerrado. */
}                                   /* Fin de poner_cerrada. */

void app_main(void)                 /* Funcion principal donde arranca el programa en ESP-IDF. */
{
    /* --- Declaracion de variables al inicio de app_main (regla C89) --- */
    int pulsos = 0;                 /* Contador de pulsaciones detectadas en el intento actual. */
    int fallos_seguidos = 0;        /* Contador de intentos fallidos consecutivos (se reinicia al acertar). */
    long inicio = 0;                /* Marca de tiempo en ms cuando inicia la ventana de 3 segundos. */
    int boton_actual = 0;           /* Lectura instantanea del boton (1 = presionado, 0 = suelto). */
    int boton_anterior = 0;         /* Lectura previa del boton para detectar flancos de subida. */

    printf("=== CERRADURA NFC: MISION 8 (CLAVE DE PULSOS) ===\n"); /* Letrero inicial al encender. */
    iniciar_leds();                 /* Inicializa LED verde y LED rojo. */
    iniciar_boton();                /* Inicializa el boton. */
    iniciar_servo();                /* Inicializa el servomotor PWM. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Inicia con LED rojo encendido y servo en 0 grados (cerrada). */
    mover_servo_grados(0);          /* Asegura posicion inicial de 0 grados. */

    /* --- Paso 1: Envolver todo en while (1) para que la cerradura nunca se apague --- */
    while (1) {                     /* Bucle infinito: la cerradura permanece siempre atenta. */
        pulsos = 0;                 /* Reinicia el contador de pulsaciones para el nuevo intento. */
        boton_anterior = 0;         /* Reinicia el estado previo del boton. */

        printf("[ESPERA] Presiona el boton para iniciar la clave de %d pulsaciones...\n", CLAVE_PULSOS); /* Avisa que espera el primer pulso. */

        /* --- Paso 2: Con do-while, esperar la primera pulsacion y luego esperar a que suelten el boton --- */
        do {                        /* Repite hasta detectar que el boton fue presionado (nivel 1). */
            boton_actual = leer_boton(); /* Lee el estado actual del boton. */
            esperar_ms(20);         /* Pequena pausa para no saturar el procesador. */
        } while (boton_actual == 0); /* Continua esperando mientras el boton siga sin presionar (0). */

        esperar_ms(30);             /* Antirrebote breve tras detectar la pulsacion. */
        while (leer_boton() == 1) { /* Espera a que suelten el boton para no contar una pulsacion larga muchas veces. */
            esperar_ms(20);         /* Pausa corta mientras el boton sigue presionado. */
        }                           /* Fin de espera a soltar el boton. */
        esperar_ms(30);             /* Antirrebote breve tras soltar el boton. */

        pulsos = 1;                 /* La primera pulsacion ya ocurrio y fue soltada. */
        inicio = tiempo_ms();       /* Guarda el instante de inicio de la ventana de 3 segundos. */
        printf("[CLAVE] Pulso 1 detectado. Ventana de %ld ms iniciada...\n", VENTANA_CLAVE_MS); /* Avisa inicio de conteo. */

        /* --- Paso 3: Contar las pulsaciones restantes durante los 3 segundos siguientes --- */
        while ((tiempo_ms() - inicio) < VENTANA_CLAVE_MS) { /* Mientras no hayan pasado 3000 ms desde "inicio": */
            boton_actual = leer_boton(); /* Lee el estado actual del boton. */

            if (boton_actual == 1 && boton_anterior == 0) { /* Detecta una nueva pulsacion (flanco de 0 a 1). */
                esperar_ms(30);     /* Antirrebote para evitar lecturas falsas por contacto mecánico. */
                if (leer_boton() == 1) { /* Confirma que el boton sigue presionado. */
                    pulsos++;       /* Suma 1 al contador de pulsaciones. */
                    printf("[CLAVE] Pulso %d detectado (tiempo: %ld ms).\n", pulsos, tiempo_ms() - inicio); /* Muestra pulso y tiempo. */
                }                   /* Fin de confirmacion antirrebote. */
            }                       /* Fin de deteccion de nueva pulsacion. */

            boton_anterior = boton_actual; /* Guarda el estado actual para la siguiente iteracion. */
            esperar_ms(15);         /* Pausa corta de muestreo. */
        }                           /* Fin de la ventana de 3 segundos. */

        printf("[RESUMEN] Total de pulsaciones en la ventana: %d (requeridas: %d).\n", pulsos, CLAVE_PULSOS); /* Muestra conteo final. */

        /* --- Paso 4: Si fueron CLAVE_PULSOS (3), abrir; si no, sumar fallo y bloquear al 3er fallo seguido --- */
        if (pulsos == CLAVE_PULSOS) { /* Si el numero de pulsaciones coincide con la clave (3): */
            fallos_seguidos = 0;    /* Un acierto reinicia la cuenta de fallos consecutivos a 0. */
            printf("[ACCESO] Clave correcta (%d pulsos). Fallos seguidos reiniciados a 0.\n", pulsos); /* Confirma acierto. */
            poner_abierta();        /* Parpadea verde 1 vez, deja verde ON y mueve servo a 90 grados. */
            esperar_ms(3000);       /* Mantiene la puerta abierta 3 segundos. */
            poner_cerrada();        /* Parpadea rojo 2 veces, deja rojo ON y mueve servo a 0 grados. */
        } else {                    /* Si no fueron 3 pulsaciones (por ejemplo, 2 o 4): */
            fallos_seguidos++;      /* Suma 1 fallo consecutivo. */
            printf("[DENEGADO] Clave incorrecta (%d pulsos). Fallos seguidos: %d/3.\n", pulsos, fallos_seguidos); /* Informa fallo. */
            gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
            gpio_set_level(PIN_LED_ROJO, 1);  /* Mantiene LED rojo encendido. */
            mover_servo_grados(0);  /* Mantiene servo en 0 grados. */

            if (fallos_seguidos >= 3) { /* Al tercer fallo seguido, activa el bloqueo de 10 segundos: */
                printf("[BLOQUEO] 3 fallos seguidos alcanzados! Cerradura bloqueada por %ld ms (10 s) con LED ROJO encendido.\n", TIEMPO_BLOQUEO_MS); /* Avisa bloqueo. */
                gpio_set_level(PIN_LED_ROJO, 1); /* Deja el LED rojo encendido durante todo el bloqueo. */
                esperar_ms((int)TIEMPO_BLOQUEO_MS); /* Espera 10 segundos (10000 ms) bloqueada. */
                fallos_seguidos = 0; /* Reinicia el contador de fallos tras cumplir el bloqueo. */
                printf("[BLOQUEO] Bloqueo terminado. Contador de fallos reiniciado a 0.\n\n"); /* Informa fin del bloqueo. */
            }                       /* Fin del bloque de bloqueo por 3 fallos. */
        }                           /* Fin del if / else de validacion de clave. */
    }                               /* Fin de while (1). */
}                                   /* Fin de app_main. */
