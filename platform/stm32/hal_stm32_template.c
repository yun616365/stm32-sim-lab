/*
 * STM32 HAL backend template.
 *
 * This file is NOT part of the host build. Copy it into your STM32 project
 * (or compile it with -DSTM32_PLATFORM) and adapt the handles and pins.
 *
 * The portable core only needs the five functions in hal_t.
 */
#if defined(STM32_PLATFORM)

#include "hal/hal.h"
#include "stm32u5xx_hal.h"

extern I2C_HandleTypeDef hi2c1; /* adjust to your CubeMX handle */

#define LED_PIN 0u

static int stm32_i2c_read(void *ctx, uint8_t dev_addr, uint8_t reg,
                          uint8_t *data, uint16_t len)
{
    (void)ctx;
    HAL_StatusTypeDef status = HAL_I2C_Mem_Read(
        &hi2c1,
        (uint16_t)(dev_addr << 1),
        reg,
        I2C_MEMADD_SIZE_8BIT,
        data,
        len,
        100);
    return (status == HAL_OK) ? 0 : -1;
}

static int stm32_i2c_write(void *ctx, uint8_t dev_addr, uint8_t reg,
                           const uint8_t *data, uint16_t len)
{
    (void)ctx;
    HAL_StatusTypeDef status = HAL_I2C_Mem_Write(
        &hi2c1,
        (uint16_t)(dev_addr << 1),
        reg,
        I2C_MEMADD_SIZE_8BIT,
        (uint8_t *)data,
        len,
        100);
    return (status == HAL_OK) ? 0 : -1;
}

static void stm32_gpio_write(void *ctx, uint8_t pin, bool level)
{
    (void)ctx;
    if (pin == LED_PIN) {
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13,
                          level ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
}

static uint32_t stm32_tick_ms(void *ctx)
{
    (void)ctx;
    return HAL_GetTick();
}

static void stm32_delay_ms(void *ctx, uint32_t ms)
{
    (void)ctx;
    HAL_Delay(ms);
}

void hal_stm32_init(hal_t *hal)
{
    if (hal == 0) {
        return;
    }
    hal->i2c_read = stm32_i2c_read;
    hal->i2c_write = stm32_i2c_write;
    hal->gpio_write = stm32_gpio_write;
    hal->tick_ms = stm32_tick_ms;
    hal->delay_ms = stm32_delay_ms;
    hal->ctx = 0;
}

#endif /* STM32_PLATFORM */
