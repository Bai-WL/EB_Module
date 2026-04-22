/**
 * @file test_can_loopback.h
 * @brief CAN回环模式测试头文件
 */

#ifndef __TEST_CAN_LOOPBACK_H__
#define __TEST_CAN_LOOPBACK_H__

#include "gd32f30x.h"

/* 测试函数声明 */
void test_init(void);
void test_main_loop(void);
void test_can_echo(void);
void test_state_machine_handler(void);

#endif /* __TEST_CAN_LOOPBACK_H__ */
