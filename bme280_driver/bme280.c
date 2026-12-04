/*
Author: Kushal Timsina
Desc: This is a custom driver that I wrote for the BME280.
I am referencing: https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf

This is my first driver that I've written for embedded systems.

The BME280 has calibration registers that are used to calibrate the temperature, pressure, and humidity readings.
For this driver, I only added support for the temperature readings for now.

Here are the electrical connections on the breadboard:
- SDA -> GPIO 4
- SCL -> GPIO 5
- VCC -> 3.3V
- GND -> GND
- CSB -> 3.3V (I2C mode)
- SDO -> GND
*/

#include <stdio.h>

#include "bme280.h"
#include "pico/stdlib.h"    
#include "hardware/i2c.h"

#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5
#define I2C_SPEED 100000

// BME280 Calibration register addresses
#define DIG_T1_REG 0x88
#define DIG_T2_REG 0x8A
#define DIG_T3_REG 0x8C

#define TEMPERATURE_RESOLUTION 0.01f  // 4.2.3 on the datasheet says that the output value of 5123 equals 51.23 DegC, so the resolution is 0.01 DegC.

// Chip address
const unsigned int BME280_CHIP_ADDR = 0x76;

// Register addresses
const unsigned int REG_CHIP_ID = 0xD0;
const unsigned int REG_TEMP_MSB = 0xFA;
const unsigned int REG_TEMP_LSB = 0xFB;
const unsigned int REG_TEMP_XLSB = 0xFC;

const unsigned int CHIP_ID_READ_VALUE = 0x60;

// Actual calibration coefficients
static uint16_t dig_T1 = 0;
static int16_t dig_T2 = 0;
static int16_t dig_T3 = 0;

static bool calibrated = false;

typedef int32_t BME280_S32_t;

bool bme280_initialize() {
    // initialize the i2c hardware controller with a clock frequency of 100 kHz
    i2c_init(I2C_PORT, I2C_SPEED);

    // set SDA and SCL to use i2c
    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);

    // pull up resistors on SDA and SCL
    gpio_pull_up(SDA_PIN);
    gpio_pull_up(SCL_PIN);

    const uint8_t reg = REG_CHIP_ID; // reg here is the register address that we want the BME280 to select, which is 0xD0 for the chip ID register.

    /*
    Here's where things get a bit complex, so this is my interpretation of what's happening:

    1. Pico sends 0x76 + write bit: Pico is asking "is there a device with address 0x76 on the I2C bus?"
    2. BME280 acknowledges (ACK)
    3. Pico sends 0xD0: Pico is asking "Can you check register 0xD0?" 
    4. BME280 acknowledges (ACK) (yes, I have selected 0xD0 and I am looking there now.)
    */

    int bytes_written = i2c_write_blocking(I2C_PORT, BME280_CHIP_ADDR, &reg, 1, true);

    printf("# of bytes written: %d\n", bytes_written);

    if (bytes_written != 1) {
        return false;
    }

    uint8_t chip_id = 0;

    /*
    Pico now says: "Hey, device 0x76, give me one byte from the register we just selected?"

    And the BME280 responds by setting chip_id to the value in the chip ID register, which is 0x60.
    */
    int bytes_read = i2c_read_blocking(I2C_PORT, BME280_CHIP_ADDR, &chip_id, 1, false);

    if (bytes_read != 1) {
        return false;
    }

    printf("BME280 Chip ID: 0x%02X\n", chip_id);

    if (chip_id != CHIP_ID_READ_VALUE) {
        printf("ERROR: Unexpected chip ID. Expected 0x%02X, but got 0x%02X\n", CHIP_ID_READ_VALUE, chip_id);
        return false;
    }
    
    // Register 0xF4: enable temperature sampling and start normal mode.
    const uint8_t ctrl_meas[] = {0xF4, 0x23};
    if (i2c_write_blocking(I2C_PORT, BME280_CHIP_ADDR,
                        ctrl_meas, sizeof ctrl_meas, false) != sizeof ctrl_meas) {
        return false;
    }

    return true;
}

bool bme280_calibrate() {
    const uint8_t reg_T1 = DIG_T1_REG; 
    const uint8_t reg_T2 = DIG_T2_REG;
    const uint8_t reg_T3 = DIG_T3_REG;

    /* 
    i2c_write_blocking expects a uint8_t pointer.
    So, I created arrays to hold the bytes read from the calibration registers.
    When an array is passed into a function, it decays into a pointer to the first element of the array, so no need to use the & operator to get the address of the array.
    */

    uint8_t dig_T1_bytes[2] = {};
    uint8_t dig_T2_bytes[2] = {};
    uint8_t dig_T3_bytes[2] = {};

    // Dig_T1

    /*
    Pico asks "is there a device with address 0x76 on the I2C bus?", then sends 0x88 to select the first calibration register, and the BME280 responds with an ACK.
    */
    int bytes_written = i2c_write_blocking(I2C_PORT, BME280_CHIP_ADDR, &reg_T1, 1, true); // 1 byte because the register address is 1 byte long.

    if (bytes_written != 1) {
        return false;
    }
    
    /*
    Read two bytes from dig_T1 register, which is an unsigned 16-bit integer.
    */

    int bytes_read_t1 = i2c_read_blocking(I2C_PORT, BME280_CHIP_ADDR, dig_T1_bytes, 2, false);

    if (bytes_read_t1 != 2) {
        return false;
    }

    // Dig_T2
    
    bytes_written = i2c_write_blocking(I2C_PORT, BME280_CHIP_ADDR, &reg_T2, 1, true);

    if (bytes_written != 1) {
        return false;
    }

    
    int bytes_read_t2 = i2c_read_blocking(I2C_PORT, BME280_CHIP_ADDR, dig_T2_bytes, 2, false);

    if (bytes_read_t2 != 2) {
        return false;
    }

    // Dig_T3

    bytes_written = i2c_write_blocking(I2C_PORT, BME280_CHIP_ADDR, &reg_T3, 1, true);

    if (bytes_written != 1) {
        return false;
    }

    int bytes_read_t3 = i2c_read_blocking(I2C_PORT, BME280_CHIP_ADDR, dig_T3_bytes, 2, false);

    if (bytes_read_t3 != 2) {
        return false;
    }

    /* Now that we have all the bytes into the buffers, we can convert them into the actual calibration coefficients.

    dig_T1_bytes is like {LSB, MSB}, so we need to shift the MSB left by 8 bits and OR it with the LSB to get the actual value.
    */
    dig_T1 = (uint16_t)(dig_T1_bytes[1] << 8 | dig_T1_bytes[0]);
    dig_T2 = (uint16_t)(dig_T2_bytes[1] << 8 | dig_T2_bytes[0]);
    dig_T3 = (uint16_t)(dig_T3_bytes[1] << 8 | dig_T3_bytes[0]);

    calibrated = true;
    return true;
}

// Returns temperature in DegC, resolution is 0.01 DegC.
// Output value of 5123 equals 51.23 DegC.
// t_fine carries fine temperature as global value.
// 4.2.3 on the datasheet
BME280_S32_t t_fine;

BME280_S32_t BME280_compensate_T_int32(BME280_S32_t adc_T)
{
    BME280_S32_t var1, var2, T;

    var1 = ((((adc_T >> 3) - ((BME280_S32_t)dig_T1 << 1))) * ((BME280_S32_t)dig_T2)) >> 11;
    var2 = (((((adc_T >> 4) - ((BME280_S32_t)dig_T1)) * ((adc_T >> 4) - ((BME280_S32_t)dig_T1))) >> 12) * ((BME280_S32_t)dig_T3)) >> 14;

    t_fine = var1 + var2;
    T = (t_fine * 5 + 128) >> 8;

    return T;
}

float get_temperature(void) {
    /*
    To get the temperature, from the datasheet, there are 3 registers that hold the raw temperature measurement data:

    REG_TEMP_MSB (0xFA) - Most Significant Byte
    REG_TEMP_LSB (0xFB) - Least Significant Byte
    REG_TEMP_XLSB (0xFC) - Extra Least Significant Byte

    */

    // MSB
    uint8_t reg = REG_TEMP_MSB;
    int bytes_written = i2c_write_blocking(I2C_PORT, BME280_CHIP_ADDR, &reg, 1, true);

    if (bytes_written != 1) {
        return 0.0f;
    }

    uint8_t temp_msb = 0;
    int bytes_read_msb = i2c_read_blocking(I2C_PORT, BME280_CHIP_ADDR, &temp_msb, 1, false);

    if (bytes_read_msb != 1) {
        return 0.0f;
    }

    // LSB
    reg = REG_TEMP_LSB;
    bytes_written = i2c_write_blocking(I2C_PORT, BME280_CHIP_ADDR, &reg, 1, true);

    if (bytes_written != 1) {
        return 0.0f;
    }

    uint8_t temp_lsb = 0;
    int bytes_read_lsb = i2c_read_blocking(I2C_PORT, BME280_CHIP_ADDR, &temp_lsb, 1, false);

    if (bytes_read_lsb != 1) {
        return 0.0f;
    }

    // XLSB
    reg = REG_TEMP_XLSB;
    bytes_written = i2c_write_blocking(I2C_PORT, BME280_CHIP_ADDR, &reg, 1, true);

    if (bytes_written != 1) {
        return 0.0f;
    }

    uint8_t temp_xlsb = 0;
    int bytes_read_xlsb = i2c_read_blocking(I2C_PORT, BME280_CHIP_ADDR, &temp_xlsb, 1, false);

    if (bytes_read_xlsb != 1) {
        return 0.0f;
    }

    // And finally, I can combine the 3 bytes into a single value, which is the raw temperature measurement.
    /*
    The BME280 datasheet says that the raw temperature measurement is a 20-bit value.
    It also says on Table 18 (Memory Map) that temp_xlsb has temp_xlsb[7:4] in bits 7:4 and 0000 in bits 3:0. So, I need to shift temp_xlsb right by 4 bits to get the actual value.
    */
    BME280_S32_t adc_T = (temp_msb << 12) | (temp_lsb << 4) | (temp_xlsb >> 4);

    // Now that I have the raw temperature measurement, I can use the calibration coefficients to get the actual temperature in DegC.
    return (float)(BME280_compensate_T_int32(adc_T) * TEMPERATURE_RESOLUTION);
}