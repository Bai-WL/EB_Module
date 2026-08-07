#include <string.h>

#include "bsp_gd32f303xx_inputX.h"
#include "bsp_gd32f303xx_module.h"
#include "gd32f30x_compat.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_rcu.h"
/* EB8X8YT模块配置结构体 */
typedef struct {
    uint8_t input_filter_time;  /* 输入滤波时间 (0-50ms) */
    uint8_t stop_output_config; /* 停止时输出设置 */
    uint8_t stop_output_value;  /* 停止时输出设定值 */
} eb8x8yt_config_t;

static eb8x8yt_config_t eb8x8yt_config = {
    .input_filter_time = 10, /* 默认: 10ms */
    .stop_output_config = 0, /* 默认: 按设定值 */
    .stop_output_value = 0   /* 默认: OFF */
};

static uint8_t eb8x8yt_output_cache = 0;
static uint8_t eb8x8yt_output_cache_valid = 0;

void eb8x8yt_unused_pins_init(void);

/* 输入状态 */
static uint16_t input_state = 0;

static module_interface_t eb8x8yt_interface = {
    .module_id_low = 0x11,  /* EB8X8YT module ID 低位 */
    .module_id_high = 0x10, /* EB8X8YT module ID 高位 */
    .version_low = 0x01,    /* 版本1.0 */
    .version_high = 0x00,   /* 版本1.0 */

    .init = eb8x8yt_module_init,
    .process_app_params = eb8x8yt_process_app_params,
    .read_inputs_fliter = bsp_8x_input_filter_date,
    .fliter_handler = bsp_8x_input_filter_update,
    .read_inputs = eb8x8yt_read_inputs,
    .write_outputs = eb8x8yt_write_outputs,
    .handle_stop_state = eb8x8yt_handle_stop_state,
    .get_input_data_length = eb8x8yt_get_input_data_length,
    .get_output_data_length = eb8x8yt_get_output_data_length};

static module_interface_t eb8x8ytp_interface = {
    .module_id_low = 0x11,  /* EB8X8YTP module ID 低位 */
    .module_id_high = 0x11, /* EB8X8YTP module ID 高位 */
    .version_low = 0x01,    /* 版本1.0 */
    .version_high = 0x00,   /* 版本1.0 */

    .init = eb8x8yt_module_init,
    .process_app_params = eb8x8yt_process_app_params,
    .read_inputs_fliter = bsp_8x_input_filter_date,
    .fliter_handler = bsp_8x_input_filter_update,
    .read_inputs = eb8x8yt_read_inputs,
    .write_outputs = eb8x8yt_write_outputs,
    .handle_stop_state = eb8x8yt_handle_stop_state,
    .get_input_data_length = eb8x8yt_get_input_data_length,
    .get_output_data_length = eb8x8yt_get_output_data_length};

void eb8x8yt_module_init(void) {
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);

    gpio_init(GPIOA, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_2MHZ,
              GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
                  GPIO_PIN_6 | GPIO_PIN_7);

    gpio_init(GPIOB, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ,
              GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 |
                  GPIO_PIN_14 | GPIO_PIN_15);

    // gpio_port_write(GPIOB, 0x00);
    eb8x8yt_output_cache_valid = 0;

    eb8x8yt_unused_pins_init();
}

void eb8x8yt_process_app_params(uint8_t* params) {
    if (params == NULL) return;
    /* byte0: 输入滤波时间 (0-50ms) */
    /* byte1: 停止时输出设置 */
    /* byte2: 停止时输出设定值 */

    if (params[0] <= 50) {
        eb8x8yt_config.input_filter_time = params[0];
        bsp_fliterTimeUpdate(eb8x8yt_config.input_filter_time);
    }

    if (params[1] <= 0xFF) {
        eb8x8yt_config.stop_output_config = params[1];
    }

    if (params[2] <= 0xFF) {
        eb8x8yt_config.stop_output_value = params[2];
    }
}

uint16_t* eb8x8yt_read_inputs(void) {
    uint16_t port_value = bsp_read_Input();
    input_state = (uint8_t)(port_value & 0x00FF);

    return &input_state;
}

void eb8x8yt_write_outputs(uint8_t* outputs) {
    if (outputs == NULL) return;

    if (!eb8x8yt_output_cache_valid || outputs[0] != eb8x8yt_output_cache) {
        gpio_port_write(GPIOB, outputs[0] << 8 | (gpio_output_port_get(GPIOB) & 0X00FF));
        eb8x8yt_output_cache = outputs[0];
        eb8x8yt_output_cache_valid = 1;
    }
}

uint8_t eb8x8yt_get_input_data_length(void) {
    return 1;
}

uint8_t eb8x8yt_get_output_data_length(void) {
    return 1;
}

const module_interface_t* eb8x8yt_get_interface(void) {
    return &eb8x8yt_interface;
}

const module_interface_t* eb8x8ytp_get_interface(void) {
    return &eb8x8ytp_interface;
}

void eb8x8yt_handle_stop_state(void) {
    uint8_t current_output = eb8x8yt_output_cache_valid
                                 ? eb8x8yt_output_cache
                                 : (uint8_t)(gpio_output_port_get(GPIOB) >> 8);
    uint8_t stop_output = (current_output & eb8x8yt_config.stop_output_config) |
                          (eb8x8yt_config.stop_output_value &
                           (uint8_t)~eb8x8yt_config.stop_output_config);

    if (!eb8x8yt_output_cache_valid || stop_output != eb8x8yt_output_cache) {
        gpio_port_write(GPIOB, stop_output << 8 | (gpio_output_port_get(GPIOB) & 0X00FF));
        eb8x8yt_output_cache = stop_output;
        eb8x8yt_output_cache_valid = 1;
    }
}

void eb8x8yt_unused_pins_init(void) {
    /* GPIOA未使用的引脚: PA15 */
    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_15);
    gpio_bit_reset(GPIOA, GPIO_PIN_15);

    /* GPIOC未使用的引脚 PC14 PC15*/
    gpio_init(GPIOC, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_14 | GPIO_PIN_15);
    gpio_bit_reset(GPIOC, GPIO_PIN_14 | GPIO_PIN_15);
}
