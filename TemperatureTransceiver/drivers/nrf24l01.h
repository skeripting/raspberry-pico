#ifndef NRF24L01_H
#define NRF24L01_H

#include <stdint.h>
#include <stdbool.h>

// Function declarations
void nrf_init(void);
void nrf_test_connection(void);
void nrf_test_write(void);
bool nrf_read_register(uint8_t reg, uint8_t *value);
bool nrf_write_register(uint8_t reg, uint8_t value);


#endif