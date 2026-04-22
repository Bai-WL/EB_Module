#ifndef __BSO_GD32F303XX_INPUTX_H__
#define __BSO_GD32F303XX_INPUTX_H__

#include <stdint.h>

/* 数据记录相关函数 */
void bsp_x_input_init(void);
void bsp_x_input_filter_init(void);
void bsp_16x_input_filter_date(void);
void bsp_16x_input_filter_update(void);
void bsp_8x_input_filter_date(void);
void bsp_8x_input_filter_update(void);
uint16_t bsp_read_Input(void);

void bsp_fliterTimeUpdate(uint8_t filter_time_ms);

#endif /*__BSO_GD32F303XX_INPUTX_H__*/
