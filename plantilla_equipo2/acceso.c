/*
- Archivo:     acceso.c
- Equipo:      (Kevin Martin De la Rosa Dominguez
                Fernada Castillo Lopez
                Enrique Candia Herrera)
- Fecha:       (2026-12-08)
- Descripcion: Cerradura inteligente NFC. Este es el UNICO archivo que
-              escribe el equipo; se prueba en Dev-C++ y se carga en
-              el ESP32 sin cambiar una coma.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_timer.h"

#define LED_VERDE_GPIO   GPIO_NUM_25
#define LED_ROJO_GPIO    GPIO_NUM_26
#define BOTON_GPIO       GPIO_NUM_4
#define SERVO_GPIO       GPIO_NUM_27

#define RC522_SCK_GPIO   GPIO_NUM_18
#define RC522_MOSI_GPIO  GPIO_NUM_23
#define RC522_MISO_GPIO  GPIO_NUM_19
#define RC522_CS_GPIO    GPIO_NUM_5
#define RC522_RST_GPIO   GPIO_NUM_22

#define SERVO_TIMER      LEDC_TIMER_0
#define SERVO_MODE       LEDC_LOW_SPEED_MODE
#define SERVO_CHANNEL    LEDC_CHANNEL_0
#define SERVO_FREQ_HZ    50
#define SERVO_RES        LEDC_TIMER_14_BIT
#define SERVO_PERIODO_US 20000

#define REG_COMMAND      0x01
#define REG_COM_IRQ      0x04
#define REG_FIFO_DATA    0x09
#define REG_FIFO_LEVEL   0x0A
#define REG_BIT_FRAMING  0x0D
#define REG_MODE         0x11
#define REG_TX_CONTROL   0x14
#define REG_TX_ASK       0x15
#define REG_T_MODE       0x2A
#define REG_T_PRESCALER  0x2B
#define REG_T_RELOAD_HI  0x2C
#define REG_T_RELOAD_LO  0x2D

#define CMD_IDLE         0x00
#define CMD_TRANSCEIVE   0x0C
#define CMD_SOFT_RESET   0x0F

#define PICC_REQIDL      0x26
#define PICC_ANTICOLL    0x93

#define CLAVE_PULSOS     3
#define PULSOS_BITACORA  5
#define VENTANA_MS       3000
#define MAX_FALLIDOS     3
#define CAP_BITACORA     10
#define MAX_UID_LEN      15
#define NUM_USUARIOS     5

typedef struct
{
    char uid[MAX_UID_LEN];
    char numero_control[16];
    char nombre[48];
    char carrera[36];
    char fecha_alta[16];
    int accesos;
    int es_admin;
} Usuario;

typedef struct
{
    long hora_ms;
    char uid[MAX_UID_LEN];
    int resultado;
} Registro;

/* Prototipos antes de app_main */
static void configurar_hardware(void);
static int leer_boton(void);
static long tiempo_ms(void);
static void servo_pulso(int pulso_us);

static int pulsoDesdeAngulo(int angulo);
static void moverMotor(int angulo);
static void parpadearRojo(int veces, int ms);
static int contarPulsos(int ventanaMs);
static void imprimirHora(long ms);

static void mostrar_letrero(void);
static void esperar_primera_pulsacion(void);
static void abrirPuerta(int segundos);
static void negar_acceso(void);
static void bloquear(int segundos, int rondasAlarma);

static int buscarUsuario(const char uid[], const Usuario lista[], int cantidad);
static void mostrarUsuario(Usuario u);
static void mostrarUsuarios(const Usuario lista[], int cantidad);
static void mostrarUsuarioMasAccesos(const Usuario lista[], int cantidad);

static void registrarEvento(Registro regs[], int total, long horaMs, const char uid[], int resultado);
static void mostrarBitacora(const Registro regs[], int total, int exitosos, const Usuario lista[], int cantUsuarios);

static void rc522_write_reg(uint8_t reg, uint8_t val);
static uint8_t rc522_read_reg(uint8_t reg);
static void rc522_set_bits(uint8_t reg, uint8_t mask);
static void rc522_clear_bits(uint8_t reg, uint8_t mask);
static void rc522_init(void);
static int rc522_transceive(const uint8_t *send_data, int send_len,
                            uint8_t *back_data, int *back_len, uint8_t tx_last_bits);
static int leerTarjeta(char uid[], int maxLen);

static void aMayusculas(char cad[]);
static void procesarTarjeta(const char uid[], long ahoraMs);

/* Estado compartido entre funciones */
static int fallidos = 0;
static int anguloAbierto = 90;
static Registro bitacora[CAP_BITACORA];
static int total_intentos = 0;
static int total_exitosos = 0;
static spi_device_handle_t rc522_spi = NULL;

/* Dos usuarios buenos autorizados; cualquier otro UID o pulso invalido sera malo */
static Usuario usuarios[NUM_USUARIOS] = {
    {
        "8804E194",
        "25061067",
        "Kevin Martin de la Rosa",
        "Ingenieria Electronica",
        "2026-12-09",
        0,
        1
    },
    {
        "8804A11D",
        "25061099",
        "Fernanda Castillo Lopez",
        "Ingenieria Electronica",
        "2026-12-09",
        0,
        0
    },
    { "", "", "", "", "", 0, 0 },
    { "", "", "", "", "", 0, 0 },
    { "", "", "", "", "", 0, 0 }
};

/*
- Ficha: rc522_write_reg
- Proposito: Escribe un byte en un registro del MFRC522 por SPI.
 */
static void rc522_write_reg(uint8_t reg, uint8_t val)
{
    uint8_t tx[2];
    spi_transaction_t t;

    tx[0] = (uint8_t)((reg << 1) & 0x7E);
    tx[1] = val;

    memset(&t, 0, sizeof(t));
    t.length = 16;
    t.tx_buffer = tx;
    spi_device_transmit(rc522_spi, &t);
}

/*
- Ficha: rc522_read_reg
- Proposito: Lee y devuelve el valor de un registro del MFRC522 por SPI.
 */
static uint8_t rc522_read_reg(uint8_t reg)
{
    uint8_t tx[2];
    uint8_t rx[2];
    spi_transaction_t t;

    tx[0] = (uint8_t)(((reg << 1) & 0x7E) | 0x80);
    tx[1] = 0x00;
    rx[0] = 0x00;
    rx[1] = 0x00;

    memset(&t, 0, sizeof(t));
    t.length = 16;
    t.tx_buffer = tx;
    t.rx_buffer = rx;
    spi_device_transmit(rc522_spi, &t);

    return rx[1];
}

/*
- Ficha: rc522_set_bits
- Proposito: Activa bits en un registro del MFRC522 sin alterar los demas.
 */
static void rc522_set_bits(uint8_t reg, uint8_t mask)
{
    uint8_t cur = rc522_read_reg(reg);
    rc522_write_reg(reg, (uint8_t)(cur | mask));
}

/*
- Ficha: rc522_clear_bits
- Proposito: Limpia bits en un registro del MFRC522 sin alterar los demas.
 */
static void rc522_clear_bits(uint8_t reg, uint8_t mask)
{
    uint8_t cur = rc522_read_reg(reg);
    rc522_write_reg(reg, (uint8_t)(cur & (~mask)));
}

/*
- Ficha: rc522_init
- Proposito: Inicializa el bus SPI2, reinicia el RC522 y activa su antena RF.
 */
static void rc522_init(void)
{
    spi_bus_config_t buscfg = {0};
    spi_device_interface_config_t devcfg = {0};

    gpio_reset_pin(RC522_RST_GPIO);
    gpio_set_direction(RC522_RST_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(RC522_RST_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(RC522_RST_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(50));

    buscfg.miso_io_num = RC522_MISO_GPIO;
    buscfg.mosi_io_num = RC522_MOSI_GPIO;
    buscfg.sclk_io_num = RC522_SCK_GPIO;
    buscfg.quadwp_io_num = -1;
    buscfg.quadhd_io_num = -1;
    buscfg.max_transfer_sz = 32;
    spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_DISABLED);

    devcfg.clock_speed_hz = 1000000;
    devcfg.mode = 0;
    devcfg.spics_io_num = RC522_CS_GPIO;
    devcfg.queue_size = 1;
    spi_bus_add_device(SPI2_HOST, &devcfg, &rc522_spi);

    rc522_write_reg(REG_COMMAND, CMD_SOFT_RESET);
    vTaskDelay(pdMS_TO_TICKS(50));

    rc522_write_reg(REG_T_MODE, 0x8D);
    rc522_write_reg(REG_T_PRESCALER, 0x3E);
    rc522_write_reg(REG_T_RELOAD_LO, 30);
    rc522_write_reg(REG_T_RELOAD_HI, 0);
    rc522_write_reg(REG_TX_ASK, 0x40);
    rc522_write_reg(REG_MODE, 0x3D);

    rc522_set_bits(REG_TX_CONTROL, 0x03);
}

/*
- Ficha: rc522_transceive
- Proposito: Envia comandos RF al tag y recupera la respuesta del FIFO.
 */
static int rc522_transceive(const uint8_t *send_data, int send_len,
                            uint8_t *back_data, int *back_len, uint8_t tx_last_bits)
{
    uint8_t irq;
    int wait_loops = 25;
    int n, i;

    rc522_write_reg(REG_COMMAND, CMD_IDLE);
    rc522_write_reg(REG_COM_IRQ, 0x7F);
    rc522_set_bits(REG_FIFO_LEVEL, 0x80);

    for (i = 0; i < send_len; i++)
    {
        rc522_write_reg(REG_FIFO_DATA, send_data[i]);
    }

    rc522_write_reg(REG_BIT_FRAMING, tx_last_bits);
    rc522_write_reg(REG_COMMAND, CMD_TRANSCEIVE);
    rc522_set_bits(REG_BIT_FRAMING, 0x80);

    do
    {
        vTaskDelay(pdMS_TO_TICKS(2));
        irq = rc522_read_reg(REG_COM_IRQ);
        wait_loops--;
    } while (wait_loops > 0 && !(irq & 0x30) && !(irq & 0x01));

    rc522_clear_bits(REG_BIT_FRAMING, 0x80);

    if (wait_loops <= 0 || (irq & 0x01))
    {
        return 0;
    }

    n = (int)rc522_read_reg(REG_FIFO_LEVEL);
    if (n <= 0 || n > *back_len)
    {
        return 0;
    }

    for (i = 0; i < n; i++)
    {
        back_data[i] = rc522_read_reg(REG_FIFO_DATA);
    }
    *back_len = n;
    return 1;
}

/*
- Ficha: leerTarjeta
- Proposito: Detecta un tag en el RC522 y escribe su UID en cadena en uid.
 */
static int leerTarjeta(char uid[], int maxLen)
{
    uint8_t req[1] = {PICC_REQIDL};
    uint8_t anticoll[2] = {PICC_ANTICOLL, 0x20};
    uint8_t buf[16];
    int len;
    int i, pos = 0;
    uint8_t bcc = 0;

    if (maxLen < 3)
    {
        return 0;
    }

    len = sizeof(buf);
    rc522_write_reg(REG_BIT_FRAMING, 0x07);
    if (!rc522_transceive(req, 1, buf, &len, 0x07))
    {
        return 0;
    }

    len = sizeof(buf);
    rc522_write_reg(REG_BIT_FRAMING, 0x00);
    if (!rc522_transceive(anticoll, 2, buf, &len, 0x00) || len < 5)
    {
        return 0;
    }

    for (i = 0; i < 4; i++)
    {
        bcc = (uint8_t)(bcc ^ buf[i]);
    }
    if (bcc != buf[4])
    {
        return 0;
    }

    for (i = 0; i < 4 && (pos + 2) < maxLen; i++)
    {
        pos += snprintf(&uid[pos], (size_t)(maxLen - pos), "%02X", buf[i]);
    }
    uid[pos] = '\0';
    return 1;
}

/*
- Ficha: configurar_hardware
- Proposito: Configura LEDs, boton, servo PWM LEDC y lector RC522 por SPI.
 */
static void configurar_hardware(void)
{
    gpio_config_t btn_conf = {0};
    ledc_timer_config_t timer_conf = {0};
    ledc_channel_config_t ch_conf = {0};

    gpio_reset_pin(LED_VERDE_GPIO);
    gpio_set_direction(LED_VERDE_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_VERDE_GPIO, 0);

    gpio_reset_pin(LED_ROJO_GPIO);
    gpio_set_direction(LED_ROJO_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_ROJO_GPIO, 0);

    btn_conf.pin_bit_mask = (1ULL << BOTON_GPIO);
    btn_conf.mode = GPIO_MODE_INPUT;
    btn_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    btn_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    btn_conf.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&btn_conf);

    timer_conf.speed_mode = SERVO_MODE;
    timer_conf.duty_resolution = SERVO_RES;
    timer_conf.timer_num = SERVO_TIMER;
    timer_conf.freq_hz = SERVO_FREQ_HZ;
    timer_conf.clk_cfg = LEDC_AUTO_CLK;
    ledc_timer_config(&timer_conf);

    ch_conf.gpio_num = SERVO_GPIO;
    ch_conf.speed_mode = SERVO_MODE;
    ch_conf.channel = SERVO_CHANNEL;
    ch_conf.timer_sel = SERVO_TIMER;
    ch_conf.duty = 0;
    ch_conf.hpoint = 0;
    ledc_channel_config(&ch_conf);

    rc522_init();
}

/*
- Ficha: leer_boton
- Proposito: Devuelve 1 si el boton esta presionado (nivel bajo), 0 si no.
 */
static int leer_boton(void)
{
    return (gpio_get_level(BOTON_GPIO) == 0) ? 1 : 0;
}

/*
- Ficha: tiempo_ms
- Proposito: Devuelve el tiempo transcurrido del sistema en milisegundos.
 */
static long tiempo_ms(void)
{
    return (long)(esp_timer_get_time() / 1000LL);
}

/*
- Ficha: servo_pulso
- Proposito: Envia un pulso en microsegundos al servomotor mediante LEDC.
 */
static void servo_pulso(int pulso_us)
{
    uint32_t max_duty;
    uint32_t duty;

    max_duty = (1U << 14) - 1U;
    duty = (uint32_t)(((long)pulso_us * (long)max_duty) / SERVO_PERIODO_US);
    ledc_set_duty(SERVO_MODE, SERVO_CHANNEL, duty);
    ledc_update_duty(SERVO_MODE, SERVO_CHANNEL);
}

/*
- Ficha: pulsoDesdeAngulo
- Proposito: Calcula el pulso en microsegundos correspondiente a un angulo.
 */
static int pulsoDesdeAngulo(int angulo)
{
    return 500 + angulo * 2000 / 180;
}

/*
- Ficha: moverMotor
- Proposito: Mueve el servomotor al angulo indicado usando pulsoDesdeAngulo.
 */
static void moverMotor(int angulo)
{
    servo_pulso(pulsoDesdeAngulo(angulo));
}

/*
- Ficha: parpadearRojo
- Proposito: Parpadea el LED rojo una cantidad de veces con pausa ms.
 */
static void parpadearRojo(int veces, int ms)
{
    int i;

    for (i = 0; i < veces; i++)
    {
        gpio_set_level(LED_ROJO_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(ms));
        gpio_set_level(LED_ROJO_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(ms));
    }
}

/*
- Ficha: contarPulsos
- Proposito: Cuenta las pulsaciones dentro de ventanaMs tras la primera presion.
 */
static int contarPulsos(int ventanaMs)
{
    int pulsos;
    long inicio;

    esperar_primera_pulsacion();
    pulsos = 1;
    inicio = tiempo_ms();
    while ((tiempo_ms() - inicio) < ventanaMs)
    {
        if (leer_boton())
        {
            pulsos = pulsos + 1;
            while (leer_boton()) { vTaskDelay(pdMS_TO_TICKS(10)); }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }

    return pulsos;
}

/*
- Ficha: imprimirHora
- Proposito: Imprime el tiempo en formato [hh:mm:ss] a partir de milisegundos.
 */
static void imprimirHora(long ms)
{
    long total_seg;
    long horas;
    long minutos;
    long segundos;

    total_seg = ms / 1000L;
    horas = (total_seg / 3600L) % 24L;
    minutos = (total_seg / 60L) % 60L;
    segundos = total_seg % 60L;

    printf("[%02ld:%02ld:%02ld] ", horas, minutos, segundos);
    fflush(stdout);
}

/*
- Ficha: mostrar_letrero
- Proposito: Muestra el encabezado inicial y coloca el servo cerrado en 0 deg.
 */
static void mostrar_letrero(void)
{
    printf("=== CERRADURA NFC v1.6 (FUNCIONES CON ESTRUCTURA) ===\n");
    fflush(stdout);
    moverMotor(0);
}

/*
- Ficha: esperar_primera_pulsacion
- Proposito: Espera a que se presione el boton por primera vez y a que se suelte.
 */
static void esperar_primera_pulsacion(void)
{
    printf("\nEsperando clave de pulsos...\n");
    fflush(stdout);
    do
    {
        vTaskDelay(pdMS_TO_TICKS(20));
    } while (!leer_boton());

    while (leer_boton())
    {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

/*
- Ficha: abrirPuerta
- Proposito: Enciende LED verde, abre y cierra suavemente con barra de progreso.
 */
static void abrirPuerta(int segundos)
{
    int angulo;
    int hash_idx;

    fallidos = 0;
    gpio_set_level(LED_VERDE_GPIO, 1);

    for (angulo = 0; angulo <= anguloAbierto; angulo += 10)
    {
        moverMotor(angulo);
        printf("Abriendo (%d deg): ", angulo);
        for (hash_idx = 0; hash_idx < (angulo / 10); hash_idx++) { printf("#"); }
        printf(" %d%%\n", (angulo * 100) / anguloAbierto);
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(50));
    }

    vTaskDelay(pdMS_TO_TICKS(segundos * 1000));

    for (angulo = anguloAbierto; angulo >= 0; angulo -= 10)
    {
        moverMotor(angulo);
        printf("Cerrando (%d deg)\n", angulo);
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    gpio_set_level(LED_VERDE_GPIO, 0);
}

/*
- Ficha: bloquear
- Proposito: Ejecuta rondas de alarma y cuenta regresiva en LED rojo.
 */
static void bloquear(int segundos, int rondasAlarma)
{
    int ronda;
    int cuenta;

    printf("ALARMA: %d rondas de 3 destellos rapidos\n", rondasAlarma);
    fflush(stdout);
    for (ronda = 0; ronda < rondasAlarma; ronda++)
    {
        parpadearRojo(3, 70);
        vTaskDelay(pdMS_TO_TICKS(200));
    }

    printf("BLOQUEADA: ");
    for (cuenta = segundos; cuenta >= 1; cuenta--)
    {
        printf("%d ", cuenta);
        fflush(stdout);
        parpadearRojo(1, 500);
    }
    printf("\n");
    fflush(stdout);
    fallidos = 0;
}

/*
- Ficha: negar_acceso
- Proposito: Suma un fallo, destella el LED rojo y llama a bloquear si llega a 3.
 */
static void negar_acceso(void)
{
    fallidos = fallidos + 1;
    printf("Acceso denegado / fallo (%d de %d)\n", fallidos, MAX_FALLIDOS);
    fflush(stdout);
    parpadearRojo(1, 500);

    if (fallidos >= MAX_FALLIDOS) { bloquear(10, 3); }
}

/*
- Ficha: buscarUsuario
- Proposito: Busca un UID en el arreglo de Usuario y devuelve su indice o -1.
 */
static int buscarUsuario(const char uid[], const Usuario lista[], int cantidad)
{
    int i;

    for (i = 0; i < cantidad; i++)
    {
        if (lista[i].uid[0] != '\0' && strcmp(uid, lista[i].uid) == 0) { return i; }
    }
    return -1;
}

/*
- Ficha: mostrarUsuario
- Proposito: Recibe una copia de struct Usuario e imprime sus datos.
 */
static void mostrarUsuario(Usuario u)
{
    printf("  UID:%s | Numero de control:%s | Nombre:%s | Carrera:%s | Alta:%s | Admin:%s | Accesos:%d\n",
           u.uid,
           u.numero_control,
           u.nombre,
           u.carrera,
           u.fecha_alta,
           (u.es_admin == 1) ? "SI" : "NO",
           u.accesos);
    fflush(stdout);
}

/*
- Ficha: mostrarUsuarios
- Proposito: Recorre la lista de usuarios registrados e invoca mostrarUsuario.
 */
static void mostrarUsuarios(const Usuario lista[], int cantidad)
{
    int i;
    int encontrados = 0;

    printf("\n=== USUARIOS REGISTRADOS ===\n");
    for (i = 0; i < cantidad; i++)
    {
        if (lista[i].uid[0] != '\0')
        {
            mostrarUsuario(lista[i]);
            encontrados = encontrados + 1;
        }
    }
    if (encontrados == 0)
    {
        printf("  Sin usuarios configurados.\n");
    }
    fflush(stdout);
}

/*
- Ficha: mostrarUsuarioMasAccesos
- Proposito: Muestra al usuario con mayor numero de accesos registrados.
 */
static void mostrarUsuarioMasAccesos(const Usuario lista[], int cantidad)
{
    int i;
    int mejor_idx = -1;
    int max_acc = 0;

    for (i = 0; i < cantidad; i++)
    {
        if (lista[i].uid[0] != '\0' && lista[i].accesos > max_acc)
        {
            max_acc = lista[i].accesos;
            mejor_idx = i;
        }
    }

    printf("Usuario con mas accesos: ");
    if (mejor_idx >= 0)
    {
        printf("%s (%d accesos)\n", lista[mejor_idx].nombre, lista[mejor_idx].accesos);
    }
    else
    {
        printf("Ninguno aun\n");
    }
    fflush(stdout);
}

/*
- Ficha: registrarEvento
- Proposito: Construye un struct Registro y lo guarda en la bitacora en total % 10.
 */
static void registrarEvento(Registro regs[], int total, long horaMs, const char uid[], int resultado)
{
    Registro ev;
    int idx;

    ev.hora_ms = horaMs;
    strncpy(ev.uid, uid, (size_t)(MAX_UID_LEN - 1));
    ev.uid[MAX_UID_LEN - 1] = '\0';
    ev.resultado = resultado;

    idx = total % CAP_BITACORA;
    regs[idx] = ev;
}

/*
- Ficha: mostrarBitacora
- Proposito: Muestra los ultimos 10 registros con nombre de usuario si existe.
 */
static void mostrarBitacora(const Registro regs[], int total, int exitosos,
                             const Usuario lista[], int cantUsuarios)
{
    int cantidad;
    int inicio_logico;
    int k;
    int idx;
    int pos_u;

    printf("\n=== BITACORA (ULTIMOS %d INTENTOS) ===\n", CAP_BITACORA);
    if (total <= 0) { printf("Sin intentos registrados.\n"); }
    else
    {
        cantidad = (total < CAP_BITACORA) ? total : CAP_BITACORA;
        inicio_logico = total - cantidad;
        for (k = 0; k < cantidad; k++)
        {
            idx = (inicio_logico + k) % CAP_BITACORA;
            pos_u = buscarUsuario(regs[idx].uid, lista, cantUsuarios);
            printf("#%d -> ", inicio_logico + k + 1);
            imprimirHora(regs[idx].hora_ms);
            if (pos_u >= 0) { printf("Usuario:%s", lista[pos_u].nombre); }
            else { printf("UID:%s", regs[idx].uid); }
            printf(" -> %s\n", (regs[idx].resultado == 1) ? "EXITO" : "FALLO");
        }
    }
    printf("Total de intentos exitosos: %d\n", exitosos);
    mostrarUsuarioMasAccesos(lista, cantUsuarios);
    fflush(stdout);
}

/*
- Ficha: aMayusculas
- Proposito: Convierte minusculas ('a'-'z') a mayusculas usando la distancia ASCII.
 */
static void aMayusculas(char cad[])
{
    int i;

    i = 0;
    while (cad[i] != '\0')
    {
        if (cad[i] >= 'a' && cad[i] <= 'z') { cad[i] = (char)(cad[i] - ('a' - 'A')); }
        i = i + 1;
    }
}

/*
- Ficha: procesarTarjeta
- Proposito: Valida usuario por UID, saluda, suma acceso y registra evento.
 */
static void procesarTarjeta(const char uid[], long ahoraMs)
{
    char uid_limpio[MAX_UID_LEN];
    size_t len;
    int pos;

    strncpy(uid_limpio, uid, (size_t)(MAX_UID_LEN - 1));
    uid_limpio[MAX_UID_LEN - 1] = '\0';
    aMayusculas(uid_limpio);
    len = strlen(uid_limpio);

    imprimirHora(ahoraMs);
    printf("Tarjeta UID: %s (%u caracteres)\n", uid_limpio, (unsigned int)len);
    fflush(stdout);

    pos = (len > 0) ? buscarUsuario(uid_limpio, usuarios, NUM_USUARIOS) : -1;
    if (pos >= 0)
    {
        usuarios[pos].accesos = usuarios[pos].accesos + 1;
        printf("Bienvenido, %s | Numero de control: %s | Carrera: %s | Accesos: %d\n",
               usuarios[pos].nombre,
               usuarios[pos].numero_control,
               usuarios[pos].carrera,
               usuarios[pos].accesos);
        fflush(stdout);
        registrarEvento(bitacora, total_intentos, ahoraMs, uid_limpio, 1);
        total_intentos = total_intentos + 1;
        total_exitosos = total_exitosos + 1;
        abrirPuerta(3);
    }
    else
    {
        registrarEvento(bitacora, total_intentos, ahoraMs, uid_limpio, 0);
        total_intentos = total_intentos + 1;
        negar_acceso();
    }
}

void app_main(void)
{
    char uid[MAX_UID_LEN];
    int pulsos;
    long ahora_ms;
    long inicio_ventana;

    configurar_hardware();
    mostrar_letrero();
    mostrarUsuarios(usuarios, NUM_USUARIOS);

    while (1)
    {
        ahora_ms = tiempo_ms();
        if (leerTarjeta(uid, MAX_UID_LEN))
        {
            procesarTarjeta(uid, ahora_ms);
            vTaskDelay(pdMS_TO_TICKS(600));
        }
        else if (leer_boton())
        {
            while (leer_boton()) { vTaskDelay(pdMS_TO_TICKS(10)); }
            pulsos = 1;
            inicio_ventana = tiempo_ms();
            while ((tiempo_ms() - inicio_ventana) < VENTANA_MS)
            {
                if (leer_boton())
                {
                    pulsos = pulsos + 1;
                    while (leer_boton()) { vTaskDelay(pdMS_TO_TICKS(10)); }
                }
                vTaskDelay(pdMS_TO_TICKS(20));
            }
            ahora_ms = tiempo_ms();
            imprimirHora(ahora_ms);
            printf("Pulsos: %d\n", pulsos);
            fflush(stdout);
            if (pulsos == PULSOS_BITACORA)
            {
                mostrarBitacora(bitacora, total_intentos, total_exitosos, usuarios, NUM_USUARIOS);
            }
            else if (pulsos == CLAVE_PULSOS)
            {
                registrarEvento(bitacora, total_intentos, ahora_ms, "BOTON", 1);
                total_intentos = total_intentos + 1;
                total_exitosos = total_exitosos + 1;
                abrirPuerta(3);
            }
            else
            {
                registrarEvento(bitacora, total_intentos, ahora_ms, "BOTON", 0);
                total_intentos = total_intentos + 1;
                negar_acceso();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
