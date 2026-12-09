# Ficha técnica de nuestra placa

**Equipo:2** 
**Integrantes:Kevin De la Rosa,Fernanda Castillo y Enrique Candia** 

## 1. Identificación

| Dato | Lo que encontramos | Cómo lo supimos |
| --- | --- | --- |
| Texto impreso en el módulo metálico | ESP-MODULE-32 | Lectura directa del texto grabado en el blindaje matálico de la placa. |
| Familia del chip (ESP32, ESP32-S3, ESP32-C3) | ESP32 | Por la designación ESP-MODULE-32 y la distribución de pines (DX,VN,VP). |
| Conector USB | Micro-USB | Inspección visual del puerto en la parte inferior de la placa. |
| Chip convertidor USB-serie (CH340, CP2102 o USB nativo) | CP2102 | Integrado cuadrado junto al puerto USB/botón BOOT (confirmable en la carcasa del chip o en el puerto COM de la PC.) |
| Número de pines de la placa | 30 pines | Conteo físico de los pines en las dos filas laterales (15 por lado). |
| Pin del botón BOOT | GPIO0 | Botón BOOT integrado en la placa, asociado a GPIO0 en esta familia de desarrollo. |

## 2. Diagrama de pines

Enlace o foto del diagrama de pines (pinout) de nuestra placa: https://share.google/7Zpp9WSSFMQT8RkYo 

## 3. Pines que vamos a usar

| Función | Pin | Por qué elegimos ese pin |
| --- | --- | --- |
| LED verde | D25 (GPIO25) | Salida digital/ADC2_8 DAC1/soporta PWM. |
| LED rojo | D26 (GPIO26) | Salida digital/ADC2_9 DAC2/soporta PWM. |
| Servo | D27 (GPIO27) | Salida digital/ADC2_7 Touch7/soporta PWM (ideal para pulsos de 500-2500 µs). |
| SPI SCK | D18 (GPIO18) | Marcado como SCK / V_SPI_CLK (reloj VSPI) y soporta PWM. |
| SPI MOSI | D23 (GPIO23) | Marcado como MOSI / V_SPI_D (datos VSPI) y soporta PWM. |
| SPI MISO | D19 (GPIO19) | Marcado como MISO / V_SPI_Q (datos VSPI) y soporta PWM. |
| RC522 SS (SDA) | D5 (GPIO5) | Marcado de sincronisado de relojes y soporta PWM. |
| RC522 RST | D22 (GPIO22) | Marcado de sincronisado de relojes y soporta PWM. |

## 4. Pines que NO debemos usar y por qué
 1. No se deben de usar del pin 6 al 11 ya que estos están conectados a la memoria flash interna. 
 2. Pines 1 y 3: no usar ya que estos son el puerto serie del USB: se usan para cargar programas y para el monitor serie.
 3. Pin 0: Si está en nivel bajo al encender, la placa entra en modo de carga en vez de ejecutar tu programa.
 4. Pin 12:	Si está en alto al encender, el chip configura mal el voltaje de su memoria y no arranca (Precaución).



## 5. Visto bueno del profesor

- [ ] Revisado antes de conectar

## 6. Diagrama de flujo de la cerradura (requisitos 1 a 4)

![Diagrama de flujo](diagrama_flujo.jpg)
```mermaid
flowchart TD
    A([Inicio]) --> B[/Mostrar información inicial y mantener cerrada la cerradura/]
    B --> C[Hacer parpadeo verde de inicio y mover el motor para abrir]
    C --> D{¿Funcionaron bien el parpadeo y la apertura?}
    D -- No --> E[Revisar conexión y funcionamiento]
    E --> C
    D -- Sí --> F[/Indicar que la cerradura está abierta/]
    F --> G[Mover el motor para cerrar y encender indicador rojo]
    G --> H{¿Quedó cerrada y encendido el indicador rojo?}
    H -- No --> I[Revisar cierre y señal roja]
    I --> G
    H -- Sí --> J[/Indicar que volvió a quedar cerrada y mostrar fin del proceso/]
    J --> K([Fin])




      D -- Sí --> E([Fin])
    

```
