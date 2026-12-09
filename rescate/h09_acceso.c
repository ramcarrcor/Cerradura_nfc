/*
 * Archivo:     acceso.c          Punto de rescate: hora 9
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Ciclos for: la puerta abre y cierra con un barrido suave
 *              de 10 en 10 grados, y el bloqueo muestra una cuenta
 *              regresiva y hace parpadear el LED rojo.
 */
#include <stdio.h>
#include "hardware.h"

#define CLAVE_PULSOS  3
#define VENTANA_MS    3000
#define MAX_FALLIDOS  3

int main(void)
{
    int pulsos, fallidos = 0;
    int angulo, i;
    long inicio;
    int anguloAbierto = 90;

    iniciarHardware();
    printf("=== CERRADURA NFC v0.9 ===\n");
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
            for (angulo = 0; angulo <= anguloAbierto; angulo += 10) {
                servoPulso(500 + angulo * 2000 / 180);   /* abre poco a poco */
                esperar(50);
            }
            esperar(3000);
            for (angulo = anguloAbierto; angulo >= 0; angulo -= 10) {
                servoPulso(500 + angulo * 2000 / 180);   /* cierra */
                esperar(50);
            }
            ledVerde(0);
        } else {
            fallidos = fallidos + 1;
            printf("Clave incorrecta (%d de %d)\n", fallidos, MAX_FALLIDOS);
            ledRojo(1);
            esperar(1000);
            ledRojo(0);
            if (fallidos >= MAX_FALLIDOS) {
                printf("BLOQUEADA: ");
                for (i = 10; i > 0; i--) {             /* cuenta regresiva */
                    printf("%d ", i);
                    fflush(stdout);
                    ledRojo(1);
                    esperar(500);
                    ledRojo(0);
                    esperar(500);
                }
                printf("\nDesbloqueada\n");
                fallidos = 0;
            }
        }
    }
    return 0;
}
