/*
 * Archivo:     acceso.c          Punto de rescate: hora 13
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Bitacora con arreglos: guarda la hora y el resultado de
 *              los ultimos 10 intentos. Cinco pulsos la muestran.
 *              El indice circular usa el % de la hora 4.
 */
#include <stdio.h>
#include "hardware.h"

#define CLAVE_PULSOS   3
#define VENTANA_MS     3000
#define MAX_FALLIDOS   3
#define ANGULO_ABIERTO 90
#define PULSOS_BITACORA 5
#define MAX_BITACORA  10

void mostrarBanner(void);
void esperarPrimeraPresion(void);
int contarPulsos(int ventanaMs);
int pulsoDesdeAngulo(int angulo);
void moverMotor(int angulo);
void abrirPuerta(int segundosAbierta);
void parpadearRojo(int veces, int ms);
void bloquear(int segundos);
void imprimirHora(long ms);
int registrarFallo(int fallidos);
int registrarEvento(long tiempos[], int resultados[], int total, int permitido);
void mostrarBitacora(long tiempos[], int resultados[], int total);

int main(void)
{
    int pulsos, fallidos = 0;
    long tiempos[MAX_BITACORA];        /* cuando ocurrio cada intento */
    int resultados[MAX_BITACORA];      /* 1 = abrio, 0 = negado */
    int total = 0;                     /* intentos registrados en total */

    iniciarHardware();
    mostrarBanner();
    moverMotor(0);

    while (1) {
        esperarPrimeraPresion();
        pulsos = contarPulsos(VENTANA_MS);
        imprimirHora(tiempoMs());
        printf("Pulsos: %d\n", pulsos);

        if (pulsos == PULSOS_BITACORA) {
            mostrarBitacora(tiempos, resultados, total);
        } else if (pulsos == CLAVE_PULSOS) {
            fallidos = 0;
            total = registrarEvento(tiempos, resultados, total, 1);
            abrirPuerta(3);
        } else {
            total = registrarEvento(tiempos, resultados, total, 0);
            fallidos = registrarFallo(fallidos);
        }
    }
    return 0;
}

/*
 * registrarFallo: niega el acceso y, al llegar a MAX_FALLIDOS, bloquea.
 * Recibe:   fallidos acumulados antes de este intento.
 * Devuelve: el nuevo numero de fallidos (0 despues de un bloqueo).
 */
int registrarFallo(int fallidos)
{
    fallidos = fallidos + 1;
    printf("Acceso negado (%d de %d)\n", fallidos, MAX_FALLIDOS);
    parpadearRojo(1, 1000);
    if (fallidos >= MAX_FALLIDOS) {
        bloquear(10);
        return 0;
    }
    return fallidos;
}

/*
 * registrarEvento: guarda un intento en la bitacora circular.
 * Los arreglos se modifican directamente (un arreglo no se copia).
 * Devuelve: el nuevo total de intentos.
 */
int registrarEvento(long tiempos[], int resultados[], int total, int permitido)
{
    int i = total % MAX_BITACORA;      /* al llenarse, sobrescribe el mas viejo */

    tiempos[i] = tiempoMs();
    resultados[i] = permitido;
    return total + 1;
}

/* mostrarBitacora: imprime los ultimos intentos, del mas viejo al mas nuevo. */
void mostrarBitacora(long tiempos[], int resultados[], int total)
{
    int i, inicio, cuantos;

    cuantos = total < MAX_BITACORA ? total : MAX_BITACORA;
    inicio = total - cuantos;
    printf("--- Bitacora: %d de %d intentos ---\n", cuantos, total);
    for (i = inicio; i < total; i++) {
        imprimirHora(tiempos[i % MAX_BITACORA]);
        printf("%s\n", resultados[i % MAX_BITACORA] ? "ABRIO" : "negado");
    }
}

void mostrarBanner(void)
{
    printf("==============================\n");
    printf("   CERRADURA NFC  v1.3\n");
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
