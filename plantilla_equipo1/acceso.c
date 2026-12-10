/* Archivo: main/main.c */
/* Equipo 1 Julio Acosta Fierro, Jovany Othoniel Islas Barriga, Sergio Alexander Martinez Cordova.  */
/* Descripcion: Mision 13 en ESP-IDF (completo): bitacora circular de los ultimos 10 intentos con arreglos y %, comando de 5 pulsos para mostrarla, total de exitos y todas las funciones definidas. */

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
#define PULSOS_BITACORA    5        /* Cantidad de pulsaciones que muestra la bitacora en vez de contar fallo. */
#define MAX_BITACORA       10       /* Capacidad maxima de la bitacora circular (indices 0 a 9). */
#define VENTANA_CLAVE_MS   3000     /* Duracion en ms de la ventana para completar la clave (3 segundos). */
#define SEGUNDOS_ABIERTA   3        /* Segundos que permanece abierta la puerta antes de cerrar. */
#define SEGUNDOS_BLOQUEO   10       /* Segundos de bloqueo tras 3 fallos seguidos. */
#define RONDAS_ALARMA      3        /* Rondas de alarma de 3 destellos rapidos antes del bloqueo. */
#define DESTELLOS_RONDA    3        /* Destellos rapidos por ronda de alarma. */
#define PAUSA_ALARMA_MS    80       /* Duracion en ms de cada encendido/apagado de alarma rapida. */

#define PASO_GRADOS        10       /* Incremento/decremento escalonado del servo en cada paso (10 grados). */
#define PAUSA_ABRIR_MS     40       /* Pausa por paso al abrir (0 -> 90 deg). */
#define PAUSA_CERRAR_MS    90       /* Pausa por paso al cerrar (90 -> 0 deg), mas lenta que al abrir. */

/* ============================================================================
 * PROTOTIPOS DE FUNCIONES (ANTES DE app_main)
 * ============================================================================ */
static void mostrarLetreroInicial(void);               /* Prototipo: muestra letrero inicial y prepara hardware. */
static void esperarPrimeraPulsacion(void);             /* Prototipo: espera el primer pulso y a que suelten el boton. */
static int contarPulsos(int ventanaMs);                /* Prototipo: cuenta pulsos en ventanaMs y devuelve el total. */
static void registrarIntento(long horas[], int resultados[], int totalIntentos, long horaMs, int resultado); /* Prototipo: guarda intento en totalIntentos % 10. */
static void mostrarBitacora(long horas[], int resultados[], int totalIntentos, int totalExitos); /* Prototipo: muestra ultimos 10 intentos en orden y total de exitos. */
static void abrirPuerta(int segundosAbierta);          /* Prototipo: abre suave con barra, espera segundosAbierta y cierra suave. */
static void negarAcceso(int pulsosRecibidos);          /* Prototipo: suma fallo y dispara bloquear() al 3er fallo seguido. */
static void bloquear(int segundosBloqueo, int rondasAlarma); /* Prototipo: da rondasAlarma de 3 destellos y cuenta regresiva segundosBloqueo..1. */
static void imprimirHora(long ms);                     /* Prototipo: imprime ms en formato [hh:mm:ss]. */

static int pulsoDesdeAngulo(int angulo);               /* Prototipo: UNICA formula de grados (0..180) a us (500..2500). */
static void moverMotor(int angulo);                    /* Prototipo: usa pulsoDesdeAngulo(angulo) para mover el servo. */
static void parpadearRojo(int veces, int ms);          /* Prototipo: parpadea el LED rojo "veces" con duracion "ms". */
static void parpadearVerde(int veces, int ms);         /* Prototipo: parpadea el LED verde "veces" con duracion "ms". */

static void esperar_ms(int ms);                        /* Prototipo auxiliar: pausa la tarea ms milisegundos. */
static long tiempo_ms(void);                           /* Prototipo auxiliar: devuelve milisegundos desde el encendido. */
static void iniciar_leds(void);                        /* Prototipo auxiliar: configura pines de LEDs. */
static void iniciar_boton(void);                       /* Prototipo auxiliar: configura pin de boton con pull-down. */
static int leer_boton(void);                           /* Prototipo auxiliar: lee boton (1 presionado, 0 suelto). */
static void iniciar_servo(void);                       /* Prototipo auxiliar: configura canal PWM a 50 Hz. */
static void barridoAbrirSuaveConBarra(void);           /* Prototipo auxiliar: barre 0->90 deg con barra de '#' y %. */
static void barridoCerrarSuave(void);                   /* Prototipo auxiliar: barre 90->0 deg mas lento. */

/* Estado compartido de fallos consecutivos entre intentos. */
static int g_fallos_seguidos = 0;   /* Contador de fallos consecutivos (se reinicia al acertar o tras bloquear). */

/* ============================================================================
 * FUNCION PRINCIPAL (SE LEE COMO UN INDICE)
 * ============================================================================ */
void app_main(void)                 /* Punto de entrada principal en ESP-IDF. */
{
    /* --- Declaracion de variables y arreglos al inicio de app_main (regla C89) --- */
    long horas_bitacora[MAX_BITACORA]; /* Arreglo de 10 long para almacenar la hora (en ms) de cada intento. */
    int resultados_bitacora[MAX_BITACORA]; /* Arreglo de 10 int para almacenar resultado (1 = EXITO, 0 = FALLO). */
    int total_intentos = 0;         /* Cantidad total de intentos de clave evaluados hasta el momento. */
    int total_exitos = 0;           /* Reto opcional: cantidad acumulada de intentos exitosos en total. */
    int pulsos_intento = 0;         /* Total de pulsos detectados en el intento actual. */
    long hora_intento = 0;          /* Marca de tiempo en ms tomada al iniciar el intento. */

    mostrarLetreroInicial();        /* 1. Muestra letrero inicial e inicializa hardware. */

    while (1) {                     /* 2. Bucle infinito: la cerradura nunca se apaga. */
        esperarPrimeraPulsacion();  /* 3. Espera la primera pulsacion y a que suelten el boton. */
        hora_intento = tiempo_ms(); /* 4. Captura la hora del intento en milisegundos. */
        printf("[INTENTO] ");       /* Prefijo del intento actual. */
        imprimirHora(hora_intento); /* 5. Imprime la hora del intento en formato [hh:mm:ss]. */
        printf("\n");               /* Salto de linea tras imprimir la hora. */
        fflush(stdout);             /* Muestra la hora de inmediato. */

        pulsos_intento = contarPulsos(VENTANA_CLAVE_MS); /* 6. Cuenta pulsos en la ventana y devuelve el total. */

        if (pulsos_intento == PULSOS_BITACORA) { /* 7. Si dan 5 pulsos, muestra la bitacora sin contar un fallo: */
            printf("[COMANDO] %d pulsos detectados: mostrando bitacora.\n", PULSOS_BITACORA); /* Informa comando de bitacora. */
            fflush(stdout);         /* Imprime de inmediato. */
            mostrarBitacora(horas_bitacora, resultados_bitacora, total_intentos, total_exitos); /* Muestra bitacora y exitos. */
        } else if (pulsos_intento == CLAVE_PULSOS) { /* 8. Si acierta con 3 pulsos: */
            registrarIntento(horas_bitacora, resultados_bitacora, total_intentos, hora_intento, 1); /* Registra exito (1) en total_intentos % 10. */
            total_intentos++;       /* Incrementa el contador total de intentos registrados. */
            total_exitos++;         /* Incrementa el contador total de intentos exitosos. */
            abrirPuerta(SEGUNDOS_ABIERTA); /* 9. Abre suavemente, espera SEGUNDOS_ABIERTA y cierra suave. */
        } else {                    /* 10. Si falla con otro numero de pulsos (distinto de 3 y de 5): */
            registrarIntento(horas_bitacora, resultados_bitacora, total_intentos, hora_intento, 0); /* Registra fallo (0) en total_intentos % 10. */
            total_intentos++;       /* Incrementa el contador total de intentos registrados. */
            negarAcceso(pulsos_intento); /* 11. Registra fallo consecutivo y bloquea si llega a 3 seguidos. */
        }                           /* Fin del condicional de decision. */
    }                               /* Fin del bucle infinito while (1). */
}                                   /* Fin de app_main. */

/* ============================================================================
 * DEFINICIONES DE FUNCIONES DE BITACORA, CONTROL Y UTILIDAD
 * ============================================================================ */

/*
 * Ficha de funcion: registrarIntento
 * Proposito : Guarda la hora y el resultado de un intento en el indice circular totalIntentos % MAX_BITACORA.
 * Entradas  : long horas[], int resultados[], int totalIntentos, long horaMs, int resultado.
 * Salidas   : Ninguna (void).
 * Efectos   : Modifica directamente los arreglos horas[] y resultados[] en la posicion totalIntentos % 10.
 */
static void registrarIntento(long horas[], int resultados[], int totalIntentos, long horaMs, int resultado) /* Guarda intento en posicion totalIntentos % 10. */
{
    int indice = totalIntentos % MAX_BITACORA; /* Calcula indice circular entre 0 y 9; sobrescribe el mas viejo al llenarse. */

    horas[indice] = horaMs;         /* Guarda la hora en ms del intento en el arreglo de horas. */
    resultados[indice] = resultado; /* Guarda 1 (EXITO) o 0 (FALLO) en el arreglo de resultados. */

    printf("[BITACORA] Guardado en indice %d (total registrados: %d).\n", indice, totalIntentos + 1); /* Confirma posicion en bitacora. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de registrarIntento. */

/*
 * Ficha de funcion: mostrarBitacora
 * Proposito : Imprime en orden cronologico los ultimos 10 intentos guardados y el total de intentos exitosos.
 * Entradas  : long horas[], int resultados[], int totalIntentos, int totalExitos.
 * Salidas   : Ninguna (void).
 * Efectos   : Escribe el listado de la bitacora y el total de exitos en stdout con fflush(stdout).
 */
static void mostrarBitacora(long horas[], int resultados[], int totalIntentos, int totalExitos) /* Muestra ultimos 10 intentos en orden y exitos. */
{
    int cantidad_a_mostrar = 0;     /* Cantidad de registros validos a imprimir (maximo 10). */
    int indice_mas_viejo = 0;       /* Indice inicial del elemento mas antiguo dentro de la ventana de 10. */
    int k = 0;                      /* Contador de pasos del ciclo (0 hasta cantidad_a_mostrar - 1). */
    int idx_actual = 0;             /* Indice real dentro de los arreglos de tamano 10. */

    printf("\n=== BITACORA DE INTENTOS (ULTIMOS %d) ===\n", MAX_BITACORA); /* Encabezado de bitacora. */
    printf("Total de intentos exitosos: %d\n", totalExitos); /* Reto opcional: muestra total de exitos acumulados. */
    fflush(stdout);                 /* Imprime encabezado de inmediato. */

    if (totalIntentos <= 0) {       /* Si aun no se ha registrado ningun intento: */
        printf("  (Sin intentos registrados todavia)\n"); /* Avisa que la bitacora esta vacia. */
        printf("=========================================\n\n"); /* Cierre visual. */
        fflush(stdout);             /* Imprime de inmediato. */
        return;                     /* Sale de mostrarBitacora. */
    }                               /* Fin del caso sin intentos. */

    if (totalIntentos < MAX_BITACORA) { /* Si hay menos de 10 intentos guardados: */
        cantidad_a_mostrar = totalIntentos; /* Muestra todos los que existen. */
        indice_mas_viejo = 0;       /* El primero guardado esta en el indice 0. */
    } else {                        /* Si ya hubo 10 o mas intentos (por ejemplo 12): */
        cantidad_a_mostrar = MAX_BITACORA; /* Solo muestra los ultimos 10. */
        indice_mas_viejo = totalIntentos % MAX_BITACORA; /* El mas viejo de los ultimos 10 es el que sigue a sobrescribirse. */
    }                               /* Fin del calculo de rango. */

    for (k = 0; k < cantidad_a_mostrar; k++) { /* Recorre desde el mas antiguo de la ventana hasta el mas reciente. */
        idx_actual = (indice_mas_viejo + k) % MAX_BITACORA; /* Avanza circularmente por los indices 0..9. */
        printf("  #%d [slot %d] ", k + 1, idx_actual); /* Muestra numero de orden en la lista y slot del arreglo. */
        imprimirHora(horas[idx_actual]); /* Imprime la hora guardada en formato [hh:mm:ss]. */
        if (resultados[idx_actual] == 1) { /* Si el resultado guardado fue exito (1): */
            printf(" -> EXITO\n");  /* Indica intento exitoso. */
        } else {                    /* Si el resultado guardado fue fallo (0): */
            printf(" -> FALLO\n");   /* Indica intento fallido. */
        }                           /* Fin del condicional de resultado. */
        fflush(stdout);             /* Muestra cada fila al instante. */
    }                               /* Fin del bucle de impresion. */

    printf("=========================================\n\n"); /* Linea de cierre de la bitacora. */
    fflush(stdout);                 /* Imprime cierre de inmediato. */
}                                   /* Fin de mostrarBitacora. */

/*
 * Ficha de funcion: pulsoDesdeAngulo
 * Proposito : Convierte un angulo en grados (0 a 180) a ancho de pulso en microsegundos (500 a 2500).
 * Entradas  : int angulo (angulo en grados).
 * Salidas   : int (pulso en microsegundos calculado con la formula de la hora 4).
 * Efectos   : Ninguno (unica formula de conversion en todo el programa).
 */
static int pulsoDesdeAngulo(int angulo) /* UNICA formula del servo en todo el programa. */
{
    return 500 + angulo * 2000 / 180; /* Multiplica antes de dividir para evitar truncamiento entero a 0. */
}                                   /* Fin de pulsoDesdeAngulo. */

/*
 * Ficha de funcion: moverMotor
 * Proposito : Calcula el pulso con pulsoDesdeAngulo(angulo) y mueve el servo al angulo indicado.
 * Entradas  : int angulo (angulo objetivo en grados).
 * Salidas   : Ninguna (void).
 * Efectos   : Actualiza el ciclo de trabajo PWM en PIN_SERVO.
 */
static void moverMotor(int angulo)  /* Mueve el servomotor usando exclusivamente pulsoDesdeAngulo(angulo). */
{
    int pulso_us = pulsoDesdeAngulo(angulo); /* Obtiene microsegundos usando la unica formula del servo. */
    uint32_t duty = (uint32_t)pulso_us * 16383U / 20000U; /* Convierte microsegundos (en ciclo de 20000 us) a 14 bits. */
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty); /* Carga el pulso calculado en el canal PWM. */
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0); /* Aplica el pulso en el pin del servo. */
}                                   /* Fin de moverMotor. */

/*
 * Ficha de funcion: parpadearRojo
 * Proposito : Hace parpadear el LED rojo una cantidad dada de veces con una duracion por estado.
 * Entradas  : int veces (cantidad de parpadeos), int ms (duracion en ms de encendido y de apagado).
 * Salidas   : Ninguna (void).
 * Efectos   : Alterna PIN_LED_ROJO entre 1 y 0 "veces" repitiendo pausas de "ms" milisegundos.
 */
static void parpadearRojo(int veces, int ms) /* Parpadea el LED rojo "veces" con pausa de "ms" ms. */
{
    int i = 0;                      /* Contador de parpadeos (declarado al inicio del bloque). */
    for (i = 1; i <= veces; i++) {  /* Repite el ciclo de encendido/apagado "veces" veces. */
        gpio_set_level(PIN_LED_ROJO, 1); /* Enciende el LED rojo. */
        esperar_ms(ms);             /* Mantiene encendido "ms" milisegundos. */
        gpio_set_level(PIN_LED_ROJO, 0); /* Apaga el LED rojo. */
        esperar_ms(ms);             /* Mantiene apagado "ms" milisegundos. */
    }                               /* Fin del bucle for. */
}                                   /* Fin de parpadearRojo. */

/*
 * Ficha de funcion: parpadearVerde
 * Proposito : Hace parpadear el LED verde una cantidad dada de veces con una duracion por estado.
 * Entradas  : int veces (cantidad de parpadeos), int ms (duracion en ms de encendido y de apagado).
 * Salidas   : Ninguna (void).
 * Efectos   : Alterna PIN_LED_VERDE entre 1 y 0 "veces" repitiendo pausas de "ms" milisegundos.
 */
static void parpadearVerde(int veces, int ms) /* Parpadea el LED verde "veces" con pausa de "ms" ms. */
{
    int i = 0;                      /* Contador de parpadeos (declarado al inicio del bloque). */
    for (i = 1; i <= veces; i++) {  /* Repite el ciclo de encendido/apagado "veces" veces. */
        gpio_set_level(PIN_LED_VERDE, 1); /* Enciende el LED verde. */
        esperar_ms(ms);             /* Mantiene encendido "ms" milisegundos. */
        gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
        esperar_ms(ms);             /* Mantiene apagado "ms" milisegundos. */
    }                               /* Fin del bucle for. */
}                                   /* Fin de parpadearVerde. */

/*
 * Ficha de funcion: contarPulsos
 * Proposito : Cuenta las pulsaciones restantes durante ventanaMs milisegundos (contando la primera ya hecha).
 * Entradas  : int ventanaMs (duracion de la ventana en milisegundos).
 * Salidas   : int (total de pulsaciones registradas en el intento).
 * Efectos   : Lee el boton con antirrebote e imprime cada pulsacion en el monitor serie.
 */
static int contarPulsos(int ventanaMs) /* Cuenta pulsaciones en ventanaMs y devuelve el total. */
{
    int pulsos = 1;                 /* Inicia en 1 porque la primera pulsacion ya fue detectada y soltada. */
    long inicio = tiempo_ms();      /* Marca el instante de inicio de la ventana en milisegundos. */
    int boton_actual = 0;           /* Lectura instantanea del boton. */
    int boton_anterior = 0;         /* Lectura previa del boton para detectar flanco de subida (0 -> 1). */

    printf("[CLAVE] Pulso 1 detectado. Ventana de %d ms activa...\n", ventanaMs); /* Avisa inicio de ventana. */
    fflush(stdout);                 /* Imprime de inmediato. */

    while ((tiempo_ms() - inicio) < (long)ventanaMs) { /* Mientras no haya vencido ventanaMs: */
        boton_actual = leer_boton(); /* Lee el estado actual del boton. */

        if (boton_actual == 1 && boton_anterior == 0) { /* Detecta flanco de subida (nueva pulsacion). */
            esperar_ms(30);         /* Antirrebote mecanico. */
            if (leer_boton() == 1) { /* Confirma que sigue presionado. */
                pulsos++;           /* Incrementa el contador local de pulsos. */
                printf("[CLAVE] Pulso %d detectado (tiempo: %ld ms).\n", pulsos, tiempo_ms() - inicio); /* Informa pulso. */
                fflush(stdout);     /* Muestra el pulso de inmediato. */
            }                       /* Fin de confirmacion antirrebote. */
        }                           /* Fin de deteccion de flanco. */

        boton_anterior = boton_actual; /* Actualiza lectura anterior. */
        esperar_ms(15);             /* Pausa breve de muestreo. */
    }                               /* Fin de ventana de tiempo. */

    printf("[RESUMEN] Pulsaciones recibidas: %d (clave: %d | bitacora: %d).\n", pulsos, CLAVE_PULSOS, PULSOS_BITACORA); /* Muestra resumen. */
    fflush(stdout);                 /* Imprime de inmediato. */
    return pulsos;                  /* Devuelve el total de pulsos contados. */
}                                   /* Fin de contarPulsos. */

/*
 * Ficha de funcion: imprimirHora
 * Proposito : Convierte milisegundos transcurridos a horas, minutos y segundos e imprime [hh:mm:ss].
 * Entradas  : long ms (milisegundos transcurridos desde el arranque).
 * Salidas   : Ninguna (void).
 * Efectos   : Imprime [hh:mm:ss] en stdout y llama a fflush(stdout).
 */
static void imprimirHora(long ms)   /* Formatea "ms" en [hh:mm:ss] y lo imprime. */
{
    long total_seg = ms / 1000L;    /* Convierte milisegundos a segundos totales. */
    int horas = (int)(total_seg / 3600L); /* Calcula horas completas. */
    int minutos = (int)((total_seg % 3600L) / 60L); /* Calcula minutos restantes. */
    int segundos = (int)(total_seg % 60L); /* Calcula segundos restantes. */

    printf("[%02d:%02d:%02d]", horas, minutos, segundos); /* Imprime en formato [hh:mm:ss] con dos digitos. */
    fflush(stdout);                 /* Asegura salida inmediata en pantalla. */
}                                   /* Fin de imprimirHora. */

/*
 * Ficha de funcion: mostrarLetreroInicial
 * Proposito : Imprime el letrero de la mision, inicializa LEDs, boton y servo, y deja la puerta cerrada en 0 deg.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Reinicia g_fallos_seguidos, configura perifericos y enciende el LED rojo.
 */
static void mostrarLetreroInicial(void) /* Inicializa hardware y muestra letrero inicial. */
{
    g_fallos_seguidos = 0;          /* Reinicia contador de fallos consecutivos al arrancar. */

    printf("=== CERRADURA NFC - MISION 13 (BITACORA) ===\n"); /* Letrero inicial. */
    fflush(stdout);                 /* Imprime de inmediato. */

    iniciar_leds();                 /* Configura LED verde y LED rojo. */
    iniciar_boton();                /* Configura el boton. */
    iniciar_servo();                /* Configura el servomotor PWM. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Enciende LED rojo indicando estado inicial cerrado. */
    moverMotor(0);                  /* Mueve servo a 0 grados usando moverMotor(). */
}                                   /* Fin de mostrarLetreroInicial. */

/*
 * Ficha de funcion: esperarPrimeraPulsacion
 * Proposito : Espera con do-while a que presionen el boton y luego espera a que lo suelten.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Deja el boton libre tras detectar la primera pulsacion valida.
 */
static void esperarPrimeraPulsacion(void) /* Espera primer pulso y liberacion del boton. */
{
    int boton_actual = 0;           /* Lectura actual del boton (declarada al inicio del bloque). */

    printf("[ESPERA] Presiona el boton para iniciar (%d pulsos = abrir, %d pulsos = bitacora)...\n", CLAVE_PULSOS, PULSOS_BITACORA); /* Avisa espera. */
    fflush(stdout);                 /* Imprime de inmediato. */

    do {                            /* Repite hasta detectar boton presionado (nivel 1). */
        boton_actual = leer_boton(); /* Lee estado del boton. */
        esperar_ms(20);             /* Pausa breve. */
    } while (boton_actual == 0);    /* Continua mientras no este presionado (0). */

    esperar_ms(30);                 /* Antirrebote tras pulsar. */
    while (leer_boton() == 1) {     /* Espera a que suelten el boton para no contar una pulsacion larga varias veces. */
        esperar_ms(20);             /* Pausa breve mientras sigue presionado. */
    }                               /* Fin de espera a soltar. */
    esperar_ms(30);                 /* Antirrebote tras soltar. */
}                                   /* Fin de esperarPrimeraPulsacion. */

/*
 * Ficha de funcion: abrirPuerta
 * Proposito : Reinicia fallos, abre suavemente con barra, espera segundosAbierta segundos y cierra suavemente.
 * Entradas  : int segundosAbierta (segundos que permanece abierta la cerradura).
 * Salidas   : Ninguna (void).
 * Efectos   : Cambia estado a 'A' y luego a 'C', controla LEDs y mueve el servo.
 */
static void abrirPuerta(int segundosAbierta) /* Abre suave, espera segundosAbierta y cierra suave. */
{
    char estado = 'A';              /* Estado inicial al abrir: 'A' (declarada al inicio del bloque). */

    g_fallos_seguidos = 0;          /* Un acierto reinicia la cuenta de fallos consecutivos a 0. */
    printf("[ACCESO] Clave correcta! Fallos seguidos reiniciados a 0.\n"); /* Confirma clave correcta. */
    fflush(stdout);                 /* Imprime de inmediato. */

    printf("[ACCION] Abriendo cerradura...\n"); /* Informa apertura. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_ROJO, 0); /* Apaga el LED rojo. */
    printf("[LED] Parpadeo 1 del LED VERDE al abrir...\n"); /* Avisa parpadeo verde. */
    fflush(stdout);                 /* Imprime de inmediato. */
    parpadearVerde(1, 250);         /* Parpadea el LED verde 1 vez con pausa de 250 ms. */
    barridoAbrirSuaveConBarra();    /* Barrido suave de 0 a 90 deg con barra de '#' y porcentaje. */
    gpio_set_level(PIN_LED_VERDE, 1); /* Deja el LED verde encendido fijo. */
    printf("[ESTADO] Cerradura en '%c' (ABIERTA) - 90 grados, LED VERDE encendido.\n", estado); /* Muestra estado abierto. */
    fflush(stdout);                 /* Imprime de inmediato. */

    esperar_ms(segundosAbierta * 1000); /* Espera los segundos indicados en segundosAbierta. */

    estado = 'C';                   /* Actualiza estado a cerrada ('C'). */
    printf("[ACCION] Cerrando cerradura...\n"); /* Informa cierre. */
    fflush(stdout);                 /* Imprime de inmediato. */
    gpio_set_level(PIN_LED_VERDE, 0); /* Apaga el LED verde. */
    printf("[LED] 2 parpadeos del LED ROJO al cerrar...\n"); /* Avisa 2 parpadeos rojos. */
    fflush(stdout);                 /* Imprime de inmediato. */
    parpadearRojo(2, 250);          /* Parpadea el LED rojo 2 veces con pausa de 250 ms. */
    barridoCerrarSuave();           /* Barrido suave mas lento de 90 a 0 deg. */
    gpio_set_level(PIN_LED_ROJO, 1); /* Deja el LED rojo encendido fijo. */
    printf("[ESTADO] Cerradura en '%c' (CERRADA) - 0 grados, LED ROJO encendido.\n\n", estado); /* Muestra estado cerrado. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de abrirPuerta. */

/*
 * Ficha de funcion: negarAcceso
 * Proposito : Suma un fallo consecutivo, mantiene cerrada la puerta y llama a bloquear() al 3er fallo seguido.
 * Entradas  : int pulsosRecibidos (cantidad de pulsos detectados en el intento fallido).
 * Salidas   : Ninguna (void).
 * Efectos   : Incrementa g_fallos_seguidos, deja LED rojo ON y dispara bloquear() si llega a 3.
 */
static void negarAcceso(int pulsosRecibidos) /* Registra fallo y dispara bloqueo al 3er fallo seguido. */
{
    g_fallos_seguidos++;            /* Suma 1 fallo consecutivo. */
    printf("[DENEGADO] Clave incorrecta (%d pulsos). Fallos seguidos: %d/3.\n\n", pulsosRecibidos, g_fallos_seguidos); /* Informa fallo. */
    fflush(stdout);                 /* Imprime de inmediato. */

    gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
    gpio_set_level(PIN_LED_ROJO, 1); /* Mantiene LED rojo encendido. */
    moverMotor(0);                  /* Mantiene el servo en 0 grados. */

    if (g_fallos_seguidos >= 3) {   /* Al tercer fallo seguido: */
        bloquear(SEGUNDOS_BLOQUEO, RONDAS_ALARMA); /* Bloquea pasando segundos y rondas de alarma. */
        g_fallos_seguidos = 0;      /* Reinicia el contador de fallos tras cumplir el bloqueo. */
    }                               /* Fin del bloque de 3 fallos. */
}                                   /* Fin de negarAcceso. */

/*
 * Ficha de funcion: bloquear
 * Proposito : Da rondasAlarma rondas de 3 destellos rapidos y luego cuenta regresiva de segundosBloqueo a 1.
 * Entradas  : int segundosBloqueo (duracion en segundos del bloqueo), int rondasAlarma (rondas de alarma previas).
 * Salidas   : Ninguna (void).
 * Efectos   : Parpadea el LED rojo, imprime alarma y cuenta regresiva con fflush(stdout), y deja rojo ON.
 */
static void bloquear(int segundosBloqueo, int rondasAlarma) /* Alarma parametrizada + cuenta regresiva parametrizada. */
{
    int ronda = 0;                  /* Contador del ciclo externo de rondas (declarado al inicio). */
    int destello = 0;               /* Contador del ciclo interno de 3 destellos rapidos. */
    int seg = 0;                    /* Contador regresivo de segundos. */

    gpio_set_level(PIN_LED_VERDE, 0); /* Asegura LED verde apagado. */
    moverMotor(0);                  /* Mantiene el servo en 0 grados. */

    printf("[ALARMA] 3 fallos seguidos! Activando alarma (%d rondas x %d destellos rapidos)...\n", rondasAlarma, DESTELLOS_RONDA); /* Avisa alarma. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (ronda = 1; ronda <= rondasAlarma; ronda++) { /* Ciclo externo: "rondasAlarma" rondas. */
        printf("  [ALARMA] Ronda %d/%d: ", ronda, rondasAlarma); /* Muestra numero de ronda. */
        fflush(stdout);             /* Imprime de inmediato. */

        for (destello = 1; destello <= DESTELLOS_RONDA; destello++) { /* Ciclo interno: 3 destellos rapidos por ronda. */
            printf("!");            /* Marca visual en monitor serie. */
            fflush(stdout);         /* Imprime de inmediato. */
            parpadearRojo(1, PAUSA_ALARMA_MS); /* Usa parpadearRojo con pausa rapida para el destello. */
        }                           /* Fin del ciclo interno. */

        printf("\n");               /* Salto de linea al terminar la ronda. */
        fflush(stdout);             /* Imprime de inmediato. */
        esperar_ms(300);            /* Pausa breve entre rondas. */
    }                               /* Fin del ciclo externo. */

    printf("[BLOQUEO] Iniciando cuenta regresiva de bloqueo (%d a 1):\n", segundosBloqueo); /* Avisa cuenta regresiva. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (seg = segundosBloqueo; seg >= 1; seg--) { /* Cuenta regresiva desde segundosBloqueo hasta 1. */
        gpio_set_level(PIN_LED_ROJO, 1); /* Enciende LED rojo durante el segundo. */
        printf("[BLOQUEO] Restan %2d s...\n", seg); /* Muestra segundo restante. */
        fflush(stdout);             /* Fuerza impresion inmediata. */
        esperar_ms(500);            /* Mantiene encendido 500 ms. */

        gpio_set_level(PIN_LED_ROJO, 0); /* Apaga LED rojo para parpadear cada segundo. */
        esperar_ms(500);            /* Completa 1 segundo por cada valor de la cuenta regresiva. */
    }                               /* Fin de cuenta regresiva. */

    gpio_set_level(PIN_LED_ROJO, 1); /* Deja el LED rojo encendido al terminar el bloqueo. */
    printf("[BLOQUEO] Bloqueo finalizado. Cerradura lista nuevamente.\n\n"); /* Informa fin del bloqueo. */
    fflush(stdout);                 /* Imprime de inmediato. */
}                                   /* Fin de bloquear. */

/*
 * Ficha de funcion: esperar_ms
 * Proposito : Pausa la tarea de FreeRTOS durante ms milisegundos.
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
 * Proposito : Devuelve los milisegundos transcurridos desde que arranco el ESP32.
 * Entradas  : Ninguna (void).
 * Salidas   : long (milisegundos transcurridos).
 * Efectos   : Lee el temporizador de alta resolucion de ESP-IDF.
 */
static long tiempo_ms(void)         /* Obtiene milisegundos transcurridos desde el encendido. */
{
    return (long)(esp_timer_get_time() / 1000LL); /* Convierte microsegundos a milisegundos. */
}                                   /* Fin de tiempo_ms. */

/*
 * Ficha de funcion: iniciar_leds
 * Proposito : Configura los pines GPIO del LED verde y del LED rojo como salida y los apaga.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Inicializa PIN_LED_VERDE y PIN_LED_ROJO en 0.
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
 * Proposito : Lee el nivel logico del boton y devuelve 1 si esta presionado o 0 si esta suelto.
 * Entradas  : Ninguna (void).
 * Salidas   : int (1 presionado, 0 suelto).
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
 * Proposito : Configura el temporizador y canal PWM (LEDC) a 50 Hz para el servomotor.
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
 * Ficha de funcion: barridoAbrirSuaveConBarra
 * Proposito : Mueve el servo de 0 a 90 grados de 10 en 10 usando moverMotor() e imprime barra con '#' y %.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Mueve el servo progresivamente e imprime en monitor serie con fflush(stdout).
 */
static void barridoAbrirSuaveConBarra(void) /* Barrido de apertura con barra y porcentaje. */
{
    int angulo = 0;                 /* Angulo actual del ciclo externo. */
    int bloques = 0;                /* Cantidad de '#' a imprimir (angulo / 10). */
    int b = 0;                      /* Contador del ciclo interno. */
    int porcentaje = 0;             /* Porcentaje de apertura (0..100). */

    printf("[SERVO] Apertura suave con barra de progreso (0 -> 90 deg):\n"); /* Encabezado. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (angulo = 0; angulo <= 90; angulo += PASO_GRADOS) { /* Recorre de 0 a 90 de 10 en 10. */
        moverMotor(angulo);         /* Mueve servo usando la funcion unificada moverMotor(). */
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
}                                   /* Fin de barridoAbrirSuaveConBarra. */

/*
 * Ficha de funcion: barridoCerrarSuave
 * Proposito : Mueve el servo de 90 a 0 grados de 10 en 10 usando moverMotor() con cierre mas lento.
 * Entradas  : Ninguna (void).
 * Salidas   : Ninguna (void).
 * Efectos   : Mueve el servo de 90 a 0 grados e imprime cada paso en monitor serie.
 */
static void barridoCerrarSuave(void) /* Barrido de cierre suave mas lento. */
{
    int angulo = 90;                /* Angulo inicial del cierre. */
    printf("[SERVO] Cierre suave (90 -> 0 deg, pausa %d ms por paso)...\n", PAUSA_CERRAR_MS); /* Aviso cierre. */
    fflush(stdout);                 /* Imprime de inmediato. */

    for (angulo = 90; angulo >= 0; angulo -= PASO_GRADOS) { /* Retrocede de 90 a 0 de 10 en 10. */
        moverMotor(angulo);         /* Mueve servo usando moverMotor(). */
        printf("  -> Angulo: %2d deg (%d us)\n", angulo, pulsoDesdeAngulo(angulo)); /* Usa pulsoDesdeAngulo para mostrar us. */
        fflush(stdout);             /* Imprime de inmediato. */
        esperar_ms(PAUSA_CERRAR_MS); /* Pausa mayor para cierre mas lento. */
    }                               /* Fin del for. */
}                                   /* Fin de barridoCerrarSuave. */
