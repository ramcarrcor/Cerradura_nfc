# Misión 3: Todo en variables

*Versión 1.5 (2026-12-08)*

**Requisito** 1: la cerradura conoce su estado.

**Objetivo:** Que los tiempos y datos de la cerradura vivan en variables con el tipo correcto.

**Lo que necesitan:** `int`, `float`, `char`, `printf` con `%d`, `%f` y `%c`, `sizeof`.

## Pasos sugeridos

1. Declaren al inicio de `main` las variables: versión, milisegundos encendido, milisegundos apagado, estado (`'C'` o `'A'`) y segundos de apertura.
2. Muestren esos datos en el letrero con su formato correcto.
3. Cambien los números fijos del parpadeo por las variables.
4. Impriman `sizeof(int)` en Dev-C++ y en la placa, y comparen.

## Pistas

- En C89 todas las declaraciones van antes de cualquier instrucción.
- Un `float` se imprime con `%.1f` para ver un decimal.

## Listo cuando

- [ ] Cambiar el ritmo del parpadeo requiere cambiar un solo número.
- [ ] El letrero muestra estado y tiempo de apertura.

## Reto opcional

Agreguen una variable `char` con la inicial del equipo e imprimanla también como número con `%d`. ¿Qué número sale?

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 3: tiempos y estado en variables
```

Después, en un commit aparte, el piloto sube a `ejercicios/` el ejercicio rápido de cada integrante, con el nombre `h03_variables_nombre.c` (por ejemplo `h03_variables_ana.c`). Mensaje sugerido: `hora 3: ejercicios rapidos`.

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h03_acceso.c`.
/*
 * Archivo: acceso.c
 * Descripcion: Cerradura inteligente NFC - Mision 3: Todo en variables
 *              Se prueba en Dev-C++ y se carga en el ESP32 sin cambiar una coma.
 */
#include <stdio.h>
#include "hardware.h"

/* Definicion de pines del ESP32 */
#define led_Verde  25
#define led_Rojo   32
#define pin_Senal  27

int main(void)
{
    /* =================================================================
     * 1. DECLARACION DE VARIABLES AL INICIO DE MAIN (Regla estricta C89)
     * ================================================================= */
    int version = 1;            /* Version del sistema */
    int ms_encendido = 500;     /* Tiempo encendido en milisegundos */
    int ms_apagado = 500;       /* Tiempo apagado en milisegundos */
    char estado = 'C';          /* 'C' = Cerrada, 'A' = Abierta */
    float seg_apertura = 3.5f;  /* Segundos que permanece abierta */
    char inicial_equipo = 'T';  /* Reto opcional: 'T' de Tres (Equipo 3) */

    /* =================================================================
     * 2. INICIALIZACION Y LETRERO CON FORMATOS (%d, %.1f, %c)
     * ================================================================= */
    iniciarHardware(); /* siempre lo primero */

    printf("=== CERRADURA NFC - EQUIPO 3 ===\n");
    printf("Version del sistema : %d\n", version);
    printf("Estado actual       : %c\n", estado);
    printf("Tiempo de apertura  : %.1f segundos\n", seg_apertura);
    printf("Ritmo de parpadeo   : %d ms ON / %d ms OFF\n", ms_encendido, ms_apagado);
    
    /* Tamano de un entero en bytes (4 en PC/Dev-C++ y 4 en ESP32) */
    printf("Tamano de int       : %d bytes\n", (int)sizeof(int));

    /* Reto opcional: imprime el char como letra (%c) y su codigo ASCII (%d) */
    printf("Inicial equipo      : %c (Codigo ASCII: %d)\n", inicial_equipo, inicial_equipo);
    printf("=================================\n\n");

    /* =================================================================
     * 3. PARPADEO USANDO LAS VARIABLES DE TIEMPO
     * ================================================================= */
    while (1)
    {
        /* Enciende LEDs usando tus pines definidos */
        escribirPin(led_Verde, 1);
        escribirPin(led_Rojo, 1);
        esperarMs(ms_encendido);   /* Usa la variable en lugar de numero fijo */

        /* Apaga LEDs */
        escribirPin(led_Verde, 0);
        escribirPin(led_Rojo, 0);
        esperarMs(ms_apagado);     /* Usa la variable en lugar de numero fijo */
    }

    return 0;
}

