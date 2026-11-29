#include <stdio.h>
#include "pico/stdlib.h"
#include "bme280.h"


int main(void) {
    stdio_init_all();
    sleep_ms(3000);

    printf("Starting BME280 initialization...\n");

    bool success = bme280_initialize();

    if (!success) {
        while (true) {
            printf("Failed to initialize BME280\n");
            sleep_ms(1000);
        }
    }

    bool calibration_success = bme280_calibrate();

    if (!calibration_success) {
        while (true) {
            printf("Failed to calibrate BME280\n");
            sleep_ms(1000);
        }
    }

    printf("Successfully initialized and calibrated BME280!\n");

    while (true) {
        float temp = get_temperature();
        float temp_fahrenheit = (temp * 9.0f / 5.0f) + 32.0f;
        printf("Temperature: %.2f C (%.2f F)\n", temp, temp_fahrenheit);
        sleep_ms(1000);
    }
}

/*
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/error.h"
#include "hardware/i2c.h"

#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5
#define I2C_SPEED 100000
#define TIMEOUT_US 10000

void scan_i2c(void) {
    printf("\nScanning I2C bus...\n");

    int devices_found = 0;

    for (int address = 0x08; address <= 0x77; address++) {
        uint8_t data;
        int result = i2c_read_timeout_us(I2C_PORT, address, &data, 1, false, TIMEOUT_US);

        if (result == 1) {
            printf("Device found at 0x%02X\n", address);
            devices_found++;
        }
    }

    printf("Total devices found: %d\n", devices_found);
}

void test_bme280(uint8_t address) {
    printf("\nTesting BME280 at 0x%02X...\n", address);

    uint8_t reg = 0xD0;
    uint8_t chip_id = 0;

    int bytes_written = i2c_write_timeout_us(I2C_PORT, address, &reg, 1, true, TIMEOUT_US);

    printf("Write result: %d\n", bytes_written);

    if (bytes_written == PICO_ERROR_GENERIC) {
        printf("ERROR: Device did not respond correctly.\n");
        return;
    }

    if (bytes_written == PICO_ERROR_TIMEOUT) {
        printf("ERROR: I2C write timed out.\n");
        return;
    }

    if (bytes_written != 1) {
        printf("ERROR: Failed to select chip ID register.\n");
        return;
    }

    printf("SUCCESS: Register selected.\n");

    int bytes_read = i2c_read_timeout_us(I2C_PORT, address, &chip_id, 1, false, TIMEOUT_US);

    printf("Read result: %d\n", bytes_read);

    if (bytes_read != 1) {
        printf("ERROR: Failed to read chip ID.\n");
        return;
    }

    printf("Chip ID: 0x%02X\n", chip_id);

    if (chip_id == 0x60) {
        printf("SUCCESS: BME280 is powered and communicating!\n");
    } else if (chip_id == 0x58) {
        printf("WARNING: Device appears to be a BMP280 instead.\n");
    } else {
        printf("ERROR: Unexpected chip ID.\n");
    }
}

int main(void) {
    stdio_init_all();
    sleep_ms(3000);

    i2c_init(I2C_PORT, I2C_SPEED);

    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);

    gpio_pull_up(SDA_PIN);
    gpio_pull_up(SCL_PIN);

    sleep_ms(100);

    while (true) {
        printf("\n===== I2C DIAGNOSTICS =====\n");

        printf("SDA state: %d\n", gpio_get(SDA_PIN));
        printf("SCL state: %d\n", gpio_get(SCL_PIN));

        scan_i2c();

        test_bme280(0x76);
        test_bme280(0x77);

        sleep_ms(5000);
    }
}*/