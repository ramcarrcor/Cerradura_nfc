/*
 * Archivo:     acceso.c          Punto de rescate: hora 11
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: El codigo de la hora 10 se ordena en funciones sin
 *              parametros. main ahora se lee como un indice.
 */
#include <stdio.h>
#include "hardware.h"

#define CLAVE_PULSOS  3
#define VENTANA_MS    3000
#define MAX_FALLIDOS  3
#define ANGULO_ABIERTO 90

void mostrarBanner(void);
void esperarPrimeraPresion(void);
void abrirPuerta(void);
void negarAcceso(void);
void bloquear(void);

int main(void)
{
    int pulsos, fallidos = 0;
    long inicio;

    iniciarHardware();
    mostrarBanner();
    servoPulso(500);

    while (1) {
        esperarPrimeraPresion();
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
            abrirPuerta();
        } else {
            fallidos = fallidos + 1;
            negarAcceso();
            if (fallidos >= MAX_FALLIDOS) {
                bloquear();
                fallidos = 0;
            }
        }
    }
    return 0;
}

/* mostrarBanner: letrero de inicio del sistema. */
void mostrarBanner(void)
{
    printf("==============================\n");
    printf("   CERRADURA NFC  v1.1\n");
    printf("==============================\n");
}

/* esperarPrimeraPresion: detiene el programa hasta que se presiona
   y se suelta el boton. */
void esperarPrimeraPresion(void)
{
    printf("\nEsperando clave de pulsos...\n");
    do {
        esperar(20);
    } while (!leerBoton());
    while (leerBoton()) {
        esperar(10);
    }
}

/* abrirPuerta: verde, barrido de apertura, 3 s abierta y cierre. */
void abrirPuerta(void)
{
    int angulo;

    printf("Acceso permitido\n");
    ledVerde(1);
    for (angulo = 0; angulo <= ANGULO_ABIERTO; angulo += 10) {
        servoPulso(500 + angulo * 2000 / 180);
        esperar(50);
    }
    esperar(3000);
    for (angulo = ANGULO_ABIERTO; angulo >= 0; angulo -= 10) {
        servoPulso(500 + angulo * 2000 / 180);
        esperar(50);
    }
    ledVerde(0);
}

/* negarAcceso: un destello rojo de 1 segundo. */
void negarAcceso(void)
{
    printf("Acceso negado\n");
    ledRojo(1);
    esperar(1000);
    ledRojo(0);
}

/* bloquear: senal de alarma y 10 s de cuenta regresiva. */
void bloquear(void)
{
    int i, j, ronda;

    for (ronda = 0; ronda < 3; ronda++) {
        for (j = 0; j < 3; j++) {
            ledRojo(1);
            esperar(100);
            ledRojo(0);
            esperar(100);
        }
        esperar(400);
    }
    printf("BLOQUEADA: ");
    for (i = 10; i > 0; i--) {
        printf("%d ", i);
        fflush(stdout);
        ledRojo(1);
        esperar(500);
        ledRojo(0);
        esperar(500);
    }
    printf("\nDesbloqueada\n");
}
