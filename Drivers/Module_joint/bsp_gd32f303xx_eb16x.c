#include "bsp_gd32f303xx_module.h"
#include "bsp_gd32f303xx_inputX.h"
#include "bsp_gd32f303xx_output.h"
#include "bsp_gd32f303xx_timer.h"
#include "gd32f30x_gpio.h"
#include "gd32f30x_rcu.h"

/* EB16X模块 */

typedef struct
{
    uint8_t input_filter_time; /* 输入滤波时间 (0-50ms) */
} eb16x_config_t;

void eb16x_unused_pins_init(void);

static module_interface_t eb16x_interface = {
    .module_id_low = 0x02,  /* EB16X module ID */
    .module_id_high = 0x10, /* EB16X module ID 高位 */
    .version_low = 0x01,    /* 版本1.0 */
    .version_high = 0x00,   /* 版本1.0 */

    .init = eb16x_module_init,
    .process_app_params = eb16x_process_app_params,
    .read_inputs_fliter = bsp_16x_input_filter_date,
    .fliter_handler = bsp_16x_input_filter_update,
    .read_inputs = eb16x_read_inputs,
    //.write_outputs = eb16x_write_outputs,
    //.fliter_handler = eb16x_handle_stop_state,
    .get_input_data_length = eb16x_get_input_data_length,
    .get_output_data_length = eb16x_get_output_data_length};

static uint16_t input_state = 0;

static eb16x_config_t eb16x_config = {
    .input_filter_time = 10, /* 默认: 10ms */
};

void eb16x_module_init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);

    gpio_init(GPIOA, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_2MHZ,
              GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7);

    gpio_init(GPIOB, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_2MHZ,
              GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);

    eb16x_unused_pins_init();
}

void eb16x_process_app_params(uint8_t *params)
{
    if (params == NULL)
        return;
    if (params[0] <= 50)
    {
        eb16x_config.input_filter_time = params[0];
        bsp_fliterTimeUpdate(eb16x_config.input_filter_time);
    }
}

uint16_t *eb16x_read_inputs(void)
{
    input_state = bsp_read_Input();
    return &input_state;
}

// void eb16x_write_outputs(uint8_t *outputs)
// {
//     (void)outputs;
// }

uint8_t eb16x_get_input_data_length(void)
{
    return 2;
}

uint8_t eb16x_get_output_data_length(void)
{
    return 0;
}

const module_interface_t *eb16x_get_interface(void)
{
    return &eb16x_interface;
}
void eb16x_unused_pins_init(void)
{
    rcu_periph_clock_enable(RCU_GPIOC);

    /* GPIOA未使用的引脚: PA15 */
    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_15);
    gpio_bit_reset(GPIOA, GPIO_PIN_15);

    /* GPIOC未使用的引脚 PC14 PC15*/
    gpio_init(GPIOC, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_14 | GPIO_PIN_15);
    gpio_bit_reset(GPIOC, GPIO_PIN_14 | GPIO_PIN_15);
}
