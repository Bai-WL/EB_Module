#include <string.h>

#include "bsp_gd32f303xx_module.h"
#include "gd32f30x_compat.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_rcu.h"
/* EB16YT模块配置结构体 */
typedef struct {
    uint8_t stop_output_config[2]; /* 停止时输出设置 (2字节) */
    uint8_t stop_output_value[2];  /* 停止时输出设定值 (2字节) */
} eb16yt_config_t;

static eb16yt_config_t eb16yt_config = {
    .stop_output_config = {0, 0}, /* 默认: 按设定值 */
    .stop_output_value = {0, 0}   /* 默认: OFF */
};

static uint8_t eb16yt_output_cache[2] = {0, 0};
static uint8_t eb16yt_output_cache_valid[2] = {0, 0};

void eb16yt_unused_pins_init(void);

/* EB16YT模块 */
static module_interface_t eb16yt_interface = {

    .module_id_low = 0x20,  /* EB16YT module ID */
    .module_id_high = 0x10, /* EB16YT module ID */
    .version_low = 0x01,    /* 版本1.0 */
    .version_high = 0x00,   /* 版本1.0 */

    .init = eb16yt_module_init,
    .process_app_params = eb16yt_process_app_params,
    //.read_inputs_fliter
    //.fliter_handler
    //.read_inputs = eb16yt_read_inputs,
    .write_outputs = eb16yt_write_outputs,
    .handle_stop_state = eb16yt_handle_stop_state,
    .get_input_data_length = eb16yt_get_input_data_length,
    .get_output_data_length = eb16yt_get_output_data_length};

/* EB16YTP模块 */
static module_interface_t eb16ytp_interface = {

    .module_id_low = 0x20,  /* EB16YTP module ID */
    .module_id_high = 0x11, /* EB16YTP module ID */
    .version_low = 0x01,    /* 版本1.0 */
    .version_high = 0x00,   /* 版本1.0 */

    .init = eb16yt_module_init,
    .process_app_params = eb16yt_process_app_params,
    //.read_inputs_fliter
    //.fliter_handler
    //.read_inputs = eb16yt_read_inputs,
    .write_outputs = eb16yt_write_outputs,
    .handle_stop_state = eb16yt_handle_stop_state,
    .get_input_data_length = eb16yt_get_input_data_length,
    .get_output_data_length = eb16yt_get_output_data_length};

/* EB16YT模块初始化 */
void eb16yt_module_init(void) {
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);

    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ,
              GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
                  GPIO_PIN_6 | GPIO_PIN_7);

    gpio_init(GPIOB, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ,
              GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 |
                  GPIO_PIN_14 | GPIO_PIN_15);

    gpio_port_write(GPIOA, 0x00);
    gpio_port_write(GPIOB, 0x00);
    eb16yt_output_cache[0] = 0;
    eb16yt_output_cache[1] = 0;
    eb16yt_output_cache_valid[0] = 1;
    eb16yt_output_cache_valid[1] = 1;

    eb16yt_unused_pins_init();
}

/* EB16YT应用参数 */
void eb16yt_process_app_params(uint8_t* params) {
    if (params == NULL) return;

    /* byte0: 停止时输出设置0~7 */
    /* byte1: 停止时输出设置10~17 */
    /* byte2: 停止时输出设定值0~7 */
    /* byte3: 停止时输出设定值10~17 */

    if (params[0] <= 0xFF) {
        eb16yt_config.stop_output_config[0] = params[0];
    }

    if (params[1] <= 0xFF) {
        eb16yt_config.stop_output_config[1] = params[1];
    }

    if (params[2] <= 0xFF) {
        eb16yt_config.stop_output_value[0] = params[2];
    }

    if (params[3] <= 0xFF) {
        eb16yt_config.stop_output_value[1] = params[3];
    }
}

// uint16_t *eb16yt_read_inputs(void)
// {
//     return NULL;
// }

/* 写入EB16YT输出数据 */
void eb16yt_write_outputs(uint8_t* outputs) {
    if (outputs == NULL) return;

    if (!eb16yt_output_cache_valid[0] || outputs[0] != eb16yt_output_cache[0]) {
        gpio_port_write(GPIOA, outputs[0] | (gpio_output_port_get(GPIOA) & 0xFF00));
        eb16yt_output_cache[0] = outputs[0];
        eb16yt_output_cache_valid[0] = 1;
    }

    if (!eb16yt_output_cache_valid[1] || outputs[1] != eb16yt_output_cache[1]) {
        gpio_port_write(GPIOB, outputs[1] << 8 | (gpio_output_port_get(GPIOB) & 0x00FF));
        eb16yt_output_cache[1] = outputs[1];
        eb16yt_output_cache_valid[1] = 1;
    }
}

uint8_t eb16yt_get_input_data_length(void) {
    return 0;
}

uint8_t eb16yt_get_output_data_length(void) {
    return 2;
}

const module_interface_t* eb16yt_get_interface(void) {
    return &eb16yt_interface;
}

const module_interface_t* eb16ytp_get_interface(void) {
    return &eb16ytp_interface;
}

void eb16yt_handle_stop_state(void) {
    uint8_t current_output_low = eb16yt_output_cache_valid[0]
                                     ? eb16yt_output_cache[0]
                                     : (uint8_t)(gpio_output_port_get(GPIOA) & 0x00FF);
    uint8_t stop_output_low =
        (current_output_low & eb16yt_config.stop_output_config[0]) |
        (eb16yt_config.stop_output_value[0] & (uint8_t)~eb16yt_config.stop_output_config[0]);

    if (!eb16yt_output_cache_valid[0] || stop_output_low != eb16yt_output_cache[0]) {
        gpio_port_write(GPIOA, stop_output_low | (gpio_output_port_get(GPIOA) & 0xFF00));
        eb16yt_output_cache[0] = stop_output_low;
        eb16yt_output_cache_valid[0] = 1;
    }

    uint8_t current_output_high = eb16yt_output_cache_valid[1]
                                      ? eb16yt_output_cache[1]
                                      : (uint8_t)(gpio_output_port_get(GPIOB) >> 8);
    uint8_t stop_output_high =
        (current_output_high & eb16yt_config.stop_output_config[1]) |
        (eb16yt_config.stop_output_value[1] & (uint8_t)~eb16yt_config.stop_output_config[1]);

    if (!eb16yt_output_cache_valid[1] || stop_output_high != eb16yt_output_cache[1]) {
        gpio_port_write(GPIOB, stop_output_high << 8 | (gpio_output_port_get(GPIOB) & 0x00FF));
        eb16yt_output_cache[1] = stop_output_high;
        eb16yt_output_cache_valid[1] = 1;
    }
}
void eb16yt_unused_pins_init(void) {
    rcu_periph_clock_enable(RCU_GPIOC);
    /* GPIOA未使用的引脚: PA15 */
    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_15);
    gpio_bit_reset(GPIOA, GPIO_PIN_15);

    /* GPIOC未使用的引脚 PC14 PC15*/
    gpio_init(GPIOC, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_14 | GPIO_PIN_15);
    gpio_bit_reset(GPIOC, GPIO_PIN_14 | GPIO_PIN_15);
}
