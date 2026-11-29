#ifndef BME280_H
#define BME280_H

#include <stdbool.h>

float get_temperature(void);
bool bme280_initialize(void);
bool bme280_calibrate(void);

#endif