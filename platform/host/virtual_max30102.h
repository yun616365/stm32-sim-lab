#ifndef HOST_VIRTUAL_MAX30102_H
#define HOST_VIRTUAL_MAX30102_H

#include <stdint.h>

#include "synthetic_ppg.h"

#define VIRTUAL_MAX30102_FIFO_SIZE 32
#define VIRTUAL_MAX30102_ADDRESS 0x57
#define VIRTUAL_MAX30102_PERIOD_MS 10

/*
 * Register-level model of a MAX30102. It keeps a 32-entry FIFO and answers
 * the same pointer/data registers the real driver uses, so the production
 * driver code runs unchanged on a PC.
 */
typedef struct {
    uint32_t red[VIRTUAL_MAX30102_FIFO_SIZE];
    uint32_t ir[VIRTUAL_MAX30102_FIFO_SIZE];
    uint8_t wr;
    uint8_t rd;
    uint8_t count;
    uint8_t ovf;
    uint32_t generated_ms;
    synthetic_ppg_t generator;
    uint8_t regs[0x21]; /* 0x00..0x20, including both temperature bytes */
} virtual_max30102_t;

void virtual_max30102_init(virtual_max30102_t *dev, float base_bpm);
void virtual_max30102_advance(virtual_max30102_t *dev, uint32_t now_ms);
int virtual_max30102_read_reg(virtual_max30102_t *dev, uint8_t reg,
                              uint8_t *data, uint16_t len);
int virtual_max30102_write_reg(virtual_max30102_t *dev, uint8_t reg,
                               const uint8_t *data, uint16_t len);

#endif /* HOST_VIRTUAL_MAX30102_H */
