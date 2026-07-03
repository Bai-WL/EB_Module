#include <string.h>

#include "bsp_gd32f303xx_module.h"
#include "gd32f30x_compat.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_rcu.h"
typedef struct {
    uint8_t stop_output_config; /* 停止时输出设置 */
    uint8_t stop_output_value;  /* 停止时输出设定值 */
} eb8yt_config_t;

static eb8yt_config_t eb8yt_config = {
    .stop_output_config = 0, /* 默认: 按设定值 */
    .stop_output_value = 0   /* 默认: OFF */
};

static uint8_t eb8yt_output_cache = 0;
static uint8_t eb8yt_output_cache_valid = 0;

void eb8yt_unused_pins_init(void);

static module_interface_t eb8yt_interface = {
    /* 模块基本信息 */
    .module_id_low = 0x10,  /* EB8YT module ID 低位 */
    .module_id_high = 0x10, /* EB8YT module ID 高位 */
    .version_low = 0x01,    /* 版本1.0 */
    .version_high = 0x00,   /* 版本1.0 */

    /* 模块操作函数 */
    .init = eb8yt_module_init,
    .process_app_params = eb8yt_process_app_params,
    // .read_inputs_fliter = eb8yt_input_filter_date,
    // .fliter_handler = eb8yt_input_filter_update,
    .read_inputs = eb8yt_read_inputs,
    .write_outputs = eb8yt_write_outputs,
    .handle_stop_state = eb8yt_handle_stop_state,
    // .get_input_data_length = eb8yt_get_input_data_length,
    .get_input_data_length = NULL,
    .get_output_data_length = eb8yt_get_output_data_length};

static module_interface_t eb8yr_interface = {
    /* 模块基本信息 */
    .module_id_low = 0x10,  /* EB8YR module ID 低位 */
    .module_id_high = 0x12, /* EB8YR module ID 高位 */
    .version_low = 0x01,    /* 版本1.0 */
    .version_high = 0x00,   /* 版本1.0 */

    /* 模块操作函数 */
    .init = eb8yt_module_init,
    .process_app_params = eb8yt_process_app_params,
    // .read_inputs_fliter = eb8yt_input_filter_date,
    // .fliter_handler = eb8yt_input_filter_update,
    .read_inputs = eb8yt_read_inputs,
    .write_outputs = eb8yt_write_outputs,
    .handle_stop_state = eb8yt_handle_stop_state,
    // .get_input_data_length = eb8yt_get_input_data_length,
    .get_input_data_length = NULL,
    .get_output_data_length = eb8yt_get_output_data_length};
void eb8yt_module_init(void) {
    rcu_periph_clock_enable(RCU_GPIOA);

    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ,
              GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
                  GPIO_PIN_6 | GPIO_PIN_7);

    gpio_port_write(GPIOA, 0x00);
    eb8yt_output_cache = 0;
    eb8yt_output_cache_valid = 1;

    eb8yt_unused_pins_init();
}

void eb8yt_process_app_params(uint8_t* params) {
    if (params == NULL) return;
    if (params[0] <= 0xFF) {
        eb8yt_config.stop_output_config = params[0];
    }

    if (params[1] <= 0xFF) {
        eb8yt_config.stop_output_value = params[1];
    }
}

// void eb8yt_input_filter_date(void)
// {
//     return NULL;
// }

// void eb8yt_input_filter_update(void)
// {
//     return NULL;
// }

uint16_t* eb8yt_read_inputs(void) {
    return NULL;
}

void eb8yt_write_outputs(uint8_t* outputs) {
    if (outputs == NULL) return;

    if (!eb8yt_output_cache_valid || outputs[0] != eb8yt_output_cache) {
        gpio_port_write(GPIOA, outputs[0] | (gpio_output_port_get(GPIOA) & 0XFF00));
        eb8yt_output_cache = outputs[0];
        eb8yt_output_cache_valid = 1;
    }
}

uint8_t eb8yt_get_input_data_length(void) {
    return 0;
}

uint8_t eb8yt_get_output_data_length(void) {
    return 1;
}

const module_interface_t* eb8yt_get_interface(void) {
    return &eb8yt_interface;
}
const module_interface_t* eb8yr_get_interface(void) {
    return &eb8yr_interface;
}
void eb8yt_handle_stop_state(void) {
    uint8_t current_output = eb8yt_output_cache_valid
                                 ? eb8yt_output_cache
                                 : (uint8_t)(gpio_output_port_get(GPIOA) & 0x00FF);
    uint8_t stop_output = (current_output & eb8yt_config.stop_output_config) |
                          (eb8yt_config.stop_output_value & (uint8_t)~eb8yt_config.stop_output_config);

    if (!eb8yt_output_cache_valid || stop_output != eb8yt_output_cache) {
        gpio_port_write(GPIOA, stop_output | (gpio_output_port_get(GPIOA) & 0XFF00));
        eb8yt_output_cache = stop_output;
        eb8yt_output_cache_valid = 1;
    }
}

void eb8yt_unused_pins_init(void) {
    rcu_periph_clock_enable(RCU_GPIOC);
    rcu_periph_clock_enable(RCU_GPIOB);

    /* GPIOA未使用的引脚: PA15 */
    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_15);
    gpio_bit_reset(GPIOA, GPIO_PIN_15);

    /* GPIOC未使用的引脚 PC14 PC15*/
    gpio_init(GPIOC, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_14 | GPIO_PIN_15);
    gpio_bit_reset(GPIOC, GPIO_PIN_14 | GPIO_PIN_15);

    gpio_init(GPIOB, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ,
              GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 |
                  GPIO_PIN_14 | GPIO_PIN_15);
    gpio_bit_reset(
        GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIOC,
        GPIO_PIN_14 | GPIO_PIN_15);
}
