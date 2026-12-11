/*
Author: Kushal Timsina
Description: This is a project where two Raspberry Pi Pico boards communicate with each other using the nRF24L01 transceiver module.

One board collects the temperature data from a sensor and sends it to the other board, which displays the received temperature on a screen.

This is my first time working with the nRF24L01.
*/
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "drivers/nrf24l01.h"

#define MISO_PIN 16
#define CSN_PIN 17
#define SCK_PIN 18
#define MOSI_PIN 19
#define CE_PIN 20

int main(void) {
    stdio_init_all();
    sleep_ms(2000);

    nrf_init();
    nrf_test_connection();

    while (true) {
        sleep_ms(1000);
        nrf_test_connection();
    }
}