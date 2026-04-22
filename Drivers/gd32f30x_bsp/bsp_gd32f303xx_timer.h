/**
 * @file bsp_gd32f303xx_timer.h
 * @author
 * @brief Hardware timer for X input detection
 * @version 0.1
 * @date 2025-01-20
 *
 * @copyright Copyright (c) 2025
 *
 */

#ifndef __BSP_GD32F303XX_TIMER_H__
#define __BSP_GD32F303XX_TIMER_H__

#include <stdint.h>

#define TIMEOUTTIM TIMER4
#define TIMEOUTTIM_DISABLE() timer_disable(TIMEOUTTIM)
#define TIMEOUTTIM_ENABLE() timer_enable(TIMEOUTTIM)
#define TIMEOUTTIM_LOAD_RST() timer_counter_value_config(TIMEOUTTIM, 0)
#define TIMEOUTTIM_RESET()     \
    {                          \
        TIMEOUTTIM_DISABLE();  \
        TIMEOUTTIM_LOAD_RST(); \
        TIMEOUTTIM_ENABLE();   \
    }
#define SENDTIM TIMER4
#define SENDTIM_DISABLE() timer_disable(SENDTIM)
#define SENDTIM_ENABLE() timer_enable(SENDTIM)
#define SENDTIM_LOAD_RST() timer_counter_value_config(SENDTIM, 0)
#define SENDTIM_RESET()     \
    {                       \
        SENDTIM_DISABLE();  \
        SENDTIM_LOAD_RST(); \
        SENDTIM_ENABLE();   \
    }

void bsp_TimerInit(void);
void bsp_TimerStart(void);
void bsp_TimerStop(void);

uint32_t bsp_get_tick(void);
#endif /* __BSP_GD32F303XX_TIMER_H__ */
