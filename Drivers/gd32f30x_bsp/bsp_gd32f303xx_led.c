#include "bsp_gd32f303xx_led.h"
#include "gd32f30x_gpio.h"
#include "gd32f30x_rcu.h"
#include "bsp_gd32f303xx_output.h"
#include "bsp_gd32f303xx_inputX.h"
#include "bsp_gd32f303xx_module.h"
#include "bsp_gd32f303xx_ccbus.h"

#define LED_GROUP_PB_MASK (GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | \
                           GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)
#define LED_PA8_MASK GPIO_PIN_8
#define LED_PA9_MASK GPIO_PIN_9

static uint8_t led_data_low = 0;  // X0-X7 状态
static uint8_t led_data_high = 0; // X8-X15 状态
static uint8_t refresh_state = 0; // 0: 显示第一组，1: 显示第二组
void bsp_led_data_low_show(void);
void bsp_led_data_high_show(void);

void bsp_led_init(void)
{
    led_data_low = 0;
    led_data_high = 0;
    refresh_state = 0;

    rcu_periph_clock_enable(RCU_AF);
    gpio_pin_remap_config(GPIO_SWJ_SWDPENABLE_REMAP, ENABLE); // JTAG-DP 关闭，SW-DP 开启，PB3和PB4作为普通IO

    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_GPIOC);

    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_10MHZ, OUTPUT_GROUP_A);
    gpio_init(GPIOB, GPIO_MODE_OUT_PP, GPIO_OSPEED_10MHZ, OUTPUT_GROUP_B);

    gpio_init(GPIOC, GPIO_MODE_OUT_PP, GPIO_OSPEED_10MHZ, GPIO_PIN_13);

    bsp_output_reset(OUTPUT_ALL);
}

void bsp_led_refresh(void)
{
    /* 获取当前模块类型 */
    static uint32_t last_time = 0;
    if (bsp_get_tick() - last_time < 5)
    {
        return;
    }
    else
    {
        last_time = bsp_get_tick();
    }
    module_type_t type = module_get_current_type();

    /* 根据模块类型获取LED显示数据 */
    uint16_t display_data = 0;

    switch (type)
    {
    case MODULE_TYPE_EB16X:
        display_data = (gpio_input_port_get(GPIOA) & 0x00FF) | (gpio_input_port_get(GPIOB) & 0xFF00);
        break;
    case MODULE_TYPE_EB16YT:
    case MODULE_TYPE_EB16YTP:
        display_data = (gpio_output_port_get(GPIOA) & 0x00FF) | (gpio_output_port_get(GPIOB) & 0xFF00);
        break;
    case MODULE_TYPE_EB8X8YT:
    case MODULE_TYPE_EB8X8YTP:
        display_data = (gpio_input_port_get(GPIOA) & 0x00FF) | (gpio_output_port_get(GPIOB) & 0xFF00);
        break;
    case MODULE_TYPE_EB8YT:
    case MODULE_TYPE_EB8YR:
        display_data = (gpio_output_port_get(GPIOA) & 0x00FF);
        break;
    case MODULE_TYPE_EB4T:
        display_data = 0;
        break;
    case MODULE_TYPE_EB4A4D:
        display_data = (uint16_t)eb4a4d_get_enable_state();
        break;

    default:
        display_data = 0;
        break;
    }
    led_data_low = display_data & 0x00FF;
    led_data_high = (display_data >> 8) & 0x00FF;

    // test
    //    led_data_low =0xFF;
    //    led_data_high =0xFF;
    // test_end
    if (type == MODULE_TYPE_EB4A4D)
    {
        bsp_output_reset(LED_PA8_MASK);
    }
    else
    {
        bsp_output_reset(LED_PA8_MASK | LED_PA9_MASK);
        bsp_output_reset(LED_GROUP_PB_MASK);
    }

    if (refresh_state == 0)
    {
        if (led_data_low)
        {
            bsp_led_data_low_show();
        }
        refresh_state = 1;
    }
    else
    {
        if (type == MODULE_TYPE_EB4A4D)
        {
            refresh_state = 0;
            return;
        }

        if (led_data_high)
        {
            //            bsp_output_reset(LED_PA8_MASK | LED_PA9_MASK);
            bsp_led_data_high_show();
        }
        refresh_state = 0;
    }
}

void bsp_led_data_low_show(void)
{
    uint16_t pins_to_set = 0;
    if (led_data_low & 0x01)
        pins_to_set |= GPIO_PIN_0;
    if (led_data_low & 0x02)
        pins_to_set |= GPIO_PIN_1;
    if (led_data_low & 0x04)
        pins_to_set |= GPIO_PIN_2;
    if (led_data_low & 0x08)
        pins_to_set |= GPIO_PIN_3;
    if (led_data_low & 0x10)
        pins_to_set |= GPIO_PIN_4;
    if (led_data_low & 0x20)
        pins_to_set |= GPIO_PIN_5;
    if (led_data_low & 0x40)
        pins_to_set |= GPIO_PIN_6;
    if (led_data_low & 0x80)
        pins_to_set |= GPIO_PIN_7;

    bsp_output_set(LED_PA8_MASK);
    bsp_output_set(pins_to_set);
}
void bsp_led_data_high_show(void)
{
    uint16_t pins_to_set = 0;
    if (led_data_high & 0x01)
        pins_to_set |= GPIO_PIN_0;
    if (led_data_high & 0x02)
        pins_to_set |= GPIO_PIN_1;
    if (led_data_high & 0x04)
        pins_to_set |= GPIO_PIN_2;
    if (led_data_high & 0x08)
        pins_to_set |= GPIO_PIN_3;
    if (led_data_high & 0x10)
        pins_to_set |= GPIO_PIN_4;
    if (led_data_high & 0x20)
        pins_to_set |= GPIO_PIN_5;
    if (led_data_high & 0x40)
        pins_to_set |= GPIO_PIN_6;
    if (led_data_high & 0x80)
        pins_to_set |= GPIO_PIN_7;

    bsp_output_set(LED_PA9_MASK);
    bsp_output_set(pins_to_set);
}

void bsp_output_set(uint16_t pins)
{
    if (pins & GPIO_PIN_8)
        gpio_bit_set(GPIOA, GPIO_PIN_8);
    if (pins & GPIO_PIN_9)
        gpio_bit_set(GPIOA, GPIO_PIN_9);
    if (pins & GPIO_PIN_10)
        gpio_bit_set(GPIOA, GPIO_PIN_10);

    if (pins & GPIO_PIN_0)
        gpio_bit_set(GPIOB, GPIO_PIN_0);
    if (pins & GPIO_PIN_1)
        gpio_bit_set(GPIOB, GPIO_PIN_1);
    if (pins & GPIO_PIN_2)
        gpio_bit_set(GPIOB, GPIO_PIN_2);
    if (pins & GPIO_PIN_3)
        gpio_bit_set(GPIOB, GPIO_PIN_3);
    if (pins & GPIO_PIN_4)
        gpio_bit_set(GPIOB, GPIO_PIN_4);
    if (pins & GPIO_PIN_5)
        gpio_bit_set(GPIOB, GPIO_PIN_5);
    if (pins & GPIO_PIN_6)
        gpio_bit_set(GPIOB, GPIO_PIN_6);
    if (pins & GPIO_PIN_7)
        gpio_bit_set(GPIOB, GPIO_PIN_7);
}

void bsp_output_reset(uint16_t pins)
{
    if (pins & GPIO_PIN_8)
        gpio_bit_reset(GPIOA, GPIO_PIN_8);
    if (pins & GPIO_PIN_9)
        gpio_bit_reset(GPIOA, GPIO_PIN_9);
    if (pins & GPIO_PIN_10)
        gpio_bit_reset(GPIOA, GPIO_PIN_10);

    if (pins & GPIO_PIN_0)
        gpio_bit_reset(GPIOB, GPIO_PIN_0);
    if (pins & GPIO_PIN_1)
        gpio_bit_reset(GPIOB, GPIO_PIN_1);
    if (pins & GPIO_PIN_2)
        gpio_bit_reset(GPIOB, GPIO_PIN_2);
    if (pins & GPIO_PIN_3)
        gpio_bit_reset(GPIOB, GPIO_PIN_3);
    if (pins & GPIO_PIN_4)
        gpio_bit_reset(GPIOB, GPIO_PIN_4);
    if (pins & GPIO_PIN_5)
        gpio_bit_reset(GPIOB, GPIO_PIN_5);
    if (pins & GPIO_PIN_6)
        gpio_bit_reset(GPIOB, GPIO_PIN_6);
    if (pins & GPIO_PIN_7)
        gpio_bit_reset(GPIOB, GPIO_PIN_7);
}

uint16_t bsp_output_read(void)
{
    uint16_t value = 0;

    if (gpio_output_bit_get(GPIOA, GPIO_PIN_8))
        value |= GPIO_PIN_8;
    if (gpio_output_bit_get(GPIOA, GPIO_PIN_9))
        value |= GPIO_PIN_9;
    if (gpio_output_bit_get(GPIOA, GPIO_PIN_10))
        value |= GPIO_PIN_10;

    if (gpio_output_bit_get(GPIOB, GPIO_PIN_0))
        value |= GPIO_PIN_0;
    if (gpio_output_bit_get(GPIOB, GPIO_PIN_1))
        value |= GPIO_PIN_1;
    if (gpio_output_bit_get(GPIOB, GPIO_PIN_2))
        value |= GPIO_PIN_2;
    if (gpio_output_bit_get(GPIOB, GPIO_PIN_3))
        value |= GPIO_PIN_3;
    if (gpio_output_bit_get(GPIOB, GPIO_PIN_4))
        value |= GPIO_PIN_4;
    if (gpio_output_bit_get(GPIOB, GPIO_PIN_5))
        value |= GPIO_PIN_5;
    if (gpio_output_bit_get(GPIOB, GPIO_PIN_6))
        value |= GPIO_PIN_6;
    if (gpio_output_bit_get(GPIOB, GPIO_PIN_7))
        value |= GPIO_PIN_7;

    return value;
}

void show_running_led(void)
{
    bsp_output_set(GPIO_PIN_10);
}
void stop_running_led(void)
{
    bsp_output_reset(GPIO_PIN_10);
}
