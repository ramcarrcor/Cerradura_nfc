/*
 * Archivo:     acceso.c          Punto de rescate: hora 3
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Los tiempos y datos de la cerradura viven en variables.
 *              Cambiar el ritmo del parpadeo es cambiar un solo numero.
 */
#include <stdio.h>
#include "hardware.h"

int main(void)
{
    int version = 3;
    int msEncendido = 300;             /* cuanto dura prendido el LED */
    int msApagado = 700;
    char estado = 'C';                 /* C = cerrada, A = abierta */
    float segundosAbierta = 3.5f;      /* tiempo que la puerta queda abierta */

    iniciarHardware();
    printf("=== CERRADURA NFC v0.%d ===\n", version);
    printf("Estado: %c | Tiempo de apertura: %.1f s\n", estado, segundosAbierta);
    printf("Un int ocupa %d bytes en esta maquina\n", (int)sizeof(int));

    ledVerde(1);
    esperar(msEncendido);
    ledVerde(0);
    esperar(msApagado);

    ledVerde(1);
    esperar(msEncendido);
    ledVerde(0);
    esperar(msApagado);

    ledVerde(1);
    esperar(msEncendido);
    ledVerde(0);
    return 0;
}
