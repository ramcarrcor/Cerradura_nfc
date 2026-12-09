/* Archivo: main/main.c */
/*Equipo 1 Julio Acosta Fierro, Jovany Othoniel Islas Barriga, Sergio Alexander Martinez Cordova*\
/* Descripcion: Mision 11 en ESP-IDF: version 1.0 ordenada en funciones sin parametros, con prototipos y fichas de documentacion. */

#include <stdio.h>                  /* Permite usar printf() y fflush(stdout) en el monitor serie. */
#include "driver/gpio.h"            /* Controla pines digitales (GPIO) para LEDs y boton. */
#include "driver/ledc.h"            /* Controla el modulo PWM (LEDC) para mover el servomotor. */
#include "esp_timer.h"              /* Permite leer el tiempo transcurrido desde el arranque (tiempoMs). */
#include "freertos/FreeRTOS.h"      /* Definiciones base del sistema en tiempo real FreeRTOS. */
#include "freertos/task.h"          /* Permite usar vTaskDelay() y pdMS_TO_TICKS() para pausas en ms. */

#define PIN_LED_VERDE GPIO_NUM_26   /* Pin GPIO del LED verde (indica puerta ABIERTA). */
#define PIN_LED_ROJO  GPIO_NUM_27   /* Pin GPIO del LED rojo (indica puerta CERRADA / fallo / alarma / bloqueo). */
#define PIN_SERVO     GPIO_NUM_13   /* Pin GPIO de senal PWM para el servomotor. */
#define PIN_BOTON     GPIO_NUM_4   /* Pin GPIO del boton (activo en nivel alto: 1 = presionado, 0 = suelto). */

#define CLAVE_PULSOS       3        /* Cantidad de pulsaciones requeridas para abrir la cerradura. */
#define VENTANA_CLAVE_MS   3000L    /* Duracion en ms de la ventana para completar la clave (3 segundos). */
#define SEGUNDOS_BLOQUEO   10       /* Segundos de bloqueo tras 3 fallos seguidos (cuenta regresiva 10 a 1). */

#define PASO_GRADOS        10       /* Incremento/decremento escalonado del servo en cada paso (10 grados). */
#define PAUSA_ABRIR_MS     40       /* Pausa por paso al abrir (0 -> 90 deg). */
#define PAUSA_CERRAR_MS    90       /* Pausa por paso al cerrar (90 -> 0 deg), mas lenta que al abrir. */

#define RONDAS_ALARMA      3        /* Numero de rondas de la alarma previa al bloqueo. */
#define DESTELLOS_RONDA    3        /* Numero de destellos rapidos por ronda de alarma. */
#define PAUSA_ALARMA_MS    80       /* Duracion en ms de cada encendido/apagado del destello rapido. */

/* ============================================================================
 * PROTOTIPOS DE FUNCIONES SIN PARAMETROS (ANTES DE app_main)
 * ============================================================================ */
static void mostrar_letrero_inicial(void);      /* Prototipo: imprime letrero y prepara hardware inicial. */
static void esperar_primera_pulsacion(void);    /* Prototipo: espera el primer pulso y a que suelten el boton. */
static void contar_pulsaciones_ventana(void);   /* Prototipo (reto opcional): cuenta pulsos en la ventana de 3 s. */
static void abrir_puerta(void);                 /* Prototipo: abre con parpadeo verde, barra con # y % y cierre suave. */
static void negar_acceso(void);                 /* Prototipo: registra fallo y dispara alarma y bloqueo al 3er fallo. */
static void bloquear_sistema(void);             /* Prototipo: ejecuta alarma 3x3 y cuenta regresiva de 10 a 1. */

static void esperar_ms(int ms);                 /* Prototipo auxiliar: pausa la tarea durante ms milisegundos. */
static long tiempo_ms(void);                    /* Prototipo auxiliar: devuelve milisegundos desde el arranque. */
static void iniciar_leds(void);                 /* Prototipo auxiliar: configura pines de LEDs verde y rojo. */
static void iniciar_boton(void);                /* Prototipo auxiliar: configura pin del boton con pull-down. */
static int leer_boton(void);                    /* Prototipo auxiliar: lee boton (1 presionado, 0 suelto). */
static void iniciar_servo(void);                /* Prototipo auxiliar: configura canal PWM a 50 Hz para servo. */
static int grados_a_us(int angulo);             /* Prototipo auxiliar: convierte grados (0..180) a us (500..2500). */
static void aplicar_pulso_servo(int angulo);    /* Prototipo auxiliar: envia pulso PWM al angulo indicado. */
static void barrido_abrir_suave_con_barra(void); /* Prototipo auxiliar: barre 0->90 deg dibujando barra con #. */
static void barrido_cerrar_suave(void);         /* Prototipo auxiliar: barre 90->0 deg mas lento que al abrir. */
static void parpadear_verde_una_vez(void);      /* Prototipo auxiliar: parpadea 1 vez el LED verde al abrir. */
static void parpadear_rojo_dos_veces(void);     /* Prototipo auxiliar: parpadea 2 veces el LED rojo al cerrar. */

/* Estado compartido entre funciones sin parametros (evita pasar argumentos). */
static int g_pulsos = 0;            /* Pulsos acumulados en el intento actual. */
static int g_fallos_seguidos = 0;   /* Fallos consecutivos acumulados hasta el momento. */

/* ============================================================================
 * FUNCION PRINCIPAL (SE LEE COMO UN INDICE, MENOS DE 30 LINEAS)
 * ============================================================================ */
void app_main(void)                 /* Punto de entrada principal en ESP-IDF. */
{
    mostrar_letrero_inicial();      /* 1. Muestra letrero inicial e inicializa perifericos. */

    while (1) {                     /* 2. Bucle infinito: la cerradura permanece siempre activa. */
        esperar_primera_pulsacion(); /* 3. Espera la primera pulsacion y a que suelten el boton. */
        contar_pulsaciones_ventana(); /* 4. Cuenta las pulsaciones durante la ventana de 3 segundos. */

        if (g_pulsos == CLAVE_PULSOS) { /* 5. Si la cantidad de pulsos coincide con la clave (3): */
            abrir_puerta();         /* 6. Abre suavemente con barra, espera y cierra suavemente. */
        } else {                    /* 7. Si no coincide con la clave: */
            negar_acceso();         /* 8. Suma fallo y, si llega a 3 seguidos, bloquea el sistema. */
        }                           /* Fin del condicional de validacion. */
    }                               /* Fin del bucle infinito while (1). */
}                                   /* Fin de app_main. */

/* ============================================================================
 * DEFINICIONES DE FUNCIONES PRINCIPALES CON SU FICHA DE DOCUMENTACION
 * ============================================================================ */

/*
 * Ficha de funcion: mostrar_letrero_inicial
 * Proposito : Imprime el encabezado v1.0, configura LEDs, boton y servo, y deja la cerradura cerrada en 0 deg.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Configura GPIOs/LEDC, enciende LED rojo, mueve servo a 0 deg y reinicia contadores globales.
 */
static void mostrar_letrero_inicial(void) /* Inicializa hardware y muestra el letrero de arranque. */
{
    g_pulsos = 0;                   /* Inicializa contador de pulsos en 0. */
    g_fallos_seguidos = 0;          /* Inicializa contador de fallos seguidos en 0. */

    printf("=== CERRADURA NFC v1.0 - MISION 11 (FUNCIONES) ===\n"); /* Letrero inicial al encender. */
    fflush(stdout);                 /* Imprime de inmediato en monitor serie. */

    iniciar_leds();                 /* Configura LED verde y LED rojo. */
    iniciar_boton();                /* Configura el boton. */
    iniciar_servo();                /* Configura el servomotor PWM. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Enciende LED rojo indicando estado inicial cerrado. */
    aplicar_pulso_servo(0);         /* Asegura posicion inicial en 0 grados. */
}                                   /* Fin de mostrar_letrero_inicial. */

/*
 * Ficha de funcion: esperar_primera_pulsacion
 * Proposito : Espera con do-while a que presionen el boton y luego espera a que lo suelten.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Deja g_pulsos = 1 al completar la primera pulsacion limpia.
 */
static void esperar_primera_pulsacion(void) /* Espera primer pulso y liberacion del boton. */
{
    int boton_actual = 0;           /* Lectura actual del boton (declarada al inicio del bloque). */

    g_pulsos = 0;                   /* Reinicia el contador antes de esperar el primer pulso. */
    printf("[ESPERA] Presiona el boton para iniciar la clave de %d pulsaciones...\n", CLAVE_PULSOS); /* Avisa espera. */
    fflush(stdout);                 /* Muestra el mensaje de inmediato. */

    do {                            /* Repite hasta detectar boton presionado (nivel 1). */
        boton_actual = leer_boton(); /* Lee el estado del boton. */
        esperar_ms(20);             /* Pausa breve para no saturar el CPU. */
    } while (boton_actual == 0);    /* Continua mientras el boton siga sin presionar (0). */

    esperar_ms(30);                 /* Antirrebote tras pulsar. */
    while (leer_boton() == 1) {     /* Espera a que suelten el boton para evitar contar una pulsacion larga varias veces. */
        esperar_ms(20);             /* Pausa corta mientras sigue presionado. */
    }                               /* Fin de espera a soltar. */
    esperar_ms(30);                 /* Antirrebote tras soltar. */

    g_pulsos = 1;                   /* Registra la primera pulsacion ya completada. */
}                                   /* Fin de esperar_primera_pulsacion. */

/*
 * Ficha de funcion: contar_pulsaciones_ventana
 * Proposito : Cuenta las pulsaciones restantes durante VENTANA_CLAVE_MS (3 segundos) desde el primer pulso.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Actualiza g_pulsos y muestra en serie cada pulsacion y el total recibido.
 */
static void contar_pulsaciones_ventana(void) /* Reto opcional: conteo de pulsos en la ventana de tiempo. */
{
    long inicio = tiempo_ms();      /* Marca de tiempo en ms al iniciar la ventana (declarada al inicio). */
    int boton_actual = 0;           /* Lectura actual del boton. */
    int boton_anterior = 0;         /* Lectura previa del boton para detectar flanco de subida. */

    printf("[CLAVE] Pulso 1 detectado. Ventana de %ld ms activa...\n", VENTANA_CLAVE_MS); /* Avisa inicio de conteo. */
    fflush(stdout);                 /* Imprime de inmediato. */

    while ((tiempo_ms() - inicio) < VENTANA_CLAVE_MS) { /* Mientras no venza la ventana de 3 segundos: */
        boton_actual = leer_boton(); /* Lee estado actual del boton. */

        if (boton_actual == 1 && boton_anterior == 0) { /* Detecta flanco de 0 a 1 (nueva pulsacion). */
            esperar_ms(30);         /* Antirrebote mecánico. */
            if (leer_boton() == 1) { /* Confirma que sigue presionado. */
                g_pulsos++;         /* Suma 1 pulsacion al contador global. */
                printf("[CLAVE] Pulso %d detectado (tiempo: %ld ms).\n", g_pulsos, tiempo_ms() - inicio); /* Informa pulso. */
                fflush(stdout);     /* Muestra el pulso de inmediato. */
            }                       /* Fin de confirmacion antirrebote. */
        }                           /* Fin de deteccion de flanco. */

        boton_anterior = boton_actual; /* Actualiza estado anterior. */
        esperar_ms(15);             /* Pausa corta de muestreo. */
    }                               /* Fin del bucle de ventana de tiempo. */

    printf("[RESUMEN] Pulsaciones recibidas: %d (clave: %d).\n", g_pulsos, CLAVE_PULSOS); /* Muestra resumen. */
    fflush(stdout);                 /* Muestra el resumen de inmediato. */
}                                   /* Fin de contar_pulsaciones_ventana. */

/*
 * Ficha de funcion: abrir_puerta
 * Proposito : Reinicia fallos, abre suavemente con barra de progreso, espera 3 s y cierra suavemente.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Cambia estado a 'A' y luego a 'C', controla LEDs y mueve el servo de 0 a 90 y de 90 a 0 deg.
 */
static void abrir_puerta(void)      /* Ejecuta la secuencia completa de apertura y cierre de la cerradura. */
{
    char estado = 'A';              /* Estado de apertura (declarada al inicio del bloque). */

    g_fallos_seguidos = 0;          /* Un acierto reinicia la cuenta de fallos consecutivos a 0. */
    printf("[ACCESO] Clave correcta! Fallos seguidos reiniciados a 0.\n"); /* Confirma clave correcta. */
    fflush(stdout);                 /* Imprime de inmediato. */

    printf("[ACCION] Abriendo cerradura (v1.0)...\n"); /* Informa apertura. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_ROJO, 0); /* Apaga el LED rojo. */
    parpadear_verde_una_vez();      /* Parpadea el LED verde 1 vez. */
    barrido_abrir_suave_con_barra(); /* Barrido suave de 0 a 90 deg con barra y porcentaje. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Deja el LED verde encendido fijo. */
    printf("[ESTADO] Cerradura en '%c' (ABIERTA) - 90 grados, LED VERDE encendido.\n\n", estado); /* Muestra estado abierto. */
    fflush(stdout);                 /* Imprime de inmediato. */

    esperar_ms(3000);               /* Mantiene la puerta abierta 3 segundos. */

    estado = 'C';                   /* Actualiza estado a cerrada ('C'). */
    printf("[ACCION] Cerrando cerradura (v1.0)...\n"); /* Informa cierre. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    parpadear_rojo_dos_veces();     /* Parpadea el LED rojo 2 veces. */
    barrido_cerrar_suave();         /* Barrido suave mas lento de 90 a 0 deg. */
    gpio_set_level(PIN_LED_ROJO, 1); /* Deja el LED rojo encendido fijo. */
    printf("[ESTADO] Cerradura en '%c' (CERRADA) - 0 grados, LED ROJO encendido.\n\n", estado); /* Muestra estado cerrado. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de abrir_puerta. */

/*
 * Ficha de funcion: negar_acceso
 * Proposito : Suma un fallo consecutivo, mantiene cerrada la puerta y activa el bloqueo al tercer fallo.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Incrementa g_fallos_seguidos, deja LED rojo ON y llama a bloquear_sistema() si llega a 3.
 */
static void negar_acceso(void)      /* Gestiona un intento fallido y el disparo del bloqueo tras 3 fallos. */
{
    g_fallos_seguidos++;            /* Suma 1 fallo consecutivo. */
    printf("[DENEGADO] Clave incorrecta (%d pulsos). Fallos seguidos: %d/3.\n\n", g_pulsos, g_fallos_seguidos); /* Informa fallo. */
    fflush(stdout);                 /* Imprime de inmediato. */

    gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
    gpio_set_level(PIN_LED_ROJO, 1); /* Mantiene LED rojo encendido. */
    aplicar_pulso_servo(0);         /* Mantiene el servo en 0 grados. */

    if (g_fallos_seguidos >= 3) {   /* Al tercer fallo seguido: */
        bloquear_sistema();         /* Ejecuta alarma y cuenta regresiva de bloqueo. */
        g_fallos_seguidos = 0;      /* Reinicia el contador de fallos tras cumplir el bloqueo. */
    }                               /* Fin del bloque de 3 fallos. */
}                                   /* Fin de negar_acceso. */

/*
 * Ficha de funcion: bloquear_sistema
 * Proposito : Ejecuta 3 rondas de 3 destellos rapidos de alarma y luego cuenta regresiva de 10 a 1.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Parpadea el LED rojo, imprime la alarma y la cuenta regresiva con fflush(stdout), y deja rojo ON.
 */
static void bloquear_sistema(void)  /* Ejecuta alarma 3x3 y cuenta regresiva de bloqueo de 10 a 1. */
{
    int ronda = 0;                  /* Contador de rondas de alarma (declarado al inicio del bloque). */
    int destello = 0;               /* Contador de destellos rapidos por ronda. */
    int seg = 0;                    /* Contador de segundos para la cuenta regresiva. */

    gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
    aplicar_pulso_servo(0);         /* Mantiene el servo en 0 grados. */

    printf("[ALARMA] 3 fallos seguidos! Activando alarma (%d rondas x %d destellos rapidos)...\n", RONDAS_ALARMA, DESTELLOS_RONDA); /* Avisa alarma. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (ronda = 1; ronda <= RONDAS_ALARMA; ronda++) { /* Ciclo externo: 3 rondas de alarma. */
        printf("  [ALARMA] Ronda %d/%d: ", ronda, RONDAS_ALARMA); /* Muestra numero de ronda. */
        fflush(stdout);             /* Imprime de inmediato. */

        for (destello = 1; destello <= DESTELLOS_RONDA; destello++) { /* Ciclo interno: 3 destellos rapidos. */
            gpio_set_level(PIN_LED_ROJO, 1); /* Enciende LED rojo. */
            printf("!");            /* Muestra marca de destello. */
            fflush(stdout);         /* Imprime de inmediato. */
            esperar_ms(PAUSA_ALARMA_MS); /* Espera pausa rapida encendido. */

            gpio_set_level(PIN_LED_ROJO, 0); /* Apaga LED rojo. */
            esperar_ms(PAUSA_ALARMA_MS); /* Espera pausa rapida apagado. */
        }                           /* Fin del ciclo interno de destellos. */

        printf("\n");               /* Salto de linea al terminar la ronda. */
        fflush(stdout);             /* Imprime de inmediato. */
        esperar_ms(300);            /* Pausa entre rondas de alarma. */
    }                               /* Fin del ciclo externo de rondas. */

    printf("[BLOQUEO] Iniciando cuenta regresiva de bloqueo (%d a 1):\n", SEGUNDOS_BLOQUEO); /* Avisa cuenta regresiva. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (seg = SEGUNDOS_BLOQUEO; seg >= 1; seg--) { /* Cuenta regresiva de 10 hasta 1. */
        gpio_set_level(PIN_LED_ROJO, 1); /* Enciende LED rojo. */
        printf("[BLOQUEO] Restan %2d s...\n", seg); /* Muestra segundo restante. */
        fflush(stdout);             /* Fuerza impresion inmediata. */
        esperar_ms(500);            /* Mantiene encendido 500 ms. */

        gpio_set_level(PIN_LED_ROJO, 0); /* Apaga LED rojo para parpadear cada segundo. */
        esperar_ms(500);            /* Pausa 500 ms completando el segundo. */
    }                               /* Fin de cuenta regresiva. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Deja el LED rojo encendido al terminar el bloqueo. */
    printf("[BLOQUEO] Bloqueo finalizado. Cerradura lista nuevamente.\n\n"); /* Informa fin de bloqueo. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de bloquear_sistema. */

/* ============================================================================
 * FUNCIONES AUXILIARES DE HARDWARE Y MOVIMIENTO CON SU FICHA
 * ============================================================================ */

/*
 * Ficha de funcion: esperar_ms
 * Proposito : Pausa la tarea de FreeRTOS durante la cantidad indicada de milisegundos.
 * Entradas  : int ms (milisegundos a esperar).
 * Salidas   : Ninguna (void).
 * Efectos   : Suspende la tarea actual si ms > 0.
 */
static void esperar_ms(int ms)      /* Pausa en milisegundos usando vTaskDelay. */
{
    if (ms > 0) {                   /* Verifica que la duracion sea positiva. */
        vTaskDelay(pdMS_TO_TICKS((uint32_t)ms)); /* Convierte ms a ticks y espera. */
    }                               /* Fin del if. */
}                                   /* Fin de esperar_ms. */

/*
 * Ficha de funcion: tiempo_ms
 * Proposito : Devuelve los milisegundos transcurridos desde que arranco la placa.
 * Entradas  : Ninguna (void).
 * Salidas   : long (milisegundos transcurridos).
 * Efectos   : Lee el temporizador de alta resolucion de ESP-IDF.
 */
static long tiempo_ms(void)         /* Obtiene tiempo transcurrido en milisegundos. */
{
    return (long)(esp_timer_get_time() / 1000LL); /* Convierte microsegundos a milisegundos. */
}                                   /* Fin de tiempo_ms. */

/*
 * Ficha de funcion: iniciar_leds
 * Proposito : Configura los pines GPIO del LED verde y del LED rojo como salida y los apaga.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Inicializa PIN_LED_VERDE y PIN_LED_ROJO en nivel bajo (0).
 */
static void iniciar_leds(void)      /* Configura pines de LEDs. */
{
    gpio_reset_pin(PIN_LED_VERDE);  /* Limpia configuracion previa del LED verde. */
    gpio_set_direction(PIN_LED_VERDE, GPIO_MODE_OUTPUT); /* Configura como salida. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga al inicio. */

    gpio_reset_pin(PIN_LED_ROJO);   /* Limpia configuracion previa del LED rojo. */
    gpio_set_direction(PIN_LED_ROJO, GPIO_MODE_OUTPUT); /* Configura como salida. */
    gpio_set_level(PIN_LED_ROJO, 0);  /* Apaga al inicio. */
}                                   /* Fin de iniciar_leds. */

/*
 * Ficha de funcion: iniciar_boton
 * Proposito : Configura el pin del boton como entrada con resistencia pull-down interna.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Deja PIN_BOTON listo para leer 0 en reposo y 1 al presionar a VCC.
 */
static void iniciar_boton(void)     /* Configura pin del boton. */
{
    gpio_reset_pin(PIN_BOTON);      /* Limpia configuracion previa del boton. */
    gpio_set_direction(PIN_BOTON, GPIO_MODE_INPUT); /* Configura como entrada digital. */
    gpio_pullup_dis(PIN_BOTON);     /* Desactiva pull-up interna. */
    gpio_pulldown_en(PIN_BOTON);    /* Activa pull-down interna. */
}                                   /* Fin de iniciar_boton. */

/*
 * Ficha de funcion: leer_boton
 * Proposito : Lee el nivel logico del boton y normaliza su estado a 1 o 0.
 * Entradas  : Ninguna (void).
 * Salidas   : int (1 si esta presionado, 0 si no lo esta).
 * Efectos   : Lee el estado digital de PIN_BOTON.
 */
static int leer_boton(void)         /* Devuelve 1 si el boton esta presionado (nivel 1) o 0 si no. */
{
    if (gpio_get_level(PIN_BOTON) == 1) { /* Comprueba nivel alto (1). */
        return 1;                   /* Retorna 1 cuando esta presionado. */
    }                               /* Fin del if. */
    return 0;                       /* Retorna 0 cuando no esta presionado. */
}                                   /* Fin de leer_boton. */

/*
 * Ficha de funcion: iniciar_servo
 * Proposito : Configura el temporizador y el canal PWM (LEDC) a 50 Hz para el servomotor.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Prepara PIN_SERVO para recibir pulsos PWM.
 */
static void iniciar_servo(void)     /* Configura PWM a 50 Hz para el servo. */
{
    ledc_timer_config_t timer_conf = { /* Configuracion del temporizador PWM. */
        .speed_mode = LEDC_LOW_SPEED_MODE, /* Modo de baja velocidad. */
        .duty_resolution = LEDC_TIMER_14_BIT, /* Resolucion de 14 bits (0..16383). */
        .timer_num = LEDC_TIMER_0,  /* Temporizador 0. */
        .freq_hz = 50,              /* Frecuencia de 50 Hz (periodo de 20 ms). */
        .clk_cfg = LEDC_AUTO_CLK    /* Reloj automatico. */
    };                              /* Fin de timer_conf. */
    ledc_timer_config(&timer_conf); /* Aplica configuracion de temporizador. */

    ledc_channel_config_t canal_conf = { /* Configuracion del canal PWM. */
        .gpio_num = PIN_SERVO,      /* Pin del servo. */
        .speed_mode = LEDC_LOW_SPEED_MODE, /* Modo de baja velocidad. */
        .channel = LEDC_CHANNEL_0,  /* Canal 0. */
        .timer_sel = LEDC_TIMER_0,  /* Enlazado al temporizador 0. */
        .duty = 0,                  /* Duty inicial 0. */
        .hpoint = 0                 /* Punto inicial 0. */
    };                              /* Fin de canal_conf. */
    ledc_channel_config(&canal_conf); /* Aplica configuracion de canal. */
}                                   /* Fin de iniciar_servo. */

/*
 * Ficha de funcion: grados_a_us
 * Proposito : Convierte un angulo en grados (0 a 180) a ancho de pulso en microsegundos (500 a 2500).
 * Entradas  : int angulo (angulo deseado en grados).
 * Salidas   : int (pulso equivalente en microsegundos).
 * Efectos   : Ninguno (calculo matematico puro).
 */
static int grados_a_us(int angulo)  /* Formula de conversion de grados a microsegundos. */
{
    return 500 + angulo * 2000 / 180; /* Multiplica antes de dividir para preservar precision. */
}                                   /* Fin de grados_a_us. */

/*
 * Ficha de funcion: aplicar_pulso_servo
 * Proposito : Envia el pulso PWM correspondiente al angulo indicado hacia el servomotor.
 * Entradas  : int angulo (angulo objetivo en grados).
 * Salidas   : Ninguna (void).
 * Efectos   : Actualiza el ciclo de trabajo PWM en PIN_SERVO.
 */
static void aplicar_pulso_servo(int angulo) /* Aplica el pulso PWM para el angulo dado. */
{
    int pulso_us = grados_a_us(angulo); /* Calcula microsegundos para el angulo. */
    uint32_t duty = (uint32_t)pulso_us * 16383U / 20000U; /* Convierte a escala de 14 bits. */
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty); /* Carga duty en canal. */
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0); /* Aplica cambio en pin. */
}                                   /* Fin de aplicar_pulso_servo. */

/*
 * Ficha de funcion: barrido_abrir_suave_con_barra
 * Proposito : Mueve el servo de 0 a 90 grados de 10 en 10 e imprime barra de '#' con porcentaje.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Mueve el servo progresivamente e imprime en monitor serie con fflush(stdout).
 */
static void barrido_abrir_suave_con_barra(void) /* Barrido de apertura con barra y porcentaje. */
{
    int angulo = 0;                 /* Angulo actual del ciclo externo. */
    int bloques = 0;                /* Cantidad de '#' a imprimir (angulo / 10). */
    int b = 0;                      /* Contador del ciclo interno. */
    int porcentaje = 0;             /* Porcentaje de apertura (0..100). */

    printf("[SERVO] Apertura suave con barra de progreso (0 -> 90 deg):\n"); /* Encabezado. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (angulo = 0; angulo <= 90; angulo += PASO_GRADOS) { /* Recorre de 0 a 90 de 10 en 10. */
        aplicar_pulso_servo(angulo); /* Mueve servo al angulo actual. */
        bloques = angulo / 10;      /* Calcula cantidad de '#'. */
        porcentaje = angulo * 100 / 90; /* Calcula porcentaje de apertura. */

        printf("  %2d deg: ", angulo); /* Imprime angulo. */
        for (b = 0; b < bloques; b++) { /* Imprime "bloques" caracteres '#'. */
            printf("#");            /* Caracter de barra. */
        }                           /* Fin del ciclo interno. */
        printf(" %3d%%\n", porcentaje); /* Imprime porcentaje al final. */
        fflush(stdout);             /* Fuerza salida inmediata. */
        esperar_ms(PAUSA_ABRIR_MS); /* Pausa corta entre pasos. */
    }                               /* Fin del ciclo externo. */
}                                   /* Fin de barrido_abrir_suave_con_barra. */

/*
 * Ficha de funcion: barrido_cerrar_suave
 * Proposito : Mueve el servo de 90 a 0 grados de 10 en 10 con pausa mayor para cierre mas lento.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Mueve el servo de 90 a 0 grados e imprime cada paso en monitor serie.
 */
static void barrido_cerrar_suave(void) /* Barrido de cierre suave mas lento. */
{
    int angulo = 90;                /* Angulo inicial del cierre. */
    printf("[SERVO] Cierre suave (90 -> 0 deg, pausa %d ms por paso)...\n", PAUSA_CERRAR_MS); /* Aviso cierre. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (angulo = 90; angulo >= 0; angulo -= PASO_GRADOS) { /* Retrocede de 90 a 0 de 10 en 10. */
        aplicar_pulso_servo(angulo); /* Mueve servo al angulo actual. */
        printf("  -> Angulo: %2d deg (%d us)\n", angulo, grados_a_us(angulo)); /* Muestra paso. */
        fflush(stdout);             /* Imprime de inmediato. */
        esperar_ms(PAUSA_CERRAR_MS); /* Pausa mayor para cierre mas lento. */
    }                               /* Fin del for. */
}                                   /* Fin de barrido_cerrar_suave. */

/*
 * Ficha de funcion: parpadear_verde_una_vez
 * Proposito : Realiza un parpadeo en el LED verde al iniciar la apertura.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Enciende y apaga PIN_LED_VERDE una vez con pausas de 250 ms.
 */
static void parpadear_verde_una_vez(void) /* Un parpadeo del LED verde. */
{
    printf("[LED] Parpadeo 1 del LED VERDE al abrir...\n"); /* Avisa parpadeo. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Enciende LED verde. */
    esperar_ms(250);                /* Espera 250 ms. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga LED verde. */
    esperar_ms(250);                /* Espera 250 ms. */
}                                   /* Fin de parpadear_verde_una_vez. */

/*
 * Ficha de funcion: parpadear_rojo_dos_veces
 * Proposito : Realiza dos parpadeos en el LED rojo al iniciar el cierre.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Enciende y apaga PIN_LED_ROJO dos veces con pausas de 250 ms.
 */
static void parpadear_rojo_dos_veces(void) /* Dos parpadeos del LED rojo. */
{
    printf("[LED] Parpadeo 1 del LED ROJO al cerrar...\n"); /* Avisa primer parpadeo. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_ROJO, 1); /* Enciende LED rojo. */
    esperar_ms(250);                /* Espera 250 ms. */
    gpio_set_level(PIN_LED_ROJO, 0); /* Apaga LED rojo. */
    esperar_ms(250);                /* Espera 250 ms. */

    printf("[LED] Parpadeo 2 del LED ROJO al cerrar...\n"); /* Avisa segundo parpadeo. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_ROJO, 1); /* Enciende LED rojo. */
    esperar_ms(250);                /* Espera 250 ms. */
    gpio_set_level(PIN_LED_ROJO, 0); /* Apaga LED rojo. */
    esperar_ms(250);                /* Espera 250 ms. */
}                                   /* Fin de parpadear_rojo_dos_veces. */
