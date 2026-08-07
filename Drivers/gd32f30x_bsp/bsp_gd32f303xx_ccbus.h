#ifndef __BSP_GD32F303XX_CCBUS_H__
#define __BSP_GD32F303XX_CCBUS_H__

#include "gd32f50x.h"
#include "bsp_types.h"
#include "bsp_gd32f303xx_timer.h"

/* COB-ID低4位为站号，0保留为广播地址。 */
#define CCBUS_BROADCAST_NODE_ID 0U
#define CCBUS_NODE_ID_MASK 0x0FU
#define CCBUS_NODE_ID_MIN 1U
#define CCBUS_NODE_ID_MAX CCBUS_NODE_ID_MASK

/* PLC从站状态定义 */
typedef enum
{
    SLAVE_STATE_INIT = 0x00,   /* 初始化状态 */
    SLAVE_STATE_CONFIG = 0x01, /* 已配置状态 */
    SLAVE_STATE_STOP = 0x02,   /* 停止状态 */
    SLAVE_STATE_RUN = 0x03     /* 运行状态 */
} slave_state_t;

/* CAN指令功能码定义 */
typedef enum
{
    CMD_SET_COMM_PARAM = 0x00,  /* 设置通讯参数 */
    CMD_GET_SLAVE_INFO = 0x01,  /* 读取从站信息 */
    CMD_SET_SLAVE_STATE = 0x02, /* 设置从站状态 */
    CMD_SET_APP_PARAM = 0x03,   /* 配置从站应用参数 */
    CMD_SET_OUTPUT_DATA = 0x04, /* 给定从站I/O输出数据 */
    // CMD_GET_SLAVE_STATE = 0X05, /* 读取从站状态*/

    CMD_REPLY_COMM_PARAM = 0x08,  /* 回复设置通讯参数 */
    CMD_REPLY_SLAVE_INFO = 0x09,  /* 回复从站信息 */
    CMD_REPLY_SLAVE_STATE = 0x0A, /* 回复从站当前状态 */
    CMD_REPLY_APP_PARAM = 0x0B,   /* 回复应用参数配置 */
    CMD_SEND_INPUT_DATA = 0x0C    /* 从站发送I/O输入数据 */
} can_command_t;

/* 设置通讯参数功能码 */
typedef enum
{
    COMM_RESET = 0x00,          /* 复位 */
    COMM_SET_NODE_ID = 0x01,    /* 设置站号 */
    COMM_SET_POWER = 0x02,      /* 开启/关闭电源 */
    COMM_SET_SEND_PERIOD = 0x03 /* 设定数据发送周期 */
} comm_param_cmd_t;

/* 电源控制 */
typedef enum
{
    POWER_OFF = 0x00, /* 关闭电源 */
    POWER_ON = 0x01   /* 开启电源 */
} power_ctrl_t;

/* 错误状态码 */ // TODO需要详细的错误码
typedef enum
{
    ERROR_NONE = 0x00,         /* 无错误 */
    ERROR_COMM_FAIL = 0x01,    /* 通信失败 */
    ERROR_CONFIG_FAIL = 0x02,  /* 配置失败 */
    ERROR_HARDWARE = 0x03,     /* 硬件错误 */
    ERROR_PARAM_INVALID = 0x04 /* 参数无效 */
} error_code_t;

/* 从站配置结构体 */
typedef struct
{
    uint8_t node_id;        /* 站号 (CCBUS_NODE_ID_MIN~CCBUS_NODE_ID_MAX) */
    uint8_t module_id_low;  /* Module-ID 低字节 */
    uint8_t module_id_high; /* Module-ID 高字节 */
    uint8_t version_low;    /* 版本号低字节 */
    uint8_t version_high;   /* 版本号高字节 */
    uint8_t send_period;    /* 数据发送周期 (1-10, 单位ms) */
    uint8_t power_ctrl;     /* 电源控制 */
    uint8_t app_params[56]; /* 应用参数 (最多56字节) */
    uint8_t param_received; /* 参数接收标志 */
} slave_config_t;

/* 从站状态结构体 */
typedef struct
{
    slave_state_t current_state; /* 当前状态 */
    error_code_t error_code;     /* 错误码 */
    uint32_t last_comm_time;     /* 最后通信时间 */
    uint32_t output_flag;        /* 接收到I/O输出数据标志 */
    uint8_t comm_timeout;        /* 通信超时标志 */
    uint8_t output_timeout;      /* 输出数据超时标志--暂时未使用 */
} slave_status_t;

/* CAN消息结构体 */
typedef struct
{
    uint32_t cob_id; /* CAN标识符 */
    uint8_t data[8]; /* 数据域 */
    uint8_t dlc;     /* 数据长度 */
    uint8_t full;    /* 是否空闲*/
} can_message_t;

void ccbus_init(void);
void ccbus_slave_init(void);
void ccbus_slave_state_to_init(void);

void ccbus_state_machine_handler(void);
void ccbus_change_state(slave_state_t new_state);

void ccbus_can_receive_handler(void);
void ccbus_process_can_message(can_message_t *msg);
void ccbus_send_can_message(uint32_t cob_id, uint8_t *data, uint8_t dlc);

void ccbus_handle_comm_param(can_message_t *msg);
void ccbus_handle_slave_info(can_message_t *msg);
void ccbus_handle_slave_state(can_message_t *msg);
void ccbus_handle_app_param(can_message_t *msg);
void ccbus_handle_output_data(can_message_t *msg);

void ccbus_reply_comm_param(uint8_t cmd, uint8_t status);
void ccbus_reply_slave_info(void);
void ccbus_reply_slave_state(void);
void ccbus_reply_app_param(uint8_t fid);
void ccbus_send_input_data(void);

uint8_t ccbus_get_node_id_from_cob(uint32_t cob_id);
uint32_t ccbus_build_cob_id(uint8_t node_id, can_command_t cmd);
void ccbus_reset_slave(void);
void ccbus_check_timeout(void);

void ccbus_set_can_mode(uint32_t mode);
void ccbus_power_ctrl(void);
void ccbus_runLed_ctrl(void);

void refresh_input_data(void);

/* 外部变量声明 */
extern slave_config_t slave_config;
extern slave_status_t slave_status;
// extern can_message_t rx_msg[4];
extern uint8_t io_input_data[8];
extern uint8_t io_output_data[8];

#endif /* __BSP_GD32F303XX_CCBUS_H__ */
