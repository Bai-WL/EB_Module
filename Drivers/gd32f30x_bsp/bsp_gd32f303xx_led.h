#ifndef __BSP_GD32F303XX_LED_H__
#define __BSP_GD32F303XX_LED_H__

#include <stdint.h>
#include <stdbool.h>

#define OUTPUT_GROUP_A (GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10)
#define OUTPUT_GROUP_B (GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | \
                        GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)
#define OUTPUT_ALL (OUTPUT_GROUP_A | OUTPUT_GROUP_B)

/* LED显示功能函数 */

void bsp_output_set(uint16_t pins);
void bsp_output_reset(uint16_t pins);
uint16_t bsp_output_read(void);

void bsp_led_init(void);

void bsp_led_refresh(void);
void show_running_led(void);
void stop_running_led(void);

#endif /* __BSP_GD32F303XX_LED_H__ */
