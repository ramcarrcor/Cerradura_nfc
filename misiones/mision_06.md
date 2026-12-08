# Misión 6: Abre o niega

*Versión 1.3 (2026-12-08)*

**Requisitos** 2 y 3: verde y puerta si hay acceso; rojo si no.

**Objetivo:** Que la cerradura tome una decisión con `if` / `else`.

**Lo que necesitan:** `if`, `else if`, `else` y todo lo anterior.

## Pasos sugeridos

1. Si está fuera de horario, avisen y enciendan el rojo.
2. Si hay acceso, enciendan el verde, abran el servo a 90 grados, esperen 3 segundos y cierren.
3. Si no, un destello rojo de 1 segundo.
4. Prueben las tres ramas en Dev-C++ antes de ir a la estación.

## Pistas

- El orden de las condiciones importa: revisen primero lo que descarta todo lo demás.
- Usen llaves en cada rama, aunque tenga una sola línea.

## Listo cuando

- [ ] Las tres ramas funcionan en la PC.
- [ ] En la placa, la puerta abre con el botón y no abre sin él.

## Reto opcional

Agreguen un mensaje distinto si el sistema está desactivado.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 6: la puerta abre con el boton y niega sin el
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h06_acceso.c`.
