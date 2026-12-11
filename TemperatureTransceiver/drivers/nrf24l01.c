/*
Author: Kushal Timsina 
Description: This is a driver for the NRF24L01 transceiver module. 

Datasheet: https://cdn.sparkfun.com/assets/3/d/8/5/1/nRF24L01P_Product_Specification_1_0.pdf
*/

#include "nrf24l01.h"
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include <stdio.h>

#define NRF_SPI spi0
#define MISO_PIN 16
#define CSN_PIN 17 // Chip Select NOT (NOT means active low)
#define SCK_PIN 18 
#define MOSI_PIN 19 
#define CE_PIN 20

#define NRF_REG_CONFIG 0x00
#define NRF_REG_RF_CH 0x05 // This is the register that sets the radio frequency channel.

#define NRF_CMD_R_REGISTER 0x00 // page 51 000A AAAA
#define NRF_CMD_W_REGISTER 0x20 // page 51 001A AAAA


void nrf_init(void) {
    spi_init(NRF_SPI, 1000000); // 1 MHz = 1 microsecond per bit. This is how quickly the pico will send data to the nRF24L01.
    spi_set_format(NRF_SPI, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    gpio_set_function(MISO_PIN, GPIO_FUNC_SPI);
    gpio_set_function(MOSI_PIN, GPIO_FUNC_SPI);
    gpio_set_function(SCK_PIN, GPIO_FUNC_SPI);

    gpio_init(CSN_PIN);
    gpio_set_dir(CSN_PIN, GPIO_OUT);
    gpio_put(CSN_PIN, 1); // Initially set CSN high (inactive)

    gpio_init(CE_PIN);
    gpio_set_dir(CE_PIN, GPIO_OUT);
    gpio_put(CE_PIN, 0);

    sleep_ms(100);
}

/*
For the test connection, I read the config register and checked if it was equal to its reset value, which is 0x08. If it is, then the connection is good.
*/
void nrf_test_connection(void) {
   
    uint8_t RESET_CONFIG_REGISTER_VALUE = 0x08;
    uint8_t config_register_value;

    bool read_successful = nrf_read_register(NRF_REG_CONFIG, &config_register_value);

    if (!read_successful) {
        printf("Failed to read config register. Invalid register address.\n");
        return;
    }

    if (config_register_value == RESET_CONFIG_REGISTER_VALUE) {
        printf("Connection to NRF24L01 is good.\n");
    } else {
        printf("Connection to NRF24L01 is not good. Expected 0x08, got 0x%02X.\n", config_register_value);
    }
}

void nrf_test_write(void) {
    // Read the current value of the RF_CH.
    uint8_t current_rf_channel;
    bool read_successful = nrf_read_register(NRF_REG_RF_CH, &current_rf_channel);

    if (read_successful) {
        printf("Current RF channel: 0x%02X\n", current_rf_channel);
    } else {
        printf("Failed to read RF channel register.\n");
        return;
    }

    // Modify the RF channel to channel 10.
    uint8_t new_rf_channel = 0x0A; // Set to channel 10
    bool write_successful = nrf_write_register(NRF_REG_RF_CH, new_rf_channel);

    if (write_successful) {
        printf("Successfully wrote to RF channel register.\n");
    } else {
        printf("Failed to write to RF channel register.\n");
        return;
    }

    // Verify that the write was successful by reading back the value.
    uint8_t verify_rf_channel;
    read_successful = nrf_read_register(NRF_REG_RF_CH, &verify_rf_channel);

    if (!read_successful) {
        printf("Failed to read back RF channel register for verification.\n");
    } else if (verify_rf_channel == new_rf_channel) {
        printf("Test write succeeded!\n");
    } else {
        printf("Failed test write: Expected 0x%02X, got 0x%02X\n", new_rf_channel, verify_rf_channel);
    }

    // Restore the original RF channel value.
    write_successful = nrf_write_register(NRF_REG_RF_CH, current_rf_channel);
}

/*
In order to read a register, we must use NRF_CMD_R_REGISTER, where we have 000AAAAA, where AAAAA is the register address.
Sometimes, registers have 8 bit addresses. We want to preserve only the lower 5 bits.
If we don't mask the register address, we might interfere with the 3 upper bits of the command byte. 

I decided to make this function return a boolean value, so that we can check if the register address is valid or not.
The other option was turning this into a uint8_t and directly returning the value of the register, but that would make it impossible to check if the register address is valid or not.
*/
bool nrf_read_register(uint8_t reg, uint8_t *value) {
    /*
    The maximum value of reg is 00011111, since we need the first 3 bits to be 0 for the command byte.
    00011111 is 1 + 2 + 4 + 8 + 16 in decimal => 0x1F in hexadecimal. 
    */
    if (reg > 0x1F || value == NULL) { // If value is NULL, then we would end up dereferencing a NULL pointer, which would cause a crash.
        return false;
    }

    uint8_t command = NRF_CMD_R_REGISTER | reg;

    gpio_put(CSN_PIN, 0); // Set CSN low to start the SPI transaction. This tells the NRF24L01 that we want to communicate with it.

    /*
    8.3.1 states that "The STATUS register is serially shifted out on the MISO pin simultaneously to the SPI command word shifting to the MOSI pin."
    
    Because SPI uses full-duplex communication, this means that for us to receive something from MISO, we must send something to MOSI.

    1. As we give it the command, it will give us the STATUS register value on MISO for the first 8 clock cycles.
    2. From there though, we won't get anything back until the next 8 clock cycles. So, we have to send a dummy byte, for the sole purpose of taking those next 
    8 clock cycles to receive the value of the register we want to read.
    */

    uint8_t status_register_value;

    uint8_t dummy_byte = 0xFF;

    spi_write_read_blocking(NRF_SPI, &command, &status_register_value, 1); 

    // At this point, status_register_value contains the value of the STATUS register.

    spi_write_read_blocking(NRF_SPI, &dummy_byte, value, 1);

    // And now, the value of the register we wanted to read is stored in the variable pointed to by value.

    gpio_put(CSN_PIN, 1); // Set CSN high to end the SPI transaction. This tells the NRF24L01 that we are done communicating with it.
    
    return true;
}

bool nrf_write_register(uint8_t reg, uint8_t value) {
    if (reg > 0x1F) {
        return false;
    }

    uint8_t command = NRF_CMD_W_REGISTER | reg;

    gpio_put(CSN_PIN, 0); // Set CSN low to start the SPI transaction.

    int result = spi_write_blocking(NRF_SPI, &command, 1); // Use SPI to write the command byte to the NRF24L01. "I want to write to this register."

    spi_write_blocking(NRF_SPI, &value, 1); // I want to write this value to the register.

    gpio_put(CSN_PIN, 1); // Set CSN high to end the SPI transaction.

    return true;
}