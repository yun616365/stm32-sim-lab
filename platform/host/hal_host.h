#ifndef HOST_HAL_HOST_H
#define HOST_HAL_HOST_H

#include <stdint.h>

#include "hal/hal.h"
#include "virtual_max30102.h"

typedef struct {
    uint32_t now_ms;
    virtual_max30102_t max30102;
    uint8_t gpio_state[8];
    hal_t hal;
} hal_host_ctx_t;

void hal_host_init(hal_host_ctx_t *ctx, float base_bpm);
void hal_host_advance(hal_host_ctx_t *ctx, uint32_t delta_ms);
const hal_t *hal_host_get(const hal_host_ctx_t *ctx);

#endif /* HOST_HAL_HOST_H */
