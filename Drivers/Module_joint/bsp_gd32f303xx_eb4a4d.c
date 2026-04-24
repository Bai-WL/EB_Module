#include "bsp_gd32f303xx_module.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_rcu.h"
#include "gd32f50x_adc.h"
#include "gd32f50x_dac.h"
#include "gd32f50x_dma.h"
#include "gd32f50x_timer.h"
#include <string.h>
#include "gd32f30x_compat.h"
/* EB4A4D模块配置结构体 */
typedef struct
{
    /* AD通道配置 */
    uint8_t ad_enable;          /* AD0~AD3通道使能 (bit0~3) */
    uint8_t ad_mode[4];         /* AD0~AD3工作模式 */
    uint16_t ad_upper_limit[4]; /* AD0~AD3检测上限 (100~30000) */
    int8_t ad_offset[4];        /* AD0~AD3偏移数值修正 (-128~127) */
    uint8_t ad_filter_time[4];  /* AD0~AD3采样滤波时间 (1~50ms) */

    /* DA通道配置 */
    uint8_t da_enable;          /* DA0~DA3通道使能 (bit0~3) */
    uint8_t da_mode[4];         /* DA0~DA3工作模式 */
    uint16_t da_upper_limit[4]; /* DA0~DA3输出上限 (100~30000) */
    uint8_t da_stop_config;     /* 停止时DA0~DA3输出设置 (bit0~3) */
    uint16_t da_stop_value[4];  /* 停止时DA0~DA3输出设定值 */
} eb4a4d_config_t;

/* 模块状态 */
static eb4a4d_config_t eb4a4d_config = {
    /* AD默认配置 */
    .ad_enable = 0x0F,       /* 所有AD通道使能 */
    .ad_mode = {2, 2, 2, 2}, /* 默认: 0~10V模式 */
    .ad_upper_limit = {4000, 4000, 4000, 4000},
    .ad_offset = {0, 0, 0, 0},
    .ad_filter_time = {10, 10, 10, 10},

    /* DA默认配置 */
    .da_enable = 0x0F,       /* 所有DA通道使能 */
    .da_mode = {0, 0, 0, 0}, /* 默认: 0~10V模式 */
    .da_upper_limit = {4000, 4000, 4000, 4000},
    .da_stop_config = 0x00, /* 停止时按设定值 */
    .da_stop_value = {0, 0, 0, 0}};

/* DMA最大8个通道：4个AD通道 + 4个开路检查通道 */
static uint16_t adc_dma_buffer[8] = {0};

/* AD输入数据 */
static uint16_t ad_raw_values[4] = {0};      /* 原始ADC值 */
static uint16_t ad_filtered_values[4] = {0}; /* 滤波后的ADC值(修正后且对应上限后的值)*/

/* 滤波缓冲区大小 */
#define FILTER_BUFFER_SIZE 64

typedef struct
{
    uint16_t buffer[FILTER_BUFFER_SIZE]; /* 滤波缓冲区 */
    uint8_t index;                       /* 当前写入索引 */
    uint8_t count;                       /* 有效数据计数 */
    uint32_t sum;                        /* 缓冲区数据总和 */
    uint16_t filtered_value;             /* 滤波后的值 */
    uint32_t last_fliter_time;           /* 上一次滤波时间 */
} ad_filter_t;

static ad_filter_t ad_filters[4] = {0}; /* 4个AD通道的滤波器 */

/* 输出数据缓冲区 */
static uint16_t da_values[4] = {0};

static void eb4a4d_adc_init(void);
static void eb4a4d_dac_init(void);
static uint16_t eb4a4d_read_adc_channel(uint8_t channel);
static void eb4a4d_write_dac_channel(uint8_t channel, uint16_t value);
static void eb4a4d_update_hardware_config(void);
void bsp_ad_input_filter_date(void);
void bsp_ad_input_filter_update(void);
void eb4a4d_unused_pins_init(void);

/* EB4A4D模块接口实例 */
static module_interface_t eb4a4d_interface = {
    /* 模块基本信息 */
    .module_id_low = 0x00,  /* EB4A4D module ID 低位 */
    .module_id_high = 0x02, /* EB4A4D module ID 高位 (0x0200) */
    .version_low = 0x01,    /* 版本1.0 */
    .version_high = 0x00,   /* 版本1.0 */

    /* 模块操作函数 */
    .init = eb4a4d_module_init,
    .process_app_params = eb4a4d_process_app_params,
    .read_inputs_fliter = bsp_ad_input_filter_date,
    .fliter_handler = bsp_ad_input_filter_update,
    .read_inputs = eb4a4d_read_inputs,
    .write_outputs = eb4a4d_write_outputs,
    .handle_stop_state = eb4a4d_handle_stop_state,
    .get_input_data_length = eb4a4d_get_input_data_length,
    .get_output_data_length = eb4a4d_get_output_data_length};

void eb4a4d_module_init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_GPIOC);

    rcu_periph_clock_enable(RCU_ADC0);

    // rcu_periph_clock_enable(RCU_DAC); 不使用该硬件DAC

    /* 模拟输入引脚 PA0-PA3 作为ADC输入 */
    gpio_init(GPIOA, GPIO_MODE_AIN, GPIO_OSPEED_50MHZ,
              GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3);

    /* 开路检查引脚 PA4-PA7 作为ADC输入 */
    gpio_init(GPIOA, GPIO_MODE_AIN, GPIO_OSPEED_50MHZ,
              GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7);

    /* PWM输出引脚 PB8-PB11 */
    gpio_init(GPIOB, GPIO_MODE_AF_PP, GPIO_OSPEED_10MHZ,
              GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11);

    /* AD通道选择控制引脚 PB12-PB15 */
    gpio_init(GPIOB, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ,
              GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);

    /* DA通道选择控制引脚 PB9-PB15-PC14-PC15 */
    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ,
              GPIO_PIN_15 | GPIO_PIN_9);
    gpio_init(GPIOC, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ,
              GPIO_PIN_15 | GPIO_PIN_14);

    eb4a4d_adc_init();

    eb4a4d_dac_init();

    eb4a4d_unused_pins_init();
}

void eb4a4d_process_app_params(uint8_t *params)
{
    if (params == NULL)
        return;

    /* EB4A4D有38个应用参数 */

    /* byte0: AD0~AD3通道使能 */
    eb4a4d_config.ad_enable = params[0] & 0x0F;

    /* byte1-4: AD0~AD3工作模式 */
    for (int i = 0; i < 4; i++)
    {
        if (params[1 + i] <= 4)
        { /* 0-4有效 */
            eb4a4d_config.ad_mode[i] = params[1 + i];
        }
    }

    /* byte5-12: AD0~AD3检测上限 2字节 */
    for (int i = 0; i < 4; i++)
    {
        uint16_t limit = (params[6 + i * 2] << 8) | params[7 + i * 2];
        if (limit >= 100 && limit <= 30000)
        {
            eb4a4d_config.ad_upper_limit[i] = limit;
        }
    }

    /* byte13-16: AD0~AD3偏移数值修正 */
    for (int i = 0; i < 4; i++)
    {
        int8_t offset = (int8_t)params[13 + i];
        if (offset >= -128 && offset <= 127)
        {
            eb4a4d_config.ad_offset[i] = offset;
        }
    }

    /* byte17-20: AD0~AD3采样滤波时间 */
    for (int i = 0; i < 4; i++)
    {
        if (params[17 + i] >= 1 && params[17 + i] <= 50)
        {
            eb4a4d_config.ad_filter_time[i] = params[17 + i];
        }
    }

    /* byte21: DA0~DA3通道使能 */
    eb4a4d_config.da_enable = params[21] & 0x0F;

    /* byte22-25: DA0~DA3工作模式 */
    for (int i = 0; i < 4; i++)
    {
        if (params[22 + i] <= 4)
        { /* 0-4有效 */
            eb4a4d_config.da_mode[i] = params[22 + i];
        }
    }

    /* byte26,28,30,32: DA0~DA3输出上限 (2字节) */
    for (int i = 0; i < 4; i++)
    {
        uint16_t limit = (params[26 + i * 2] << 8) | params[27 + i * 2];
        if (limit >= 100 && limit <= 30000)
        {
            eb4a4d_config.da_upper_limit[i] = limit;
        }
    }

    /* byte34: 停止时DA0~DA3输出设置 */
    eb4a4d_config.da_stop_config = params[33] & 0x0F;

    /* byte35-42: 停止时DA0~DA3输出设定值 */
    for (int i = 0; i < 4; i++)
    {
        uint16_t value = (params[34 + i * 2] << 8) | params[35 + i * 2];
        if (value <= eb4a4d_config.da_upper_limit[i])
        {
            eb4a4d_config.da_stop_value[i] = value;
        }
    }
    eb4a4d_update_hardware_config();
}

/* 读取4个AD通道 */
uint16_t *eb4a4d_read_inputs(void)
{
    return ad_filtered_values;
}

/* 写入4个DA通道*/
void eb4a4d_write_outputs(uint8_t *outputs)
{
    if (outputs == NULL)
        return;
    for (int i = 0; i < 4; i++)
    {
        if (eb4a4d_config.da_enable & (1 << i))
        {
            uint16_t value = (outputs[i * 2] << 8) | outputs[i * 2 + 1];
            if (value > eb4a4d_config.da_upper_limit[i])
            {
                value = eb4a4d_config.da_upper_limit[i];
            }
            da_values[i] = value;
            eb4a4d_write_dac_channel(i, da_values[i]);
        }
        else
        {
            da_values[i] = 0;
        }
    }
}

/* 处理停止状态 */
void eb4a4d_handle_stop_state(void)
{
    /* 根据停止配置处理DA输出 */
    for (int i = 0; i < 4; i++)
    {
        if (eb4a4d_config.da_enable & (1 << i))
        {
            if (eb4a4d_config.da_stop_config & (1 << i))
            {
                continue;
            }
            else
            {
                /* bit=0: 按设定值输出 */
                uint16_t stop_value = eb4a4d_config.da_stop_value[i];

                if (stop_value > eb4a4d_config.da_upper_limit[i])
                {
                    stop_value = eb4a4d_config.da_upper_limit[i];
                }

                /* 写入停止值到DAC */
                da_values[i] = stop_value;
                eb4a4d_write_dac_channel(i, stop_value);
            }
        }
    }
}

uint8_t eb4a4d_get_input_data_length(void)
{
    return 8;
}

uint8_t eb4a4d_get_output_data_length(void)
{
    return 8;
}

const module_interface_t *eb4a4d_get_interface(void)
{
    return &eb4a4d_interface;
}

static void eb4a4d_adc_reconfig_channels(void)
{
    uint8_t enabled_count = 0;
    uint8_t enabled_channels[8] = {0}; /* 最多8个通道：4个AD + 4个开路检查 */
    uint8_t seq = 0;

    for (int i = 0; i < 4; i++)
    {
        if (eb4a4d_config.ad_enable & (1 << i))
        {
            enabled_count++;
            enabled_channels[seq] = i; /* AD通道0-3对应ADC通道0-3 */
            seq++;
        }
    }
    for (int i = 0; i < 4; i++)
    {
        enabled_count++;
        enabled_channels[seq] = i + 4;
        seq++;
    }

    adc_channel_length_config(ADC0, ADC_REGULAR_CHANNEL, enabled_count);

    /* 配置ADC通道序列 */
    for (int i = 0; i < enabled_count; i++)
    {
        uint8_t channel = enabled_channels[i];
        switch (channel)
        {
        case 0:
            adc_regular_channel_config(ADC0, i, ADC_CHANNEL_0, ADC_SAMPLETIME_239POINT5);
            break;
        case 1:
            adc_regular_channel_config(ADC0, i, ADC_CHANNEL_1, ADC_SAMPLETIME_239POINT5);
            break;
        case 2:
            adc_regular_channel_config(ADC0, i, ADC_CHANNEL_2, ADC_SAMPLETIME_239POINT5);
            break;
        case 3:
            adc_regular_channel_config(ADC0, i, ADC_CHANNEL_3, ADC_SAMPLETIME_239POINT5);
            break;
        case 4:
            adc_regular_channel_config(ADC0, i, ADC_CHANNEL_4, ADC_SAMPLETIME_239POINT5);
            break;
        case 5:
            adc_regular_channel_config(ADC0, i, ADC_CHANNEL_5, ADC_SAMPLETIME_239POINT5);
            break;
        case 6:
            adc_regular_channel_config(ADC0, i, ADC_CHANNEL_6, ADC_SAMPLETIME_239POINT5);
            break;
        case 7:
            adc_regular_channel_config(ADC0, i, ADC_CHANNEL_7, ADC_SAMPLETIME_239POINT5);
            break;
        }
    }

    if (enabled_count > 0)
    {
        dma_transfer_number_config(DMA0, DMA_CH0, enabled_count);
    }
}

static void eb4a4d_adc_dma_init(void)
{
    dma_parameter_struct dma_init_struct;

    rcu_periph_clock_enable(RCU_DMA0);

    /* 初始化DMA通道0（ADC0使用DMA0通道0） */
    dma_deinit(DMA0, DMA_CH0);
    dma_struct_para_init(&dma_init_struct);

    dma_init_struct.periph_addr = (uint32_t)&ADC_RDATA(ADC0);  /* 外设地址：ADC数据寄存器 */
    dma_init_struct.memory_addr = (uint32_t)adc_dma_buffer;    /* 内存地址：DMA缓冲区 */
    dma_init_struct.direction = DMA_PERIPHERAL_TO_MEMORY;      /* 传输方向：外设到内存 */
    dma_init_struct.number = 8;                                /* 传输数量：最多8个通道（4个AD + 4个开路检查） */
    dma_init_struct.periph_inc = DMA_PERIPH_INCREASE_DISABLE;  /* 外设地址不递增 */
    dma_init_struct.memory_inc = DMA_MEMORY_INCREASE_ENABLE;   /* 内存地址递增 */
    dma_init_struct.periph_width = DMA_PERIPHERAL_WIDTH_16BIT; /* 外设数据宽度：16位 */
    dma_init_struct.memory_width = DMA_MEMORY_WIDTH_16BIT;     /* 内存数据宽度：16位 */
    dma_init_struct.priority = DMA_PRIORITY_HIGH;              /* 优先级：高 */

    dma_init(DMA0, DMA_CH0, &dma_init_struct);

    /* 使能DMA循环模式 */
    dma_circulation_enable(DMA0, DMA_CH0);

    /* 使能DMA通道 */
    dma_channel_enable(DMA0, DMA_CH0);

    /* 配置ADC使用DMA传输 */
    adc_dma_mode_enable(ADC0);
}

static void eb4a4d_adc_init(void)
{
    /* 初始化DMA */
    eb4a4d_adc_dma_init();

    /* 初始化ADC */
    adc_deinit(ADC0);
    adc_mode_config(ADC_MODE_FREE);                                 /* 独立模式 */
    adc_special_function_config(ADC0, ADC_SCAN_MODE, ENABLE);       /* 扫描模式 */
    adc_special_function_config(ADC0, ADC_CONTINUOUS_MODE, ENABLE); /* 连续转换模式 */
    adc_data_alignment_config(ADC0, ADC_DATAALIGN_RIGHT);           /* 右对齐 */
    adc_resolution_config(ADC0, ADC_RESOLUTION_12B);                /* 12位分辨率 */

    /* 默认所有通道都使能 */
    eb4a4d_adc_reconfig_channels();

    adc_external_trigger_config(ADC0, ADC_REGULAR_CHANNEL, ENABLE);
    adc_external_trigger_source_config(ADC0, ADC_REGULAR_CHANNEL, ADC0_1_2_EXTTRIG_REGULAR_NONE);

    /* 使能ADC */
    adc_enable(ADC0);
    //adc_calibration_enable(ADC0);

    /* 短暂延时等待校准完成 */
    for (volatile uint32_t i = 0; i < 10000; i++)
        ;

    /* 启动ADC转换 */
    adc_software_trigger_enable(ADC0, ADC_REGULAR_CHANNEL);
}

static void eb4a4d_dac_init(void)
{
    timer_parameter_struct timer_initpara;
    timer_oc_parameter_struct timer_ocinitpara;

    rcu_periph_clock_enable(RCU_AF);

    rcu_periph_clock_enable(RCU_TIMER3);
    timer_deinit(TIMER3);
    timer_struct_para_init(&timer_initpara);

    timer_initpara.prescaler = 48 - 1;                  /* 预分频值 */
    timer_initpara.alignedmode = TIMER_COUNTER_EDGE;    /* 边沿对齐模式 */
    timer_initpara.counterdirection = TIMER_COUNTER_UP; /* 向上计数 */
    timer_initpara.period = 4095;                       /* 周期值，12位分辨率 */
    timer_initpara.clockdivision = TIMER_CKDIV_DIV1;    /* 时钟分频 */
    timer_initpara.repetitioncounter = 0;               /* 重复计数器 */

    timer_init(TIMER3, &timer_initpara);

    timer_channel_output_struct_para_init(&timer_ocinitpara);

    for (int i = 2; i <= 3; i++)
    {
        timer_ocinitpara.outputstate = TIMER_CCX_ENABLE;
        timer_ocinitpara.outputnstate = TIMER_CCXN_DISABLE;
        timer_ocinitpara.ocpolarity = TIMER_OC_POLARITY_HIGH;
        timer_ocinitpara.ocnpolarity = TIMER_OCN_POLARITY_HIGH;
        timer_ocinitpara.ocidlestate = TIMER_OC_IDLE_STATE_LOW;
        timer_ocinitpara.ocnidlestate = TIMER_OCN_IDLE_STATE_LOW;

        timer_channel_output_config(TIMER3, i, &timer_ocinitpara);
        timer_channel_output_mode_config(TIMER3, i, TIMER_OC_MODE_PWM0);
        timer_channel_output_shadow_config(TIMER3, i, TIMER_OC_SHADOW_DISABLE);

        /* 初始占空比为0 */
        timer_channel_output_pulse_value_config(TIMER3, i, 0);
    }

    timer_auto_reload_shadow_enable(TIMER3);
    timer_enable(TIMER3);

    rcu_periph_clock_enable(RCU_TIMER1);
    gpio_pin_remap_config(GPIO_TIMER1_PARTIAL_REMAP1, ENABLE);
    timer_deinit(TIMER1);
    timer_struct_para_init(&timer_initpara);

    timer_initpara.prescaler = 48 - 1;
    timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
    timer_initpara.counterdirection = TIMER_COUNTER_UP;
    timer_initpara.period = 4095;
    timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
    timer_initpara.repetitioncounter = 0;

    timer_init(TIMER1, &timer_initpara);

    timer_channel_output_struct_para_init(&timer_ocinitpara);

    for (int i = 2; i <= 3; i++)
    {
        timer_ocinitpara.outputstate = TIMER_CCX_ENABLE;
        timer_ocinitpara.outputnstate = TIMER_CCXN_DISABLE;
        timer_ocinitpara.ocpolarity = TIMER_OC_POLARITY_HIGH;
        timer_ocinitpara.ocnpolarity = TIMER_OCN_POLARITY_HIGH;
        timer_ocinitpara.ocidlestate = TIMER_OC_IDLE_STATE_LOW;
        timer_ocinitpara.ocnidlestate = TIMER_OCN_IDLE_STATE_LOW;

        timer_channel_output_config(TIMER1, i, &timer_ocinitpara);
        timer_channel_output_mode_config(TIMER1, i, TIMER_OC_MODE_PWM0);
        timer_channel_output_shadow_config(TIMER1, i, TIMER_OC_SHADOW_DISABLE);

        /* 初始占空比为0 */
        timer_channel_output_pulse_value_config(TIMER1, i, 0);
    }

    timer_auto_reload_shadow_enable(TIMER1);
    timer_enable(TIMER1);
}

static void ad_filter_update(uint8_t channel, uint16_t raw_value)
{
    ad_filter_t *filter = &ad_filters[channel];

    /* 如果缓冲区已满，减去最旧的值 */
    if (filter->count >= FILTER_BUFFER_SIZE)
    {
        filter->sum -= filter->buffer[filter->index];
    }
    else
    {
        filter->count++;
    }
    filter->buffer[filter->index] = raw_value;
    filter->sum += raw_value;

    filter->index = (filter->index + 1) % FILTER_BUFFER_SIZE;
}

void bsp_ad_input_filter_date(void)
{
    for (int i = 0; i < 4; i++)
    {
        if (eb4a4d_config.ad_enable & (1 << i))
        {
            uint16_t raw_value = eb4a4d_read_adc_channel(i);
            ad_raw_values[i] = raw_value;
            ad_filter_update(i, (uint16_t)ad_raw_values[i]);
        }
        else
        {
            ad_raw_values[i] = 0;
            ad_filtered_values[i] = 0;
        }
    }
    eb4a4d_update_open_circuit_data();
}

void bsp_ad_input_filter_update(void)
{
    for (int i = 0; i < 4; i++)
    {
        if (eb4a4d_config.ad_enable & (1 << i))
        {

            ad_filter_t *filter = &ad_filters[i];
            if (bsp_get_tick() - filter->last_fliter_time < eb4a4d_config.ad_filter_time[i])
                continue;
            filter->last_fliter_time = bsp_get_tick();
            /* 计算平均值 */
            if (filter->count > 0)
            {
                filter->filtered_value = (uint16_t)(filter->sum / filter->count);
            }
            else
            {
                filter->filtered_value = 0;
            }

            uint16_t processed_value = filter->filtered_value;

            uint8_t mode = eb4a4d_config.ad_mode[i];
            uint16_t down_value = 0;
            uint16_t up_value = 0;
            /*需要测出电压输入或者电流输入时的下限值和上限值*/
            /*理论算出*10V-->3901 *5V--->1950 *1V--->391 *20mA->1929 *4mA-->386*/
            switch (mode)
            {
            /* 4~20mA */
            case 0:
                down_value = 386;
                up_value = 1929;
                break;
            /* 0~20mA */
            case 1:
                down_value = 0;
                up_value = 1929;
                break;
            /* 0~10V */
            case 2:
                down_value = 0;
                up_value = 3901;
                break;
            /* 0~5V */
            case 3:
                down_value = 0;
                up_value = 1950;
                break;
            /* 1~5V */
            case 4:
                down_value = 391;
                up_value = 1950;
                break;
            default:
                break;
            }

            if (eb4a4d_config.ad_upper_limit[i] > 0)
            {
                /*限制范围*/
                processed_value = (processed_value < down_value) ? down_value : processed_value;
                processed_value = (processed_value > up_value) ? up_value : processed_value;
                uint32_t mapped_value = ((uint32_t)processed_value - down_value) / (up_value - down_value) * eb4a4d_config.ad_upper_limit[i];
                if (mapped_value > 65535)
                    mapped_value = 65535;
                processed_value = (uint16_t)mapped_value;
            }
            int32_t corrected_value = (int32_t)processed_value + eb4a4d_config.ad_offset[i];
            if (corrected_value < 0)
                corrected_value = 0;
            if (corrected_value > 65535)
                corrected_value = 65535;

            ad_filtered_values[i] = (uint16_t)corrected_value;
        }
        else
        {
            ad_filtered_values[i] = 0;
        }
    }

    eb4a4d_update_open_circuit_updata(); /*开路检测滤波处理*/
}
static uint16_t eb4a4d_read_adc_channel(uint8_t channel)
{
    uint8_t dma_index = 0;
    for (int i = 0; i < 4; i++)
    {
        if (i == channel)
        {
            break;
        }
        if (eb4a4d_config.ad_enable & (1 << i))
        {
            dma_index++;
        }
    }
    if (dma_index >= 4)
    {
        return 0;
    }
    return adc_dma_buffer[dma_index];
}

static void eb4a4d_write_dac_channel(uint8_t channel, uint16_t value)
{
    if (channel >= 4)
        return;

    if (!(eb4a4d_config.da_enable & (1 << channel)))
    {
        switch (channel)
        {
        case 0:
            timer_channel_output_pulse_value_config(TIMER3, TIMER_CH_2, 0);
            break;
        case 1:
            timer_channel_output_pulse_value_config(TIMER3, TIMER_CH_3, 0);
            break;
        case 2:
            timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_2, 0);
            break;
        case 3:
            timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_3, 0);
            break;
        }
        return;
    }

    uint32_t pwm_value = 0;

    if (eb4a4d_config.da_upper_limit[channel] > 0)
    {
        uint8_t mode = eb4a4d_config.da_mode[channel];
        uint16_t down_value = 0;
        uint16_t up_value = 0;
        /*需要测出电压输入或者电流输入时的下限值和上限值*/
        /*理论算出*10V-->1614 *5V--->807 *1V--->161 *20mA->3227 *4mA-->645*/
        switch (mode)
        {
        /* 0~10V */
        case 0:
            down_value = 0;
            up_value = 1614;
            break;
        /* 0~5V */
        case 1:
            down_value = 0;
            up_value = 807;
            break;
        /* 1~5V */
        case 2:
            down_value = 161;
            up_value = 807;
            break;
        /* 0~20mA */
        case 3:
            down_value = 0;
            up_value = 3227;
            break;
        /* 4~20mA */
        case 4:
            down_value = 645;
            up_value = 3227;
            break;
        default:
            break;
        }
        pwm_value = ((uint32_t)value * (up_value - down_value)) / eb4a4d_config.da_upper_limit[channel] + down_value;
        if (pwm_value > 4095)
            pwm_value = 4095;
    }

    /* 设置PWM占空比 */
    switch (channel)
    {
    case 0:
        timer_channel_output_pulse_value_config(TIMER3, TIMER_CH_2, pwm_value);
        break;
    case 1:
        timer_channel_output_pulse_value_config(TIMER3, TIMER_CH_3, pwm_value);
        break;
    case 2:
        timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_2, pwm_value);
        break;
    case 3:
        timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_3, pwm_value);
        break;
    }
}

static void eb4a4d_update_hardware_config(void)
{
    eb4a4d_adc_reconfig_channels();
    /* 配置AD通道选择控制引脚 (PB12-PB15) */
    for (int i = 0; i < 4; i++)
    {
        if (eb4a4d_config.ad_enable & (1 << i))
        {
            uint8_t mode = eb4a4d_config.ad_mode[i];
            if (mode == 0 || mode == 1)
            {
                /*电流模式*/
                if (i == 0)
                    gpio_bit_set(GPIOB, GPIO_PIN_12);
                else if (i == 1)
                    gpio_bit_set(GPIOB, GPIO_PIN_13);
                else if (i == 2)
                    gpio_bit_set(GPIOB, GPIO_PIN_14);
                else if (i == 3)
                    gpio_bit_set(GPIOB, GPIO_PIN_15);
            }
            else
            {
                /*电压模式*/
                if (i == 0)
                    gpio_bit_reset(GPIOB, GPIO_PIN_12);
                else if (i == 1)
                    gpio_bit_reset(GPIOB, GPIO_PIN_13);
                else if (i == 2)
                    gpio_bit_reset(GPIOB, GPIO_PIN_14);
                else if (i == 3)
                    gpio_bit_reset(GPIOB, GPIO_PIN_15);
            }
        }
        else
        { /*未使能*/
            if (i == 0)
                gpio_bit_reset(GPIOB, GPIO_PIN_12);
            else if (i == 1)
                gpio_bit_reset(GPIOB, GPIO_PIN_13);
            else if (i == 2)
                gpio_bit_reset(GPIOB, GPIO_PIN_14);
            else if (i == 3)
                gpio_bit_reset(GPIOB, GPIO_PIN_15);
        }
    }

    /* 配置DA通道选择控制引脚 (PC14, PC15, PA9,PA15) */
    for (int i = 0; i < 4; i++)
    {
        if (eb4a4d_config.da_enable & (1 << i))
        {
            uint8_t mode = eb4a4d_config.da_mode[i];
            if (mode == 3 || mode == 4)
            {
                /* 电流模式 */
                switch (i)
                {
                case 0:
                    gpio_bit_reset(GPIOC, GPIO_PIN_14);
                    break;
                case 1:
                    gpio_bit_reset(GPIOC, GPIO_PIN_15);
                    break;
                case 2:
                    gpio_bit_reset(GPIOA, GPIO_PIN_9);
                    break;
                case 3:
                    gpio_bit_reset(GPIOA, GPIO_PIN_15);
                    break;
                }
            }
            else
            {
                /* 电压模式 */
                switch (i)
                {
                case 0:
                    gpio_bit_set(GPIOC, GPIO_PIN_14);
                    break;
                case 1:
                    gpio_bit_set(GPIOC, GPIO_PIN_15);
                    break;
                case 2:
                    gpio_bit_set(GPIOA, GPIO_PIN_9);
                    break;
                case 3:
                    gpio_bit_set(GPIOA, GPIO_PIN_15);
                    break;
                }
            }
        }
        else
        {
            /* 默认电压 */
            switch (i)
            {
            case 0:
                gpio_bit_set(GPIOC, GPIO_PIN_14);
                break;
            case 1:
                gpio_bit_set(GPIOC, GPIO_PIN_15);
                break;
            case 2:
                gpio_bit_set(GPIOA, GPIO_PIN_9);
                break;
            case 3:
                gpio_bit_set(GPIOA, GPIO_PIN_15);
                break;
            }
        }
    }
}

void eb4a4d_unused_pins_init(void)
{
    return;
}

uint8_t eb4a4d_get_enable_state(void)
{
    uint8_t state = eb4a4d_config.ad_enable | eb4a4d_config.da_enable << 4;
    return state;
}

static uint8_t open_circuit_status = 0x00;             /* bit0~3对应DA0~DA3开路状态: 0正常, 1开路 */
static uint16_t open_circuit_raw_values[4] = {0};      /* 开路检查ADC原始值 */
static uint16_t open_circuit_filtered_values[4] = {0}; /* 开路检查ADC滤波后值 */
static ad_filter_t open_circuit_filters[4] = {0};      /* 4个开路检查通道的滤波器 */

static uint16_t eb4a4d_read_open_circuit_channel(uint8_t channel)
{
    if (channel >= 4)
        return 0;

    uint8_t dma_index = 0;

    for (int i = 0; i < 4; i++)
    {
        if (eb4a4d_config.ad_enable & (1 << i))
        {
            dma_index++;
        }
    }

    dma_index += channel;

    if (dma_index >= 8)
        return 0;

    return adc_dma_buffer[dma_index];
}

void eb4a4d_check_open_circuit(void)
{
    uint8_t new_status = 0x00;

    for (int i = 0; i < 4; i++)
    {
        if ((eb4a4d_config.da_enable & (1 << i)) &&
            (eb4a4d_config.da_mode[i] == 3 || eb4a4d_config.da_mode[i] == 4))
        {
            uint16_t oc_value = eb4a4d_read_open_circuit_channel(i);
            open_circuit_raw_values[i] = oc_value;

            /* 2V对应的ADC值：2V / 3.3V * 4095 ≈ 2482 */
            /*2400 (约1.93V) */
            if (oc_value > 2400)
            {
                new_status |= (1 << i); /* 开路 */
            }
            else
            {
                new_status &= ~(1 << i); /* 正常 */
            }
        }
        else
        {
            /* 非电流模式或通道禁用，清除开路状态 */
            new_status &= ~(1 << i);
        }
    }

    open_circuit_status = new_status;
}

uint8_t eb4a4d_get_open_circuit_status(void)
{
    return open_circuit_status;
}

uint16_t *eb4a4d_get_open_circuit_raw_values(void)
{
    return open_circuit_raw_values;
}

uint16_t *eb4a4d_get_open_circuit_filtered_values(void)
{
    return open_circuit_filtered_values;
}

void eb4a4d_update_open_circuit_data(void)
{
    for (int i = 0; i < 4; i++)
    {
        uint16_t oc_value = eb4a4d_read_open_circuit_channel(i);
        open_circuit_raw_values[i] = oc_value;

        ad_filter_t *filter = &open_circuit_filters[i];

        if (filter->count >= FILTER_BUFFER_SIZE)
        {
            filter->sum -= filter->buffer[filter->index];
        }
        else
        {
            filter->count++;
        }
        filter->buffer[filter->index] = oc_value;
        filter->sum += oc_value;
        filter->index = (filter->index + 1) % FILTER_BUFFER_SIZE;
    }
}

void eb4a4d_update_open_circuit_updata(void)
{
    uint8_t new_status = 0x00;
    for (int i = 0; i < 4; i++)
    {

        ad_filter_t *filter = &open_circuit_filters[i];
        if (bsp_get_tick() - filter->last_fliter_time < 50)
            continue;
        filter->last_fliter_time = bsp_get_tick();
        /* 计算平均值 */
        if (filter->count > 0)
        {
            filter->filtered_value = (uint16_t)(filter->sum / filter->count);
        }
        else
        {
            filter->filtered_value = 0;
        }

        if ((eb4a4d_config.da_enable & (1 << i)) &&
            (eb4a4d_config.da_mode[i] == 3 || eb4a4d_config.da_mode[i] == 4))
        {
            if (open_circuit_filtered_values[i] > 2400) /*2400 理论上约等于 1.93V*/
            {
                new_status |= (1 << i); /* 开路 */
            }
            else
            {
                new_status &= ~(1 << i);
            }
        }
        else
        {
            new_status &= ~(1 << i);
        }
    }
    open_circuit_status = new_status;
}
