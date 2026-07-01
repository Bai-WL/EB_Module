/**
 * @file bsp_gd32f303xx_timer.c
 * @author
 * @brief Hardware timer for X input detection
 * @version 0.1
 * @date 2025-12-23
 *
 * @copyright Copyright (c) 2025
 *
 */

#include "bsp_gd32f303xx_timer.h"
#include "gd32f50x.h"
#include "gd32f50x_timer.h"
#include "gd32f50x_rcu.h"
#include "bsp_gd32f303xx_init.h"
#include "bsp_gd32f303xx_ccbus.h"

#define TIMER_PRESCALER 479U
volatile uint32_t _tick = 0;

void bsp_TimerStart(void);
void bsp_Timer2Init(void);
// void bsp_Timer3Init(void);
void bsp_Timer4Init(void);

void bsp_TimerInit(void)
{
    bsp_Timer2Init();
    // bsp_Timer3Init();
    bsp_Timer4Init();
}

void bsp_Timer2Init(void)
{
    rcu_periph_clock_enable(RCU_TIMER2);
    timer_deinit(TIMER2);

    timer_parameter_struct timer_initpara;
    timer_struct_para_init(&timer_initpara);
    timer_initpara.prescaler = TIMER_PRESCALER;
    timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
    timer_initpara.counterdirection = TIMER_COUNTER_UP;
    timer_initpara.period = (1 * 100U) - 1;
    timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
    timer_initpara.repetitioncounter = 0;
    timer_init(TIMER2, &timer_initpara);

    timer_update_source_config(TIMER2, TIMER_UPDATE_SRC_REGULAR); // 更新请求源
    timer_auto_reload_shadow_enable(TIMER2);                      // 影子寄存器，防止定时器中断时计数器值改变时产生错误

    timer_counter_value_config(TIMER2, 0); // 计数器值清零

    timer_interrupt_enable(TIMER2, TIMER_INT_UP); // 更新中断使能
    timer_interrupt_flag_clear(TIMER2, TIMER_INT_FLAG_UP);

    nvic_irq_enable(TIMER2_IRQn, 1, 0);
    timer_enable(TIMER2);
}

// void bsp_Timer3Init(void)
// {
//     rcu_periph_clock_enable(RCU_TIMER3);
//     timer_deinit(TIMER3);

//     timer_parameter_struct timer_initpara;
//     timer_struct_para_init(&timer_initpara);
//     timer_initpara.prescaler = TIMER_PRESCALER;
//     timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
//     timer_initpara.counterdirection = TIMER_COUNTER_UP;
//     timer_initpara.period = (30 * 100U) - 1;
//     timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
//     timer_initpara.repetitioncounter = 0;
//     timer_init(TIMER3, &timer_initpara);

//     timer_update_source_config(TIMER3, TIMER_UPDATE_SRC_REGULAR); // 更新请求源
//     timer_auto_reload_shadow_enable(TIMER3);                      // 影子寄存器，防止定时器中断时计数器值改变时产生错误

//     timer_counter_value_config(TIMER3, 0); // 计数器值清零

//     timer_interrupt_enable(TIMER3, TIMER_INT_UP); // 更新中断使能
//     timer_interrupt_flag_clear(TIMER3, TIMER_INT_FLAG_UP);

//     nvic_irq_enable(TIMER3_IRQn, 1, 1);
// }

void bsp_Timer4Init(void)
{
    rcu_periph_clock_enable(RCU_TIMER4);
    timer_deinit(TIMER4);

    timer_parameter_struct timer_initpara;
    timer_struct_para_init(&timer_initpara);
    timer_initpara.prescaler = TIMER_PRESCALER;
    timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
    timer_initpara.counterdirection = TIMER_COUNTER_UP;
    timer_initpara.period = (30 * 100U) - 1;
    timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
    timer_initpara.repetitioncounter = 0;
    timer_init(TIMER4, &timer_initpara);

    timer_update_source_config(TIMER4, TIMER_UPDATE_SRC_REGULAR); // 更新请求源
    timer_auto_reload_shadow_enable(TIMER4);                      // 影子寄存器，防止定时器中断时计数器值改变时产生错误

    timer_counter_value_config(TIMER4, 0); // 计数器值清零

    timer_interrupt_enable(TIMER4, TIMER_INT_UP); // 更新中断使能
    timer_interrupt_flag_clear(TIMER4, TIMER_INT_FLAG_UP);

    nvic_irq_enable(TIMER4_IRQn, 1, 0);
}

void bsp_TimerStart(void)
{
    timer_enable(TIMER2);
}

void bsp_TimerStop(void)
{
    timer_disable(TIMER2);
}

void TIMER2_IRQHandler(void)
{
    if (timer_interrupt_flag_get(TIMER2, TIMER_INT_FLAG_UP) != RESET)
    {
        timer_interrupt_flag_clear(TIMER2, TIMER_INT_FLAG_UP);
        _tick++;
    }
}
// void TIMER3_IRQHandler(void)
// {
//     if (timer_interrupt_flag_get(TIMER3, TIMER_INT_FLAG_UP) != RESET)
//     {
//         timer_interrupt_flag_clear(TIMER3, TIMER_INT_FLAG_UP);
//         slave_status.comm_timeout = 1;
//         /* 通信超时，退回Config状态 */
//         ccbus_change_state(SLAVE_STATE_CONFIG);
//         slave_status.error_code = ERROR_COMM_FAIL;
//     }
// }

void TIMER4_IRQHandler(void)
{
    if (timer_interrupt_flag_get(TIMER4, TIMER_INT_FLAG_UP) != RESET)
    {
        timer_interrupt_flag_clear(TIMER4, TIMER_INT_FLAG_UP);
        slave_status.comm_timeout = 1;
        /* 通信超时，退回Config状态 */
        // ccbus_change_state(SLAVE_STATE_CONFIG);
        // slave_status.error_code = ERROR_COMM_FAIL;
    }
}

uint32_t bsp_get_tick(void)
{
    return _tick;
}
