# Misión 7: Modos de operación

*Versión 1.3 (2026-12-08)*

**Requisito** del encargado: poder poner la cerradura en mantenimiento o bloquearla.

**Objetivo:** Configurar el comportamiento de la cerradura con `switch`.

**Lo que necesitan:** `switch`, `case`, `break`, `default`, variables `char`.

## Pasos sugeridos

1. Declaren `char modo` con valor `'N'` (normal).
2. En `'N'`, la cerradura se comporta como en la hora 6.
3. En `'M'` (mantenimiento), abre de inmediato y se queda abierta con el verde encendido.
4. En `'B'` (bloqueada), solo enciende el rojo fijo.
5. Prueben cada modo cambiando la letra y volviendo a compilar.

## Pistas

- Cada `case` termina con `break`.
- `default` atrapa una letra que no esperaban.

## Listo cuando

- [ ] Los tres modos funcionan en la placa.
- [ ] Una letra desconocida muestra un aviso.

## Reto opcional

Quiten un `break` a propósito y expliquen qué pasa.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 7: modos normal, mantenimiento y bloqueada
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h07_acceso.c`.
