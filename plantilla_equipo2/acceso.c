/*
 * Archivo:     acceso.c
 * Equipo:      (nombre del equipo e integrantes)
 * Fecha:       (aaaa-mm-dd)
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
