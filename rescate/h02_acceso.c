/*
 * Archivo:     acceso.c          Punto de rescate: hora 2
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Primer programa en la placa: letrero de bienvenida y
 *              tres parpadeos del LED verde.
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
