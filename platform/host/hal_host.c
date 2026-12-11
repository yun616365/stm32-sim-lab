#include "hal_host.h"

#include <string.h>

static int host_i2c_read(void *vctx, uint8_t address, uint8_t reg,
                         uint8_t *data, uint16_t len)
{
    hal_host_ctx_t *ctx = (hal_host_ctx_t *)vctx;
    if (ctx == 0 || address != VIRTUAL_MAX30102_ADDRESS) {
        return -1;
    }
    return virtual_max30102_read_reg(&ctx->max30102, reg, data, len);
}

static int host_i2c_write(void *vctx, uint8_t address, uint8_t reg,
                          const uint8_t *data, uint16_t len)
{
    hal_host_ctx_t *ctx = (hal_host_ctx_t *)vctx;
    if (ctx == 0 || address != VIRTUAL_MAX30102_ADDRESS) {
        return -1;
    }
    return virtual_max30102_write_reg(&ctx->max30102, reg, data, len);
}

static void host_gpio_write(void *vctx, uint8_t pin, bool level)
{
    hal_host_ctx_t *ctx = (hal_host_ctx_t *)vctx;
    if (ctx != 0 && pin < 8u) {
        ctx->gpio_state[pin] = level ? 1u : 0u;
    }
}

static uint32_t host_tick_ms(void *vctx)
{
    hal_host_ctx_t *ctx = (hal_host_ctx_t *)vctx;
    return (ctx != 0) ? ctx->now_ms : 0u;
}

static void host_delay_ms(void *vctx, uint32_t ms)
{
    hal_host_advance((hal_host_ctx_t *)vctx, ms);
}

void hal_host_init(hal_host_ctx_t *ctx, float base_bpm)
{
    if (ctx == 0) {
        return;
    }

    memset(ctx, 0, sizeof(*ctx));
    virtual_max30102_init(&ctx->max30102, base_bpm);

    ctx->hal.i2c_read = host_i2c_read;
    ctx->hal.i2c_write = host_i2c_write;
    ctx->hal.gpio_write = host_gpio_write;
    ctx->hal.tick_ms = host_tick_ms;
    ctx->hal.delay_ms = host_delay_ms;
    ctx->hal.ctx = ctx;
}

void hal_host_advance(hal_host_ctx_t *ctx, uint32_t delta_ms)
{
    if (ctx == 0) {
        return;
    }
    ctx->now_ms += delta_ms;
    virtual_max30102_advance(&ctx->max30102, ctx->now_ms);
}

const hal_t *hal_host_get(const hal_host_ctx_t *ctx)
{
    return (ctx != 0) ? &ctx->hal : 0;
}
