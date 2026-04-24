#ifndef __GD32F30X_COMPAT_H__
#define __GD32F30X_COMPAT_H__

#include "gd32f50x.h"
#include "gd32f50x_adc.h"
#include "gd32f50x_can.h"
#include "gd32f50x_gpio.h"

#define GPIO_MODE_OUT_PP      (0x1001U)
#define GPIO_MODE_IN_FLOATING (0x0001U)
#define GPIO_MODE_IPU         (0x0002U)
#define GPIO_MODE_AF_PP       (0x1002U)
#define GPIO_MODE_AIN         (0x0003U)

#define GPIO_OSPEED_2MHZ   GPIO_OSPEED_LEVEL0
#define GPIO_OSPEED_10MHZ  GPIO_OSPEED_LEVEL1
#define GPIO_OSPEED_50MHZ  GPIO_OSPEED_LEVEL3
#define GPIO_OSPEED_MAX    GPIO_OSPEED_LEVEL3

#define ADC_REGULAR_CHANNEL ADC_ROUTINE_CHANNEL

#define GPIO_SWJ_SWDPENABLE_REMAP 0U
#define GPIO_TIMER1_PARTIAL_REMAP1 0U

#define USBD_LP_CAN0_RX0_IRQn CAN0_RX0_IRQn

#define can_trasnmit_message_struct can_transmit_message_struct

static inline void gpio_init(uint32_t gpio_periph, uint32_t mode, uint32_t speed, uint32_t pin)
{
    switch(mode) {
    case GPIO_MODE_OUT_PP:
        gpio_mode_set(gpio_periph, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, pin);
        gpio_output_options_set(gpio_periph, GPIO_OTYPE_PP, speed, pin);
        break;

    case GPIO_MODE_AF_PP:
        gpio_mode_set(gpio_periph, GPIO_MODE_AF, GPIO_PUPD_NONE, pin);
        gpio_output_options_set(gpio_periph, GPIO_OTYPE_PP, speed, pin);
        break;

    case GPIO_MODE_IPU:
        gpio_mode_set(gpio_periph, GPIO_MODE_INPUT, GPIO_PUPD_PULLUP, pin);
        break;

    case GPIO_MODE_AIN:
        gpio_mode_set(gpio_periph, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, pin);
        break;

    case GPIO_MODE_IN_FLOATING:
    default:
        gpio_mode_set(gpio_periph, GPIO_MODE_INPUT, GPIO_PUPD_NONE, pin);
        break;
    }
}

static inline void gpio_pin_remap_config(uint32_t remap, ControlStatus newvalue)
{
    (void)remap;
    (void)newvalue;
}

static inline void adc_regular_channel_config(uint32_t adc_periph, uint8_t rank, uint8_t adc_channel, uint32_t sample_time)
{
    adc_routine_channel_config(adc_periph, rank, adc_channel, sample_time);
}

static inline void adc_mode_config(uint32_t mode)
{
    adc_sync_mode_config(mode);
}

static inline void adc_external_trigger_source_config(uint32_t adc_periph, uint8_t adc_sequence, uint32_t source)
{
    (void)adc_periph;
    (void)adc_sequence;
    (void)source;
}

static inline void gd32_adc_dma_mode_enable_routine(uint32_t adc_periph)
{
    (adc_dma_mode_enable)(adc_periph, ADC_ROUTINE_CHANNEL);
}

#define adc_dma_mode_enable(adc_periph) gd32_adc_dma_mode_enable_routine(adc_periph)

#define ADC0_1_2_EXTTRIG_REGULAR_NONE 0U

#endif /* __GD32F30X_COMPAT_H__ */
