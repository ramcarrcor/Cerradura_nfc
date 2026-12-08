/*
 * Archivo:     acceso.c
 * Equipo:      (Kevin Martin De la Rosa Dominguez
                Fernada Castillo Lopez
                Enrique Candia Herrera)
 * Fecha:       (2026-12-08)
 * Descripcion: Cerradura inteligente NFC. Este es el UNICO archivo que
 *              escribe el equipo; se prueba en Dev-C++ y se carga en
 *              el ESP32 sin cambiar una coma.
 */
#include <stdio.h>
#include "hardware.h"

int main(void)
{
    iniciarHardware();                 /* siempre lo primero */
    printf("=== CERRADURA NFC ===\n");

    /* Su codigo va aqui */

    return 0;
}
