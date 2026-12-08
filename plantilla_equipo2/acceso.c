/*
- Archivo:     acceso.c
- Equipo:      (Kevin Martin De la Rosa Dominguez
                Fernada Castillo Lopez
                Enrique Candia Herrera)
- Fecha:       (2026-12-08)
- Descripcion: Cerradura inteligente NFC. Este es el UNICO archivo que
-              escribe el equipo; se prueba en Dev-C++ y se carga en
-              el ESP32 sin cambiar una coma.
 */
#include <stdio.h>
#include "hardware.h"

int main(void)
{
    iniciarHardware();                 /* siempre lo primero */
    printf("=== CERRADURA NFC v0.2 ===\n");

    ledVerde(1);
    esperar(500);
    ledVerde(0);
    esperar(500);

    ledVerde(1);
    esperar(500);
    ledVerde(0);
    esperar(500);

    ledVerde(1);
    esperar(500);
    ledVerde(0);

    ledRojo(1);                        /* el rojo queda encendido: fin */
    printf("Fin del programa\n");
    return 0;
}
