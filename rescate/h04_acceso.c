/*
 * Archivo:     acceso.c          Punto de rescate: hora 4
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Aritmetica y casteo al servicio de la cerradura:
 *              angulo -> pulso del servo, milisegundos -> hh:mm:ss,
 *              y porcentaje de intentos negados.
 */
#include <stdio.h>
#include "hardware.h"

int main(void)
{
    int angulo, pulso;
    long total;
    int horas, minutos, segundos;
    int intentos = 8, negados = 3;     /* datos de prueba */
    float porcentaje;
    float segundosAbierta = 3.5f;
    int msAbierta;

    iniciarHardware();
    printf("=== CERRADURA NFC v0.4 ===\n");

    /* El servo SG90 va de 0 a 180 grados con pulsos de 500 a 2500 us */
    angulo = 90;
    pulso = 500 + angulo * 2000 / 180;           /* primero multiplica */
    printf("%d grados -> %d us\n", angulo, pulso);
    printf("Orden equivocado: %d us\n", 500 + angulo / 180 * 2000);

    servoPulso(500 + 0 * 2000 / 180);            /* 0 grados: cerrado */
    esperar(1000);
    servoPulso(pulso);                           /* 90 grados: abierto */
    esperar(1000);
    servoPulso(500);

    /* Casteo: float a int corta los decimales, no redondea */
    msAbierta = (int)(segundosAbierta * 1000);
    printf("Puerta abierta %d ms\n", msAbierta);

    /* Sin el (float), 3 / 8 da 0 por ser division entera */
    porcentaje = (float)negados / intentos * 100;
    printf("Intentos negados: %.1f %%\n", porcentaje);

    /* Hora de encendido en formato reloj, con / y % */
    total = tiempoMs() / 1000;
    horas = (int)(total / 3600);
    minutos = (int)(total % 3600 / 60);
    segundos = (int)(total % 60);
    printf("Encendida desde hace %02d:%02d:%02d\n", horas, minutos, segundos);
    return 0;
}
