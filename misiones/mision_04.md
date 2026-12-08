# Misión 4: La fórmula del servo

*Versión 1.3 (2026-12-08)*

**Requisito** 6: la puerta se mueve con el servo.

**Objetivo:** Convertir grados a microsegundos para mover el servo, y usar `/`, `%` y el casteo a favor de la cerradura.

**Lo que necesitan:** Operadores aritméticos, casteo, `servoPulso()`, `tiempoMs()`. Conecten el servo.

## Pasos sugeridos

1. El servo recibe de 500 µs (0 grados) a 2500 µs (180 grados). Encuentren en papel la fórmula de grados a microsegundos.
2. Muevan el servo a 0, luego a 90 grados y de regreso a 0, con un segundo entre cada movimiento.
3. Escriban la fórmula en dos órdenes distintos y comparen el resultado para 90 grados.
4. Conviertan `tiempoMs()` a horas, minutos y segundos (`hh:mm:ss`) con `/` y `%`.
5. Calculen el porcentaje de intentos negados con 3 negados de 8 intentos.

## Pistas

- Con enteros, 90 / 180 vale 0.
- `(float)3 / 8` no es lo mismo que `(float)(3 / 8)`.
- `%02d` imprime un número con dos dígitos.

## Listo cuando

- [ ] El servo llega a 90 grados en la placa.
- [ ] El porcentaje sale 37.5, no 0.
- [ ] Pueden explicar por qué un orden de la fórmula falla.

## Reto opcional

¿Qué pasa con `(int)3.99`? ¿Y si quieren redondear en lugar de truncar?

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 4: formula del servo y reloj hh:mm:ss
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h04_acceso.c`.
