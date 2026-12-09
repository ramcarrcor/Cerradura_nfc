# Misión 11: Ordenar en funciones

*Versión 1.3 (2026-12-08)*

**Requisito** 10: código que cualquiera del equipo pueda leer y cambiar.

**Objetivo:** Reorganizar la versión 1.0 en funciones sin parámetros hasta que `main` se lea como un índice.

**Lo que necesitan:** Prototipos, llamadas y definiciones.

## Pasos sugeridos

1. Escriban los prototipos antes de `main`.
2. Muevan a funciones: el letrero, esperar la primera pulsación, abrir la puerta, negar el acceso y bloquear.
3. Escriban la ficha de documentación de cada función.
4. Abran `hardware/hardware_pc.c` y busquen cómo está hecha `ledVerde`.

## Pistas

- Si la cerradura funcionaba antes, debe funcionar exactamente igual después: es solo reorganizar.
- Las variables de una función solo existen dentro de ella.

## Listo cuando

- [ ] `main` tiene menos de 30 líneas.
- [ ] Todo se comporta igual que en la hora 10.
- [ ] Cada función tiene su ficha.

## Reto opcional

¿Qué otra parte del `main` se podría convertir en función?

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 11: codigo ordenado en funciones
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h11_acceso.c`.
