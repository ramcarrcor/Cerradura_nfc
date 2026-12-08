/*
 * Archivo:     hardware_pc.c
 * Version:     1.3 (2026-12-08)
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Capa de hardware SIMULADA para probar acceso.c en la PC
 *              (Dev-C++ en Windows, o gcc en Linux). Los LEDs y el servo
 *              se muestran como texto; el teclado simula el boton ('b')
 *              y la tarjeta ('t'). Los alumnos la abren en la hora 11
 *              para descubrir que eran funciones normales.
 */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200112L    /* para select y gettimeofday en Linux */
#endif

#include <stdio.h>
#include <time.h>
#include "hardware.h"
#include "pines.h"

#ifdef _WIN32
#include <conio.h>                 /* _kbhit y _getch de Dev-C++ */
#else
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#endif

static int teclaPendiente = 0;     /* ultima tecla leida y aun no usada */
static int botonRecienPresionado = 0; /* simula soltar el boton */

#ifdef _WIN32
static clock_t inicio;
#else
static struct timeval inicio;
#endif

/*
 * revisarTeclado: si se presiono una tecla, la guarda en teclaPendiente.
 * Solo conserva 'b' (boton) y 't' (tarjeta); las demas se ignoran.
 */
static void revisarTeclado(void)
{
    int c = 0;

    if (teclaPendiente != 0) {
        return;
    }
#ifdef _WIN32
    if (_kbhit()) {
        c = _getch();
    }
#else
    {
        fd_set lectura;
        struct timeval cero;

        FD_ZERO(&lectura);
        FD_SET(0, &lectura);
        cero.tv_sec = 0;
        cero.tv_usec = 0;
        if (select(1, &lectura, NULL, NULL, &cero) > 0) {
            unsigned char ch;

            if (read(0, &ch, 1) == 1) {   /* una tecla a la vez */
                c = ch;
            }
        }
    }
#endif
    if (c == 'b' || c == 't') {
        teclaPendiente = c;
    }
}

void iniciarHardware(void)
{
#ifdef _WIN32
    inicio = clock();
#else
    gettimeofday(&inicio, NULL);
#endif
    printf("[PC] Hardware simulado. Tecla b = boton, tecla t = tarjeta.\n");
}

void ledVerde(int encendido)
{
    printf("[LED VERDE %s]\n", encendido ? "ENCENDIDO" : "apagado");
}

void ledRojo(int encendido)
{
    printf("[LED ROJO %s]\n", encendido ? "ENCENDIDO" : "apagado");
}

long tiempoMs(void)
{
#ifdef _WIN32
    return (long)((clock() - inicio) * 1000L / CLOCKS_PER_SEC);
#else
    struct timeval ahora;

    gettimeofday(&ahora, NULL);
    return (ahora.tv_sec - inicio.tv_sec) * 1000L + (ahora.tv_usec - inicio.tv_usec) / 1000L;
#endif
}

/*
 * esperar: pausa real de 'ms' milisegundos. Mientras espera revisa el
 * teclado, para no perder una presion de tecla.
 */
void esperar(int ms)
{
    long fin = tiempoMs() + ms;

    while (tiempoMs() < fin) {
        revisarTeclado();
#ifndef _WIN32
        {
            struct timespec pausa;

            pausa.tv_sec = 0;
            pausa.tv_nsec = 1000000L;   /* 1 ms para no acaparar el CPU */
            nanosleep(&pausa, NULL);
        }
#endif
    }
}

/*
 * leerBoton: cada tecla 'b' cuenta como presionar Y soltar el boton:
 * devuelve 1 una vez y en la siguiente llamada devuelve 0.
 */
int leerBoton(void)
{
    if (botonRecienPresionado) {
        botonRecienPresionado = 0;
        return 0;
    }
    revisarTeclado();
    if (teclaPendiente == 'b') {
        teclaPendiente = 0;
        botonRecienPresionado = 1;
        printf("[BOTON presionado]\n");
        return 1;
    }
    return 0;
}

void servoPulso(int microsegundos)
{
    if (microsegundos < 500 || microsegundos > 2500) {
        printf("[SERVO: pulso %d us fuera de rango 500-2500, ignorado]\n", microsegundos);
        return;
    }
    printf("[SERVO pulso %d us]\n", microsegundos);
}

int leerTarjeta(char uid[])
{
    revisarTeclado();
    if (teclaPendiente == 't') {
        teclaPendiente = 0;
        printf("[NFC] UID de la tarjeta: ");
        if (scanf("%14s", uid) != 1) {
            return 0;
        }
        return 1;
    }
    return 0;
}
