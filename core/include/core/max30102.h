#ifndef CORE_MAX30102_H
#define CORE_MAX30102_H

#include <stddef.h>
#include <stdint.h>

#include "hal/hal.h"

#define MAX30102_FIFO_DEPTH 32

typedef struct {
    const hal_t *hal;
    uint8_t address;
} max30102_t;

typedef struct {
    uint32_t red;
    uint32_t ir;
} max30102_sample_t;

/*
 * Initialise the sensor in SpO2 mode at 100 Hz (4-sample average).
 * Returns 0 on success, negative on I2C or part-id failure.
 */
int max30102_init(max30102_t *dev, const hal_t *hal, uint8_t address);

/*
 * Drain up to max_samples 6-byte FIFO words.
 * num_read receives the number of samples actually read.
 */
int max30102_read_fifo(max30102_t *dev, max30102_sample_t *samples,
                       size_t max_samples, size_t *num_read);

#endif /* CORE_MAX30102_H */
