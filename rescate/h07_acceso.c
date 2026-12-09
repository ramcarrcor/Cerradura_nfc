/*
 * Archivo:     acceso.c          Punto de rescate: hora 7
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Modos de operacion con switch:
 *              'N' normal, 'M' mantenimiento (abre sin pedir nada),
 *              'B' bloqueada (rojo fijo). Se cambia la letra y se recarga.
 */
#include <stdio.h>
#include "hardware.h"

int main(void)
{
    char modo = 'N';                   /* configuracion de la cerradura */
    int anguloAbierto = 90;

    iniciarHardware();
    printf("=== CERRADURA NFC v0.7 === modo %c\n", modo);
    servoPulso(500);

    switch (modo) {
        case 'N':
            printf("Manten presionado el boton (o tecla b)...\n");
            esperar(3000);
            if (leerBoton()) {
                ledVerde(1);
                servoPulso(500 + anguloAbierto * 2000 / 180);
                esperar(3000);
                servoPulso(500);
                ledVerde(0);
            } else {
                ledRojo(1);
                esperar(1000);
                ledRojo(0);
            }
            break;
        case 'M':
            printf("Mantenimiento: puerta abierta\n");
            ledVerde(1);
            servoPulso(500 + anguloAbierto * 2000 / 180);
            break;
        case 'B':
            printf("Cerradura bloqueada\n");
            ledRojo(1);
            break;
        default:
            printf("Modo desconocido: %c\n", modo);
    }
    return 0;
}
