#ifndef HAL_HAL_H
#define HAL_HAL_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Hardware abstraction used by the portable core.
 *
 * A platform backend fills in these function pointers. The core never
 * includes a vendor SDK header, which is what makes it testable on a PC.
 */
typedef struct hal_s {
    int (*i2c_read)(void *ctx, uint8_t dev_addr, uint8_t reg,
                    uint8_t *data, uint16_t len);
    int (*i2c_write)(void *ctx, uint8_t dev_addr, uint8_t reg,
                     const uint8_t *data, uint16_t len);
    void (*gpio_write)(void *ctx, uint8_t pin, bool level);
    uint32_t (*tick_ms)(void *ctx);
    void (*delay_ms)(void *ctx, uint32_t ms);
    void *ctx;
} hal_t;

#endif /* HAL_HAL_H */
