/*
 * Archivo:     acceso.c          Punto de rescate: hora 12
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Funciones con parametros y retorno. La formula del
 *              servo vive en un solo lugar y contar pulsos devuelve
 *              un resultado.
 */
#include <stdio.h>
#include "hardware.h"

#define CLAVE_PULSOS   3
#define VENTANA_MS     3000
#define MAX_FALLIDOS   3
#define ANGULO_ABIERTO 90

void mostrarBanner(void);
void esperarPrimeraPresion(void);
int contarPulsos(int ventanaMs);
int pulsoDesdeAngulo(int angulo);
void moverMotor(int angulo);
void abrirPuerta(int segundosAbierta);
void parpadearRojo(int veces, int ms);
void bloquear(int segundos);
void imprimirHora(long ms);

int main(void)
{
    int pulsos, fallidos = 0;

    iniciarHardware();
    mostrarBanner();
    moverMotor(0);

    while (1) {
        esperarPrimeraPresion();
        pulsos = contarPulsos(VENTANA_MS);
        imprimirHora(tiempoMs());
        printf("Pulsos: %d\n", pulsos);

        if (pulsos == CLAVE_PULSOS) {
            fallidos = 0;
            abrirPuerta(3);
        } else {
            fallidos = fallidos + 1;
            printf("Acceso negado (%d de %d)\n", fallidos, MAX_FALLIDOS);
            parpadearRojo(1, 1000);
            if (fallidos >= MAX_FALLIDOS) {
                bloquear(10);
                fallidos = 0;
            }
        }
    }
    return 0;
}

void mostrarBanner(void)
{
    printf("==============================\n");
    printf("   CERRADURA NFC  v1.2\n");
    printf("==============================\n");
}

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

/*
 * contarPulsos: cuenta las presiones del boton durante ventanaMs.
 * Recibe:   duracion de la ventana en milisegundos.
 * Devuelve: pulsos contados, incluida la primera presion.
 */
int contarPulsos(int ventanaMs)
{
    int pulsos = 1;
    long inicio = tiempoMs();

    while (tiempoMs() - inicio < ventanaMs) {
        if (leerBoton()) {
            pulsos = pulsos + 1;
            while (leerBoton()) {
                esperar(10);
            }
        }
        esperar(20);
    }
    return pulsos;
}

/*
 * pulsoDesdeAngulo: traduce grados (0 a 180) a microsegundos
 * (500 a 2500) para el servo SG90.
 */
int pulsoDesdeAngulo(int angulo)
{
    return 500 + angulo * 2000 / 180;
}

void moverMotor(int angulo)
{
    servoPulso(pulsoDesdeAngulo(angulo));
}

/* abrirPuerta: abre con barrido, espera los segundos indicados y cierra. */
void abrirPuerta(int segundosAbierta)
{
    int angulo;

    printf("Acceso permitido\n");
    ledVerde(1);
    for (angulo = 0; angulo <= ANGULO_ABIERTO; angulo += 10) {
        moverMotor(angulo);
        esperar(50);
    }
    esperar(segundosAbierta * 1000);
    for (angulo = ANGULO_ABIERTO; angulo >= 0; angulo -= 10) {
        moverMotor(angulo);
        esperar(50);
    }
    ledVerde(0);
}

/* parpadearRojo: 'veces' destellos de 'ms' milisegundos. */
void parpadearRojo(int veces, int ms)
{
    int i;

    for (i = 0; i < veces; i++) {
        ledRojo(1);
        esperar(ms);
        ledRojo(0);
        esperar(ms / 2);
    }
}

/* bloquear: alarma y cuenta regresiva de 'segundos'. */
void bloquear(int segundos)
{
    int i, ronda;

    for (ronda = 0; ronda < 3; ronda++) {
        parpadearRojo(3, 100);
        esperar(400);
    }
    printf("BLOQUEADA: ");
    for (i = segundos; i > 0; i--) {
        printf("%d ", i);
        fflush(stdout);
        parpadearRojo(1, 600);
        esperar(100);
    }
    printf("\nDesbloqueada\n");
}

/* imprimirHora: muestra ms como [hh:mm:ss] desde el encendido. */
void imprimirHora(long ms)
{
    long s = ms / 1000;

    printf("[%02ld:%02ld:%02ld] ", s / 3600, s % 3600 / 60, s % 60);
}
