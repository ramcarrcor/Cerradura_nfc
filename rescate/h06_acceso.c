/*
 * Archivo:     acceso.c          Punto de rescate: hora 6
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Con if / else la cerradura decide: abre (verde y servo)
 *              o niega (rojo), y avisa si esta fuera de horario.
 */
#include <stdio.h>
#include "hardware.h"

int main(void)
{
    int presionado, enHorario;
    int horaSimulada = 9;
    int anguloAbierto = 90;

    iniciarHardware();
    printf("=== CERRADURA NFC v0.6 ===\n");
    servoPulso(500);                   /* empieza cerrada */
    printf("Manten presionado el boton (o tecla b en la PC)...\n");
    esperar(3000);

    presionado = leerBoton();
    enHorario = horaSimulada >= 7 && horaSimulada < 21;

    if (!enHorario) {
        printf("Fuera de horario\n");
        ledRojo(1);
    } else if (presionado) {
        printf("Acceso permitido\n");
        ledVerde(1);
        servoPulso(500 + anguloAbierto * 2000 / 180);
        esperar(3000);
        servoPulso(500);
        ledVerde(0);
    } else {
        printf("Acceso negado\n");
        ledRojo(1);
        esperar(1000);
        ledRojo(0);
    }
    return 0;
}
