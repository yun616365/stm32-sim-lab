#include "core/max30102.h"

#define REG_PART_ID      0x00
#define REG_FIFO_WR_PTR  0x04
#define REG_OVF_COUNTER  0x05
#define REG_FIFO_RD_PTR  0x06
#define REG_FIFO_DATA    0x07
#define REG_FIFO_CONFIG  0x09
#define REG_MODE_CONFIG  0x0A
#define REG_SPO2_CONFIG  0x0C

#define MAX30102_PART_ID 0x15

static int read_reg(max30102_t *dev, uint8_t reg, uint8_t *value)
{
    return dev->hal->i2c_read(dev->hal->ctx, dev->address, reg, value, 1);
}

static int write_reg(max30102_t *dev, uint8_t reg, uint8_t value)
{
    return dev->hal->i2c_write(dev->hal->ctx, dev->address, reg, &value, 1);
}

int max30102_init(max30102_t *dev, const hal_t *hal, uint8_t address)
{
    if (dev == 0 || hal == 0) {
        return -1;
    }

    dev->hal = hal;
    dev->address = (address != 0u) ? address : 0x57u;

    uint8_t part_id = 0;
    if (read_reg(dev, REG_PART_ID, &part_id) != 0) {
        return -2;
    }
    if (part_id != MAX30102_PART_ID) {
        return -3;
    }

    /* 4-sample average, rollover enabled, almost-full at 15. */
    if (write_reg(dev, REG_FIFO_CONFIG, 0x0Fu) != 0) {
        return -4;
    }
    /* SpO2 mode: red + IR. */
    if (write_reg(dev, REG_MODE_CONFIG, 0x03u) != 0) {
        return -5;
    }
    /* 4096 nA range, 100 Hz, 411 us pulse width. */
    if (write_reg(dev, REG_SPO2_CONFIG, 0x27u) != 0) {
        return -6;
    }

    if (write_reg(dev, REG_FIFO_WR_PTR, 0x00u) != 0) {
        return -7;
    }
    if (write_reg(dev, REG_FIFO_RD_PTR, 0x00u) != 0) {
        return -8;
    }
    if (write_reg(dev, REG_OVF_COUNTER, 0x00u) != 0) {
        return -9;
    }

    return 0;
}

int max30102_read_fifo(max30102_t *dev, max30102_sample_t *samples,
                       size_t max_samples, size_t *num_read)
{
    if (dev == 0 || samples == 0 || num_read == 0) {
        return -1;
    }

    *num_read = 0;

    uint8_t wr = 0;
    uint8_t rd = 0;
    if (read_reg(dev, REG_FIFO_WR_PTR, &wr) != 0) {
        return -2;
    }
    if (read_reg(dev, REG_FIFO_RD_PTR, &rd) != 0) {
        return -3;
    }

    uint8_t available = (uint8_t)((wr + MAX30102_FIFO_DEPTH - rd) %
                                  MAX30102_FIFO_DEPTH);
    size_t n = available;
    if (n > max_samples) {
        n = max_samples;
    }

    for (size_t i = 0; i < n; i++) {
        uint8_t raw[6] = {0};
        if (dev->hal->i2c_read(dev->hal->ctx, dev->address, REG_FIFO_DATA,
                               raw, sizeof(raw)) != 0) {
            return -4;
        }
        samples[i].red = (((uint32_t)raw[0] << 16) |
                          ((uint32_t)raw[1] << 8) |
                          (uint32_t)raw[2]) & 0x3FFFFu;
        samples[i].ir = (((uint32_t)raw[3] << 16) |
                         ((uint32_t)raw[4] << 8) |
                         (uint32_t)raw[5]) & 0x3FFFFu;
    }

    *num_read = n;
    return 0;
}
