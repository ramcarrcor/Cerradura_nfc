/* Archivo: main/main.c */
/*
 * Archivo:     acceso.c
 * Equipo:      Equipo 1 Julio Acosta Fierro, Jovany Othoniel Islas Barriga, Sergio Alexander Martinez Cordova
 */
/* Descripcion: Mision 10 (version 1.0) en ESP-IDF: barra con for anidados y porcentaje al abrir, alarma de 3x3 destellos rapidos antes del bloqueo, cuenta regresiva 10..1 y clave de pulsos. */

#include <stdio.h>                  /* Permite usar printf() y fflush(stdout) para mostrar texto inmediato en el monitor serie. */
#include "driver/gpio.h"            /* Controla los pines digitales (GPIO) para LEDs y boton. */
#include "driver/ledc.h"            /* Controla el modulo PWM (LEDC) para mover el servomotor. */
#include "esp_timer.h"              /* Permite leer el tiempo transcurrido desde el arranque (equivalente a tiempoMs()). */
#include "freertos/FreeRTOS.h"      /* Definiciones base del sistema en tiempo real FreeRTOS. */
#include "freertos/task.h"          /* Permite usar vTaskDelay() y pdMS_TO_TICKS() para pausas en ms. */

#define PIN_LED_VERDE GPIO_NUM_25   /* Pin GPIO del LED verde (indica puerta ABIERTA). */
#define PIN_LED_ROJO  GPIO_NUM_32   /* Pin GPIO del LED rojo (indica puerta CERRADA / fallo / alarma / bloqueo). */
#define PIN_SERVO     GPIO_NUM_18   /* Pin GPIO de senal PWM para el servomotor. */
#define PIN_BOTON     GPIO_NUM_27   /* Pin GPIO del boton (activo en nivel alto: 1 = presionado, 0 = suelto). */

#define CLAVE_PULSOS       3        /* Cantidad de pulsaciones requeridas para abrir la cerradura. */
#define VENTANA_CLAVE_MS   3000L    /* Duracion en ms de la ventana para completar la clave (3 segundos). */
#define SEGUNDOS_BLOQUEO   10       /* Segundos de bloqueo tras 3 fallos seguidos (cuenta regresiva de 10 a 1). */

#define PASO_GRADOS        10       /* Incremento/decremento escalonado del servo en cada paso (10 grados). */
#define PAUSA_ABRIR_MS     40       /* Pausa por paso al abrir (0 -> 90 deg). */
#define PAUSA_CERRAR_MS    90       /* Pausa por paso al cerrar (90 -> 0 deg), mas lenta que al abrir. */

#define RONDAS_ALARMA      3        /* Numero de rondas de la alarma previa al bloqueo (3 rondas). */
#define DESTELLOS_RONDA    3        /* Numero de destellos rapidos por ronda de alarma (3 destellos). */
#define PAUSA_ALARMA_MS    80       /* Duracion en ms de cada encendido/apagado del destello rapido de alarma. */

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

static int grados_a_us(int angulo)  /* Convierte grados (0 a 180) a pulso en microsegundos (500 a 2500 us). */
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

static void barrido_abrir_suave_con_barra(void) /* Paso 1 + reto opcional: mueve de 0 a 90 deg e imprime barra con # y porcentaje. */
{
    int angulo = 0;                 /* Angulo actual en el ciclo externo (declarado al inicio del bloque). */
    int bloques = 0;                /* Cantidad de '#' a dibujar para el angulo actual (angulo / 10). */
    int b = 0;                      /* Contador del ciclo interno que imprime cada '#'. */
    int porcentaje = 0;             /* Porcentaje de apertura alcanzado (0% en 0 deg hasta 100% en 90 deg). */

    printf("[SERVO] Apertura suave con barra de progreso (0 -> 90 deg):\n"); /* Encabezado de la barra al abrir. */
    fflush(stdout);                 /* Muestra el encabezado de inmediato. */

    for (angulo = 0; angulo <= 90; angulo += PASO_GRADOS) { /* Ciclo externo: recorre angulos de 0 a 90 de 10 en 10. */
        aplicar_pulso_servo(angulo); /* Mueve el servo al angulo actual. */
        bloques = angulo / 10;      /* Calcula cuantos '#' corresponden al angulo actual (0 a 9). */
        porcentaje = angulo * 100 / 90; /* Calcula porcentaje de apertura (multiplica antes de dividir). */

        printf("  %2d deg: ", angulo); /* Imprime el angulo antes de los caracteres '#'. */
        for (b = 0; b < bloques; b++) { /* Ciclo interno: da "bloques" vueltas por cada vuelta del ciclo externo. */
            printf("#");            /* Imprime un bloque '#' por cada 10 grados. */
        }                           /* Fin del ciclo interno de '#'. */
        printf(" %3d%%\n", porcentaje); /* Reto opcional: imprime el porcentaje al final de la barra. */
        fflush(stdout);             /* Fuerza a que la barra crezca al instante en el monitor serie. */

        esperar_ms(PAUSA_ABRIR_MS); /* Pausa corta entre pasos para movimiento escalonado visible. */
    }                               /* Fin del ciclo externo de apertura. */
}                                   /* Fin de barrido_abrir_suave_con_barra. */

static void barrido_cerrar_suave(void) /* Mueve el servo de 90 a 0 grados de 10 en 10 con cierre mas lento. */
{
    int angulo = 90;                /* Angulo inicial del cierre suave (declarado al inicio del bloque). */
    printf("[SERVO] Cierre suave (90 -> 0 deg, pausa %d ms por paso)...\n", PAUSA_CERRAR_MS); /* Avisa cierre suave. */
    fflush(stdout);                 /* Imprime el aviso de inmediato. */

    for (angulo = 90; angulo >= 0; angulo -= PASO_GRADOS) { /* Retrocede de 90 a 0 grados restando 10. */
        aplicar_pulso_servo(angulo); /* Mueve el servo al angulo actual. */
        printf("  -> Angulo: %2d deg (%d us)\n", angulo, grados_a_us(angulo)); /* Muestra avance del cierre. */
        fflush(stdout);             /* Imprime cada paso de inmediato. */
        esperar_ms(PAUSA_CERRAR_MS); /* Pausa mayor para que el cierre sea mas lento que la apertura. */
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

static void poner_abierta_suave(void) /* Abre con 1 parpadeo verde, barra de progreso suave a 90 deg y deja LED verde ON ('A'). */
{
    char estado = 'A';              /* Estado de cerradura abierta ('A'). */
    printf("[ACCION] Abriendo cerradura (v1.0)...\n"); /* Informa apertura. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga el LED rojo. */
    parpadear_verde_una_vez();      /* Parpadea el LED verde 1 vez. */
    barrido_abrir_suave_con_barra(); /* Barrido suave de 0 a 90 grados con barra y porcentaje. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Deja el LED verde encendido fijo indicando abierta. */
    printf("[ESTADO] Cerradura en '%c' (ABIERTA) - 90 grados, LED VERDE encendido.\n\n", estado); /* Muestra estado abierto. */
    fflush(stdout);                 /* Imprime el estado de inmediato. */
}                                   /* Fin de poner_abierta_suave. */

static void poner_cerrada_suave(void) /* Cierra con 2 parpadeos rojos, barrido suave a 0 deg y deja LED rojo ON ('C'). */
{
    char estado = 'C';              /* Estado de cerradura cerrada ('C'). */
    printf("[ACCION] Cerrando cerradura (v1.0)...\n"); /* Informa cierre. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    parpadear_rojo_dos_veces();     /* Parpadea el LED rojo 2 veces. */
    barrido_cerrar_suave();         /* Barrido suave mas lento de 90 a 0 grados. */
    gpio_set_level(PIN_LED_ROJO, 1);  /* Deja el LED rojo encendido fijo indicando cerrada. */
    printf("[ESTADO] Cerradura en '%c' (CERRADA) - 0 grados, LED ROJO encendido.\n\n", estado); /* Muestra estado cerrado. */
    fflush(stdout);                 /* Imprime el estado de inmediato. */
}                                   /* Fin de poner_cerrada_suave. */

static void ejecutar_alarma_y_bloqueo(void) /* Paso 2 y 3: 3 rondas de 3 destellos rapidos y luego cuenta regresiva 10..1. */
{
    int ronda = 0;                  /* Contador del ciclo externo de rondas de alarma (declarado al inicio del bloque). */
    int destello = 0;               /* Contador del ciclo interno de destellos rapidos por ronda. */
    int seg = 0;                    /* Contador de segundos para la cuenta regresiva de 10 a 1. */

    gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
    aplicar_pulso_servo(0);         /* Mantiene el servo en 0 grados (cerrada). */

    /* --- Paso 2: Alarma de 3 rondas de 3 destellos rapidos antes de la cuenta regresiva --- */
    printf("[ALARMA] 3 fallos seguidos! Activando alarma (%d rondas x %d destellos rapidos)...\n", RONDAS_ALARMA, DESTELLOS_RONDA); /* Avisa alarma. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (ronda = 1; ronda <= RONDAS_ALARMA; ronda++) { /* Ciclo externo: 3 rondas de alarma. */
        printf("  [ALARMA] Ronda %d/%d: ", ronda, RONDAS_ALARMA); /* Inicia linea de la ronda actual. */
        fflush(stdout);             /* Muestra la ronda al instante. */

        for (destello = 1; destello <= DESTELLOS_RONDA; destello++) { /* Ciclo interno: 3 destellos rapidos por ronda. */
            gpio_set_level(PIN_LED_ROJO, 1); /* Enciende el LED rojo para el destello rapido. */
            printf("!");            /* Marca visual rapida en el monitor serie. */
            fflush(stdout);         /* Imprime el destello de inmediato. */
            esperar_ms(PAUSA_ALARMA_MS); /* Pausa corta de destello rapido. */

            gpio_set_level(PIN_LED_ROJO, 0); /* Apaga el LED rojo entre destellos rapidos. */
            esperar_ms(PAUSA_ALARMA_MS); /* Pausa corta antes del siguiente destello. */
        }                           /* Fin del ciclo interno de destellos. */

        printf("\n");               /* Salto de linea al terminar la ronda. */
        fflush(stdout);             /* Muestra el salto de linea de inmediato. */
        esperar_ms(300);            /* Pausa entre rondas para distinguir cada ronda de 3 destellos. */
    }                               /* Fin del ciclo externo de rondas. */

    /* --- Paso 3: Cuenta regresiva de 10 a 1 durante el bloqueo --- */
    printf("[BLOQUEO] Iniciando cuenta regresiva de bloqueo (%d a 1):\n", SEGUNDOS_BLOQUEO); /* Avisa cuenta regresiva. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (seg = SEGUNDOS_BLOQUEO; seg >= 1; seg--) { /* Cuenta regresiva de 10 hasta 1. */
        gpio_set_level(PIN_LED_ROJO, 1); /* Enciende el LED rojo durante el segundo. */
        printf("[BLOQUEO] Restan %2d s...\n", seg); /* Imprime el segundo restante. */
        fflush(stdout);             /* Fuerza a que aparezca de inmediato en pantalla. */
        esperar_ms(500);            /* Mantiene encendido 500 ms. */

        gpio_set_level(PIN_LED_ROJO, 0); /* Apaga el LED rojo para parpadear cada segundo. */
        esperar_ms(500);            /* Pausa 500 ms completando 1 segundo por numero. */
    }                               /* Fin del for de cuenta regresiva. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Deja el LED rojo encendido al finalizar el bloqueo. */
    printf("[BLOQUEO] Bloqueo finalizado. Cerradura lista nuevamente.\n\n"); /* Informa fin del bloqueo. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de ejecutar_alarma_y_bloqueo. */

void app_main(void)                 /* Funcion principal donde arranca el programa en ESP-IDF. */
{
    /* --- Declaracion de variables al inicio de app_main (regla C89) --- */
    int pulsos = 0;                 /* Contador de pulsaciones detectadas en la ventana de tiempo. */
    int fallos_seguidos = 0;        /* Contador de fallos consecutivos (al llegar a 3 dispara alarma y bloqueo). */
    long inicio = 0;                /* Instante en ms en que inicia la ventana de conteo de pulsos. */
    int boton_actual = 0;           /* Estado actual del boton (1 = presionado, 0 = suelto). */
    int boton_anterior = 0;         /* Estado anterior del boton para detectar flancos de subida. */

    printf("=== CERRADURA NFC v1.0 - MISION 10 (BARRA Y ALARMA) ===\n"); /* Letrero de version 1.0 al encender. */
    fflush(stdout);                 /* Muestra el letrero de inmediato. */

    iniciar_leds();                 /* Configura LED verde y LED rojo. */
    iniciar_boton();                /* Configura el boton. */
    iniciar_servo();                /* Configura el servomotor PWM. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Inicia con LED rojo encendido. */
    aplicar_pulso_servo(0);         /* Asegura posicion inicial en 0 grados. */

    while (1) {                     /* Bucle infinito: la cerradura permanece siempre activa. */
        pulsos = 0;                 /* Reinicia el contador de pulsaciones para el nuevo intento. */
        boton_anterior = 0;         /* Reinicia el estado previo del boton. */

        printf("[ESPERA] Presiona el boton para iniciar la clave de %d pulsaciones...\n", CLAVE_PULSOS); /* Indica como iniciar. */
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

        if (pulsos == CLAVE_PULSOS) { /* Si el numero de pulsos coincide con la clave (3): */
            fallos_seguidos = 0;    /* Un acierto reinicia el contador de fallos consecutivos a 0. */
            printf("[ACCESO] Clave correcta! Fallos seguidos reiniciados a 0.\n"); /* Confirma clave correcta. */
            fflush(stdout);         /* Imprime de inmediato. */
            poner_abierta_suave();  /* Parpadea verde 1 vez, dibuja barra con # y porcentaje a 90 deg y deja verde ON. */
            esperar_ms(3000);       /* Mantiene la puerta abierta 3 segundos. */
            poner_cerrada_suave();  /* Parpadea rojo 2 veces, cierra suavemente a 0 deg y deja rojo ON. */
        } else {                    /* Si no coincide con la clave: */
            fallos_seguidos++;      /* Suma 1 fallo consecutivo. */
            printf("[DENEGADO] Clave incorrecta (%d pulsos). Fallos seguidos: %d/3.\n\n", pulsos, fallos_seguidos); /* Informa fallo. */
            fflush(stdout);         /* Imprime de inmediato. */
            gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
            gpio_set_level(PIN_LED_ROJO, 1);  /* Mantiene LED rojo encendido. */
            aplicar_pulso_servo(0); /* Mantiene el servo en 0 grados. */

            if (fallos_seguidos >= 3) { /* Al tercer fallo seguido, dispara la alarma de 3x3 y la cuenta regresiva: */
                ejecutar_alarma_y_bloqueo(); /* Ejecuta alarma de 3 rondas de 3 destellos rapidos y cuenta regresiva 10..1. */
                fallos_seguidos = 0; /* Reinicia el contador de fallos tras completar el bloqueo. */
            }                       /* Fin del bloque de 3 fallos. */
        }                           /* Fin del if / else de clave. */
    }                               /* Fin de while (1). */
}                                   /* Fin de app_main. */
