#include <stdio.h>

#include "bsp_gd32f303xx_ccbus.h"
#include "bsp_gd32f303xx_init.h"
#include "bsp_gd32f303xx_led.h"
#include "bsp_gd32f303xx_module.h"
#include "gd32f30x_compat.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_rcu.h"
#include "test_can_loopback.h"
#include "bsp_gd32f303xx_systick.h"
/* 模块选择配置 */
//  #define MODULE_TYPE MODULE_TYPE_EB16X /* EB16X模块 - 16输入 */
//  #define MODULE_TYPE MODULE_TYPE_EB16YT /* EB16YT模块 - 16输出 */ //
//  #define MODULE_TYPE MODULE_TYPE_EB16YTP /* EB16YTP模块 - 16输出 */ //
  #define MODULE_TYPE MODULE_TYPE_EB8X8YT      /* EB8X8YT模块 - 8输入8输出 */
//  #define MODULE_TYPE MODULE_TYPE_EB8X8YTP     /* EB8X8YP模块 - 8输入8输出 */
//  #define MODULE_TYPE MODULE_TYPE_EB8YT        /* EB8YT模块 - 8输出 */
//  #define MODULE_TYPE MODULE_TYPE_EB8YR        /* EB8YR模块 - 8输出 */
//  #define MODULE_TYPE MODULE_TYPE_EB4A4D       /* EB4A4D模块 - 4模拟输入4模拟输出 */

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

    //    test_init();
    while (1) {
        
        static uint32_t last_time = 0;
        static uint32_t whole_time = 0;
        static uint32_t max_time = 0;
        
        last_time = bsp_get_systick();
        ccbus_state_machine_handler();

        //        test_main_loop();

        bsp_led_refresh();
        whole_time = bsp_get_systick() - last_time;
        max_time = (whole_time > max_time)? whole_time:max_time;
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
