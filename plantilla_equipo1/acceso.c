/* Archivo: main/main.c */
/*
 * Archivo:     acceso.c
 * Equipo:      Equipo 1 Julio Acosta Fierro, Jovany Othoniel Islas Barriga, Sergio Alexander Martinez Cordova
 */
/* Descripcion: Mision 9 en ESP-IDF: barrido suave del servo con for (0->90 y 90->0, cierre mas lento), cuenta regresiva 10..1 con parpadeo rojo y clave de pulsos. */

#include <stdio.h>                  /* Permite usar printf() y fflush(stdout) para mostrar texto inmediato en el monitor serie. */
#include "driver/gpio.h"            /* Controla los pines digitales (GPIO) para LEDs y boton. */
#include "driver/ledc.h"            /* Controla el modulo PWM (LEDC) para mover el servomotor. */
#include "esp_timer.h"              /* Permite leer el tiempo transcurrido desde el arranque (equivalente a tiempoMs()). */
#include "freertos/FreeRTOS.h"      /* Definiciones base del sistema en tiempo real FreeRTOS. */
#include "freertos/task.h"          /* Permite usar vTaskDelay() y pdMS_TO_TICKS() para pausas en ms. */

#define PIN_LED_VERDE GPIO_NUM_26   /* Pin GPIO del LED verde (indica puerta ABIERTA). */
#define PIN_LED_ROJO  GPIO_NUM_27   /* Pin GPIO del LED rojo (indica puerta CERRADA / fallo / bloqueo). */
#define PIN_SERVO     GPIO_NUM_13   /* Pin GPIO de senal PWM para el servomotor. */
#define PIN_BOTON     GPIO_NUM_4   /* Pin GPIO del boton (activo en nivel alto: 1 = presionado, 0 = suelto). */

#define CLAVE_PULSOS       3        /* Cantidad de pulsaciones requeridas para abrir la cerradura. */
#define VENTANA_CLAVE_MS   3000L    /* Duracion en ms de la ventana para completar la clave (3 segundos). */
#define SEGUNDOS_BLOQUEO   10       /* Segundos de bloqueo tras 3 fallos seguidos (cuenta regresiva de 10 a 1). */

#define PASO_GRADOS        10       /* Incremento/decremento escalonado del servo en cada paso del for (10 grados). */
#define PAUSA_ABRIR_MS     40       /* Pausa por paso al abrir (0 -> 90 deg): mas rapida. */
#define PAUSA_CERRAR_MS    90       /* Reto opcional: pausa por paso al cerrar (90 -> 0 deg), mayor para cierre mas lento. */

static void esperar_ms(int ms)      /* Pausa la ejecucion durante "ms" milisegundos. */
{
    if (ms > 0) {                   /* Comprueba que el tiempo sea positivo antes de pausar. */
        vTaskDelay(pdMS_TO_TICKS((uint32_t)ms)); /* Convierte milisegundos a ticks de FreeRTOS y pausa la tarea. */
    }                               /* Fin del condicional if. */
}                                   /* Fin de esperar_ms. */

static long tiempo_ms(void)         /* Equivale a tiempoMs(): devuelve los milisegundos desde el encendido. */
{
    return (long)(esp_timer_get_time() / 1000LL); /* Convierte microsegundos a milisegundos. */
}                                   /* Fin de tiempo_ms. */

static void iniciar_leds(void)      /* Configura los pines del LED verde y del LED rojo como salidas digitales. */
{
    printf("[INIT] Configurando LED verde (GPIO %d) y LED rojo (GPIO %d)...\n", (int)PIN_LED_VERDE, (int)PIN_LED_ROJO); /* Informa pines de LEDs. */
    fflush(stdout);                 /* Fuerza la salida inmediata del mensaje en el monitor serie. */

    gpio_reset_pin(PIN_LED_VERDE);  /* Restablece configuracion previa del pin del LED verde. */
    gpio_set_direction(PIN_LED_VERDE, GPIO_MODE_OUTPUT); /* Configura el LED verde como salida. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde al inicio. */

    gpio_reset_pin(PIN_LED_ROJO);   /* Restablece configuracion previa del pin del LED rojo. */
    gpio_set_direction(PIN_LED_ROJO, GPIO_MODE_OUTPUT); /* Configura el LED rojo como salida. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo al inicio. */

    printf("[INIT] LEDs listos.\n"); /* Confirma que los LEDs quedaron listos. */
    fflush(stdout);                 /* Muestra el mensaje de inmediato. */
}                                   /* Fin de iniciar_leds. */

static void iniciar_boton(void)     /* Configura el boton con pull-down interna (1 = presionado a VCC, 0 = suelto). */
{
    gpio_reset_pin(PIN_BOTON);      /* Limpia configuracion previa del pin del boton. */
    gpio_set_direction(PIN_BOTON, GPIO_MODE_INPUT); /* Configura el pin como entrada digital. */
    gpio_pullup_dis(PIN_BOTON);     /* Desactiva pull-up interna. */
    gpio_pulldown_en(PIN_BOTON);    /* Activa pull-down interna para leer 0 en reposo y 1 al presionar. */
    printf("[INIT] Boton listo en GPIO %d (1 = presionado, 0 = suelto).\n", (int)PIN_BOTON); /* Muestra estado del boton. */
    fflush(stdout);                 /* Asegura impresion inmediata. */
}                                   /* Fin de iniciar_boton. */

static int leer_boton(void)         /* Lee el boton: devuelve 1 si esta presionado (nivel 1) o 0 si esta suelto. */
{
    if (gpio_get_level(PIN_BOTON) == 1) { /* Nivel alto (1) significa boton presionado. */
        return 1;                   /* Devuelve 1 cuando esta presionado. */
    }                               /* Fin del if. */
    return 0;                       /* Devuelve 0 cuando esta suelto. */
}                                   /* Fin de leer_boton. */

static void iniciar_servo(void)     /* Configura el temporizador y canal PWM a 50 Hz para el servomotor. */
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
    fflush(stdout);                 /* Imprime de inmediato en monitor serie. */
}                                   /* Fin de iniciar_servo. */

static int grados_a_us(int angulo)  /* Convierte grados (0 a 180) a microsegundos (500 a 2500 us) usando la formula de la hora 4. */
{
    return 500 + angulo * 2000 / 180; /* Multiplica antes de dividir para evitar truncar a 0 en division entera. */
}                                   /* Fin de grados_a_us. */

static void aplicar_pulso_servo(int angulo) /* Envia al canal PWM el pulso correspondiente a "angulo". */
{
    int pulso_us = grados_a_us(angulo); /* Calcula los microsegundos del angulo. */
    uint32_t duty = (uint32_t)pulso_us * 16383U / 20000U; /* Convierte microsegundos a ciclo de trabajo de 14 bits. */
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty); /* Carga el pulso en el canal PWM. */
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0); /* Aplica la senal en el pin del servo. */
}                                   /* Fin de aplicar_pulso_servo. */

static void barrido_abrir_suave(void) /* Paso 1: mueve el servo de 0 a 90 grados de 10 en 10 con pausa corta. */
{
    int angulo = 0;                 /* Contador de angulo para el barrido de apertura (declarado al inicio del bloque). */
    printf("[SERVO] Barrido de apertura suave (0 -> 90 deg, paso %d deg, pausa %d ms)...\n", PASO_GRADOS, PAUSA_ABRIR_MS); /* Avisa inicio de apertura suave. */
    fflush(stdout);                 /* Muestra el aviso de inmediato. */

    for (angulo = 0; angulo <= 90; angulo += PASO_GRADOS) { /* Avanza de 0 a 90 grados sumando PASO_GRADOS (10). */
        aplicar_pulso_servo(angulo); /* Mueve el servo al angulo actual. */
        printf("  -> Angulo: %d deg (%d us)\n", angulo, grados_a_us(angulo)); /* Imprime cada paso del barrido. */
        fflush(stdout);             /* Fuerza a que cada paso aparezca de inmediato en pantalla. */
        esperar_ms(PAUSA_ABRIR_MS); /* Pausa corta entre cada paso para que el movimiento sea escalonado y visible. */
    }                               /* Fin del for de apertura. */
}                                   /* Fin de barrido_abrir_suave. */

static void barrido_cerrar_suave(void) /* Paso 2 + reto opcional: mueve de 90 a 0 grados de 10 en 10 mas lento que al abrir. */
{
    int angulo = 90;                /* Contador de angulo para el barrido de cierre (declarado al inicio del bloque). */
    printf("[SERVO] Barrido de cierre suave mas lento (90 -> 0 deg, paso %d deg, pausa %d ms)...\n", PASO_GRADOS, PAUSA_CERRAR_MS); /* Avisa cierre suave mas lento. */
    fflush(stdout);                 /* Muestra el aviso de inmediato. */

    for (angulo = 90; angulo >= 0; angulo -= PASO_GRADOS) { /* Retrocede de 90 a 0 grados restando PASO_GRADOS (10). */
        aplicar_pulso_servo(angulo); /* Mueve el servo al angulo actual. */
        printf("  -> Angulo: %d deg (%d us)\n", angulo, grados_a_us(angulo)); /* Imprime cada paso del cierre. */
        fflush(stdout);             /* Fuerza a que cada paso aparezca de inmediato en pantalla. */
        esperar_ms(PAUSA_CERRAR_MS); /* Pausa mayor que al abrir para hacer el cierre mas lento. */
    }                               /* Fin del for de cierre. */
}                                   /* Fin de barrido_cerrar_suave. */

static void parpadear_verde_una_vez(void) /* Parpadea una vez el LED verde al abrir la cerradura. */
{
    printf("[LED] Parpadeo 1 del LED VERDE al abrir...\n"); /* Avisa el parpadeo verde. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Enciende el LED verde. */
    esperar_ms(250);                /* Espera 250 ms encendido. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    esperar_ms(250);                /* Espera 250 ms apagado. */
}                                   /* Fin de parpadear_verde_una_vez. */

static void parpadear_rojo_dos_veces(void) /* Parpadea dos veces el LED rojo al cerrar la cerradura. */
{
    printf("[LED] Parpadeo 1 del LED ROJO al cerrar...\n"); /* Avisa primer parpadeo rojo. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Enciende el LED rojo (1er parpadeo). */
    esperar_ms(250);                /* Espera 250 ms encendido. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    esperar_ms(250);                /* Espera 250 ms entre parpadeos. */

    printf("[LED] Parpadeo 2 del LED ROJO al cerrar...\n"); /* Avisa segundo parpadeo rojo. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Enciende el LED rojo (2do parpadeo). */
    esperar_ms(250);                /* Espera 250 ms encendido. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    esperar_ms(250);                /* Espera 250 ms apagado. */
}                                   /* Fin de parpadear_rojo_dos_veces. */

static void poner_abierta_suave(void) /* Abre con 1 parpadeo verde, barrido suave a 90 deg y deja LED verde encendido ('A'). */
{
    char estado = 'A';              /* Estado de cerradura abierta ('A'). */
    printf("[ACCION] Abriendo cerradura de forma suave...\n"); /* Informa apertura suave. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    parpadear_verde_una_vez();      /* Parpadea el LED verde 1 vez. */
    barrido_abrir_suave();          /* Barrido suave de 0 a 90 grados. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Deja el LED verde encendido fijo indicando abierta. */
    printf("[ESTADO] Cerradura en '%c' (ABIERTA) - 90 grados, LED VERDE encendido.\n\n", estado); /* Muestra estado abierto. */
    fflush(stdout);                 /* Imprime el estado de inmediato. */
}                                   /* Fin de poner_abierta_suave. */

static void poner_cerrada_suave(void) /* Cierra con 2 parpadeos rojos, barrido suave lento a 0 deg y deja LED rojo encendido ('C'). */
{
    char estado = 'C';              /* Estado de cerradura cerrada ('C'). */
    printf("[ACCION] Cerrando cerradura de forma suave...\n"); /* Informa cierre suave. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    parpadear_rojo_dos_veces();     /* Parpadea el LED rojo 2 veces. */
    barrido_cerrar_suave();         /* Barrido suave mas lento de 90 a 0 grados. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Deja el LED rojo encendido fijo indicando cerrada. */
    printf("[ESTADO] Cerradura en '%c' (CERRADA) - 0 grados, LED ROJO encendido.\n\n", estado); /* Muestra estado cerrado. */
    fflush(stdout);                 /* Imprime el estado de inmediato. */
}                                   /* Fin de poner_cerrada_suave. */

static void ejecutar_bloqueo_con_cuenta_regresiva(void) /* Paso 3: cuenta regresiva de 10 a 1 parpadeando el LED rojo cada segundo. */
{
    int seg = 0;                    /* Contador de segundos para la cuenta regresiva (declarado al inicio del bloque). */
    printf("[BLOQUEO] 3 fallos seguidos! Bloqueo activado con cuenta regresiva:\n"); /* Avisa inicio del bloqueo. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado durante el bloqueo. */
    aplicar_pulso_servo(0);         /* Mantiene el servo en 0 grados (cerrada). */

    for (seg = SEGUNDOS_BLOQUEO; seg >= 1; seg--) { /* Cuenta regresiva de 10 hasta 1. */
        gpio_set_level(PIN_LED_ROJO, 1); /* Enciende el LED rojo durante la primera mitad del segundo. */
        printf("[BLOQUEO] Restan %2d s...\n", seg); /* Imprime el numero actual de la cuenta regresiva. */
        fflush(stdout);             /* Fuerza a que el numero aparezca de inmediato en pantalla. */
        esperar_ms(500);            /* Mantiene el LED rojo encendido 500 ms. */

        gpio_set_level(PIN_LED_ROJO, 0); /* Apaga el LED rojo durante la segunda mitad del segundo para parpadear. */
        esperar_ms(500);            /* Pausa 500 ms completando 1 segundo por cada numero de la cuenta regresiva. */
    }                               /* Fin del for de cuenta regresiva. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Deja el LED rojo encendido al terminar el bloqueo. */
    printf("[BLOQUEO] Cuenta regresiva terminada. Cerradura desbloqueada.\n\n"); /* Informa fin del bloqueo. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de ejecutar_bloqueo_con_cuenta_regresiva. */

void app_main(void)                 /* Funcion principal donde arranca el programa en ESP-IDF. */
{
    /* --- Declaracion de variables al inicio de app_main (regla C89) --- */
    int pulsos = 0;                 /* Contador de pulsaciones detectadas en la ventana de tiempo. */
    int fallos_seguidos = 0;        /* Contador de fallos consecutivos (al llegar a 3 activa el bloqueo). */
    long inicio = 0;                /* Instante en ms en que inicia la ventana de conteo de pulsos. */
    int boton_actual = 0;           /* Estado actual del boton (1 = presionado, 0 = suelto). */
    int boton_anterior = 0;         /* Estado anterior del boton para detectar nuevas pulsaciones. */

    printf("=== CERRADURA NFC: MISION 9 (MOVIMIENTO SUAVE) ===\n"); /* Letrero inicial al encender. */
    fflush(stdout);                 /* Muestra el letrero de inmediato. */

    iniciar_leds();                 /* Configura LED verde y LED rojo. */
    iniciar_boton();                /* Configura el boton. */
    iniciar_servo();                /* Configura el servomotor PWM. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Inicia con LED rojo encendido. */
    aplicar_pulso_servo(0);         /* Asegura posicion inicial en 0 grados. */

    while (1) {                     /* Bucle infinito: la cerradura permanece siempre activa. */
        pulsos = 0;                 /* Reinicia el contador de pulsaciones para el intento. */
        boton_anterior = 0;         /* Reinicia el estado previo del boton. */

        printf("[ESPERA] Presiona el boton para iniciar la clave de %d pulsaciones...\n", CLAVE_PULSOS); /* Indica como iniciar el intento. */
        fflush(stdout);             /* Muestra el mensaje de inmediato. */

        do {                        /* Espera hasta que el boton sea presionado (nivel 1). */
            boton_actual = leer_boton(); /* Lee el estado actual del boton. */
            esperar_ms(20);         /* Pausa corta para no saturar el CPU. */
        } while (boton_actual == 0); /* Repite mientras el boton siga sin presionar. */

        esperar_ms(30);             /* Antirrebote tras pulsar. */
        while (leer_boton() == 1) { /* Espera a que suelten el boton para no contar una pulsacion larga varias veces. */
            esperar_ms(20);         /* Pausa corta mientras sigue presionado. */
        }                           /* Fin de espera a soltar. */
        esperar_ms(30);             /* Antirrebote tras soltar. */

        pulsos = 1;                 /* Registra la primera pulsacion ya completada. */
        inicio = tiempo_ms();       /* Guarda el tiempo inicial de la ventana de 3 segundos. */
        printf("[CLAVE] Pulso 1 detectado. Ventana de %ld ms activa...\n", VENTANA_CLAVE_MS); /* Avisa inicio de ventana. */
        fflush(stdout);             /* Muestra el aviso de inmediato. */

        while ((tiempo_ms() - inicio) < VENTANA_CLAVE_MS) { /* Cuenta pulsaciones mientras dure la ventana de 3 segundos. */
            boton_actual = leer_boton(); /* Lee el boton en el instante actual. */

            if (boton_actual == 1 && boton_anterior == 0) { /* Detecta flanco de 0 a 1 (nueva pulsacion). */
                esperar_ms(30);     /* Antirrebote mecánico. */
                if (leer_boton() == 1) { /* Confirma que sigue presionado. */
                    pulsos++;       /* Incrementa el contador de pulsaciones. */
                    printf("[CLAVE] Pulso %d detectado (tiempo: %ld ms).\n", pulsos, tiempo_ms() - inicio); /* Muestra pulso y tiempo. */
                    fflush(stdout); /* Muestra el pulso de inmediato en pantalla. */
                }                   /* Fin de confirmacion antirrebote. */
            }                       /* Fin de deteccion de flanco. */

            boton_anterior = boton_actual; /* Actualiza el estado previo del boton. */
            esperar_ms(15);         /* Pausa breve de muestreo. */
        }                           /* Fin de la ventana de tiempo. */

        printf("[RESUMEN] Pulsaciones recibidas: %d (clave: %d).\n", pulsos, CLAVE_PULSOS); /* Muestra resumen del intento. */
        fflush(stdout);             /* Muestra el resumen de inmediato. */

        if (pulsos == CLAVE_PULSOS) { /* Si la cantidad de pulsos coincide con la clave (3): */
            fallos_seguidos = 0;    /* Un acierto reinicia el contador de fallos consecutivos a 0. */
            printf("[ACCESO] Clave correcta! Fallos seguidos reiniciados a 0.\n"); /* Confirma clave correcta. */
            fflush(stdout);         /* Imprime de inmediato. */
            poner_abierta_suave();  /* Parpadea verde 1 vez, barre suavemente de 0 a 90 deg y deja verde ON. */
            esperar_ms(3000);       /* Mantiene la puerta abierta 3 segundos. */
            poner_cerrada_suave();  /* Parpadea rojo 2 veces, barre suavemente mas lento de 90 a 0 deg y deja rojo ON. */
        } else {                    /* Si no coincide con la clave: */
            fallos_seguidos++;      /* Suma 1 fallo consecutivo. */
            printf("[DENEGADO] Clave incorrecta (%d pulsos). Fallos seguidos: %d/3.\n\n", pulsos, fallos_seguidos); /* Informa fallo. */
            fflush(stdout);         /* Imprime de inmediato. */
            gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
            gpio_set_level(PIN_LED_ROJO, 1);  /* Mantiene LED rojo encendido. */
            aplicar_pulso_servo(0); /* Mantiene el servo en 0 grados. */

            if (fallos_seguidos >= 3) { /* Al tercer fallo seguido, ejecuta el bloqueo con cuenta regresiva de 10 a 1: */
                ejecutar_bloqueo_con_cuenta_regresiva(); /* Muestra 10..1 con fflush(stdout) y parpadea el rojo. */
                fallos_seguidos = 0; /* Reinicia el contador de fallos tras cumplir el bloqueo. */
            }                       /* Fin del bloque de 3 fallos. */
        }                           /* Fin del if / else de clave. */
    }                               /* Fin de while (1). */
}                                   /* Fin de app_main. */
