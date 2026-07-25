#ifndef NRF24L01PLUS_H
#define NRF24L01PLUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <avr/io.h>

/* SPI commands */
#define R_REGISTER    0x00
#define W_REGISTER    0x20
#define R_RX_PL_WID   0x60
#define R_RX_PAYLOAD  0x61
#define W_TX_PAYLOAD  0xA0
#define FLUSH_TX      0xE1
#define FLUSH_RX      0xE2
#define REUSE_TX_PL   0xE3
#define NOP           0xFF

/* Registers */
#define CONFIG        0x00
#define EN_AA         0x01
#define EN_RXADDR     0x02
#define SETUP_AW      0x03
#define SETUP_RETR    0x04
#define RF_CH         0x05
#define RF_SETUP      0x06
#define STATUS        0x07
#define OBSERVE_TX    0x08
#define RPD           0x09
#define RX_ADDR_P0    0x0A
#define TX_ADDR       0x10
#define RX_PW_P0      0x11
#define FIFO_STATUS   0x17
#define DYNPD         0x1C
#define FEATURE       0x1D

/* CONFIG register bits */
#define MASK_RX_DR    6
#define MASK_TX_DS    5
#define MASK_MAX_RT   4
#define EN_CRC        3
#define CRCO          2
#define PWR_UP        1
#define PRIM_RX       0

/* STATUS register bits */
#define RX_DR         6
#define TX_DS         5
#define MAX_RT        4
#define RX_P_NO_MASK  0x0E
#define TX_FULL       0

/* EN_AA register bits */
#define ENAA_P0       0
#define ENAA_P1       1
#define ENAA_P2       2
#define ENAA_P3       3
#define ENAA_P4       4
#define ENAA_P5       5

/* EN_RXADDR register bits */
#define ERX_P0        0
#define ERX_P1        1
#define ERX_P2        2
#define ERX_P3        3
#define ERX_P4        4
#define ERX_P5        5

/* DYNPD register bits */
#define DPL_P0        0
#define DPL_P1        1
#define DPL_P2        2
#define DPL_P3        3
#define DPL_P4        4
#define DPL_P5        5

/* FEATURE register bits */
#define EN_DPL        2
#define EN_ACK_PAY    1
#define EN_DYN_ACK    0

typedef struct {
    volatile uint8_t *port;
    uint8_t pin;
} gpio_pin;

typedef struct {
    gpio_pin ss;
    gpio_pin ce;
    gpio_pin sck;
    gpio_pin mosi;
    gpio_pin miso;
    uint8_t status;
} nRF24L01;

typedef struct {
    uint8_t data[32];
    uint8_t length;
} nRF24L01Message;

nRF24L01 *nRF24L01_init(void);
void nRF24L01_begin(nRF24L01 *rf);
void nRF24L01_restart(nRF24L01 *rf);
uint8_t nRF24L01_send_command(nRF24L01 *rf, uint8_t command, void *data, size_t length);
uint8_t nRF24L01_write_register(nRF24L01 *rf, uint8_t reg_address, void *data, size_t length);
uint8_t nRF24L01_read_register(nRF24L01 *rf, uint8_t reg_address, void *data, size_t length);
uint8_t nRF24L01_no_op(nRF24L01 *rf);
uint8_t nRF24L01_update_status(nRF24L01 *rf);
uint8_t nRF24L01_get_status(nRF24L01 *rf);
bool nRF24L01_data_received(nRF24L01 *rf);
void nRF24L01_listen(nRF24L01 *rf, int pipe, uint8_t *address);
bool nRF24L01_read_received_data(nRF24L01 *rf, nRF24L01Message *message);
int nRF24L01_pipe_number_received(nRF24L01 *rf);
void nRF24L01_transmit(nRF24L01 *rf, void *address, nRF24L01Message *msg);
int nRF24L01_transmit_success(nRF24L01 *rf);
void nRF24L01_flush_transmit_message(nRF24L01 *rf);
void nRF24L01_retry_transmit(nRF24L01 *rf);
void nRF24L01_clear_interrupts(nRF24L01 *rf);
void nRF24L01_clear_transmit_interrupts(nRF24L01 *rf);
void nRF24L01_clear_receive_interrupt(nRF24L01 *rf);

#endif
