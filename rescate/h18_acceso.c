/*
 * Archivo:     acceso.c          Punto de rescate: hora 18
 * Proyecto:    Cerradura inteligente NFC
 * Descripcion: Version final para la placa. Paso por referencia
 *              completo: agregarUsuario recibe &nUsuarios y la
 *              tarjeta admin abre 10 s de modo registro para dar de
 *              alta una tarjeta nueva sin recompilar.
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
#define VENTANA_MS       3000
#define MAX_FALLIDOS     3
#define ANGULO_ABIERTO   90
#define PULSOS_BITACORA  5
#define MAX_BITACORA     10
#define MAX_USUARIOS     10
#define UID_LEN          15
#define MS_MODO_REGISTRO 10000

struct Usuario {
    char uid[UID_LEN];
    char numero_control[16];
    char nombre[40];
    char carrera[32];
    int accesos;
    int esAdmin;
};

struct Registro {
    long tiempo;
    char uid[UID_LEN];
    int permitido;
};

struct Cerradura {
    int fallidos;
    int bloqueos;
    int aperturas;
    long registroHasta;
};

/* Prototipos antes de app_main */
static void configurar_hardware(void);
static int leerBoton(void);
static long tiempoMs(void);
static void servoPulso(int pulso_us);

static void rc522_write_reg(uint8_t reg, uint8_t val);
static uint8_t rc522_read_reg(uint8_t reg);
static void rc522_set_bits(uint8_t reg, uint8_t mask);
static void rc522_clear_bits(uint8_t reg, uint8_t mask);
static void rc522_init(void);
static int rc522_transceive(const uint8_t *send_data, int send_len,
                            uint8_t *back_data, int *back_len, uint8_t tx_last_bits);
static int leerTarjeta(char uid[]);

static void mostrarBanner(void);
static int contarPulsos(int ventanaMs);
static int pulsoDesdeAngulo(int angulo);
static void moverMotor(int angulo);
static void abrirPuerta(int segundosAbierta);
static void parpadearRojo(int veces, int ms);
static void bloquear(int segundos);
static void imprimirHora(long ms);
static void aMayusculas(char texto[]);

static int buscarUsuario(struct Usuario lista[], int n, const char uid[]);
static int agregarUsuario(struct Usuario lista[], int *n, const char uid[], const char nombre[]);
static void registrarEvento(struct Registro bit[], int *total, const char uid[], int permitido);
static void registrarFallo(struct Cerradura *c);
static void registrarApertura(struct Cerradura *c, struct Usuario *u);
static void mostrarEstado(struct Cerradura c);
static void mostrarUsuario(struct Usuario u);
static void mostrarUsuarios(struct Usuario lista[], int n);
static void mostrarBitacora(struct Registro bit[], int total, struct Usuario lista[], int n);
static void procesarTarjeta(struct Usuario lista[], int *n, const char uid[],
                            struct Cerradura *c, struct Registro bit[], int *total);

static spi_device_handle_t rc522_spi = NULL;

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
- Proposito: Inicializa SPI2, reinicia el RC522 y enciende su antena RF.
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
- Proposito: Envia datos RF al tag y recupera la respuesta desde el FIFO.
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
- Proposito: Lee el UID de un tag cercano en el RC522 y lo escribe en uid.
 */
static int leerTarjeta(char uid[])
{
    uint8_t req[1] = {PICC_REQIDL};
    uint8_t anticoll[2] = {PICC_ANTICOLL, 0x20};
    uint8_t buf[16];
    int len;
    int i, pos = 0;
    uint8_t bcc = 0;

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

    for (i = 0; i < 4 && (pos + 2) < UID_LEN; i++)
    {
        pos += snprintf(&uid[pos], (size_t)(UID_LEN - pos), "%02X", buf[i]);
    }
    uid[pos] = '\0';
    return 1;
}

/*
- Ficha: configurar_hardware
- Proposito: Configura LEDs, boton, PWM LEDC del servo y bus SPI del RC522.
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
- Ficha: leerBoton
- Proposito: Devuelve 1 si el boton esta presionado, 0 si no.
 */
static int leerBoton(void)
{
    return (gpio_get_level(BOTON_GPIO) == 0) ? 1 : 0;
}

/*
- Ficha: tiempoMs
- Proposito: Devuelve el tiempo del sistema en milisegundos.
 */
static long tiempoMs(void)
{
    return (long)(esp_timer_get_time() / 1000LL);
}

/*
- Ficha: servoPulso
- Proposito: Envia un pulso en microsegundos al servomotor mediante LEDC.
 */
static void servoPulso(int pulso_us)
{
    uint32_t max_duty;
    uint32_t duty;

    max_duty = (1U << 14) - 1U;
    duty = (uint32_t)(((long)pulso_us * (long)max_duty) / SERVO_PERIODO_US);
    ledc_set_duty(SERVO_MODE, SERVO_CHANNEL, duty);
    ledc_update_duty(SERVO_MODE, SERVO_CHANNEL);
}

/*
- Ficha: agregarUsuario
- Proposito: Agrega un nuevo usuario en lista[*n] e incrementa *n.
 */
static int agregarUsuario(struct Usuario lista[], int *n, const char uid[], const char nombre[])
{
    if (*n >= MAX_USUARIOS)
    {
        return 0;
    }

    strncpy(lista[*n].uid, uid, (size_t)(UID_LEN - 1));
    lista[*n].uid[UID_LEN - 1] = '\0';
    strcpy(lista[*n].numero_control, "INVITADO");
    strncpy(lista[*n].nombre, nombre, sizeof(lista[*n].nombre) - 1);
    lista[*n].nombre[sizeof(lista[*n].nombre) - 1] = '\0';
    strcpy(lista[*n].carrera, "Ingenieria Electronica");
    lista[*n].accesos = 0;
    lista[*n].esAdmin = 0;
    *n = *n + 1;
    return 1;
}

/*
- Ficha: procesarTarjeta
- Proposito: Gestiona alta en modo registro (10 s), apertura/admin o fallo.
 */
static void procesarTarjeta(struct Usuario lista[], int *n, const char uid[],
                            struct Cerradura *c, struct Registro bit[], int *total)
{
    int pos = buscarUsuario(lista, *n, uid);
    char nombre[40];

    if (pos == -1 && tiempoMs() < c->registroHasta)
    {
        sprintf(nombre, "Invitado%d", *n);
        c->registroHasta = 0;
        if (agregarUsuario(lista, n, uid, nombre))
        {
            printf("Tarjeta %s registrada como %s\n", uid, nombre);
            fflush(stdout);
            gpio_set_level(LED_VERDE_GPIO, 1);
            parpadearRojo(2, 150);
            gpio_set_level(LED_VERDE_GPIO, 0);
        }
        else
        {
            printf("Lista llena: no se pudo registrar\n");
            fflush(stdout);
        }
        return;
    }

    registrarEvento(bit, total, uid, pos != -1);
    if (pos == -1)
    {
        printf("Tarjeta %s no registrada\n", uid);
        fflush(stdout);
        registrarFallo(c);
        return;
    }

    registrarApertura(c, &lista[pos]);
    if (lista[pos].esAdmin)
    {
        c->registroHasta = tiempoMs() + MS_MODO_REGISTRO;
        printf("Modo registro: acerque la tarjeta nueva (10 s)\n");
        fflush(stdout);
    }
}

/*
- Ficha: registrarEvento
- Proposito: Guarda un intento en la bitacora circular e incrementa *total.
 */
static void registrarEvento(struct Registro bit[], int *total, const char uid[], int permitido)
{
    int k = *total % MAX_BITACORA;

    bit[k].tiempo = tiempoMs();
    strncpy(bit[k].uid, uid, (size_t)(UID_LEN - 1));
    bit[k].uid[UID_LEN - 1] = '\0';
    bit[k].permitido = permitido;
    *total = *total + 1;
}

/*
- Ficha: registrarFallo
- Proposito: Suma fallos en *c y bloquea al llegar a MAX_FALLIDOS.
 */
static void registrarFallo(struct Cerradura *c)
{
    c->fallidos = c->fallidos + 1;
    printf("Acceso negado (%d de %d)\n", c->fallidos, MAX_FALLIDOS);
    fflush(stdout);
    parpadearRojo(1, 1000);

    if (c->fallidos >= MAX_FALLIDOS)
    {
        c->bloqueos = c->bloqueos + 1;
        bloquear(10);
        c->fallidos = 0;
    }
}

/*
- Ficha: registrarApertura
- Proposito: Suma acceso a *u (si existe) y apertura a *c, luego abre.
 */
static void registrarApertura(struct Cerradura *c, struct Usuario *u)
{
    if (u != NULL)
    {
        u->accesos = u->accesos + 1;
        printf("Hola, %s | Control: %s | Carrera: %s (acceso %d)\n",
               u->nombre, u->numero_control, u->carrera, u->accesos);
        fflush(stdout);
    }
    c->aperturas = c->aperturas + 1;
    c->fallidos = 0;
    abrirPuerta(3);
}

/*
- Ficha: mostrarEstado
- Proposito: Imprime aperturas, bloqueos, fallidos seguidos y ventana de registro.
 */
static void mostrarEstado(struct Cerradura c)
{
    long restante = (tiempoMs() < c.registroHasta) ? ((c.registroHasta - tiempoMs()) / 1000L) : 0L;

    printf("Aperturas: %d | Bloqueos: %d | Fallidos seguidos: %d | Modo registro: %ld s\n",
           c.aperturas, c.bloqueos, c.fallidos, restante);
    fflush(stdout);
}

/*
- Ficha: mostrarUsuario
- Proposito: Recibe una copia de struct Usuario e imprime sus datos.
 */
static void mostrarUsuario(struct Usuario u)
{
    printf("%-24s %-10s Ctrl:%-9s accesos: %2d %s\n",
           u.nombre, u.uid, u.numero_control, u.accesos, u.esAdmin ? "(admin)" : "");
}

/*
- Ficha: mostrarUsuarios
- Proposito: Recorre y muestra los usuarios registrados.
 */
static void mostrarUsuarios(struct Usuario lista[], int n)
{
    int i;

    printf("--- %d usuarios registrados ---\n", n);
    for (i = 0; i < n; i++)
    {
        mostrarUsuario(lista[i]);
    }
    fflush(stdout);
}

/*
- Ficha: mostrarBitacora
- Proposito: Imprime los ultimos eventos con nombre si el usuario existe.
 */
static void mostrarBitacora(struct Registro bit[], int total, struct Usuario lista[], int n)
{
    int i, k, pos;

    printf("--- Bitacora ---\n");
    for (i = (total > MAX_BITACORA) ? (total - MAX_BITACORA) : 0; i < total; i++)
    {
        k = i % MAX_BITACORA;
        pos = buscarUsuario(lista, n, bit[k].uid);
        imprimirHora(bit[k].tiempo);
        printf("%-24s %s\n", (pos != -1) ? lista[pos].nombre : bit[k].uid,
               bit[k].permitido ? "ABRIO" : "negado");
    }
    fflush(stdout);
}

/*
- Ficha: buscarUsuario
- Proposito: Busca uid en la lista de usuarios y devuelve su indice o -1.
 */
static int buscarUsuario(struct Usuario lista[], int n, const char uid[])
{
    int i;

    for (i = 0; i < n; i++)
    {
        if (strcmp(lista[i].uid, uid) == 0)
        {
            return i;
        }
    }
    return -1;
}

/*
- Ficha: aMayusculas
- Proposito: Convierte minusculas a mayusculas en texto[].
 */
static void aMayusculas(char texto[])
{
    int i;

    for (i = 0; texto[i] != '\0'; i++)
    {
        if (texto[i] >= 'a' && texto[i] <= 'z')
        {
            texto[i] = (char)(texto[i] - ('a' - 'A'));
        }
    }
}

/*
- Ficha: mostrarBanner
- Proposito: Muestra el encabezado inicial de la cerradura v1.8.
 */
static void mostrarBanner(void)
{
    printf("==============================\n");
    printf("   CERRADURA NFC  v1.8\n");
    printf("==============================\n");
    fflush(stdout);
}

/*
- Ficha: contarPulsos
- Proposito: Cuenta las presiones del boton dentro de ventanaMs.
 */
static int contarPulsos(int ventanaMs)
{
    int pulsos = 1;
    long inicio = tiempoMs();

    while ((tiempoMs() - inicio) < ventanaMs)
    {
        if (leerBoton())
        {
            pulsos = pulsos + 1;
            while (leerBoton())
            {
                vTaskDelay(pdMS_TO_TICKS(10));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return pulsos;
}

/*
- Ficha: pulsoDesdeAngulo
- Proposito: Traduce grados (0 a 180) a microsegundos (500 a 2500).
 */
static int pulsoDesdeAngulo(int angulo)
{
    return 500 + angulo * 2000 / 180;
}

/*
- Ficha: moverMotor
- Proposito: Posiciona el servomotor en el angulo indicado.
 */
static void moverMotor(int angulo)
{
    servoPulso(pulsoDesdeAngulo(angulo));
}

/*
- Ficha: abrirPuerta
- Proposito: Enciende LED verde, abre el servo, espera y vuelve a cerrar.
 */
static void abrirPuerta(int segundosAbierta)
{
    int angulo;

    printf("Acceso permitido\n");
    fflush(stdout);
    gpio_set_level(LED_VERDE_GPIO, 1);
    for (angulo = 0; angulo <= ANGULO_ABIERTO; angulo += 10)
    {
        moverMotor(angulo);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    vTaskDelay(pdMS_TO_TICKS(segundosAbierta * 1000));
    for (angulo = ANGULO_ABIERTO; angulo >= 0; angulo -= 10)
    {
        moverMotor(angulo);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    gpio_set_level(LED_VERDE_GPIO, 0);
}

/*
- Ficha: parpadearRojo
- Proposito: Destella el LED rojo 'veces' veces con duracion ms.
 */
static void parpadearRojo(int veces, int ms)
{
    int i;

    for (i = 0; i < veces; i++)
    {
        gpio_set_level(LED_ROJO_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(ms));
        gpio_set_level(LED_ROJO_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(ms / 2));
    }
}

/*
- Ficha: bloquear
- Proposito: Ejecuta alarma y cuenta regresiva de bloqueo en segundos.
 */
static void bloquear(int segundos)
{
    int i, ronda;

    for (ronda = 0; ronda < 3; ronda++)
    {
        parpadearRojo(3, 100);
        vTaskDelay(pdMS_TO_TICKS(400));
    }
    printf("BLOQUEADA: ");
    for (i = segundos; i > 0; i--)
    {
        printf("%d ", i);
        fflush(stdout);
        parpadearRojo(1, 600);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    printf("\nDesbloqueada\n");
    fflush(stdout);
}

/*
- Ficha: imprimirHora
- Proposito: Muestra ms en formato [hh:mm:ss] desde el encendido.
 */
static void imprimirHora(long ms)
{
    long s = ms / 1000L;

    printf("[%02ld:%02ld:%02ld] ", s / 3600L, (s % 3600L) / 60L, s % 60L);
}

void app_main(void)
{
    int pulsos;
    char uid[UID_LEN];
    struct Usuario usuarios[MAX_USUARIOS] = {
        {"8804E194", "25061067", "Kevin Martin de la Rosa", "Ingenieria Electronica", 0, 1},
        {"8804A11D", "25061099", "Fernanda Castillo Lopez", "Ingenieria Electronica", 0, 0}
    };
    int nUsuarios = 2;
    struct Registro bitacora[MAX_BITACORA];
    int total = 0;
    struct Cerradura cerradura = {0, 0, 0, 0};

    configurar_hardware();
    mostrarBanner();
    mostrarUsuarios(usuarios, nUsuarios);
    moverMotor(0);
    printf("Acerque una tarjeta o use la clave de pulsos\n");
    fflush(stdout);

    while (1)
    {
        if (leerTarjeta(uid))
        {
            aMayusculas(uid);
            imprimirHora(tiempoMs());
            procesarTarjeta(usuarios, &nUsuarios, uid, &cerradura, bitacora, &total);
            vTaskDelay(pdMS_TO_TICKS(600));
        }
        else if (leerBoton())
        {
            while (leerBoton())
            {
                vTaskDelay(pdMS_TO_TICKS(10));
            }
            pulsos = contarPulsos(VENTANA_MS);
            if (pulsos == PULSOS_BITACORA)
            {
                mostrarBitacora(bitacora, total, usuarios, nUsuarios);
                mostrarEstado(cerradura);
            }
            else
            {
                registrarEvento(bitacora, &total, "PULSOS", pulsos == CLAVE_PULSOS);
                if (pulsos == CLAVE_PULSOS)
                {
                    registrarApertura(&cerradura, NULL);
                }
                else
                {
                    registrarFallo(&cerradura);
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
