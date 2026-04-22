#include "bsp_gd32f303xx_init.h"
#include "gd32f30x_gpio.h"
#include "gd32f30x_rcu.h"
#include "bsp_gd32f303xx_inputX.h"
#include "bsp_gd32f303xx_output.h"
#include "bsp_gd32f303xx_timer.h"
#include "bsp_gd32f303xx_led.h"
#include "bsp_gd32f303xx_systick.h"
#include "bsp_gd32f303xx_module.h"

void bsp_init(void)
{
    bsp_x_input_init();
    bsp_led_init();
    bsp_TimerInit();
    bsp_SysTickInit(); //不使用
}
