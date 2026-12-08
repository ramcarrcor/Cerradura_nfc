# Misión 9: Movimiento suave

*Versión 1.3 (2026-12-08)*

**Requisito** 6: la puerta abre y cierra suave, no de golpe.

**Objetivo:** Usar `for` para el barrido del servo y la cuenta regresiva del bloqueo.

**Lo que necesitan:** `for`, contadores, la fórmula de la hora 4.

## Pasos sugeridos

1. Abran la puerta con un `for` de 0 a 90 grados de 10 en 10, con una pausa corta entre cada paso.
2. Ciérrenla con otro `for` de 90 a 0.
3. Durante el bloqueo, muestren una cuenta regresiva de 10 a 1 mientras parpadea el rojo.

## Pistas

- `fflush(stdout);` hace que el número aparezca de inmediato en pantalla.
- Prueben pausas de 30, 50 y 100 ms y elijan la que se vea mejor.

## Listo cuando

- [ ] El servo se mueve de forma escalonada y visible.
- [ ] La cuenta regresiva baja de 10 a 1.

## Reto opcional

Hagan que el cierre sea más lento que la apertura.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 9: barrido suave y cuenta regresiva
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h09_acceso.c`.
