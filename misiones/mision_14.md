# Misión 14: Llega el NFC

*Versión 1.3 (2026-12-08)*

**Requisitos** 2 y 3 con tarjetas reales.

**Objetivo:** Leer tarjetas NFC y compararlas con una lista de UIDs autorizados.

**Lo que necesitan:** Cadenas, `'\0'`, `strcmp`, `strlen`, `leerTarjeta()`. Conecten el lector RC522.

## Pasos sugeridos

1. Declaren `char uid[15];` y una lista `char autorizadas[5][15]` con dos UIDs de ejemplo.
2. En el ciclo principal, revisen primero si hay tarjeta; si no, revisen el botón.
3. Escriban una función que diga si un UID está en la lista, usando `strcmp`.
4. Escriban `aMayusculas` para que `a1b2c3d4` y `A1B2C3D4` cuenten igual.
5. En la placa, lean el UID de su tarjeta en el monitor serie y agréguenlo a la lista.

## Pistas

- Las cadenas no se comparan con `==`.
- `'a' - 'A'` es la distancia entre minúsculas y mayúsculas: un `char` es un número.

## Listo cuando

- [ ] Su tarjeta abre la puerta en la placa.
- [ ] Una tarjeta desconocida cuenta como fallo y se registra en la bitácora.
- [ ] La clave de pulsos sigue funcionando.

## Reto opcional

Muestren cuántos caracteres tiene cada UID leído.

## Al terminar

Suban `acceso.c` a GitHub con el mensaje:

```
hora 14: lectura de tarjetas NFC
```

Si se atrasaron, al empezar la siguiente hora encontrarán la versión oficial en `rescate/h14_acceso.c`.
