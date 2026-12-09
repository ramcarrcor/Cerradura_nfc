/*
 * Archivo:     acceso.c          Punto de rescate: hora 10
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Ciclos anidados: barra de progreso mientras la puerta
 *              abre, y senal de bloqueo de 3 rondas de 3 destellos.
 *              Version 1.0: cierre de la sesion 1.
 */
#include <stdio.h>
#include "hardware.h"

#define CLAVE_PULSOS  3
#define VENTANA_MS    3000
#define MAX_FALLIDOS  3

int main(void)
{
    int pulsos, fallidos = 0;
    int angulo, i, j, ronda;
    long inicio;
    int anguloAbierto = 90;

    iniciarHardware();
    printf("=== CERRADURA NFC v1.0 ===\n");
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
                printf("%3d |", angulo);
                for (j = 0; j < angulo / 10; j++) {      /* barra de progreso */
                    printf("#");
                }
                printf("\n");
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
                for (ronda = 0; ronda < 3; ronda++) {    /* senal de alarma */
                    for (j = 0; j < 3; j++) {
                        ledRojo(1);
                        esperar(100);
                        ledRojo(0);
                        esperar(100);
                    }
                    esperar(400);
                }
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
