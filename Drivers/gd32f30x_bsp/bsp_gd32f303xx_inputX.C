#include "bsp_gd32f303xx_inputX.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_rcu.h"
#include "bsp_gd32f303xx_timer.h"
#include "bsp_gd32f303xx_module.h"

#define X_INPUT_MAX_CHANNELS 16

static uint16_t filtered_inputs = 0; // 输入滤波后的最终结果，每一位对应一个X输入点
static uint8_t stable_counts[X_INPUT_MAX_CHANNELS]; // 每个输入点连续不同于当前输出状态的采样次数，1次约等于1ms

static uint8_t fliterTime = 10; // 滤波时间默认10ms，单位ms

static void input_filter_sample(uint16_t raw, uint8_t channels){
    uint16_t valid_mask = 0xFFFF;

    if (channels < X_INPUT_MAX_CHANNELS)
    {
        valid_mask = (uint16_t)((1U << channels) - 1U);
    }

    raw &= valid_mask;
    filtered_inputs &= valid_mask;

    if (fliterTime == 0)
    {
        filtered_inputs = raw;
        for (uint8_t i = 0; i < channels; i++)
        {
            stable_counts[i] = 0;
        }
        return;
    }

    for (uint8_t i = 0; i < channels; i++)
    {
        uint16_t mask = (uint16_t)(1U << i);
        uint8_t raw_bit = (raw & mask) ? 1 : 0;
        uint8_t filtered_bit = (filtered_inputs & mask) ? 1 : 0;

        if (raw_bit == filtered_bit)
        {
            stable_counts[i] = 0;
        }
        else
        {
            if (stable_counts[i] < fliterTime)
            {
                stable_counts[i]++;
            }

            if (stable_counts[i] >= fliterTime)
            {
                if (raw_bit)
                {
                    filtered_inputs |= mask;
                }
                else
                {
                    filtered_inputs &= (uint16_t)(~mask);
                }
                stable_counts[i] = 0;
            }
        }
    }
}

void bsp_x_input_init(void)
{
    bsp_x_input_filter_init();
}

void bsp_16x_input_filter_date(void)
{
    uint16_t raw = 0;
    uint16_t port_value_low = gpio_input_port_get(GPIOA);
    uint16_t port_value_hight = gpio_input_port_get(GPIOB);
    raw = (uint16_t)(port_value_low & 0x00FF) + (uint16_t)(port_value_hight & 0xFF00);

    input_filter_sample(raw, 16);
}
void bsp_8x_input_filter_date(void)
{
    uint16_t raw = 0;
    uint16_t port_value_low;
    port_value_low = gpio_input_port_get(GPIOA);
    //uint16_t port_value_hight = gpio_input_port_get(GPIOB);
    raw = (uint16_t)(port_value_low & 0x00FF);

    input_filter_sample(raw, 8);
}

void bsp_16x_input_filter_update(void)
{ 
    /* X输入在1ms采样阶段完成连续稳定滤波，此接口保留给模块框架调用。 */
}
void bsp_8x_input_filter_update(void)
{
    /* X输入在1ms采样阶段完成连续稳定滤波，此接口保留给模块框架调用。 */
}

uint16_t bsp_read_Input(void)
{
    return filtered_inputs;
}

void bsp_x_input_filter_init(void)
{
    for (int i = 0; i < X_INPUT_MAX_CHANNELS; i++)
    {
        stable_counts[i] = 0;
    }

    filtered_inputs = 0;
}

void bsp_fliterTimeUpdate(uint8_t filter_time_ms)
{
    fliterTime = filter_time_ms;
}
