#include "virtual_max30102.h"

#include <string.h>

#define REG_PART_ID      0x00
#define REG_FIFO_WR_PTR  0x04
#define REG_OVF_COUNTER  0x05
#define REG_FIFO_RD_PTR  0x06
#define REG_FIFO_DATA    0x07

void virtual_max30102_init(virtual_max30102_t *dev, float base_bpm)
{
    if (dev == 0) {
        return;
    }

    memset(dev, 0, sizeof(*dev));
    synthetic_ppg_init(&dev->generator, 100.0f, base_bpm);
    dev->regs[REG_PART_ID] = 0x15; /* MAX30102 part id */
    dev->regs[0x1F] = 0x1A;        /* temperature, integer part */
    dev->regs[0x20] = 0x00;        /* temperature, fraction */
}

void virtual_max30102_advance(virtual_max30102_t *dev, uint32_t now_ms)
{
    if (dev == 0 || now_ms < dev->generated_ms) {
        return;
    }

    while ((dev->generated_ms + VIRTUAL_MAX30102_PERIOD_MS) <= now_ms) {
        dev->generated_ms += VIRTUAL_MAX30102_PERIOD_MS;

        if (dev->count >= (VIRTUAL_MAX30102_FIFO_SIZE - 1)) {
            /* Keep one slot free so wr-rd never aliases to "empty". */
            dev->rd = (uint8_t)((dev->rd + 1) %
                                VIRTUAL_MAX30102_FIFO_SIZE);
            dev->count--;
            dev->ovf = 1;
        }

        uint32_t red = 0;
        uint32_t ir = 0;
        synthetic_ppg_next(&dev->generator, &red, &ir);

        dev->red[dev->wr] = red;
        dev->ir[dev->wr] = ir;
        dev->wr = (uint8_t)((dev->wr + 1) % VIRTUAL_MAX30102_FIFO_SIZE);
        dev->count++;
    }
}

static uint8_t register_value(const virtual_max30102_t *dev, uint8_t reg)
{
    switch (reg) {
    case REG_FIFO_WR_PTR:
        return dev->wr;
    case REG_OVF_COUNTER:
        return dev->ovf;
    case REG_FIFO_RD_PTR:
        return dev->rd;
    case REG_FIFO_DATA:
        return 0xFFu;
    default:
        return (reg < sizeof(dev->regs)) ? dev->regs[reg] : 0u;
    }
}

int virtual_max30102_read_reg(virtual_max30102_t *dev, uint8_t reg,
                              uint8_t *data, uint16_t len)
{
    if (dev == 0 || data == 0) {
        return -1;
    }

    if (reg == REG_FIFO_DATA) {
        if (len != 6u) {
            return -2;
        }
        if (dev->count == 0u) {
            memset(data, 0xFF, len);
            return 0;
        }

        uint32_t red = dev->red[dev->rd];
        uint32_t ir = dev->ir[dev->rd];
        data[0] = (uint8_t)((red >> 16) & 0x03u);
        data[1] = (uint8_t)((red >> 8) & 0xFFu);
        data[2] = (uint8_t)(red & 0xFFu);
        data[3] = (uint8_t)((ir >> 16) & 0x03u);
        data[4] = (uint8_t)((ir >> 8) & 0xFFu);
        data[5] = (uint8_t)(ir & 0xFFu);

        dev->rd = (uint8_t)((dev->rd + 1) % VIRTUAL_MAX30102_FIFO_SIZE);
        dev->count--;
        return 0;
    }

    for (uint16_t i = 0; i < len; i++) {
        data[i] = register_value(dev, (uint8_t)(reg + i));
    }
    return 0;
}

int virtual_max30102_write_reg(virtual_max30102_t *dev, uint8_t reg,
                               const uint8_t *data, uint16_t len)
{
    if (dev == 0 || data == 0 || len == 0u) {
        return -1;
    }

    uint8_t value = data[0];
    switch (reg) {
    case REG_FIFO_WR_PTR:
        dev->wr = (uint8_t)(value % VIRTUAL_MAX30102_FIFO_SIZE);
        dev->count = 0;
        break;
    case REG_FIFO_RD_PTR:
        dev->rd = (uint8_t)(value % VIRTUAL_MAX30102_FIFO_SIZE);
        dev->count = 0;
        break;
    case REG_OVF_COUNTER:
        dev->ovf = value;
        break;
    default:
        if (reg < sizeof(dev->regs)) {
            dev->regs[reg] = value;
        }
        break;
    }
    return 0;
}
