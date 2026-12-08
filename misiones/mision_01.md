# Misión 1: Conoce tu placa

*Versión 1.3 (2026-12-08)*

**Requisito** 10: el programa debe funcionar en la placa de **su** equipo.

**Objetivo:** Identificar exactamente qué placa tienen, decidir qué pines usarán antes de conectar nada y hacer su primer commit en GitHub.

**Lo que necesitan:** Su ESP32, internet, un celular para tomar una foto, y `placa.md` y `pines.h` de su carpeta.

## Pasos sugeridos

1. Lean el texto impreso en el módulo metálico de la placa y anótenlo en `placa.md`.
2. Investiguen qué familia de chip es (ESP32, ESP32-S3 o ESP32-C3) y cómo se conecta por USB.
3. Busquen el diagrama de pines (*pinout*) de su placa exacta y pongan el enlace en la ficha.
4. Elijan pines para LED verde, LED rojo, servo y lector, y escriban por qué cada uno.
5. Pasen esos números a `pines.h`.
6. Dibujen en papel el diagrama de flujo de la cerradura (requisitos 1 a 4), tómenle una foto y guárdenla como `diagrama_flujo.jpg`.

## Pistas

- No todos los pines sirven para todo: algunos los usa la memoria interna y otros deciden cómo arranca la placa. La hoja de datos del chip lo dice.
- El botón BOOT de la placa está conectado a un pin: ¿a cuál?
- Para editar `placa.md` y `pines.h` no necesitan Dev-C++: el lápiz de GitHub basta (Manual, *Hacer un cambio pequeño sin salir del navegador*).

## Listo cuando

- [ ] `placa.md` completa en GitHub, con la foto del diagrama visible al final.
- [ ] `pines.h` sin `-1` en LEDs, botón y servo.
- [ ] El historial de su carpeta muestra su primer commit.
- [ ] El profesor dio el visto bueno a la ficha.

## Retos opcionales

- Averigüen qué pines de su chip solo pueden ser entradas.
- Pasen su diagrama de flujo a texto con Mermaid dentro de `placa.md`: GitHub lo dibuja a partir de lo que escriban (no lee la foto). Los pasos y la tabla de símbolos están en el Manual, sección *Dibujar el diagrama de flujo con Mermaid*.

## Al terminar

El piloto sube los cambios desde el navegador, en este orden:

1. `diagrama_flujo.jpg` con **Add file → Upload files**, dentro de su carpeta.
2. `placa.md` y `pines.h` con el lápiz. La sección 6 de `placa.md` ya trae esta línea, que muestra la foto; no la borren y revisen que el nombre coincida letra por letra:

```
![Diagrama de flujo](diagrama_flujo.jpg)
```

Mensaje del último commit:

```
hora 1: ficha de la placa y pines elegidos
```
