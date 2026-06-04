#ifndef __BSP_GD32F303XX_MODULE_H__
#define __BSP_GD32F303XX_MODULE_H__

#include <stdint.h>

#include "bsp_gd32f303xx_ccbus.h"
#include "bsp_gd32f303xx_timer.h"

/* 模块类型定义 */
typedef enum {
    MODULE_TYPE_EB16X = 0x1002,    /* EB16X 模块 */
    MODULE_TYPE_EB16YT = 0x1020,   /* EB16YT 模块 */
    MODULE_TYPE_EB16YTP = 0x1120,  /* EB16YTP 模块 */
    MODULE_TYPE_EB8X8YT = 0X1011,  /* EB8X8YT 模块 */
    MODULE_TYPE_EB8X8YTP = 0X1111, /* EB8X8YTP 模块 */
    MODULE_TYPE_EB8YT = 0x1010,    /* EB8YT 模块 */
    MODULE_TYPE_EB8YR = 0x1210,    /* EB8YR 模块 */

    MODULE_TYPE_EB4A4D = 0x2044, /* EB4A4D 模块 */
    MODULE_TYPE_EB4T = 0x3044,   /* EB4T 模块 */
} module_type_t;

/* 模块操作接口结构体 */
typedef struct {
    /* 模块基本信息 */
    uint8_t module_id_low;  /* Module-ID 低字节 */
    uint8_t module_id_high; /* Module-ID 高字节 */
    uint8_t version_low;    /* 版本号低字节 */
    uint8_t version_high;   /* 版本号高字节 */

    void (*init)(void);                          /* 模块初始化 */
    void (*process_app_params)(uint8_t *params); /* 处理应用参数 */
    void (*read_inputs_fliter)(void);            /* 根据不同模块不同采集数据函数 */
    void (*fliter_handler)(void);                /* 输入滤波处理函数*/
    uint16_t *(*read_inputs)(void);              /* 转换输入数据 */
    void (*write_outputs)(uint8_t *outputs);     /* 写入输出数据 */
    void (*handle_stop_state)(void);             /* 处理停止状态 */
    uint8_t (*get_input_data_length)(void);      /* 获取输入数据长度 */
    uint8_t (*get_output_data_length)(void);     /* 获取输出数据长度 */
} module_interface_t;

/* 模块管理函数 */
void module_init(module_type_t type);
const module_interface_t *module_get_interface(void);
module_type_t module_get_current_type(void);

/* EB16X模块函数声明 */
void eb16x_module_init(void);
void eb16x_process_app_params(uint8_t *params);
// read_inputs_fliter--在bsp_gd32f303xx_inputX
// fliter_handler--在bsp_gd32f303xx_inputX
uint16_t *eb16x_read_inputs(void);
// void eb16x_write_outputs(uint8_t *outputs);
// void eb16x_handle_stop_state(void);
uint8_t eb16x_get_input_data_length(void);
uint8_t eb16x_get_output_data_length(void);
const module_interface_t *eb16x_get_interface(void);

/* EB16YT模块函数声明 */
void eb16yt_module_init(void);
void eb16yt_process_app_params(uint8_t *params);
// 无
// uint16_t *eb16yt_read_inputs(void);
// 无
void eb16yt_write_outputs(uint8_t *outputs);
void eb16yt_handle_stop_state(void);
uint8_t eb16yt_get_input_data_length(void);
uint8_t eb16yt_get_output_data_length(void);
const module_interface_t *eb16yt_get_interface(void);
const module_interface_t *eb16ytp_get_interface(void);

/* EB8X8YT模块函数声明 */
void eb8x8yt_module_init(void);
void eb8x8yt_process_app_params(uint8_t *params);
// read_inputs_fliter--在bsp_gd32f303xx_inputX
// fliter_handler--在bsp_gd32f303xx_inputX
uint16_t *eb8x8yt_read_inputs(void);
void eb8x8yt_write_outputs(uint8_t *outputs);
void eb8x8yt_handle_stop_state(void);
uint8_t eb8x8yt_get_input_data_length(void);
uint8_t eb8x8yt_get_output_data_length(void);
const module_interface_t *eb8x8yt_get_interface(void);
const module_interface_t *eb8x8ytp_get_interface(void);

/* EB8YT模块函数声明 */
void eb8yt_module_init(void);
void eb8yt_process_app_params(uint8_t *params);
// void eb8yt_input_filter_date(void);
// void eb8yt_input_filter_update(void)
uint16_t *eb8yt_read_inputs(void);
void eb8yt_write_outputs(uint8_t *outputs);
void eb8yt_handle_stop_state(void);
uint8_t eb8yt_get_input_data_length(void);
uint8_t eb8yt_get_output_data_length(void);
const module_interface_t *eb8yt_get_interface(void);
const module_interface_t *eb8yr_get_interface(void);

/* EB4A4D模块函数声明 */
void eb4a4d_module_init(void);
void eb4a4d_process_app_params(uint8_t *params);
void bsp_ad_input_filter_date(void);
void bsp_ad_input_filter_update(void);
uint16_t *eb4a4d_read_inputs(void);
void eb4a4d_write_outputs(uint8_t *outputs);
void eb4a4d_handle_stop_state(void);
void eb4a4d_handle_safe_state(void);
uint8_t eb4a4d_get_input_data_length(void);
uint8_t eb4a4d_get_output_data_length(void);
const module_interface_t *eb4a4d_get_interface(void);

uint8_t eb4a4d_get_enable_state(void);

/* EB4A4D开路检查功能 */
void eb4a4d_check_open_circuit(void);
uint8_t eb4a4d_get_open_circuit_status(void);
uint16_t *eb4a4d_get_open_circuit_raw_values(void);
uint16_t *eb4a4d_get_open_circuit_filtered_values(void);
void eb4a4d_update_open_circuit_data(void);
void eb4a4d_update_open_circuit_updata(void);

/*模块输入滤波处理函数*/
void module_read_inputs(void);
void module_fliter_input_handler(void);

#endif /* __BSP_GD32F303XX_MODULE_H__ */
