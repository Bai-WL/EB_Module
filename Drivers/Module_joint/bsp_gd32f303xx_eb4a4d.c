#include <string.h>

#include "bsp_gd32f303xx_module.h"
#include "gd32f30x_compat.h"
#include "gd32f50x_adc.h"
#include "gd32f50x_dac.h"
#include "gd32f50x_dma.h"
#include "gd32f50x_gpio.h"
#include "gd32f50x_rcu.h"
#include "gd32f50x_timer.h"

#define EB4A4D_ADC_MAX_COUNT 4095U
#define EB4A4D_PWM_MAX_COUNT 4095U
#define EB4A4D_ADC_VREF_MV 3300U
#define EB4A4D_CHANNEL_COUNT 4U
#define EB4A4D_ADC_DMA_CHANNELS_MAX 9U
#define EB4A4D_VREFINT_DMA_INDEX 8U
#define EB4A4D_VREFINT_CAL_ADDR ((uint32_t)0x1FFFF7FCU)
#define EB4A4D_VDDA_MIN_MV 2500U
#define EB4A4D_VDDA_MAX_MV 3600U

/* 原理图：AD电压输入 24K/11K 分压；AD电流输入 249R 采样后同样分压。 */
#define EB4A4D_AD_VOLT_10V_COUNT 3901U
#define EB4A4D_AD_VOLT_5V_COUNT 1950U
#define EB4A4D_AD_VOLT_1V_COUNT 390U
#define EB4A4D_AD_CURR_20MA_COUNT 1942U
#define EB4A4D_AD_CURR_4MA_COUNT 388U

/* 原理图手写标注：电流输出 = VDD * DUTY / 130，VDD 按 3.3V PWM 滤波电压计算。 */
#define EB4A4D_DA_VOLT_10V_PWM 1614U
#define EB4A4D_DA_VOLT_5V_PWM 807U
#define EB4A4D_DA_VOLT_1V_PWM 161U
#define EB4A4D_DA_CURR_20MA_PWM 3227U
#define EB4A4D_DA_CURR_4MA_PWM 645U

/* 原理图：DA电流输出开路检测 > 1.6V。 */
#define EB4A4D_OPEN_CIRCUIT_THRESHOLD_MV 1600U

#define EB4A4D_PARAM_AD_ENABLE 0U
#define EB4A4D_PARAM_AD_MODE 1U
#define EB4A4D_PARAM_AD_UPPER_LIMIT 5U
#define EB4A4D_PARAM_AD_OFFSET 13U
#define EB4A4D_PARAM_AD_FILTER_TIME 17U
#define EB4A4D_PARAM_DA_MODE 21U
#define EB4A4D_PARAM_DA_UPPER_LIMIT 25U
#define EB4A4D_PARAM_DA_ENABLE 33U
#define EB4A4D_PARAM_DA_STOP_CONFIG 34U
#define EB4A4D_PARAM_DA_STOP_VALUE 35U
#define EB4A4D_MODE_MAX 4U
#define EB4A4D_LIMIT_MIN 100U
#define EB4A4D_LIMIT_MAX 30000U
#define EB4A4D_FILTER_TIME_MIN 1U
#define EB4A4D_FILTER_TIME_MAX 50U

/* EB4A4D模块配置结构体 */
typedef struct {
    /* AD通道配置 */
    uint8_t ad_enable;                             /* AD0~AD3通道使能 (bit0~3) */
    uint8_t ad_mode[EB4A4D_CHANNEL_COUNT];         /* AD0~AD3工作模式 */
    uint16_t ad_upper_limit[EB4A4D_CHANNEL_COUNT]; /* AD0~AD3检测上限 (100~30000) */
    int8_t ad_offset[EB4A4D_CHANNEL_COUNT];        /* AD0~AD3偏移数值修正 (-128~127) */
    uint8_t ad_filter_time[EB4A4D_CHANNEL_COUNT];  /* AD0~AD3采样滤波时间 (1~50ms) */

    /* DA通道配置 */
    uint8_t da_enable;                             /* DA0~DA3通道使能 (bit0~3) */
    uint8_t da_mode[EB4A4D_CHANNEL_COUNT];         /* DA0~DA3工作模式 */
    uint16_t da_upper_limit[EB4A4D_CHANNEL_COUNT]; /* DA0~DA3输出上限 (100~30000) */
    uint8_t da_stop_config;                        /* 停止时DA0~DA3输出设置 (bit0~3) */
    uint16_t da_stop_value[EB4A4D_CHANNEL_COUNT];  /* 停止时DA0~DA3输出设定值 */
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

/* DMA最大9个通道：4个AD通道 + 4个开路检查通道 + VREFINT */
static uint16_t adc_dma_buffer[EB4A4D_ADC_DMA_CHANNELS_MAX] = {0};
static uint8_t adc_dma_channel_count = EB4A4D_ADC_DMA_CHANNELS_MAX;
static uint8_t vrefint_dma_index = EB4A4D_VREFINT_DMA_INDEX;
static uint16_t vdda_mv = EB4A4D_ADC_VREF_MV;

/* AD输入数据 */
static uint16_t ad_raw_values[EB4A4D_CHANNEL_COUNT] = {0}; /* 原始ADC值 */
static uint16_t ad_filtered_values[EB4A4D_CHANNEL_COUNT] = {
    0}; /* 滤波后的ADC值(修正后且对应上限后的值)*/

/* 滤波缓冲区大小 */
#define FILTER_BUFFER_SIZE 64

typedef struct {
    uint16_t buffer[FILTER_BUFFER_SIZE]; /* 滤波缓冲区 */
    uint8_t index;                       /* 当前写入索引 */
    uint8_t count;                       /* 有效数据计数 */
    uint32_t sum;                        /* 缓冲区数据总和 */
    uint16_t filtered_value;             /* 滤波后的值 */
    uint32_t last_fliter_time;           /* 上一次滤波时间 */
} ad_filter_t;

typedef struct {
    uint16_t down;
    uint16_t up;
} eb4a4d_range_t;

static ad_filter_t ad_filters[EB4A4D_CHANNEL_COUNT] = {0}; /* 4个AD通道的滤波器 */

/* 输出数据缓冲区 */
static uint16_t da_values[EB4A4D_CHANNEL_COUNT] = {0};
static uint16_t da_output_cache[EB4A4D_CHANNEL_COUNT] = {0};
static uint16_t da_output_vdda_cache[EB4A4D_CHANNEL_COUNT] = {0};
static uint8_t da_output_cache_valid[EB4A4D_CHANNEL_COUNT] = {0};

static void eb4a4d_adc_init(void);
static void eb4a4d_dac_init(void);
static uint16_t eb4a4d_read_adc_channel(uint8_t channel);
static void eb4a4d_force_dac_channel_zero(uint8_t channel);
static void eb4a4d_write_dac_channel(uint8_t channel, uint16_t value);
static void eb4a4d_invalidate_output_cache(void);
static void eb4a4d_update_hardware_config(void);
static uint16_t eb4a4d_scale_count_by_vdda(uint16_t count_at_3300mv);
static uint16_t eb4a4d_scale_pwm_by_vdda(uint16_t pwm_at_3300mv);
static uint16_t eb4a4d_mv_to_adc_count(uint16_t mv);
static void eb4a4d_update_vdda_data(void);
static eb4a4d_range_t eb4a4d_get_ad_range(uint8_t mode);
static eb4a4d_range_t eb4a4d_get_da_range(uint8_t mode);
static uint16_t eb4a4d_map_adc_to_process_value(uint16_t adc_value, uint8_t mode,
                                                uint16_t upper_limit);
static uint16_t eb4a4d_map_process_value_to_pwm(uint16_t value, uint8_t mode, uint16_t upper_limit);
static uint16_t eb4a4d_parse_u16_le(const uint8_t* data);
static uint16_t eb4a4d_filter_push(ad_filter_t* filter, uint16_t raw_value);
static void eb4a4d_set_dac_mode_pin(uint8_t channel, FlagStatus voltage_mode);
static void eb4a4d_set_dac_pwm(uint8_t channel, uint16_t pwm_value);
static FlagStatus eb4a4d_ad_mode_is_current(uint8_t mode);
static FlagStatus eb4a4d_da_mode_is_current(uint8_t mode);
void bsp_ad_input_filter_date(void);
void bsp_ad_input_filter_update(void);
void eb4a4d_update_open_circuit_data(void);
void eb4a4d_update_open_circuit_updata(void);
void eb4a4d_unused_pins_init(void);

/* EB4A4D模块接口实例 */
static module_interface_t eb4a4d_interface = {
    /* 模块基本信息 */
    .module_id_low = 0x44,  /* EB4A4D module ID 低位 */
    .module_id_high = 0x20, /* EB4A4D module ID 高位 (0x0200) */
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

void eb4a4d_module_init(void) {
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_GPIOC);

    rcu_periph_clock_enable(RCU_ADC0);
    rcu_adc_clock_config(RCU_CKADC_CKAHB_DIV20);

    // rcu_periph_clock_enable(RCU_DAC); 不使用该硬件DAC

    /* 模拟输入引脚 PA0-PA3 作为ADC输入 */
    gpio_init(GPIOA, GPIO_MODE_AIN, GPIO_OSPEED_50MHZ,
              GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3);

    /* 开路检查引脚 PA4-PA7 作为ADC输入 */
    gpio_init(GPIOA, GPIO_MODE_AIN, GPIO_OSPEED_50MHZ,
              GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7);

    /* PWM输出引脚 PB8-PB11 */
    gpio_init(GPIOB, GPIO_MODE_AF_PP, GPIO_OSPEED_50MHZ,
              GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11);
    gpio_af_set(GPIOB, GPIO_AF_2, GPIO_PIN_8 | GPIO_PIN_9);   /* PB8/PB9: TIMER3_CH2/CH3 */
    gpio_af_set(GPIOB, GPIO_AF_0, GPIO_PIN_10 | GPIO_PIN_11); /* PB10/PB11: TIMER1_CH2/CH3 */

    /* AD通道选择控制引脚 PB12-PB15 */
    gpio_init(GPIOB, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ,
              GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);

    /* DA通道选择控制引脚 PB9-PB15-PC14-PC15 */
    gpio_init(GPIOA, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_15 | GPIO_PIN_9);
    gpio_init(GPIOC, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, GPIO_PIN_15 | GPIO_PIN_14);

    eb4a4d_adc_init();

    eb4a4d_dac_init();

    eb4a4d_unused_pins_init();
}

void eb4a4d_process_app_params(uint8_t* params) {
    if (params == NULL) return;

    /* EB4A4D有43个应用参数(byte0~byte42) */

    eb4a4d_config.ad_enable = params[EB4A4D_PARAM_AD_ENABLE] & 0x0F;

    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        uint8_t mode = params[EB4A4D_PARAM_AD_MODE + i];
        if (mode <= EB4A4D_MODE_MAX) {
            eb4a4d_config.ad_mode[i] = mode;
        }
    }

    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        uint16_t limit = eb4a4d_parse_u16_le(&params[EB4A4D_PARAM_AD_UPPER_LIMIT + i * 2]);
        if (limit >= EB4A4D_LIMIT_MIN && limit <= EB4A4D_LIMIT_MAX) {
            eb4a4d_config.ad_upper_limit[i] = limit;
        }
    }

    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        eb4a4d_config.ad_offset[i] = (int8_t)params[EB4A4D_PARAM_AD_OFFSET + i];
    }

    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        uint8_t filter_time = params[EB4A4D_PARAM_AD_FILTER_TIME + i];
        if (filter_time >= EB4A4D_FILTER_TIME_MIN && filter_time <= EB4A4D_FILTER_TIME_MAX) {
            eb4a4d_config.ad_filter_time[i] = filter_time;
        }
    }

    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        uint8_t mode = params[EB4A4D_PARAM_DA_MODE + i];
        if (mode <= EB4A4D_MODE_MAX) {
            eb4a4d_config.da_mode[i] = mode;
        }
    }

    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        uint16_t limit = eb4a4d_parse_u16_le(&params[EB4A4D_PARAM_DA_UPPER_LIMIT + i * 2]);
        if (limit >= EB4A4D_LIMIT_MIN && limit <= EB4A4D_LIMIT_MAX) {
            eb4a4d_config.da_upper_limit[i] = limit;
        }
    }

    eb4a4d_config.da_enable = params[EB4A4D_PARAM_DA_ENABLE] & 0x0F;

    eb4a4d_config.da_stop_config = params[EB4A4D_PARAM_DA_STOP_CONFIG] & 0x0F;

    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        uint16_t value = eb4a4d_parse_u16_le(&params[EB4A4D_PARAM_DA_STOP_VALUE + i * 2]);
        if (value <= eb4a4d_config.da_upper_limit[i]) {
            eb4a4d_config.da_stop_value[i] = value;
        }
    }
    eb4a4d_update_hardware_config();
    eb4a4d_invalidate_output_cache();
}

/* 读取4个AD通道 */
uint16_t* eb4a4d_read_inputs(void) {
    return ad_filtered_values;
}

/* 写入4个DA通道*/
void eb4a4d_write_outputs(uint8_t* outputs) {
    if (outputs == NULL) return;
    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        uint16_t value = 0;

        if (eb4a4d_config.da_enable & (1 << i)) {
            value = eb4a4d_parse_u16_le(&outputs[i * 2]);
            if (value > eb4a4d_config.da_upper_limit[i]) {
                value = eb4a4d_config.da_upper_limit[i];
            }
        }

        if (!da_output_cache_valid[i] || value != da_output_cache[i] ||
            vdda_mv != da_output_vdda_cache[i]) {
            da_values[i] = value;
            eb4a4d_write_dac_channel(i, value);
            da_output_cache[i] = value;
            da_output_vdda_cache[i] = vdda_mv;
            da_output_cache_valid[i] = 1;
        }
    }
}

/* 处理停止状态 */
void eb4a4d_handle_stop_state(void) {
    /* 根据停止配置处理DA输出 */
    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        if (eb4a4d_config.da_enable & (1 << i)) {
            if (eb4a4d_config.da_stop_config & (1 << i)) {
                continue;
            }

            /* bit=0: 按设定值输出 */
            uint16_t stop_value = eb4a4d_config.da_stop_value[i];

            if (stop_value > eb4a4d_config.da_upper_limit[i]) {
                stop_value = eb4a4d_config.da_upper_limit[i];
            }

            if (!da_output_cache_valid[i] || stop_value != da_output_cache[i] ||
                vdda_mv != da_output_vdda_cache[i]) {
                da_values[i] = stop_value;
                eb4a4d_write_dac_channel(i, stop_value);
                da_output_cache[i] = stop_value;
                da_output_vdda_cache[i] = vdda_mv;
                da_output_cache_valid[i] = 1;
            }
        }
    }
}

void eb4a4d_handle_safe_state(void) {
    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        da_values[i] = 0;
        eb4a4d_force_dac_channel_zero(i);
        eb4a4d_set_dac_mode_pin(i, SET);
        da_output_cache[i] = 0;
        da_output_vdda_cache[i] = vdda_mv;
        da_output_cache_valid[i] = 1;
    }
}

uint8_t eb4a4d_get_input_data_length(void) {
    return 8;
}

uint8_t eb4a4d_get_output_data_length(void) {
    return 8;
}

const module_interface_t* eb4a4d_get_interface(void) {
    return &eb4a4d_interface;
}

static uint16_t eb4a4d_parse_u16_le(const uint8_t* data) {
    return ((uint16_t)data[1] << 8) | data[0];
}

static void eb4a4d_adc_reconfig_channels(void) {
    const uint8_t adc_channels[EB4A4D_ADC_DMA_CHANNELS_MAX] = {
        ADC_CHANNEL_0, ADC_CHANNEL_1, ADC_CHANNEL_2, ADC_CHANNEL_3, ADC_CHANNEL_4,
        ADC_CHANNEL_5, ADC_CHANNEL_6, ADC_CHANNEL_7, ADC_CHANNEL_17};

    adc_dma_channel_count = EB4A4D_ADC_DMA_CHANNELS_MAX;
    vrefint_dma_index = EB4A4D_VREFINT_DMA_INDEX;

    adc_channel_length_config(ADC0, ADC_REGULAR_CHANNEL, EB4A4D_ADC_DMA_CHANNELS_MAX);

    /* 固定扫描：AD0~AD3 + DA0_IN~DA3_IN + VREFINT，运行时参数不重配ADC/DMA。 */
    for (uint8_t i = 0; i < EB4A4D_ADC_DMA_CHANNELS_MAX; i++) {
        adc_regular_channel_config(ADC0, i, adc_channels[i], ADC_SAMPLETIME_239POINT5);
    }
}

static void eb4a4d_adc_dma_init(void) {
    dma_parameter_struct dma_init_struct;

    rcu_periph_clock_enable(RCU_DMA0);
    rcu_periph_clock_enable(RCU_DMAMUX);

    /* 初始化DMA通道0（ADC0使用DMA0通道0） */
    dma_deinit(DMA0, DMA_CH0);
    dma_struct_para_init(&dma_init_struct);

    dma_init_struct.periph_addr = (uint32_t)&ADC_RDATA(ADC0); /* 外设地址：ADC数据寄存器 */
    dma_init_struct.memory_addr = (uint32_t)adc_dma_buffer;   /* 内存地址：DMA缓冲区 */
    dma_init_struct.direction = DMA_PERIPHERAL_TO_MEMORY;     /* 传输方向：外设到内存 */
    dma_init_struct.number =
        EB4A4D_ADC_DMA_CHANNELS_MAX; /* 最多9个通道（4个AD + 4个开路检查 + VREFINT） */
    dma_init_struct.periph_inc = DMA_PERIPH_INCREASE_DISABLE;  /* 外设地址不递增 */
    dma_init_struct.memory_inc = DMA_MEMORY_INCREASE_ENABLE;   /* 内存地址递增 */
    dma_init_struct.periph_width = DMA_PERIPHERAL_WIDTH_16BIT; /* 外设数据宽度：16位 */
    dma_init_struct.memory_width = DMA_MEMORY_WIDTH_16BIT;     /* 内存数据宽度：16位 */
    dma_init_struct.priority = DMA_PRIORITY_HIGH;              /* 优先级：高 */
    dma_init_struct.request = DMA_REQUEST_ADC0_ROUTINE;        /* DMAMUX请求源：ADC0规则转换 */

    dma_init(DMA0, DMA_CH0, &dma_init_struct);

    /* 使能DMA循环模式 */
    dma_circulation_enable(DMA0, DMA_CH0);

    /* 使能DMA通道 */
    dma_channel_enable(DMA0, DMA_CH0);
}

static void eb4a4d_adc_init(void) {
    /* 初始化ADC */
    adc_deinit(ADC0);
    adc_mode_config(ADC_MODE_FREE);                                 /* 独立模式 */
    adc_special_function_config(ADC0, ADC_SCAN_MODE, ENABLE);       /* 扫描模式 */
    adc_special_function_config(ADC0, ADC_CONTINUOUS_MODE, ENABLE); /* 连续转换模式 */
    adc_data_alignment_config(ADC0, ADC_DATAALIGN_RIGHT);           /* 右对齐 */
    adc_resolution_config(ADC0, ADC_RESOLUTION_12B);                /* 12位分辨率 */
    adc_internal_channel_config(ADC_CHANNEL_INTERNAL_VREFINT, ENABLE);

    /* 默认所有通道都使能 */
    eb4a4d_adc_reconfig_channels();

    adc_external_trigger_config(ADC0, ADC_REGULAR_CHANNEL, EXTERNAL_TRIGGER_DISABLE);

    /* 初始化DMA */
    eb4a4d_adc_dma_init();

    adc_dma_mode_enable(ADC0);

    /* 使能ADC */
    adc_enable(ADC0);
    // adc_calibration_enable(ADC0);

    /* 短暂延时等待校准完成 */
    for (volatile uint32_t i = 0; i < 10000; i++);

    /* 启动ADC转换 */
    adc_software_trigger_enable(ADC0, ADC_REGULAR_CHANNEL);
}

static void eb4a4d_dac_init(void) {
    timer_parameter_struct timer_initpara;
    timer_oc_parameter_struct timer_ocinitpara;

    rcu_periph_clock_enable(RCU_AF);

    rcu_periph_clock_enable(RCU_TIMER3);
    timer_deinit(TIMER3);
    timer_struct_para_init(&timer_initpara);

    timer_initpara.prescaler = 1;                       /* 预分频值 */
    timer_initpara.alignedmode = TIMER_COUNTER_EDGE;    /* 边沿对齐模式 */
    timer_initpara.counterdirection = TIMER_COUNTER_UP; /* 向上计数 */
    timer_initpara.period = 4095;                       /* 周期值，12位分辨率 */
    timer_initpara.clockdivision = TIMER_CKDIV_DIV1;    /* 时钟分频 */
    timer_initpara.repetitioncounter = 0;               /* 重复计数器 */

    timer_init(TIMER3, &timer_initpara);

    timer_channel_output_struct_para_init(&timer_ocinitpara);

    for (int i = 2; i <= 3; i++) {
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

    timer_initpara.prescaler = 1;
    timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
    timer_initpara.counterdirection = TIMER_COUNTER_UP;
    timer_initpara.period = 4095;
    timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
    timer_initpara.repetitioncounter = 0;

    timer_init(TIMER1, &timer_initpara);

    timer_channel_output_struct_para_init(&timer_ocinitpara);

    for (int i = 2; i <= 3; i++) {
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

static uint16_t eb4a4d_filter_push(ad_filter_t* filter, uint16_t raw_value) {
    if (filter->count >= FILTER_BUFFER_SIZE) {
        filter->sum -= filter->buffer[filter->index];
    } else {
        filter->count++;
    }
    filter->buffer[filter->index] = raw_value;
    filter->sum += raw_value;

    filter->index = (filter->index + 1) % FILTER_BUFFER_SIZE;

    return (uint16_t)(filter->sum / filter->count);
}

static uint16_t eb4a4d_scale_count_by_vdda(uint16_t count_at_3300mv) {
    uint32_t scaled_count;

    if (vdda_mv == 0) {
        return count_at_3300mv;
    }

    scaled_count = ((uint32_t)count_at_3300mv * EB4A4D_ADC_VREF_MV) / vdda_mv;
    if (scaled_count > EB4A4D_ADC_MAX_COUNT) {
        scaled_count = EB4A4D_ADC_MAX_COUNT;
    }

    return (uint16_t)scaled_count;
}

static uint16_t eb4a4d_scale_pwm_by_vdda(uint16_t pwm_at_3300mv) {
    uint32_t scaled_pwm;

    if (vdda_mv == 0) {
        return pwm_at_3300mv;
    }

    scaled_pwm = ((uint32_t)pwm_at_3300mv * EB4A4D_ADC_VREF_MV) / vdda_mv;
    if (scaled_pwm > EB4A4D_PWM_MAX_COUNT) {
        scaled_pwm = EB4A4D_PWM_MAX_COUNT;
    }

    return (uint16_t)scaled_pwm;
}

static uint16_t eb4a4d_mv_to_adc_count(uint16_t mv) {
    uint32_t adc_count;

    if (vdda_mv == 0) {
        return (uint16_t)(((uint32_t)mv * EB4A4D_ADC_MAX_COUNT) / EB4A4D_ADC_VREF_MV);
    }

    adc_count = ((uint32_t)mv * EB4A4D_ADC_MAX_COUNT) / vdda_mv;
    if (adc_count > EB4A4D_ADC_MAX_COUNT) {
        adc_count = EB4A4D_ADC_MAX_COUNT;
    }

    return (uint16_t)adc_count;
}

static void eb4a4d_update_vdda_data(void) {
    uint16_t vrefint_raw;
    uint16_t vrefint_cal = (*(const uint16_t*)EB4A4D_VREFINT_CAL_ADDR) & 0x0FFFU;
    uint32_t measured_vdda_mv;

    if (vrefint_dma_index >= adc_dma_channel_count) {
        return;
    }

    vrefint_raw = adc_dma_buffer[vrefint_dma_index] & 0x0FFFU;
    if (vrefint_raw == 0 || vrefint_cal == 0 || vrefint_cal == 0x0FFFU) {
        return;
    }

    measured_vdda_mv = ((uint32_t)EB4A4D_ADC_VREF_MV * vrefint_cal) / vrefint_raw;
    if (measured_vdda_mv < EB4A4D_VDDA_MIN_MV || measured_vdda_mv > EB4A4D_VDDA_MAX_MV) {
        return;
    }

    vdda_mv = (uint16_t)(((uint32_t)vdda_mv * 15U + measured_vdda_mv + 8U) / 16U);
}

static eb4a4d_range_t eb4a4d_get_ad_range(uint8_t mode) {
    eb4a4d_range_t range = {0, 0};

    switch (mode) {
    case 0: /* 4~20mA */
        range.down = eb4a4d_scale_count_by_vdda(EB4A4D_AD_CURR_4MA_COUNT);
        range.up = eb4a4d_scale_count_by_vdda(EB4A4D_AD_CURR_20MA_COUNT);
        break;
    case 1: /* 0~20mA */
        range.up = eb4a4d_scale_count_by_vdda(EB4A4D_AD_CURR_20MA_COUNT);
        break;
    case 2: /* 0~10V */
        range.up = eb4a4d_scale_count_by_vdda(EB4A4D_AD_VOLT_10V_COUNT);
        break;
    case 3: /* 0~5V */
        range.up = eb4a4d_scale_count_by_vdda(EB4A4D_AD_VOLT_5V_COUNT);
        break;
    case 4: /* 1~5V */
        range.down = eb4a4d_scale_count_by_vdda(EB4A4D_AD_VOLT_1V_COUNT);
        range.up = eb4a4d_scale_count_by_vdda(EB4A4D_AD_VOLT_5V_COUNT);
        break;
    default:
        break;
    }

    return range;
}

static eb4a4d_range_t eb4a4d_get_da_range(uint8_t mode) {
    eb4a4d_range_t range = {0, 0};

    switch (mode) {
    case 0: /* 0~10V */
        range.up = eb4a4d_scale_pwm_by_vdda(EB4A4D_DA_VOLT_10V_PWM);
        break;
    case 1: /* 0~5V */
        range.up = eb4a4d_scale_pwm_by_vdda(EB4A4D_DA_VOLT_5V_PWM);
        break;
    case 2: /* 1~5V */
        range.down = eb4a4d_scale_pwm_by_vdda(EB4A4D_DA_VOLT_1V_PWM);
        range.up = eb4a4d_scale_pwm_by_vdda(EB4A4D_DA_VOLT_5V_PWM);
        break;
    case 3: /* 0~20mA */
        range.up = eb4a4d_scale_pwm_by_vdda(EB4A4D_DA_CURR_20MA_PWM);
        break;
    case 4: /* 4~20mA */
        range.down = eb4a4d_scale_pwm_by_vdda(EB4A4D_DA_CURR_4MA_PWM);
        range.up = eb4a4d_scale_pwm_by_vdda(EB4A4D_DA_CURR_20MA_PWM);
        break;
    default:
        break;
    }

    return range;
}

static uint16_t eb4a4d_map_adc_to_process_value(uint16_t adc_value, uint8_t mode,
                                                uint16_t upper_limit) {
    eb4a4d_range_t range = eb4a4d_get_ad_range(mode);

    if (upper_limit == 0 || range.up <= range.down) {
        return 0;
    }

    if (adc_value < range.down) {
        adc_value = range.down;
    }
    if (adc_value > range.up) {
        adc_value = range.up;
    }

    return (uint16_t)(((uint32_t)(adc_value - range.down) * upper_limit) / (range.up - range.down));
}

static uint16_t eb4a4d_map_process_value_to_pwm(uint16_t value, uint8_t mode,
                                                uint16_t upper_limit) {
    eb4a4d_range_t range = eb4a4d_get_da_range(mode);

    if (upper_limit == 0 || range.up <= range.down) {
        return 0;
    }

    if (value > upper_limit) {
        value = upper_limit;
    }

    return (uint16_t)(((uint32_t)value * (range.up - range.down)) / upper_limit + range.down);
}

void bsp_ad_input_filter_date(void) {
    eb4a4d_update_vdda_data();

    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        if (eb4a4d_config.ad_enable & (1 << i)) {
            uint16_t raw_value = eb4a4d_read_adc_channel(i);
            ad_raw_values[i] = raw_value;
            eb4a4d_filter_push(&ad_filters[i], raw_value);
        } else {
            ad_raw_values[i] = 0;
            ad_filtered_values[i] = 0;
        }
    }
    eb4a4d_update_open_circuit_data();
}

void bsp_ad_input_filter_update(void) {
    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        if (eb4a4d_config.ad_enable & (1 << i)) {
            ad_filter_t* filter = &ad_filters[i];
            if (bsp_get_tick() - filter->last_fliter_time < eb4a4d_config.ad_filter_time[i])
                continue;
            filter->last_fliter_time = bsp_get_tick();
            /* 计算平均值 */
            if (filter->count > 0) {
                filter->filtered_value = (uint16_t)(filter->sum / filter->count);
            } else {
                filter->filtered_value = 0;
            }

            uint16_t processed_value = eb4a4d_map_adc_to_process_value(
                filter->filtered_value, eb4a4d_config.ad_mode[i], eb4a4d_config.ad_upper_limit[i]);
            int32_t corrected_value = (int32_t)processed_value + eb4a4d_config.ad_offset[i];
            if (corrected_value < 0) corrected_value = 0;
            if (corrected_value > 65535) corrected_value = 65535;

            ad_filtered_values[i] = (uint16_t)corrected_value;
        } else {
            ad_filtered_values[i] = 0;
        }
    }

    eb4a4d_update_open_circuit_updata(); /*开路检测滤波处理*/
}
static uint16_t eb4a4d_read_adc_channel(uint8_t channel) {
    if (channel >= EB4A4D_CHANNEL_COUNT) {
        return 0;
    }
    return adc_dma_buffer[channel];
}

static void eb4a4d_invalidate_output_cache(void) {
    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        da_output_cache_valid[i] = 0;
    }
}

static void eb4a4d_write_dac_channel(uint8_t channel, uint16_t value) {
    if (channel >= EB4A4D_CHANNEL_COUNT) return;

    if (!(eb4a4d_config.da_enable & (1 << channel))) {
        eb4a4d_force_dac_channel_zero(channel);
        return;
    }

    uint32_t pwm_value = 0;

    pwm_value = eb4a4d_map_process_value_to_pwm(value, eb4a4d_config.da_mode[channel],
                                                eb4a4d_config.da_upper_limit[channel]);
    if (pwm_value > EB4A4D_PWM_MAX_COUNT) pwm_value = EB4A4D_PWM_MAX_COUNT;

    eb4a4d_set_dac_pwm(channel, (uint16_t)pwm_value);
}

static void eb4a4d_force_dac_channel_zero(uint8_t channel) {
    eb4a4d_set_dac_pwm(channel, 0);
}

static void eb4a4d_set_dac_pwm(uint8_t channel, uint16_t pwm_value) {
    switch (channel) {
    case 0:
        timer_channel_output_pulse_value_config(TIMER3, TIMER_CH_2, pwm_value);
        break;
    case 1:
        timer_channel_output_pulse_value_config(TIMER3, TIMER_CH_3, pwm_value);
        break;
    case 2:
        if (pwm_value) {
            __NOP();
        }
        timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_2, pwm_value);
        break;
    case 3:
        timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_3, pwm_value);
        break;
    default:
        break;
    }
}

static FlagStatus eb4a4d_ad_mode_is_current(uint8_t mode) {
    return (mode == 0 || mode == 1) ? SET : RESET;
}

static FlagStatus eb4a4d_da_mode_is_current(uint8_t mode) {
    return (mode == 3 || mode == 4) ? SET : RESET;
}

static void eb4a4d_set_dac_mode_pin(uint8_t channel, FlagStatus voltage_mode) {
    const uint32_t ports[EB4A4D_CHANNEL_COUNT] = {GPIOC, GPIOC, GPIOA, GPIOA};
    const uint16_t pins[EB4A4D_CHANNEL_COUNT] = {GPIO_PIN_14, GPIO_PIN_15, GPIO_PIN_9, GPIO_PIN_15};

    if (channel >= EB4A4D_CHANNEL_COUNT) {
        return;
    }

    if (voltage_mode == SET) {
        gpio_bit_set(ports[channel], pins[channel]);
    } else {
        gpio_bit_reset(ports[channel], pins[channel]);
    }
}

static void eb4a4d_update_hardware_config(void) {
    const uint16_t ad_mode_pins[EB4A4D_CHANNEL_COUNT] = {GPIO_PIN_12, GPIO_PIN_13, GPIO_PIN_14,
                                                         GPIO_PIN_15};

    /* 配置AD通道选择控制引脚 (PB12-PB15) */
    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        if ((eb4a4d_config.ad_enable & (1 << i)) &&
            eb4a4d_ad_mode_is_current(eb4a4d_config.ad_mode[i]) == SET) {
            gpio_bit_set(GPIOB, ad_mode_pins[i]);
        } else {
            gpio_bit_reset(GPIOB, ad_mode_pins[i]);
        }
    }

    /* 配置DA通道选择控制引脚 (PC14, PC15, PA9,PA15) */
    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        if (eb4a4d_config.da_enable & (1 << i)) {
            eb4a4d_set_dac_mode_pin(
                i, eb4a4d_da_mode_is_current(eb4a4d_config.da_mode[i]) == SET ? RESET : SET);
        } else {
            /* 默认电压 */
            da_values[i] = 0;
            eb4a4d_write_dac_channel(i, 0);
            eb4a4d_set_dac_mode_pin(i, SET);
        }
    }
}

void eb4a4d_unused_pins_init(void) {
    return;
}

uint8_t eb4a4d_get_enable_state(void) {
    uint8_t state = eb4a4d_config.ad_enable | eb4a4d_config.da_enable << 4;
    return state;
}

static uint8_t open_circuit_status = 0x00; /* bit0~3对应DA0~DA3开路状态: 0正常, 1开路 */
static uint16_t open_circuit_raw_values[EB4A4D_CHANNEL_COUNT] = {0};      /* 开路检查ADC原始值 */
static uint16_t open_circuit_filtered_values[EB4A4D_CHANNEL_COUNT] = {0}; /* 开路检查ADC滤波后值 */
static ad_filter_t open_circuit_filters[EB4A4D_CHANNEL_COUNT] = {0}; /* 4个开路检查通道的滤波器 */

static uint16_t eb4a4d_read_open_circuit_channel(uint8_t channel) {
    if (channel >= EB4A4D_CHANNEL_COUNT) return 0;

    return adc_dma_buffer[EB4A4D_CHANNEL_COUNT + channel];
}

void eb4a4d_check_open_circuit(void) {
    uint8_t new_status = 0x00;

    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        if ((eb4a4d_config.da_enable & (1 << i)) &&
            eb4a4d_da_mode_is_current(eb4a4d_config.da_mode[i]) == SET) {
            uint16_t oc_value = eb4a4d_read_open_circuit_channel(i);
            open_circuit_raw_values[i] = oc_value;

            if (oc_value > eb4a4d_mv_to_adc_count(EB4A4D_OPEN_CIRCUIT_THRESHOLD_MV)) {
                new_status |= (1 << i); /* 开路 */
            } else {
                new_status &= ~(1 << i); /* 正常 */
            }
        } else {
            /* 非电流模式或通道禁用，清除开路状态 */
            new_status &= ~(1 << i);
        }
    }

    open_circuit_status = new_status;
}

uint8_t eb4a4d_get_open_circuit_status(void) {
    return open_circuit_status;
}

uint16_t* eb4a4d_get_open_circuit_raw_values(void) {
    return open_circuit_raw_values;
}

uint16_t* eb4a4d_get_open_circuit_filtered_values(void) {
    return open_circuit_filtered_values;
}

void eb4a4d_update_open_circuit_data(void) {
    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        uint16_t oc_value = eb4a4d_read_open_circuit_channel(i);
        open_circuit_raw_values[i] = oc_value;

        eb4a4d_filter_push(&open_circuit_filters[i], oc_value);
    }
}

void eb4a4d_update_open_circuit_updata(void) {
    uint8_t new_status = open_circuit_status;
    for (uint8_t i = 0; i < EB4A4D_CHANNEL_COUNT; i++) {
        ad_filter_t* filter = &open_circuit_filters[i];
        if (bsp_get_tick() - filter->last_fliter_time < 50) continue;
        filter->last_fliter_time = bsp_get_tick();
        /* 计算平均值 */
        if (filter->count > 0) {
            filter->filtered_value = (uint16_t)(filter->sum / filter->count);
        } else {
            filter->filtered_value = 0;
        }
        open_circuit_filtered_values[i] = filter->filtered_value;

        if ((eb4a4d_config.da_enable & (1 << i)) &&
            eb4a4d_da_mode_is_current(eb4a4d_config.da_mode[i]) == SET) {
            if (open_circuit_filtered_values[i] >
                eb4a4d_mv_to_adc_count(EB4A4D_OPEN_CIRCUIT_THRESHOLD_MV)) {
                new_status |= (1 << i); /* 开路 */
            } else {
                new_status &= ~(1 << i);
            }
        } else {
            new_status &= ~(1 << i);
        }
    }
    open_circuit_status = new_status;
}
