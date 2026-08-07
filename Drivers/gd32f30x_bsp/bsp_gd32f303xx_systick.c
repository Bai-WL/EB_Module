/**
 * @file bsp_gd32f303xx_systick.c
 * @author your name (you@domain.com)
 * @brief
 * @version 0.3
 * @date 2025-06-17
 *
 * @copyright Copyright (c) 2024-2025
 *
 */

#include "gd32f50x.h"
#include "bsp_gd32f303xx_inputX.h"
#include "bsp_gd32f303xx_init.h"
#include "bsp_gd32f303xx_systick.h"

volatile uint32_t _ulSysDelay = 0;

void bsp_SysTickInit(void)
{
    /* setup systick timer for 1000Hz interrupts */
    if (SysTick_Config(SystemCoreClock / 1000U))
    {
        /* capture error */
        while (1)
        {
        }
    }
    /* configure the systick handler priority */
    NVIC_SetPriority(SysTick_IRQn, 0x00U);
}

void bsp_SysTimDelayCallback(void)
{
    _ulSysDelay++;
}

uint32_t bsp_get_systick(void)
{
    return _ulSysDelay;
}

void bsp_delay(uint32_t ms)
{
    uint32_t start = bsp_get_systick();
    while ((bsp_get_systick() - start) < ms)
    ;
}
