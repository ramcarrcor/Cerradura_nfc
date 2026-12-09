# Misión 13: La bitácora

*Versión 1.3 (2026-12-08)*

**Requisito** 7: guardar los últimos intentos con hora y resultado.

**Objetivo:** Usar arreglos para guardar los últimos 10 intentos.

**Lo que necesitan:** Arreglos, índices, paso de arreglos a funciones, `%`.

## Pasos sugeridos

1. Declaren un arreglo de 10 `long` para las horas y otro de 10 `int` para los resultados.
2. Cada intento se guarda en la posición `total % 10`: al llenarse, sobrescribe el más viejo.
3. Creen una función que registre un intento y otra que muestre la bitácora.
4. Si alguien da 5 pulsos, muestren la bitácora en lugar de contar un fallo.

## Pistas

- Los índices van de 0 a 9; el 10 ya está fuera.
- Un arreglo que pasa a una función se modifica directamente: no se copia.

## Listo cuando

- [ ] Tras 12 intentos, la bitácora muestra solo los últimos 10, en orden.
- [ ] 5 pulsos muestran la bitácora.

## Reto opcional

Muestren también cuántos intentos fueron exitosos en total.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 13: bitacora de los ultimos 10 intentos
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h13_acceso.c`.
