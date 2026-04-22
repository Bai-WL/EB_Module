#include "bsp_gd32f303xx_inputX.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_rcu.h"
#include "bsp_gd32f303xx_timer.h"
#include "bsp_gd32f303xx_module.h"

#define FILTER_LENGTH 128
#define FILTER_THRESHOLD 2
#define FILTER_CLOLECTION_MAX 64

static uint8_t input_history[FILTER_LENGTH]; /*每个X点占8个字节(8*8 = 64个历史数据) 8*16 = 128*/
static uint32_t last_fliter_time;
static uint16_t filtered_inputs = 0; //输入数据最终结果数据存储
static uint16_t number_collections = 0;
static uint8_t buffer_full = 0;

static uint8_t fliterTime = 10; // 滤波时间默认10ms，单位ms

static uint8_t count_bits(uint8_t *val, uint8_t fliter_counts)
{
    uint8_t cnt = 0;
    uint8_t byte_idx = 0;
    uint8_t bit_idx = 0;
    for(uint8_t num = 0; num < fliter_counts; num++)
    {
        byte_idx = num/8;
        bit_idx = num%8;
        cnt +=(val[byte_idx] >> bit_idx) & 1;
    }
    return cnt;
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

    /* 最长记录64次 */
    for (int i = 0; i < 16; i++)
    {
        uint8_t bit = (raw >> i) & 1;
        uint8_t index = i * 8 + number_collections / 8;
        input_history[index] = (input_history[index] << 1) | bit;
    }

    number_collections++;

    /*循环记录*/
    if(number_collections >= 64)
    {
        number_collections = 0;
        buffer_full = 0;
    }
}
void bsp_8x_input_filter_date(void)
{
    uint16_t raw = 0;
    uint16_t port_value_low;
    port_value_low = gpio_input_port_get(GPIOA);
    //uint16_t port_value_hight = gpio_input_port_get(GPIOB);
    raw = (uint16_t)(port_value_low & 0x00FF);

    /* 最长记录64次 */
    for (int i = 0; i < 8; i++)
    {
        uint8_t bit = (raw >> i) & 1;
        uint8_t index = i * 8 + number_collections / 8;
        input_history[index] = (input_history[index] << 1) | bit;
    }

    number_collections++;

    /*循环记录*/
    if(number_collections >= 64)
    {
        number_collections = 0;
        buffer_full = 0;
    }
}

void bsp_16x_input_filter_update(void)
{ 
    uint8_t fliter_count;
    if (bsp_get_tick() - last_fliter_time < fliterTime)
        return;
    last_fliter_time = bsp_get_tick();

    fliter_count = buffer_full ? 64 : number_collections;

    if(fliter_count == 0)
        return;

    for (int i = 0; i < 16; i++)
    {
        if (count_bits(&input_history[i * 8], fliter_count) == number_collections)
        {
            filtered_inputs |= (1 << i);
        }
        else if (count_bits(&input_history[i * 8], fliter_count) == 0)
        {
            filtered_inputs &= ~(1 << i);
        }
    }
}
void bsp_8x_input_filter_update(void)
{
    uint8_t fliter_count;
    if (bsp_get_tick() - last_fliter_time < fliterTime)
        return;
    last_fliter_time = bsp_get_tick();

    fliter_count = buffer_full ? 64 : number_collections;

    if(fliter_count == 0)
        return;

    for (int i = 0; i < 8; i++)
    {
        if (count_bits(&input_history[i * 8], fliter_count) == number_collections)
        {
            filtered_inputs |= (1 << i);
        }
        else if (count_bits(&input_history[i * 8], fliter_count) == 0)
        {
            filtered_inputs &= ~(1 << i);
        }
    }
    
    number_collections = 0;
}

uint16_t bsp_read_Input(void)
{
    return filtered_inputs;
}

void bsp_x_input_filter_init(void)
{
    for (int i = 0; i < FILTER_LENGTH; i++)
    {
        input_history[i] = 0;
    }

    filtered_inputs = 0;
    number_collections = 0;
    buffer_full = 0;
}

void bsp_fliterTimeUpdate(uint8_t filter_time_ms)
{
    fliterTime = filter_time_ms;
}
