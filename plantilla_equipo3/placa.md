# Ficha técnica de nuestra placa

**Equipo:** 
**Integrantes:** 

## 1. Identificación

| Dato | Lo que encontramos | Cómo lo supimos |
| --- | --- | --- |
| Texto impreso en el módulo metálico |ESP-32U |TEXTO IMPRESO EN LA PLACA  |
| Familia del chip (ESP32, ESP32-S3, ESP32-C3) |ESP32 |TEXTO IMPRESO  |
| Conector USB |TIPO MICRO USB  | SIMPLE VISTA |
| Chip convertidor USB-serie (CH340, CP2102 o USB nativo) |CH340 | CONSULTAMOS SUS CARACTERISTICAS |
| Número de pines de la placa | 40 PINES |SIMPLE VISA |
| Pin del botón BOOT | UN SOLO PIN DE BOOT |SIMPLE VISTA  |

## 2. Diagrama de pines

Enlace o foto del diagrama de pines (pinout) de nuestra placa:https://www.mercadolibre.com.mx/placa-esp32-esp32u-antena-externa-wifi-bt-devkitc-jgf78/up/MLMU4228836857

## 3. Pines que vamos a usar

| Función | Pin | Por qué elegimos ese pin |
| --- | --- | --- |
| LED verde |PIN25 |ES UN PIN DIGITAL DE SALIDA , NO AFECTA AL ARRANQUE DEL MICROCONTROLADOR Y NO TIENE RESTRICCIONES DE SU USO. PARA INDICAR ENCCENDIDO  |
| LED rojo |PIN26 |ES UN PIN DIGITAL DE SALIDA , NO TIENE RESTRICCIONES DE SU USO . INDICA PARO TOTAL  |
| Servo | PIN17| PIN DIGITAL DE SALIDAS PARA ENVIAR SEÑAL Y ORDENES A UN SERVO MOTOR |
| SPI SCK |PIN 18 |SIRVE PARA INDICAR Y ENVIAR UNA FRECUENCIA DE RELOJ  |
| SPI MOSI |PIN 23 |ENVIA SEÑALES DE SALIDAS DE DATOS   |
| SPI MISO | PIN 19|RECIBE LAS SEÑALES NATIVAS DEL SENSOR RC522 Y ACTUA EL SP32 A LAS ORDENES  |
| RC522 SS (SDA) |PIN21 | ES UN PIN DIGITAL QUE SE USA COMO ESCLAVO PARA INDICAR LA SINCRONIZACCION CON EL SENSOR RC522|
| RC522 RST |PIN 22 |PIN DIGITAL DE SALIDA , PARA REINICIAR LOS DATOS DEL SENSOR DEL RC522 SI LLEGHA A BLOQUEARSE |

## 4. Pines que NO debemos usar y por qué
- **GPIO 6, 7, 8, 9, 10 y 11 (Pines de memoria Flash):** Están conectados internamente a la memoria flash donde se guarda el programa del ESP32; si conectamos algún componente aquí, el microcontrolador se bloqueará o se reiniciará constantemente.
- **GPIO 34, 35, 36 (VP) y 39 (VN) (Pines de solo entrada):** Funcionan únicamente para leer señales de entrada y no tienen circuitos de salida ni resistencias internas, por lo que no sirven para controlar LEDs, servomotores ni enviar datos (MOSI).
- **GPIO 0, 2, 12 y 15 (Pines de arranque / Strapping Pins):** Definen el modo de inicio del ESP32 cuando recibe energía; conectar componentes que cambien su voltaje al encender puede impedir que el programa arranque correctamente.
- **GPIO 1 (TX0) y GPIO 3 (RX0) (Pines de programación USB):** Se utilizan para cargar el código desde la computadora y ver mensajes en el Monitor Serial, por lo que usarlos puede provocar errores al subir el programa.

- 

## 5. Visto bueno del profesor

- [ ] Revisado antes de conectar

## 6. Diagrama de flujo de la cerradura (requisitos 1 a 4)
```mermaid
flowchart TD
    A([Inicio]) --> B[/al encender muedtra un letrero y queda cerrada/]
    B --> C{¿hay llave?}
    C -- si -->Q{esta autorizada?}
    Q-- si --> D[autorizado]
    Q-- no --> E[no autorizado]
    D--> I([Fin])
    E--> F[led rojo no hay acceso, tres intentos se activa la alarma]
    F--> I([Fin])
    C--no -->G[/usar clave/]
    G-->H[registrar nombre, hora , y intentos]
    H-->V{esta bien la informacion?}
    V-- si -->D[autorizado]
    V-- no -->E[no autorizado]
```

![Diagrama de flujo](diagrama_flujo.jpg)
