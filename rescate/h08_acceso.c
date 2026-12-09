/*
 * Archivo:     acceso.c          Punto de rescate: hora 8
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: La cerradura ya no se apaga: un ciclo infinito espera
 *              una "clave de pulsos" (presionar el boton 3 veces en
 *              3 segundos). Tres claves equivocadas la bloquean 10 s.
 */
#include <stdio.h>
#include "hardware.h"

#define CLAVE_PULSOS  3
#define VENTANA_MS    3000
#define MAX_FALLIDOS  3

int main(void)
{
    int pulsos, fallidos = 0;
    long inicio;
    int anguloAbierto = 90;

    iniciarHardware();
    printf("=== CERRADURA NFC v0.8 ===\n");
    servoPulso(500);

    while (1) {
        printf("\nEsperando clave de pulsos...\n");
        do {                                   /* espera la primera presion */
            esperar(20);
        } while (!leerBoton());
        while (leerBoton()) {                  /* espera a que la suelte */
            esperar(10);
        }

        pulsos = 1;
        inicio = tiempoMs();
        while (tiempoMs() - inicio < VENTANA_MS) {
            if (leerBoton()) {
                pulsos = pulsos + 1;
                while (leerBoton()) {
                    esperar(10);
                }
            }
            esperar(20);
        }
        printf("Pulsos: %d\n", pulsos);

        if (pulsos == CLAVE_PULSOS) {
            fallidos = 0;
            ledVerde(1);
            servoPulso(500 + anguloAbierto * 2000 / 180);
            esperar(3000);
            servoPulso(500);
            ledVerde(0);
        } else {
            fallidos = fallidos + 1;
            printf("Clave incorrecta (%d de %d)\n", fallidos, MAX_FALLIDOS);
            ledRojo(1);
            esperar(1000);
            ledRojo(0);
            if (fallidos >= MAX_FALLIDOS) {
                printf("BLOQUEADA 10 segundos\n");
                ledRojo(1);
                esperar(10000);
                ledRojo(0);
                fallidos = 0;
            }
        }
    }
    return 0;
}
