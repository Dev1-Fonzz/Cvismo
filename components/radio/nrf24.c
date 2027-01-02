/* SPDX-License-Identifier: MIT */
/* Minimal nRF24L01+ driver: fixed 32-byte payload, one pipe, 250 kbps. */
#include "nrf24.h"
#include <string.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define PIN_SCK  GPIO_NUM_18
#define PIN_MISO GPIO_NUM_19
#define PIN_MOSI GPIO_NUM_23
#define PIN_CSN  GPIO_NUM_5
#define PIN_CE   GPIO_NUM_4
static uint8_t s_channel = 76;   /* 2476 MHz by default */
#define RF_CHANNEL s_channel

static spi_device_handle_t s_spi;
static const uint8_t ADDRESS[5] = {'C', 'v', 'i', 's', '1'};

static uint8_t command(uint8_t cmd, const uint8_t *out, uint8_t *in, int len)
{
    uint8_t tx[33] = {0}, rx[33] = {0};
    tx[0] = cmd;
    if (out) memcpy(tx + 1, out, len);
    spi_transaction_t t = { .length = (len + 1) * 8, .tx_buffer = tx, .rx_buffer = rx };
    spi_device_polling_transmit(s_spi, &t);
    if (in) memcpy(in, rx + 1, len);
    return rx[0];
}

static void write_reg(uint8_t reg, uint8_t value) { command(0x20 | reg, &value, NULL, 1); }

static uint8_t read_reg(uint8_t reg)
{
    uint8_t v = 0;
    command(reg, NULL, &v, 1);
    return v;
}

void nrf24_set_channel(uint8_t channel) { s_channel = channel <= 83 ? channel : 76; }

bool nrf24_init(bool receiver)
{
    gpio_set_direction(PIN_CE, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_CE, 0);
    spi_bus_config_t bus = { .sclk_io_num = PIN_SCK, .miso_io_num = PIN_MISO, .mosi_io_num = PIN_MOSI,
                             .quadwp_io_num = -1, .quadhd_io_num = -1 };
    spi_device_interface_config_t dev = { .clock_speed_hz = 4000000, .mode = 0,
                                          .spics_io_num = PIN_CSN, .queue_size = 1 };
    if (spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_DISABLED) != ESP_OK) return false;
    if (spi_bus_add_device(SPI3_HOST, &dev, &s_spi) != ESP_OK) return false;
    vTaskDelay(pdMS_TO_TICKS(100));

    write_reg(0x05, RF_CHANNEL);
    if (read_reg(0x05) != RF_CHANNEL) return false;   /* module absent or miswired */
    write_reg(0x00, 0x00);
    write_reg(0x01, 0x01);          /* auto ack, pipe 0 */
    write_reg(0x02, 0x01);
    write_reg(0x03, 0x03);          /* 5-byte address */
    write_reg(0x04, 0x5F);          /* 1.5 ms retry delay, 15 retries */
    write_reg(0x06, 0x26);          /* 250 kbps (best sensitivity), 0 dBm into the PA */
    command(0x2A, ADDRESS, NULL, 5);
    command(0x30, ADDRESS, NULL, 5);
    write_reg(0x11, 32);
    command(0xE1, NULL, NULL, 0);
    command(0xE2, NULL, NULL, 0);
    write_reg(0x07, 0x70);
    write_reg(0x00, receiver ? 0x0F : 0x0E);
    vTaskDelay(pdMS_TO_TICKS(5));
    if (receiver) gpio_set_level(PIN_CE, 1);
    return true;
}

bool nrf24_send(const uint8_t data[32])
{
    write_reg(0x07, 0x70);
    command(0xE1, NULL, NULL, 0);
    command(0xA0, data, NULL, 32);
    gpio_set_level(PIN_CE, 1);
    esp_rom_delay_us(15);
    gpio_set_level(PIN_CE, 0);
    uint8_t status = 0;
    for (int i = 0; i < 40 && !(status & 0x30); i++) {
        vTaskDelay(pdMS_TO_TICKS(2));
        status = read_reg(0x07);
    }
    return status & 0x20;
}

bool nrf24_receive(uint8_t data[32])
{
    if (read_reg(0x17) & 0x01) return false;   /* RX FIFO empty */
    command(0x61, NULL, data, 32);
    write_reg(0x07, 0x40);
    return true;
}

void nrf24_sweep(uint8_t hit[NRF24_CHANNELS])
{
    for (int ch = 0; ch < NRF24_CHANNELS; ch++) {
        gpio_set_level(PIN_CE, 0);
        write_reg(0x05, ch);
        gpio_set_level(PIN_CE, 1);
        esp_rom_delay_us(170);       /* settle, then the detector needs 40 us */
        gpio_set_level(PIN_CE, 0);
        hit[ch] = read_reg(0x09) & 1;
    }
    write_reg(0x05, RF_CHANNEL);
    write_reg(0x07, 0x40);
    gpio_set_level(PIN_CE, 1);
}

int nrf24_retries(void) { return read_reg(0x08) & 0x0F; }
