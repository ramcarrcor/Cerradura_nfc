# Misión 12: Funciones que reciben y devuelven

*Versión 1.3 (2026-12-08)*

**Requisito** 6: una sola fórmula del servo para todo el programa.

**Objetivo:** Agregar parámetros y valores de retorno.

**Lo que necesitan:** Parámetros, `return`.

## Pasos sugeridos

1. Creen `int pulsoDesdeAngulo(int angulo)` con la fórmula de la hora 4.
2. Creen `void moverMotor(int angulo)` que la use.
3. Creen `void parpadearRojo(int veces, int ms)` e `int contarPulsos(int ventanaMs)`.
4. Hagan que `abrirPuerta` y `bloquear` reciban sus segundos como parámetro.
5. Creen `void imprimirHora(long ms)` y úsenla en cada intento.

## Pistas

- Lean cada firma en voz alta: qué devuelve, cómo se llama, qué recibe.
- Si la fórmula del servo aparece en más de un lugar, todavía no terminaron.

## Listo cuando

- [ ] La fórmula del servo aparece una sola vez.
- [ ] Cada intento muestra la hora en formato `[hh:mm:ss]`.

## Reto opcional

Hagan que `bloquear` reciba también cuántas rondas de alarma dar.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 12: funciones con parametros y retorno
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h12_acceso.c`.
