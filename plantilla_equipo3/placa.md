# Ficha técnica de nuestra placa

**Equipo:** 
**Integrantes:** 

## 1. Identificación

| Dato | Lo que encontramos | Cómo lo supimos |
| --- | --- | --- |
| Texto impreso en el módulo metálico | | |
| Familia del chip (ESP32, ESP32-S3, ESP32-C3) | | |
| Conector USB | | |
| Chip convertidor USB-serie (CH340, CP2102 o USB nativo) | | |
| Número de pines de la placa | | |
| Pin del botón BOOT | | |

## 2. Diagrama de pines

Enlace o foto del diagrama de pines (pinout) de nuestra placa:

## 3. Pines que vamos a usar

| Función | Pin | Por qué elegimos ese pin |
| --- | --- | --- |
| LED verde | | |
| LED rojo | | |
| Servo | | |
| SPI SCK | | |
| SPI MOSI | | |
| SPI MISO | | |
| RC522 SS (SDA) | | |
| RC522 RST | | |

## 4. Pines que NO debemos usar y por qué

- 

## 5. Visto bueno del profesor

- [ ] Revisado antes de conectar

## 6. Diagrama de flujo de la cerradura (requisitos 1 a 4)
```mermaid
flowchart TD
    A([Inicio]) --> B[/al encender mostrar letrero y la cerradura quede cerradad/]
    B --> C{¿hay tarjeta?}
    C -- No --> D[Probar clave]
    D --> C
    C -- Sí --> E[Girar y abrir]
    E --> F([Fin])
```

![Diagrama de flujo](diagrama_flujo.jpg)
