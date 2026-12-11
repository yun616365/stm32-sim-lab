#include "core/max30102.h"
#include "hal_host.h"
#include "test_framework.h"

void test_max30102(void)
{
    hal_host_ctx_t ctx;
    hal_host_init(&ctx, 72.0f);
    const hal_t *hal = hal_host_get(&ctx);

    max30102_t dev;
    TEST_ASSERT(max30102_init(&dev, hal, VIRTUAL_MAX30102_ADDRESS) == 0);

    /* 100 ms at 100 Hz produces exactly ten FIFO samples. */
    hal_host_advance(&ctx, 100);
    max30102_sample_t samples[16];
    size_t n = 0;
    TEST_ASSERT(max30102_read_fifo(&dev, samples, 16, &n) == 0);
    TEST_ASSERT(n == 10);
    TEST_ASSERT(samples[0].ir > 0);
    TEST_ASSERT(samples[0].red > 0);

    /* A long stall overflows the FIFO and the overflow flag is sticky. */
    hal_host_advance(&ctx, 1000);
    TEST_ASSERT(max30102_read_fifo(&dev, samples, 16, &n) == 0);
    TEST_ASSERT(n == 16);

    uint8_t ovf = 0;
    TEST_ASSERT(hal->i2c_read(hal->ctx, VIRTUAL_MAX30102_ADDRESS, 0x05,
                              &ovf, 1) == 0);
    TEST_ASSERT(ovf == 1);
}
