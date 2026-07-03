#include <stdio.h>
#include <stdint.h>

#include "bsp_gd32f303xx_ccbus.h"
#include "bsp_gd32f303xx_init.h"
#include "bsp_gd32f303xx_led.h"
#include "bsp_gd32f303xx_module.h"
#include "gd32f30x_compat.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_rcu.h"
#include "test_can_loopback.h"
#include "bsp_gd32f303xx_systick.h"

#define MAIN_LOOP_TIME_TEST_ENABLE 1U

#if MAIN_LOOP_TIME_TEST_ENABLE
volatile uint32_t main_loop_last_cycles = 0;
volatile uint32_t main_loop_max_cycles = 0;
volatile uint32_t main_loop_min_cycles = 0xFFFFFFFFU;
volatile uint32_t main_loop_count = 0;
volatile uint32_t main_loop_core_clock_hz = 0;
volatile uint8_t main_loop_time_test_ready = 0;

static void main_loop_time_test_init(void) {
    main_loop_core_clock_hz = SystemCoreClock;
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    if ((DWT->CTRL & DWT_CTRL_NOCYCCNT_Msk) != 0U) {
        main_loop_time_test_ready = 0;
        return;
    }

    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    main_loop_time_test_ready = 1;
}

static uint32_t main_loop_time_test_now(void) {
    return DWT->CYCCNT;
}

static void main_loop_time_test_update(uint32_t start_cycles) {
    uint32_t elapsed_cycles;

    if (!main_loop_time_test_ready) {
        return;
    }

    elapsed_cycles = DWT->CYCCNT - start_cycles;
    main_loop_last_cycles = elapsed_cycles;
    if (elapsed_cycles > main_loop_max_cycles) {
        main_loop_max_cycles = elapsed_cycles;
    }
    if (elapsed_cycles < main_loop_min_cycles) {
        main_loop_min_cycles = elapsed_cycles;
    }
    main_loop_count++;
}
#endif

/* 模块选择配置 */
//  #define MODULE_TYPE MODULE_TYPE_EB16X /* EB16X模块 - 16输入 */
//  #define MODULE_TYPE MODULE_TYPE_EB16YT /* EB16YT模块 - 16输出 */ //
//  #define MODULE_TYPE MODULE_TYPE_EB16YTP /* EB16YTP模块 - 16输出 */ //
//  #define MODULE_TYPE MODULE_TYPE_EB8X8YT      /* EB8X8YT模块 - 8输入8输出 */
//  #define MODULE_TYPE MODULE_TYPE_EB8X8YTP     /* EB8X8YP模块 - 8输入8输出 */
//  #define MODULE_TYPE MODULE_TYPE_EB8YT        /* EB8YT模块 - 8输出 */
//  #define MODULE_TYPE MODULE_TYPE_EB8YR        /* EB8YR模块 - 8输出 */
  #define MODULE_TYPE MODULE_TYPE_EB4A4D         /* EB4A4D模块 - 4模拟输入4模拟输出 */

/* 默认使用EB16X模块 */
#ifndef MODULE_TYPE
#define MODULE_TYPE MODULE_TYPE_EB16X
#endif

int main(void) {
    /* 初始化扩展模块 */
    module_init(MODULE_TYPE);

    /* 初始化CCBus */
    ccbus_init();

    /* 初始化硬件 */
    bsp_init();

#if MAIN_LOOP_TIME_TEST_ENABLE
    main_loop_time_test_init();
#endif

    //    test_init();
    while (1) {
#if MAIN_LOOP_TIME_TEST_ENABLE
        uint32_t main_loop_start_cycles = main_loop_time_test_now();
#endif

        ccbus_state_machine_handler();

        //        test_main_loop();

        bsp_led_refresh();

#if MAIN_LOOP_TIME_TEST_ENABLE
        main_loop_time_test_update(main_loop_start_cycles);
#endif
    }
}

// int main(void)
//{
//     rcu_periph_clock_enable(RCU_AF);
//     gpio_pin_remap_config(GPIO_SWJ_SWDPENABLE_REMAP,ENABLE);

//     rcu_periph_clock_enable(RCU_GPIOA);
//     rcu_periph_clock_enable(RCU_GPIOB);

//    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_10MHZ, OUTPUT_GROUP_A);
//    gpio_init(GPIOB, GPIO_MODE_OUT_PP, GPIO_OSPEED_10MHZ, OUTPUT_GROUP_B);
//    while (1)
//    {
//        static uint32_t last_time = 0;
//        static uint32_t whole_time = 0;
//        last_time = bsp_get_tick();
//        whole_time = bsp_get_tick() - last_time;
//        gpio_bit_set(GPIOA, GPIO_PIN_9);
//        gpio_bit_set(GPIOA, GPIO_PIN_8);

//        gpio_bit_set(GPIOA, GPIO_PIN_10);
//        bsp_output_set(0XFF);
//    }
//}
