#include "bsp_gd32f303xx_systick.h"
#include "bsp_gd32f303xx_ccbus.h"
#include "test_can_loopback.h"
#include <stdio.h>

/* 测试状态 */
typedef enum {
    TEST_STEP_RESET = 0,
    TEST_STEP_SET_NODE_ID,
    TEST_STEP_SET_CONFIG,
    TEST_STEP_SET_RUN,
    TEST_STEP_COMPLETE
} test_step_t;

static test_step_t current_step = TEST_STEP_RESET;
static uint32_t last_step_time = 0;
static uint32_t run_state_counter = 0;

static void send_reset_command(void)
{
    uint8_t data[2] = {COMM_RESET, 0x00};
    uint32_t cob_id = ccbus_build_cob_id(0, CMD_SET_COMM_PARAM); /* 站号0为广播 */
    ccbus_send_can_message(cob_id, data, 2);
}

static void send_set_node_id_command(void)
{
    uint8_t data[2] = {COMM_SET_NODE_ID, 0x01}; /* 设置站号为1 */
    uint32_t cob_id = ccbus_build_cob_id(0, CMD_SET_COMM_PARAM); /* 使用广播地址发送 */
    ccbus_send_can_message(cob_id, data, 2);
}

static void send_set_slave_state_command(uint8_t state)
{
    uint8_t data[1] = {state};
    uint32_t cob_id = ccbus_build_cob_id(0, CMD_SET_SLAVE_STATE); /* 广播 */
    ccbus_send_can_message(cob_id, data, 1);
}

void test_state_machine_handler(void)
{
    uint32_t current_time = bsp_get_systick();
    
    /* 每10ms执行一次测试步骤 */
    if (current_time - last_step_time < 10) {
        return;
    }
    
    last_step_time = current_time;
    
    switch (current_step) {
    case TEST_STEP_RESET:
        /* 第一步: 复位 */
        send_reset_command();
        current_step = TEST_STEP_SET_NODE_ID;
        break;
        
    case TEST_STEP_SET_NODE_ID:
        /* 第二步: 设置站号为1 */
        send_set_node_id_command();
        current_step = TEST_STEP_SET_CONFIG;
        break;
        
    case TEST_STEP_SET_CONFIG:
        /* 第三步: 设置从站状态为已配置 */
        send_set_slave_state_command(0x01); 
        current_step = TEST_STEP_SET_RUN;
        break;
        
    case TEST_STEP_SET_RUN:
        /* 第四步: 每20ms设置一次从站状态为运行 */
        if (run_state_counter % 2 == 0) {
            send_set_slave_state_command(0x03);
        }
        run_state_counter++;
        break;
    case  TEST_STEP_COMPLETE:
        break;

    }
}

void test_init(void)
{
    
    /* 设置CAN为回环模式 */
//  ccbus_set_can_mode(CAN_LOOPBACK_MODE);
//      for (volatile int i = 0; i < 1000; i++)
//  ;
    /* 初始化CCBUS */
//    ccbus_init();
    
    /* 重置测试状态 */
    current_step = TEST_STEP_RESET;
    last_step_time = bsp_get_systick();
    run_state_counter = 0;
    
}

void test_main_loop(void)
{
    ccbus_state_machine_handler();
    
    /* 处理测试状态机 */
    test_state_machine_handler();
}

