#include "bsp_gd32f303xx_ccbus.h"

#include <string.h>

#include "bsp_gd32f303xx_inputX.h"
#include "bsp_gd32f303xx_led.h"
#include "bsp_gd32f303xx_module.h"
#include "bsp_gd32f303xx_systick.h"
#include "gd32f30x_compat.h"
#include "gd32f50x_can.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_misc.h"
#include "gd32f50x_rcu.h"
/* Global variables definition */
slave_config_t slave_config = {
    .node_id = 15,           /* 默认站号 15 */
    .module_id_low = 0x00,   /* 模块ID低位*/
    .module_id_high = 0x00,  /* 模块ID高位*/
    .version_low = 0x00,     /* 版本号低位*/
    .version_high = 0x00,    /* 版本号高位*/
    .send_period = 5,        /* 默认发送时间 5ms */
    .power_ctrl = POWER_OFF, /* 默认后级电源关闭 */
    .param_received = 0      /* 接收完毕*/
};

slave_status_t slave_status = {
    .current_state = SLAVE_STATE_INIT, /*初始状态*/
    .error_code = ERROR_NONE,          /*错误码*/
    .last_comm_time = 0,               /*最后通讯时间*/
    .output_flag = 0,                  /*是否输出标志*/
    .comm_timeout = 0,                 /*通讯超时*/
    .output_timeout = 0                /*输出超时*/
};

#define MAX_QUEUE_SIZE 8
#define APP_PARAM_PAYLOAD_PER_FRAME 6

static can_message_t rx_msg[MAX_QUEUE_SIZE] = {0}; /*存储信息环形队列*/
static uint8_t que_head = 0;
static uint8_t que_tail = 0;
static uint32_t ccbus_handled_tick = 0;
static uint32_t ccbus_output_check_tick = 0;

uint8_t io_input_data[8] = {0};
uint8_t io_output_data[8] = {0};

volatile uint8_t can_rx_flag = 0; /*接收标志*/  // TODO: 接收是否全部放入中断中，或者轮询的方式
volatile uint8_t slave_tx_flag = 0;             /*从站发送I/O数据标志*/

static uint8_t ccbus_get_app_param_length(void) {
    switch (module_get_current_type()) {
    case MODULE_TYPE_EB16X:
        return 1;
    case MODULE_TYPE_EB16YT:
    case MODULE_TYPE_EB16YTP:
        return 4;
    case MODULE_TYPE_EB8X8YT:
    case MODULE_TYPE_EB8X8YTP:
        return 3;
    case MODULE_TYPE_EB8YT:
    case MODULE_TYPE_EB8YR:
        return 2;
    case MODULE_TYPE_EB4A4D:
        return 44;
    default:
        return 0;
    }
}

static void ccbus_can_init(void);
static void ccbus_gpio_init(void);
static uint8_t ccbus_is_broadcast(uint32_t cob_id);
static uint8_t ccbus_is_for_me(uint32_t cob_id);
static void ccbus_process_1ms_jobs(void);
static void ccbus_check_recieve_output_data(uint32_t tick);

void ccbus_init(void) {
    ccbus_gpio_init();

    ccbus_can_init();

    ccbus_slave_init();
}

/*初始化函数(仅复位时调用)*/
void ccbus_slave_init(void) {
    const module_interface_t* module = module_get_interface();
    uint32_t tick = bsp_get_tick();

    slave_config.node_id = 15;
    slave_config.power_ctrl = POWER_OFF;
    slave_config.param_received = 0;
    ccbus_handled_tick = tick;
    ccbus_output_check_tick = tick;

    /* 从模块接口获取模块信息 */
    if (module != NULL) {
        slave_config.module_id_low = module->module_id_low;
        slave_config.module_id_high = module->module_id_high;
        slave_config.version_low = module->version_low;
        slave_config.version_high = module->version_high;
    }

    slave_status.current_state = SLAVE_STATE_INIT;
    slave_status.error_code = ERROR_NONE;
    // slave_status.last_comm_time = bsp_get_systick();
    slave_status.output_flag = 0;
    slave_status.comm_timeout = 0;
    slave_status.output_timeout = 0;

    memset(io_input_data, 0, sizeof(io_input_data));
    memset(io_output_data, 0, sizeof(io_output_data));
    if (module_get_current_type() == MODULE_TYPE_EB4A4D) {
        eb4a4d_handle_safe_state();
    }

    TIMEOUTTIM_DISABLE();
}
/*从站进入INIT状态调用(非复位时调用)*/
void ccbus_slave_state_to_init(void) {
    uint32_t tick = bsp_get_tick();

    slave_status.current_state = SLAVE_STATE_INIT;
    ccbus_handled_tick = tick;
    ccbus_output_check_tick = tick;

    slave_status.output_flag = 0;
    slave_status.comm_timeout = 0;
    slave_status.output_timeout = 0;

    memset(io_output_data, 0, sizeof(io_output_data));
    if (module_get_current_type() == MODULE_TYPE_EB4A4D) {
        eb4a4d_handle_safe_state();
    }

    TIMEOUTTIM_DISABLE();
}

static void ccbus_gpio_init(void) {
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOC);
    rcu_periph_clock_enable(RCU_AF);  // TODO如果注释掉会怎样

    /* CAN: PA11->CAN_RX, PA12->CAN_TX */
    gpio_init(GPIOA, GPIO_MODE_IPU, GPIO_OSPEED_MAX, GPIO_PIN_11);
    gpio_init(GPIOA, GPIO_MODE_AF_PP, GPIO_OSPEED_MAX, GPIO_PIN_12);
    gpio_af_set(GPIOA, GPIO_AF_1, GPIO_PIN_11);
    gpio_af_set(GPIOA, GPIO_AF_1, GPIO_PIN_12);
}

static void ccbus_can_init(void) {
    can_parameter_struct can_init_struct;
    can_filter_parameter_struct can_filter_init_struct;

    /* 使能CAN时钟 */
    rcu_periph_clock_enable(RCU_CAN0);

    can_struct_para_init(CAN_INIT_STRUCT, &can_init_struct);

    can_init_struct.working_mode = CAN_NORMAL_MODE;
    can_init_struct.auto_retrans = ENABLE;
    can_init_struct.auto_bus_off_recovery = ENABLE;
    can_init_struct.rec_fifo_overwrite = DISABLE;
    can_init_struct.trans_fifo_order = DISABLE;
    can_init_struct.time_triggered = DISABLE;
    can_init_struct.auto_wake_up = DISABLE;

    /* 采样点: (1+BS1)/(1+BS1+BS2) = (1+13)/(1+2+13) = 14/16 = 87.5% */
    can_init_struct.prescaler = 3;
    can_init_struct.time_segment_1 = CAN_BT_BS1_13TQ;
    can_init_struct.time_segment_2 = CAN_BT_BS2_2TQ;
    can_init_struct.resync_jump_width = CAN_BT_SJW_1TQ;

    can_init(CAN0, &can_init_struct);

    /* 配置CAN过滤器 - 接收所有消息 */  // TODO:是否需要使用过滤器?
    can_filter_init_struct.filter_list_high = 0x0000;
    can_filter_init_struct.filter_list_low = 0x0000;
    can_filter_init_struct.filter_mask_high = 0x0000;
    can_filter_init_struct.filter_mask_low = 0x0000;
    can_filter_init_struct.filter_fifo_number = CAN_FIFO0;
    can_filter_init_struct.filter_number = 0;
    can_filter_init_struct.filter_mode = CAN_FILTERMODE_MASK;
    can_filter_init_struct.filter_bits = CAN_FILTERBITS_32BIT;
    can_filter_init_struct.filter_enable = ENABLE;

    can_filter_init(&can_filter_init_struct);

    can_interrupt_enable(CAN0, CAN_INT_RFNE0);

    nvic_irq_enable(CAN0_RX0_IRQn, 0, 0);
}

/* 状态机 */
void ccbus_state_machine_handler(void) {
    // static uint32_t last_tick = 0;
    const module_interface_t* module = module_get_interface();

    ccbus_process_1ms_jobs();

    module_fliter_input_handler(); /*滤波处理*/

    refresh_input_data(); /*刷新输入数据*/

    ccbus_check_timeout(); /* 超时检测*/

    /*发送根据设定周期发送输入数据*/
    if (slave_tx_flag) {
        ccbus_send_input_data();
        slave_tx_flag = 0;
    }
    /*处理接收信息*/
    if (que_head != que_tail) {
        ccbus_process_can_message(&rx_msg[que_head]);
        que_head = (que_head + 1) % MAX_QUEUE_SIZE;
    }

    /*Power控制*/
    ccbus_power_ctrl();
    ccbus_runLed_ctrl();

    switch (slave_status.current_state) {
    case SLAVE_STATE_INIT:
        break;
    case SLAVE_STATE_CONFIG:
        break;
    case SLAVE_STATE_STOP:
        //        if (module != NULL && module->handle_stop_state != NULL) {
        //            module->handle_stop_state();
        //        }
        //        break;
    case SLAVE_STATE_RUN:
        if (module != NULL && module->write_outputs != NULL) {
            module->write_outputs(io_output_data);
        }
        break;
    }
}

void ccbus_change_state(slave_state_t new_state) {
    slave_status.current_state = new_state;
}

void ccbus_can_receive_handler(void) {
    can_receive_message_struct rx_message;

    if (can_receive_message_length_get(CAN0, CAN_FIFO0) > 0) {
        can_message_receive(CAN0, CAN_FIFO0, &rx_message);
        if (slave_config.node_id ==
                (((rx_message.rx_ff == CAN_FF_STANDARD) ? rx_message.rx_sfid : rx_message.rx_efid) &
                 0x0F) ||
            (((rx_message.rx_ff == CAN_FF_STANDARD) ? rx_message.rx_sfid : rx_message.rx_efid) &
             0x0F) == 0) {
            /* 转换消息格式 */
            if ((que_tail + 1) % MAX_QUEUE_SIZE != que_head) {
                rx_msg[que_tail].cob_id =
                    (rx_message.rx_ff == CAN_FF_STANDARD) ? rx_message.rx_sfid : rx_message.rx_efid;
                rx_msg[que_tail].dlc = rx_message.rx_dlen;
                memcpy(rx_msg[que_tail].data, rx_message.rx_data, rx_message.rx_dlen);
                que_tail = (que_tail + 1) % MAX_QUEUE_SIZE;
            } else {
                __NOP();
            }
            /*不在这处理消息*/
            // ccbus_process_can_message(&msg);
        }
        // can_fifo_release(CAN0, CAN_FIFO0);
    }
}

void ccbus_process_can_message(can_message_t* msg) {
    //    uint8_t node_id = ccbus_get_node_id_from_cob(msg->cob_id);
    can_command_t cmd = (can_command_t)((msg->cob_id) >> 4 & 0x0F);

    /* 检查节点或广播 */
    if (!ccbus_is_for_me(msg->cob_id) && !ccbus_is_broadcast(msg->cob_id)) {
        return;
    }

    /*重置广播通讯超时计时器 30ms则超时*/
    if (ccbus_is_broadcast(msg->cob_id)) {
        if (slave_status.current_state == SLAVE_STATE_STOP ||
            slave_status.current_state == SLAVE_STATE_RUN)
            TIMEOUTTIM_RESET();
    }

    switch (cmd) {
    /*x0x设置通讯从站参数*/
    case CMD_SET_COMM_PARAM:
        ccbus_handle_comm_param(msg);
        break;
    /*x1x读取从站信息*/
    case CMD_GET_SLAVE_INFO:
        //        if (ccbus_is_broadcast(msg->cob_id))
        //        { /* 不接收广播*/
        //            return;
        //        }
        ccbus_handle_slave_info(msg);
        break;
    /*x2x设置从站信息*/
    case CMD_SET_SLAVE_STATE:
        ccbus_handle_slave_state(msg);
        break;
    /*x3x配置从站应用参数*/
    case CMD_SET_APP_PARAM:
        if (ccbus_is_broadcast(msg->cob_id)) { /* 不接收广播*/
            return;
        }
        ccbus_handle_app_param(msg);
        break;
    /*x4x给定从站I/O输出数据*/
    case CMD_SET_OUTPUT_DATA:
        /*有输出模块才输出*/
        if (ccbus_is_broadcast(msg->cob_id)) { /* 不接收广播*/
            return;
        }
        ccbus_handle_output_data(msg);
        break;
    default:
        break;
    }
}

void ccbus_handle_comm_param(can_message_t* msg) {
    uint8_t func_code = msg->data[0];
    uint8_t param = msg->data[1];
    uint8_t status = 0x00; /* 成功 */

    switch (func_code) {
    case COMM_RESET:
        ccbus_reset_slave();
        return;

    case COMM_SET_NODE_ID:
        if (ccbus_is_broadcast(msg->cob_id)) { /* 不接收广播*/
            break;
        }
        if (param >= CCBUS_NODE_ID_MIN && param <= CCBUS_NODE_ID_MAX) {
            slave_config.node_id = param;
        } else {
            status = 0x01;
        }
        break;

    case COMM_SET_POWER:
        if (ccbus_is_broadcast(msg->cob_id)) { /* 不接收广播*/
            break;
        }
        if (param == POWER_OFF || param == POWER_ON) {
            slave_config.power_ctrl = param;
        } else {
            status = 0x01;
        }
        break;

    case COMM_SET_SEND_PERIOD:
        if (ccbus_is_broadcast(msg->cob_id)) { /* 不接收广播*/
            break;
        }
        if (param >= 1 && param <= 10) {
            slave_config.send_period = param;
        } else {
            status = 0x01;
        }
        break;

    default:
        status = 0x01;
        break;
    }
    ccbus_reply_comm_param(func_code, status);
}

void ccbus_handle_slave_info(can_message_t* msg) {
    if (msg->data[0] == 0x00) {
        ccbus_reply_slave_info();
    }
}

void ccbus_handle_slave_state(can_message_t* msg) {
    uint8_t state_cmd = msg->data[0];

    switch (slave_status.current_state) {
    case SLAVE_STATE_INIT:
        if (state_cmd == 0x01) {
            ccbus_change_state(SLAVE_STATE_CONFIG);
            TIMEOUTTIM_DISABLE();
        }
        break;

    case SLAVE_STATE_CONFIG:
        if (state_cmd == 0x00) {
            ccbus_change_state(SLAVE_STATE_INIT);
            ccbus_slave_init();
        } else if (state_cmd == 0x02) {
            ccbus_change_state(SLAVE_STATE_STOP);
            TIMEOUTTIM_ENABLE();
        } else if (state_cmd == 0x03) {
            ccbus_change_state(SLAVE_STATE_RUN);
            TIMEOUTTIM_ENABLE();
        }
        break;

    case SLAVE_STATE_STOP:
        if (state_cmd == 0x00) {
            ccbus_change_state(SLAVE_STATE_INIT);
            ccbus_slave_init();
        } else if (state_cmd == 0x01) {
            ccbus_change_state(SLAVE_STATE_CONFIG);
            TIMEOUTTIM_DISABLE();
        } else if (state_cmd == 0x02) {
        } else if (state_cmd == 0x03) {
            ccbus_change_state(SLAVE_STATE_RUN);
            TIMEOUTTIM_ENABLE();
        }
        break;

    case SLAVE_STATE_RUN:
        if (state_cmd == 0x00) {
            ccbus_change_state(SLAVE_STATE_INIT);
            ccbus_slave_init();
        } else if (state_cmd == 0x01) {
            ccbus_change_state(SLAVE_STATE_CONFIG);
            TIMEOUTTIM_DISABLE();
        } else if (state_cmd == 0x02) {
            ccbus_change_state(SLAVE_STATE_STOP);
            TIMEOUTTIM_ENABLE();
        } else if (state_cmd == 0x03) {
        }
        break;
    }
    ccbus_reply_slave_state();
}

void ccbus_handle_app_param(can_message_t* msg) {
    const module_interface_t* module = module_get_interface();
    uint8_t fid = msg->data[0]; /* 帧序号*/
    uint8_t app_param_len = ccbus_get_app_param_length();

    if (app_param_len == 0 || app_param_len > sizeof(slave_config.app_params)) {
        ccbus_reply_app_param(fid);
        return;
    }

    if (fid == 0) {
        memset(slave_config.app_params, 0, sizeof(slave_config.app_params));
    }

    if (fid * APP_PARAM_PAYLOAD_PER_FRAME < app_param_len) {
        uint8_t start_idx = fid * APP_PARAM_PAYLOAD_PER_FRAME;
        uint8_t remaining_len = app_param_len - start_idx;
        uint8_t copy_len = (msg->dlc > 1) ? (msg->dlc - 1) : 0;

        if (copy_len > APP_PARAM_PAYLOAD_PER_FRAME) copy_len = APP_PARAM_PAYLOAD_PER_FRAME;
        if (copy_len > remaining_len) copy_len = remaining_len;

        memcpy(&slave_config.app_params[start_idx], &msg->data[1], copy_len);

        /* 按当前模块实际应用参数长度判断接收完成，兼容最后一帧被0x00补齐到8字节。 */
        if (start_idx + copy_len >= app_param_len) {
            slave_config.param_received = 1;

            /* 使用模块接口处理应用参数 */
            if (module != NULL && module->process_app_params != NULL) {
                module->process_app_params(slave_config.app_params);
            }

            slave_config.param_received = 0;
        }
    }

    ccbus_reply_app_param(fid);
}

void ccbus_handle_output_data(can_message_t* msg) {
    memcpy(io_output_data, msg->data, msg->dlc);
    slave_status.output_flag = 1;
}

void ccbus_reply_comm_param(uint8_t cmd, uint8_t status) {
    uint8_t data[8] = {cmd, status, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    uint32_t cob_id = ccbus_build_cob_id(slave_config.node_id, CMD_REPLY_COMM_PARAM);
    ccbus_send_can_message(cob_id, data, 8);
}

void ccbus_reply_slave_info(void) {
    uint8_t data[8] = {0x00, /* 功能码 */
                       slave_config.module_id_low,
                       slave_config.module_id_high,
                       slave_config.version_low,
                       slave_config.version_high,
                       0xFF,
                       0xFF,
                       0xFF};

    uint32_t cob_id = ccbus_build_cob_id(slave_config.node_id, CMD_REPLY_SLAVE_INFO);
    ccbus_send_can_message(cob_id, data, 8);
}

void ccbus_reply_slave_state(void) {
    uint8_t data[8] = {(uint8_t)slave_status.current_state,
                       (uint8_t)slave_status.error_code,
                       0xFF,
                       0xFF,
                       0xFF,
                       0xFF,
                       0xFF,
                       0xFF};  // TODO错误码需要修改

    uint32_t cob_id = ccbus_build_cob_id(slave_config.node_id, CMD_REPLY_SLAVE_STATE);
    ccbus_send_can_message(cob_id, data, 8);
}

void ccbus_reply_app_param(uint8_t fid) {
    uint8_t data[8] = {fid, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    uint32_t cob_id = ccbus_build_cob_id(slave_config.node_id, CMD_REPLY_APP_PARAM);
    ccbus_send_can_message(cob_id, data, 8);
}

void ccbus_send_input_data(void) {
    static uint8_t input_data[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    const module_interface_t* module = module_get_interface();

    /* 只在Stop或Run状态下发送输入数据 */
    if (slave_status.current_state == SLAVE_STATE_STOP ||
        slave_status.current_state == SLAVE_STATE_RUN) {
        uint32_t cob_id = ccbus_build_cob_id(slave_config.node_id, CMD_SEND_INPUT_DATA);

        /* 使用模块接口获取输入数据长度 */
        uint8_t input_data_len = 0; /* 默认值 */
        if (module != NULL && module->get_input_data_length != NULL) {
            input_data_len = module->get_input_data_length();
            if (input_data_len) {
                if (input_data_len > 8) input_data_len = 8;
                for (int i = 0; i < input_data_len; i++) {
                    input_data[i] = io_input_data[i];
                }
                ccbus_send_can_message(cob_id, input_data, 8);
            }
        }
    }
}

void ccbus_send_can_message(uint32_t cob_id, uint8_t* data, uint8_t dlc) {
    can_trasnmit_message_struct tx_message;

    /* 配置发送消息 */
    tx_message.tx_sfid = cob_id;
    tx_message.tx_efid = cob_id;
    tx_message.tx_ff = CAN_FF_STANDARD; /* 标准 */
    tx_message.tx_ft = CAN_FT_DATA;     /* 数据 */
    tx_message.tx_dlen = dlc;
    tx_message.fd_flag = CAN_FDF_CLASSIC;

    if (dlc > 8) dlc = 8;
    memcpy(tx_message.tx_data, data, dlc);

    /* 发送消息 */
    can_message_transmit(CAN0, &tx_message);
}

uint8_t ccbus_get_node_id_from_cob(uint32_t cob_id) {
    /* COB-ID格式: Bit10~8固定为0, Bit7~4为指令, Bit3~0为站号 */
    return (uint8_t)(cob_id & CCBUS_NODE_ID_MASK);
}

uint32_t ccbus_build_cob_id(uint8_t node_id, can_command_t cmd) {
    /* COB-ID格式: Bit10~8固定为0, Bit7~4为指令, Bit3~0为站号 */
    return (node_id & CCBUS_NODE_ID_MASK) | ((cmd & 0x0F) << 4);
}

static uint8_t ccbus_is_broadcast(uint32_t cob_id) {
    return (ccbus_get_node_id_from_cob(cob_id) == CCBUS_BROADCAST_NODE_ID);
}

static uint8_t ccbus_is_for_me(uint32_t cob_id) {
    uint8_t node_id = ccbus_get_node_id_from_cob(cob_id);
    return (node_id == slave_config.node_id);
}

void ccbus_reset_slave(void) {
    ccbus_slave_init();
}

void ccbus_check_timeout(void) {
    if (slave_status.comm_timeout) {
        slave_status.comm_timeout = 0;
        /* 通信超时，退回INIT状态 */
        ccbus_change_state(SLAVE_STATE_INIT);
        ccbus_slave_state_to_init();
        slave_status.error_code = ERROR_COMM_FAIL;
    }
}

void ccbus_power_ctrl(void) {
    if (slave_config.power_ctrl == POWER_ON) {
        gpio_bit_set(GPIOC, GPIO_PIN_13);
    } else {
        gpio_bit_reset(GPIOC, GPIO_PIN_13);
    }
}

void ccbus_runLed_ctrl(void) {
    if (slave_status.current_state < 3) {
        stop_running_led();
    } else {
        show_running_led();
    }
}

void refresh_input_data(void) {
    const module_interface_t* module = module_get_interface();

    /* 使用模块接口读取输入数据 */
    if (module != NULL && module->read_inputs != NULL) {
        uint16_t* input_words = module->read_inputs();
        if (module != NULL && module->get_input_data_length != NULL) {
            uint8_t input_data_len = module->get_input_data_length();

            if (input_data_len > 0) {
                if (input_data_len > 8) input_data_len = 8;
                if (module_get_current_type() == MODULE_TYPE_EB4A4D) {
                    uint8_t word_count = input_data_len / 2;
                    if (word_count > 4) word_count = 4;
                    for (uint8_t i = 0; i < word_count; i++) {
                        io_input_data[i * 2] = (uint8_t)(input_words[i] & 0xFF);
                        io_input_data[i * 2 + 1] = (uint8_t)(input_words[i] >> 8);
                    }
                } else {
                    uint8_t* inputs = (uint8_t*)input_words;
                    for (uint8_t i = 0; i < input_data_len; i++) {
                        io_input_data[i] = *inputs;
                        inputs++;
                    }
                }
            }
        }
    }
}

static void ccbus_process_1ms_jobs(void) {
    uint32_t current_tick = bsp_get_tick();

    if (ccbus_handled_tick == current_tick) {
        return;
    }

    ccbus_handled_tick = current_tick;

    ccbus_check_recieve_output_data(current_tick);
    module_read_inputs(); /* 每轮主循环最多处理一次输入采样 */

    if (slave_config.send_period > 0U && (current_tick % slave_config.send_period) == 0U) {
        slave_tx_flag = 1;
    }
}

/* 进入SIOP或者RUN时开始每30ms检测一次是否接收到"给定从站I/O输出数据" */
static void ccbus_check_recieve_output_data(uint32_t tick) {
    if (module_get_current_type() == MODULE_TYPE_EB16X) {
        return;
    }

    if (slave_status.current_state == SLAVE_STATE_STOP ||
        slave_status.current_state == SLAVE_STATE_RUN) {
        if (tick - ccbus_output_check_tick > 30U) /* 超时为30ms */
        {
            ccbus_output_check_tick = tick;
            if (!slave_status.output_flag) {
                slave_status.comm_timeout = 1;
            } else {
                slave_status.output_flag = 0;
            }
        }
    } else {
        ccbus_output_check_tick = tick;
    }
}
