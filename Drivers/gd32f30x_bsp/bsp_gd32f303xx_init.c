#include "bsp_gd32f303xx_init.h"

#include "bsp_gd32f303xx_inputX.h"
#include "bsp_gd32f303xx_led.h"
#include "bsp_gd32f303xx_module.h"
#include "bsp_gd32f303xx_systick.h"
#include "bsp_gd32f303xx_timer.h"
#include "gd32f50x.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_rcu.h"

void bsp_init(void) {
    bsp_x_input_init();
    bsp_led_init();
    bsp_TimerInit();
    bsp_SysTickInit();  // 不使用
}
