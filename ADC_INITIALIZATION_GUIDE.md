# GD32F303 ADC初始化详细方案

## 概述

本文档提供了GD32F303微控制器ADC模块的详细初始化方案，特别针对EB4A4D扩展模块（4个模拟输入通道）进行了优化。该方案考虑了扩展模块的实际需求，包括多通道扫描、连续转换、滤波处理等。

## 硬件引脚配置

根据GD32F303CCT6引脚功能分类表，EB4A4D模块使用以下引脚：

### 模拟输入引脚 (ADC通道)
- **PA0**: ADC0 输入通道0 (AD0)
- **PA1**: ADC0 输入通道1 (AD1)  
- **PA2**: ADC0 输入通道2 (AD2)
- **PA3**: ADC0 输入通道3 (AD3)

### 开路检查引脚
- **PA4**: DA0_IN (开路检查)
- **PA5**: DA1_IN (开路检查)
- **PA6**: DA2_IN (开路检查)
- **PA7**: DA3_IN (开路检查)

### AD通道选择控制引脚
- **PB12**: ADC0 选择输入类型0 (AD0模式选择)
- **PB13**: ADC0 选择输入类型1 (AD1模式选择)
- **PB14**: ADC0 选择输入类型2 (AD2模式选择)
- **PB15**: ADC0 选择输入类型3 (AD3模式选择)

### 显示控制引脚
- **PA8**: 置ON (显示控制)
- **PA10**: 显示RUN (运行状态显示)

### PWM输出引脚 (DA通道)
- **PB8**: PWM 通道0 (DA0输出)
- **PB9**: PWM 通道1 (DA1输出)
- **PB10**: PWM 通道2 (DA2输出)
- **PB11**: PWM 通道3 (DA3输出)

### DA通道选择控制引脚
- **PC14**: DAC选择输出类型0 (DA0模式选择)
- **PC15**: DAC选择输出类型1 (DA1模式选择)
- **PA9**: DAC选择输出类型2 (DA2模式选择)
- **PA15**: DAC选择输出类型3 (DA3模式选择)

## ADC初始化步骤

### 1. 复位ADC模块
```c
adc_deinit(ADC0);
```

### 2. 配置ADC工作模式
```c
adc_mode_config(ADC_MODE_FREE);  /* 独立模式 */
```

### 3. 配置ADC特殊功能
```c
/* 启用扫描模式 - 支持多通道自动扫描 */
adc_special_function_config(ADC0, ADC_SCAN_MODE, ENABLE);

/* 启用连续转换模式 - 自动连续转换 */
adc_special_function_config(ADC0, ADC_CONTINUOUS_MODE, ENABLE);
```

### 4. 配置ADC数据对齐方式
```c
adc_data_alignment_config(ADC0, ADC_DATAALIGN_RIGHT);  /* 右对齐 */
```

### 5. 配置ADC分辨率
```c
adc_resolution_config(ADC0, ADC_RESOLUTION_12B);  /* 12位分辨率 */
```

### 6. 配置ADC采样时间和通道
```c
/* 设置规则通道数量 */
adc_channel_length_config(ADC0, ADC_REGULAR_CHANNEL, 4);  /* 4个规则通道 */

/* 配置每个通道的采样时间 (使用239.5个采样周期提高精度) */
adc_regular_channel_config(ADC0, 0, ADC_CHANNEL_0, ADC_SAMPLETIME_239POINT5);
adc_regular_channel_config(ADC0, 1, ADC_CHANNEL_1, ADC_SAMPLETIME_239POINT5);
adc_regular_channel_config(ADC0, 2, ADC_CHANNEL_2, ADC_SAMPLETIME_239POINT5);
adc_regular_channel_config(ADC0, 3, ADC_CHANNEL_3, ADC_SAMPLETIME_239POINT5);
```

### 7. 配置外部触发
```c
/* 启用外部触发 */
adc_external_trigger_config(ADC0, ADC_REGULAR_CHANNEL, ENABLE);

/* 配置为软件触发 */
adc_external_trigger_source_config(ADC0, ADC_REGULAR_CHANNEL, ADC0_1_2_EXTTRIG_REGULAR_NONE);
```

### 8. 使能ADC模块
```c
adc_enable(ADC0);
```

### 9. 校准ADC
```c
adc_calibration_enable(ADC0);
```

### 10. 等待ADC稳定
```c
/* 简单延时等待ADC稳定 */
for (volatile uint32_t i = 0; i < 10000; i++);
```

### 11. 配置DMA传输 (EB4A4D模块使用DMA)
```c
/* 初始化DMA通道0用于ADC数据传输 */
dma_parameter_struct dma_init_struct;
rcu_periph_clock_enable(RCU_DMA0);
dma_deinit(DMA0, DMA_CH0);
dma_struct_para_init(&dma_init_struct);

dma_init_struct.periph_addr = (uint32_t)&ADC_RDATA(ADC0);
dma_init_struct.memory_addr = (uint32_t)adc_dma_buffer;
dma_init_struct.direction = DMA_PERIPHERAL_TO_MEMORY;
dma_init_struct.number = 4;
dma_init_struct.periph_inc = DMA_PERIPH_INCREASE_DISABLE;
dma_init_struct.memory_inc = DMA_MEMORY_INCREASE_ENABLE;
dma_init_struct.periph_width = DMA_PERIPHERAL_WIDTH_16BIT;
dma_init_struct.memory_width = DMA_MEMORY_WIDTH_16BIT;
dma_init_struct.priority = DMA_PRIORITY_HIGH;

dma_init(DMA0, DMA_CH0, &dma_init_struct);
dma_circulation_enable(DMA0, DMA_CH0);
dma_channel_enable(DMA0, DMA_CH0);

/* 配置ADC使用DMA传输 */
adc_dma_mode_enable(ADC0);
```

### 12. 启动ADC转换
```c
adc_software_trigger_enable(ADC0, ADC_REGULAR_CHANNEL);
```

## ADC读取实现

### 1. 通道选择控制逻辑
EB4A4D模块使用PB12-PB15引脚控制AD通道的工作模式：
- **电流模式** (模式0或1): 对应引脚置高电平
- **电压模式** (模式2、3或4): 对应引脚置低电平

代码实现：
```c
static void eb4a4d_update_hardware_config(void)
{
    for (int i = 0; i < 4; i++) {
        if (eb4a4d_config.ad_enable & (1 << i)) {
            uint8_t mode = eb4a4d_config.ad_mode[i];
            if (mode == 0 || mode == 1) {
                /* 电流模式 - 引脚置高 */
                switch(i) {
                    case 0: gpio_bit_set(GPIOB, GPIO_PIN_12); break;
                    case 1: gpio_bit_set(GPIOB, GPIO_PIN_13); break;
                    case 2: gpio_bit_set(GPIOB, GPIO_PIN_14); break;
                    case 3: gpio_bit_set(GPIOB, GPIO_PIN_15); break;
                }
            } else {
                /* 电压模式 - 引脚置低 */
                switch(i) {
                    case 0: gpio_bit_reset(GPIOB, GPIO_PIN_12); break;
                    case 1: gpio_bit_reset(GPIOB, GPIO_PIN_13); break;
                    case 2: gpio_bit_reset(GPIOB, GPIO_PIN_14); break;
                    case 3: gpio_bit_reset(GPIOB, GPIO_PIN_15); break;
                }
            }
        }
    }
}
```

### 2. ADC数据读取流程
```c
static uint16_t eb4a4d_read_adc_channel(uint8_t channel)
{
    /* 1. 根据使能通道计算DMA缓冲区索引 */
    uint8_t dma_index = 0;
    for (int i = 0; i < 4; i++) {
        if (i == channel) break;
        if (eb4a4d_config.ad_enable & (1 << i)) {
            dma_index++;
        }
    }
    
    /* 2. 从DMA缓冲区读取ADC值 */
    if (dma_index >= 4) return 0;
    return adc_dma_buffer[dma_index];
}
```

### 3. 高级数字滤波实现
EB4A4D模块使用64点移动平均滤波算法：
```c
#define FILTER_BUFFER_SIZE 64

typedef struct {
    uint16_t buffer[FILTER_BUFFER_SIZE];
    uint8_t index;
    uint8_t count;
    uint32_t sum;
    uint16_t filtered_value;
    uint32_t last_filter_time;
} ad_filter_t;

static ad_filter_t ad_filters[4] = {0};

static void ad_filter_update(uint8_t channel, uint16_t raw_value)
{
    ad_filter_t *filter = &ad_filters[channel];
    
    if (filter->count >= FILTER_BUFFER_SIZE) {
        filter->sum -= filter->buffer[filter->index];
    } else {
        filter->count++;
    }
    
    filter->buffer[filter->index] = raw_value;
    filter->sum += raw_value;
    filter->index = (filter->index + 1) % FILTER_BUFFER_SIZE;
}

void bsp_ad_input_filter_date(void)
{
    for (int i = 0; i < 4; i++) {
        if (eb4a4d_config.ad_enable & (1 << i)) {
            /* 读取ADC值 */
            uint16_t raw_value = eb4a4d_read_adc_channel(i);
            ad_raw_values[i] = raw_value;
            
            /* 更新滤波数据 */
            ad_filter_update(i, (uint16_t)ad_raw_values[i]);
        } else {
            /* 通道禁用 */
            ad_raw_values[i] = 0;
            ad_filtered_values[i] = 0;
        }
    }
    
    /* 更新开路检查数据 */
    eb4a4d_update_open_circuit_data();
}
```

### 4. 数据转换与校准
```c
void bsp_ad_input_filter_update(void)
{
    for (int i = 0; i < 4; i++) {
        if (eb4a4d_config.ad_enable & (1 << i)) {
            ad_filter_t *filter = &ad_filters[i];
            
            /* 检查滤波时间间隔 */
            if (bsp_get_tick() - filter->last_filter_time < eb4a4d_config.ad_filter_time[i])
                continue;
            
            filter->last_filter_time = bsp_get_tick();
            
            /* 计算平均值 */
            if (filter->count > 0) {
                filter->filtered_value = (uint16_t)(filter->sum / filter->count);
            } else {
                filter->filtered_value = 0;
            }
            
            uint16_t processed_value = filter->filtered_value;
            uint8_t mode = eb4a4d_config.ad_mode[i];
            uint16_t down_value = 0;
            uint16_t up_value = 0;
            
            /* 根据工作模式设置上下限值 */
            switch (mode) {
                /* 4~20mA */
                case 0: down_value = 386; up_value = 1929; break;
                /* 0~20mA */
                case 1: down_value = 0; up_value = 1929; break;
                /* 0~10V */
                case 2: down_value = 0; up_value = 3901; break;
                /* 0~5V */
                case 3: down_value = 0; up_value = 1950; break;
                /* 1~5V */
                case 4: down_value = 391; up_value = 1950; break;
                default: break;
            }
            
            /* 限制范围并映射到用户上限值 */
            if (eb4a4d_config.ad_upper_limit[i] > 0) {
                processed_value = (processed_value < down_value) ? down_value : processed_value;
                processed_value = (processed_value > up_value) ? up_value : processed_value;
                
                uint32_t mapped_value = ((uint32_t)processed_value - down_value) * 
                                        eb4a4d_config.ad_upper_limit[i] / (up_value - down_value);
                
                if (mapped_value > 65535) mapped_value = 65535;
                processed_value = (uint16_t)mapped_value;
            }
            
            /* 应用偏移修正 */
            int32_t corrected_value = (int32_t)processed_value + eb4a4d_config.ad_offset[i];
            if (corrected_value < 0) corrected_value = 0;
            if (corrected_value > 65535) corrected_value = 65535;
            
            ad_filtered_values[i] = (uint16_t)corrected_value;
        } else {
            ad_filtered_values[i] = 0;
        }
    }
}
```

## 扩展模块特定配置

### 1. AD工作模式支持
EB4A4D模块支持5种AD工作模式：
- **0**: 4~20mA电流输入
- **1**: 0~20mA电流输入  
- **2**: 0~10V电压输入
- **3**: 0~5V电压输入
- **4**: 1~5V电压输入

### 2. DA工作模式支持
EB4A4D模块支持5种DA工作模式：
- **0**: 0~10V电压输出
- **1**: 0~5V电压输出
- **2**: 1~5V电压输出
- **3**: 0~20mA电流输出
- **4**: 4~20mA电流输出

### 3. 开路检查功能
EB4A4D模块具有开路检查功能，用于检测DA电流输出通道是否接入负载：

#### 工作原理
- 当DA通道处于电流输出模式（模式3或4）时，启用开路检查
- 使用PA4-PA7引脚（DA0_IN到DA3_IN）检测开路电压
- 当检测到电压大于2V（ADC值约2400）时，判断为开路状态

#### 实现代码
```c
/* 检查开路状态 */
void eb4a4d_check_open_circuit(void)
{
    uint8_t new_status = 0x00;
    
    for (int i = 0; i < 4; i++) {
        /* 只检查使能且处于电流模式的DA通道 */
        if ((eb4a4d_config.da_enable & (1 << i)) && 
            (eb4a4d_config.da_mode[i] == 3 || eb4a4d_config.da_mode[i] == 4)) {
            /* 读取开路检查ADC值 */
            uint16_t oc_value = eb4a4d_read_open_circuit_channel(i);
            open_circuit_values[i] = oc_value;
            
            /* 2V对应的ADC值：2V / 3.3V * 4095 ≈ 2482 */
            /* 使用稍低的阈值以提高检测灵敏度：2400 (约1.93V) */
            if (oc_value > 2400) {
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

/* 获取开路检查状态 */
uint8_t eb4a4d_get_open_circuit_status(void)
{
    return open_circuit_status;
}

/* 获取开路检查原始ADC值 */
uint16_t *eb4a4d_get_open_circuit_values(void)
{
    return open_circuit_values;
}
```

#### 开路检查状态说明
- **bit0**: DA0开路状态 (0:正常, 1:开路)
- **bit1**: DA1开路状态 (0:正常, 1:开路)
- **bit2**: DA2开路状态 (0:正常, 1:开路)
- **bit3**: DA3开路状态 (0:正常, 1:开路)

#### 使用注意事项
1. 开路检查仅在电流输出模式（0~20mA或4~20mA）下有效
2. 电压输出模式下开路检查功能自动禁用
3. 开路检测阈值可根据实际硬件调整（默认2400对应约1.93V）
4. 开路检查数据在滤波更新函数中自动更新

### 3. 通道配置参数
每个AD通道有独立的配置：
- **通道使能/禁用**: bit0~3对应AD0~AD3
- **工作模式选择**: 0~4对应5种工作模式
- **检测上限**: 100~30000 (对应实际物理量)
- **偏移数值修正**: -128~127 (数字补偿)
- **采样滤波时间**: 1~50ms (滤波周期)

每个DA通道有独立的配置：
- **通道使能/禁用**: bit0~3对应DA0~DA3
- **工作模式选择**: 0~4对应5种工作模式
- **输出上限**: 100~30000 (对应实际物理量)
- **停止时输出设置**: bit0~3控制停止时行为
- **停止时输出设定值**: 0~上限值

### 4. 应用参数字节映射
根据PDF文档，EB4A4D模块有38个应用参数：
- **byte0**: AD0~AD3通道使能 (bit0~3)
- **byte1-4**: AD0~AD3工作模式
- **byte6-9**: AD0~AD3检测上限 (2字节)
- **byte13-16**: AD0~AD3偏移数值修正
- **byte17-20**: AD0~AD3采样滤波时间
- **byte21**: DA0~DA3通道使能 (bit0~3)
- **byte22-25**: DA0~DA3工作模式
- **byte26,28,30,32**: DA0~DA3输出上限 (2字节)
- **byte33**: 停止时DA0~DA3输出设置
- **byte34-37**: 停止时DA0~DA3输出设定值

## 性能优化建议

### 1. 采样时间选择
- **239.5个采样周期**: EB4A4D模块使用，提供高精度测量
- **55.5个采样周期**: 适合大多数应用，平衡速度和精度
- **1.5个采样周期**: 高速测量，但精度较低

### 2. 滤波配置
- **软件滤波**: 64点移动平均滤波，有效抑制噪声
- **滤波时间**: 根据应用需求配置1~50ms
- **实时性**: 滤波时间越长，响应越慢但稳定性越好

### 3. DMA传输优势
- **零CPU开销**: ADC数据自动传输到内存
- **连续采集**: 支持不间断数据采集
- **高效处理**: 减少中断处理负担

## 错误处理

### 1. ADC校准检查
```c
/* 校准后检查ADC状态 */
if (adc_flag_get(ADC0, ADC_FLAG_STRC) == RESET) {
    /* 校准失败处理 */
}
```

### 2. 转换超时处理
```c
/* 设置超时机制 */
uint32_t timeout = 1000;  /* 超时计数器 */
while (adc_flag_get(ADC0, ADC_FLAG_EOC) == RESET && timeout > 0) {
    timeout--;
}
if (timeout == 0) {
    /* 超时处理 */
}
```

### 3. 数据有效性检查
```c
/* 检查ADC数据范围 */
if (adc_value > 4095) {  /* 12位ADC最大值 */
    adc_value = 4095;
}
```

### 4. 通道使能检查
```c
/* 检查通道是否使能 */
if (!(eb4a4d_config.ad_enable & (1 << channel))) {
    return 0;  /* 通道禁用，返回0 */
}
```

## 测试验证

### 1. 基本功能测试
- 验证每个通道的ADC读取
- 测试不同工作模式的切换
- 验证滤波功能
- 测试DMA传输正确性

### 2. 性能测试
- 测量转换时间
- 测试精度和线性度
- 验证多通道扫描性能
- 测试滤波效果

### 3. 稳定性测试
- 长时间运行测试
- 温度变化测试
- 电源波动测试
- 通信干扰测试

## 注意事项

1. **时钟配置**: 确保ADC时钟正确配置，通常为APB2时钟
2. **引脚配置**: 模拟输入引脚必须配置为模拟输入模式
3. **电源稳定**: ADC参考电压必须稳定
4. **接地处理**: 模拟地和数字地需要正确处理
5. **抗干扰**: 模拟信号线需要适当的屏蔽和滤波
6. **DMA配置**: 确保DMA缓冲区大小足够，避免数据溢出
7. **滤波时间**: 根据实际应用需求调整滤波时间，平衡响应速度和稳定性
8. **工作模式**: 正确配置AD/DA通道的工作模式引脚
9. **开路检查**: PA4-PA7用于开路检查，需要正确配置
10. **显示控制**: PA8和PA10用于模块状态显示

## 扩展性考虑

该初始化方案设计为可扩展的：
1. **支持更多通道**: 可扩展到最多16个规则通道
2. **支持插入通道**: 可添加插入通道配置
3. **支持DMA**: 已实现DMA传输提高效率
4. **支持过采样**: 可启用硬件过采样提高分辨率
5. **多ADC支持**: 可扩展到ADC1等其他ADC模块
6. **温度传感器**: 可启用内部温度传感器通道

## DA输出实现

### 1. DA通道初始化
EB4A4D模块使用PWM实现DA输出：
```c
static void eb4a4d_dac_init(void)
{
    timer_parameter_struct timer_initpara;
    timer_oc_parameter_struct timer_ocinitpara;
    
    /* 初始化TIMER3用于DA0和DA1 */
    rcu_periph_clock_enable(RCU_TIMER3);
    timer_deinit(TIMER3);
    timer_struct_para_init(&timer_initpara);
    
    timer_initpara.prescaler = 48 - 1;
    timer_initpara.alignedmode = TIMER_COUNTER_EDGE;
    timer_initpara.counterdirection = TIMER_COUNTER_UP;
    timer_initpara.period = 4095;  /* 12位分辨率 */
    timer_initpara.clockdivision = TIMER_CKDIV_DIV1;
    timer_initpara.repetitioncounter = 0;
    
    timer_init(TIMER3, &timer_initpara);
    
    /* 配置TIMER3通道2和3为PWM输出 */
    for (int i = 2; i <= 3; i++) {
        timer_ocinitpara.outputstate = TIMER_CCX_ENABLE;
        timer_ocinitpara.ocpolarity = TIMER_OC_POLARITY_HIGH;
        timer_channel_output_config(TIMER3, i, &timer_ocinitpara);
        timer_channel_output_mode_config(TIMER3, i, TIMER_OC_MODE_PWM0);
        timer_channel_output_pulse_value_config(TIMER3, i, 0);
    }
    
    timer_auto_reload_shadow_enable(TIMER3);
    timer_enable(TIMER3);
    
    /* 初始化TIMER1用于DA2和DA3 */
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
    
    /* 配置TIMER1通道2和3为PWM输出 */
    for (int i = 2; i <= 3; i++) {
        timer_ocinitpara.outputstate = TIMER_CCX_ENABLE;
        timer_ocinitpara.ocpolarity = TIMER_OC_POLARITY_HIGH;
        timer_channel_output_config(TIMER1, i, &timer_ocinitpara);
        timer_channel_output_mode_config(TIMER1, i, TIMER_OC_MODE_PWM0);
        timer_channel_output_pulse_value_config(TIMER1, i, 0);
    }
    
    timer_auto_reload_shadow_enable(TIMER1);
    timer_enable(TIMER1);
}
```

### 2. DA数据写入
```c
static void eb4a4d_write_dac_channel(uint8_t channel, uint16_t value)
{
    if (channel >= 4) return;
    
    if (!(eb4a4d_config.da_enable & (1 << channel))) {
        /* 通道禁用，输出0 */
        switch(channel) {
            case 0: timer_channel_output_pulse_value_config(TIMER3, TIMER_CH_2, 0); break;
            case 1: timer_channel_output_pulse_value_config(TIMER3, TIMER_CH_3, 0); break;
            case 2: timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_2, 0); break;
            case 3: timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_3, 0); break;
        }
        return;
    }
    
    uint32_t pwm_value = 0;
    
    if (eb4a4d_config.da_upper_limit[channel] > 0) {
        uint8_t mode = eb4a4d_config.da_mode[channel];
        uint16_t down_value = 0;
        uint16_t up_value = 0;
        
        /* 根据工作模式设置上下限值 */
        switch (mode) {
            /* 0~10V */
            case 0: down_value = 0; up_value = 1614; break;
            /* 0~5V */
            case 1: down_value = 0; up_value = 807; break;
            /* 1~5V */
            case 2: down_value = 161; up_value = 807; break;
            /* 0~20mA */
            case 3: down_value = 0; up_value = 3227; break;
            /* 4~20mA */
            case 4: down_value = 645; up_value = 3227; break;
            default: break;
        }
        
        pwm_value = ((uint32_t)value * (up_value - down_value)) / 
                     eb4a4d_config.da_upper_limit[channel] + down_value;
        if (pwm_value > 4095) pwm_value = 4095;
    }
    
    /* 设置PWM占空比 */
    switch(channel) {
        case 0: timer_channel_output_pulse_value_config(TIMER3, TIMER_CH_2, pwm_value); break;
        case 1: timer_channel_output_pulse_value_config(TIMER3, TIMER_CH_3, pwm_value); break;
        case 2: timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_2, pwm_value); break;
        case 3: timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_3, pwm_value); break;
    }
}
```

### 3. DA通道选择控制
```c
/* 配置DA通道选择控制引脚 */
for (int i = 0; i < 4; i++) {
    if (eb4a4d_config.da_enable & (1 << i)) {
        uint8_t mode = eb4a4d_config.da_mode[i];
        if (mode == 3 || mode == 4) {
            /* 电流模式 - 引脚置低 */
            switch(i) {
                case 0: gpio_bit_reset(GPIOC, GPIO_PIN_14); break;
                case 1: gpio_bit_reset(GPIOC, GPIO_PIN_15); break;
                case 2: gpio_bit_reset(GPIOA, GPIO_PIN_9); break;
                case 3: gpio_bit_reset(GPIOA, GPIO_PIN_15); break;
            }
        } else {
            /* 电压模式 - 引脚置高 */
            switch(i) {
                case 0: gpio_bit_set(GPIOC, GPIO_PIN_14); break;
                case 1: gpio_bit_set(GPIOC, GPIO_PIN_15); break;
                case 2: gpio_bit_set(GPIOA, GPIO_PIN_9); break;
                case 3: gpio_bit_set(GPIOA, GPIO_PIN_15); break;
            }
        }
    }
}
```

## 总结

本ADC初始化方案为EB4A4D扩展模块提供了完整、可靠的模拟输入/输出解决方案。通过详细的配置步骤、DMA传输、高级滤波算法和错误处理机制，确保了ADC/DAC模块在各种应用场景下的稳定性和准确性。

### 关键特性
1. **高性能ADC**: 12位分辨率，239.5采样周期，DMA传输
2. **高级滤波**: 64点移动平均滤波，可配置滤波时间
3. **多模式支持**: 5种AD工作模式，5种DA工作模式
4. **灵活配置**: 38个应用参数，支持通道独立配置
5. **可靠设计**: 完整的错误处理和超时机制
6. **模块化架构**: 易于扩展和维护

### 适用场景
- 工业过程控制
- 传感器数据采集
- 模拟信号监控
- 自动化测试设备
- 实验室仪器

通过本方案，EB4A4D模块能够满足大多数工业应用中对模拟信号处理的需求，提供高精度、高稳定性的数据采集和输出能力。
