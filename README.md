# EB_Module - GD32F502CCT6 PLC扩展模块从站实现

## 项目概述

本项目是基于GD32F303微控制器的PLC扩展模块从站实现，支持多种数字/模拟输入输出扩展模块。采用CAN 2.0标准帧通信协议，支持一主多从网络架构，适用于工业自动化控制系统。

**核心特性：**
- 完整的CCBus通信协议实现
- 模块化设计，支持多种扩展模块类型
- 状态机管理（Init/Config/Stop/Run）
- 可配置的应用参数
- DMA传输和高级滤波算法
- 开源且易于扩展

## 支持的模块类型

| 模块类型 | Module-ID | 描述 | 输入/输出配置 |
|---------|-----------|------|--------------|
| EB16X | 0x0100 | 16通道数字输入模块 | 16输入 |
| EB16YT | 0x0101 | 16通道数字输出模块 | 16输出 |
| EB8X8YT | 0x0103 | 8通道数字输入/8通道数字输出模块 | 8输入 + 8输出 |
| EB8YT | 0x0105 | 8通道数字输出模块 | 8输出 |
| EB4A4D | 0x0200 | 4通道模拟输入/4通道模拟输出模块 | 4模拟输入 + 4模拟输出 |

## 硬件要求

### 核心硬件
- GD32F303系列微控制器（如GD32F303CCT6）
- CAN收发器（如TJA1050）
- 电源电路（5V/3.3V）
- 扩展模块接口电路

### 引脚分配
- **CAN通信**: PA11 (CAN_RX), PA12 (CAN_TX)
- **电源控制**: PC13 (后级电源控制)
- **LED指示**: 用户可配置
- **模块特定引脚**: 参考各模块实现文档

## 软件架构

### 项目结构
```
EB_Module/
├── Drivers/                    # 硬件驱动层
│   ├── gd32f30x_bsp/          # 板级支持包
│   ├── gd32f30x_standard_peripheral/ # GD32标准外设库
│   └── Module_joint/          # 模块联合驱动
├── Middlewares/               # 中间件层
├── Projects/                  # 工程文件
│   └── MDK-ARM/               # Keil MDK工程
├── User/                      # 用户应用层
│   ├── main.c                 # 主程序
│   ├── gd32f30x_it.c          # 中断服务程序
│   └── gd32f30x_libopt.h      # 库选项配置
├── EIDE/                      # EIDE工程配置
├── ADC_INITIALIZATION_GUIDE.md # ADC初始化指南
├── PLC_EXTENSION_MODULE_README.md # PLC扩展模块文档
└── README.md                  # 本项目说明
```

### 核心模块
1. **CCBus协议处理** (`bsp_gd32f303xx_ccbus.c/h`)
   - 完整的CAN通信协议实现
   - 状态机管理（Init/Config/Stop/Run）
   - 指令解析与响应

2. **模块接口** (`bsp_gd32f303xx_module.c/h`)
   - 统一的模块接口定义
   - 模块初始化与管理
   - 参数配置处理

3. **具体模块实现**
   - `bsp_gd32f303xx_eb16x.c` - EB16X模块实现
   - `bsp_gd32f303xx_inputX.c/h` - 输入模块实现
   - `bsp_gd32f303xx_output.c/h` - 输出模块实现
   - `bsp_gd32f303xx_eb4a4d.c` - EB4A4D模拟模块实现

## 通信协议

### CAN总线配置
- **波特率**: 1Mbps
- **帧格式**: 标准帧（11位标识符）
- **采样点**: 87.5%
- **过滤器**: 接收所有消息

### 报文格式
```
标识符格式 (11位):
- Bit10~9: 预留 (0)
- Bit8~4: 站号 (0为广播地址)
- Bit3~0: 指令功能
```

### 支持的指令
1. **设置从站通讯参数** (Cob-ID: xx0)
   - 0x00: 复位
   - 0x01: 设置站号 (1-16)
   - 0x02: 开启/关闭电源
   - 0x03: 设定数据发送周期 (10-100, 单位0.1ms)

2. **读取从站信息** (Cob-ID: xx1)
   - 0x00: 读取Module-ID和版本号

3. **设置从站状态** (Cob-ID: xx2)
   - 0x00: Init状态
   - 0x01: Config状态
   - 0x02: Stop状态
   - 0x03: Run状态

4. **配置从站应用参数** (Cob-ID: xx3)
   - 分帧传输，每帧最多7字节参数数据

5. **给定从站I/O输出数据** (Cob-ID: xx4)
   - 8字节输出数据

6. **从站发送I/O输入数据** (Cob-ID: xxC)
   - 从站在Stop/Run状态下周期性发送

## 快速开始

### 1. 环境准备
- **开发工具**: Keil MDK-ARM 或 EIDE
- **编译工具链**: ARM GCC
- **调试器**: J-Link、ST-Link等
- **CAN分析仪**: 用于通信测试

### 2. 项目配置
在主程序 (`User/main.c`) 中选择要使用的模块：
```c
/* 取消注释以下一行来选择要使用的模块 */
// #define MODULE_TYPE MODULE_TYPE_EB16X     /* EB16X模块 - 16输入 */
// #define MODULE_TYPE MODULE_TYPE_EB16YT    /* EB16YT模块 - 16输出 */
// #define MODULE_TYPE MODULE_TYPE_EB8X8YT   /* EB8X8YT模块 - 8输入8输出 */
// #define MODULE_TYPE MODULE_TYPE_EB8YT     /* EB8YT模块 - 8输出 */
#define MODULE_TYPE MODULE_TYPE_EB4A4D    /* EB4A4D模块 - 4模拟输入4模拟输出 */

/* 默认使用EB16X模块 */
#ifndef MODULE_TYPE
#define MODULE_TYPE MODULE_TYPE_EB16X
#endif
```

### 3. 编译与下载
```bash
# 使用EIDE编译
cd EIDE
eide build

# 或使用Keil MDK-ARM打开 Projects/MDK-ARM/ 下的工程文件
```

### 4. 硬件连接
1. 连接CAN总线到主站设备
2. 连接电源（5V/3.3V）
3. 连接I/O线路到扩展模块
4. 确保CAN总线终端电阻正确配置（120Ω）

### 5. 配置流程
主站需要按以下顺序配置从站：
1. 发送"设置站号"指令，分配唯一站号 (1-16)
2. 发送"读取从站信息"指令，验证模块类型
3. 发送"开启电源"指令，开启后级电源
4. 发送"配置应用参数"指令，配置模块参数
5. 发送"设置从站状态"指令，进入Config状态
6. 从Config状态进入Stop或Run状态

## 模块详细说明

### EB16X模块 (16通道数字输入)
- **Module-ID**: 0x0100
- **版本号**: 1.0
- **输入数据长度**: 2字节
- **应用参数**: 1个（输入滤波时间）

### EB16YT模块 (16通道数字输出)
- **Module-ID**: 0x0101
- **版本号**: 1.0
- **输出数据长度**: 2字节
- **应用参数**: 4个（停止时输出设置和设定值）

### EB8X8YT模块 (8输入8输出)
- **Module-ID**: 0x0103
- **版本号**: 1.0
- **输入数据长度**: 1字节
- **输出数据长度**: 1字节
- **应用参数**: 3个（输入滤波时间、停止时输出设置和设定值）

### EB8YT模块 (8通道数字输出)
- **Module-ID**: 0x0105
- **版本号**: 1.0
- **输出数据长度**: 1字节
- **应用参数**: 2个（停止时输出设置和设定值）

### EB4A4D模块 (4模拟输入4模拟输出) - **高级特性**
- **Module-ID**: 0x0200
- **版本号**: 1.0
- **输入数据长度**: 8字节（4通道×2字节）
- **输出数据长度**: 8字节（4通道×2字节）
- **应用参数**: 38个（详细配置见下文）

#### EB4A4D模拟模块特性
1. **ADC配置**:
   - 12位分辨率，扫描模式，连续转换
   - DMA传输，239.5采样周期
   - 64点移动平均滤波，可配置滤波时间(1-50ms)

2. **工作模式**:
   - **AD模式**: 0:4~20mA, 1:0~20mA, 2:0~10V, 3:0~5V, 4:1~5V
   - **DA模式**: 0:0~10V, 1:0~5V, 2:1~5V, 3:0~20mA, 4:4~20mA

3. **开路检查功能**:
   - 检测DA电流输出通道是否接入负载
   - 使用PA4-PA7引脚检测开路电压
   - 阈值可配置（默认2V，约2400 ADC值）

4. **应用参数详解**:
   - AD/DA通道使能控制
   - 工作模式选择
   - 上下限值配置（100-30000）
   - 偏移数值修正（-128~127）
   - 采样滤波时间（1-50ms）
   - 停止时输出行为配置

## 开发指南

### 添加新模块类型
要添加新的扩展模块，请按照以下步骤：

1. **定义模块类型** (`bsp_gd32f303xx_module.h`)
```c
typedef enum {
    MODULE_TYPE_EB16X = 0x0100,
    MODULE_TYPE_EB16YT = 0x0101,
    MODULE_TYPE_EB8X8YT = 0x0103,
    MODULE_TYPE_EB8YT = 0x0105,
    MODULE_TYPE_EB4A4D = 0x0200,
    MODULE_TYPE_NEW_MODULE = 0x0300, // 新模块ID
} module_type_t;
```

2. **创建模块接口函数**
```c
// 在新模块实现文件中
const module_interface_t *new_module_get_interface(void)
{
    static const module_interface_t interface = {
        .module_id = 0x0300,
        .version = 1.0,
        .init = new_module_init,
        .process_parameters = new_module_process_parameters,
        .get_input_data = new_module_get_input_data,
        .set_output_data = new_module_set_output_data,
        .get_input_data_length = new_module_get_input_data_length,
        .get_output_data_length = new_module_get_output_data_length,
        .stop = new_module_stop,
    };
    return &interface;
}
```

3. **在模块初始化函数中添加支持**
```c
// 在module_init()函数中添加
switch (module_type) {
    case MODULE_TYPE_NEW_MODULE:
        current_module_interface = new_module_get_interface();
        break;
    // ... 其他模块
}
```

4. **实现模块具体功能**
   - 硬件初始化
   - 参数处理
   - 输入数据读取
   - 输出数据写入

### 调试与测试

#### 硬件调试
1. **LED指示**: 使用LED显示当前状态
2. **串口调试**: 通过串口输出调试信息（需要额外实现）
3. **CAN分析仪**: 使用CAN分析仪监控通信过程

#### 软件测试
1. **单元测试**: 测试各模块功能
2. **集成测试**: 测试完整通信流程
3. **性能测试**: 测试响应时间和稳定性

#### 常见问题排查
1. **CAN通信失败**
   - 检查波特率设置（应为1Mbps）
   - 检查终端电阻（120Ω）
   - 检查线路连接

2. **状态转换异常**
   - 检查指令序列是否正确
   - 检查状态机逻辑

3. **电源控制无效**
   - 检查PC13引脚配置
   - 检查硬件电路

## 性能指标

### 通信性能
- **CAN波特率**: 1Mbps
- **发送周期**: 可配置（默认5ms）
- **超时检测**: 30ms通信超时，输出数据超时

### EB4A4D模块性能
- **ADC分辨率**: 12位（0-4095）
- **ADC采样率**: 可配置，默认使用239.5采样周期
- **滤波深度**: 64点移动平均
- **响应时间**: 取决于滤波时间配置（1-50ms）
- **输出分辨率**: 12位PWM（0-4095）
- **开路检查精度**: 2V检测阈值，可配置灵敏度

## 文档资源

### 详细文档
1. **[ADC初始化指南](ADC_INITIALIZATION_GUIDE.md)** - GD32F303 ADC模块详细配置方案
2. **[PLC扩展模块文档](PLC_EXTENSION_MODULE_README.md)** - 完整的从站实现文档

### 相关资源
- **GD32F303数据手册**: 微控制器详细规格
- **CAN 2.0协议规范**: 通信协议标准
- **CCBus协议文档**: 自定义通信协议说明

## 许可证

本项目采用开源许可证（具体许可证请参考LICENSE文件）。

## 贡献指南

欢迎贡献代码和提出建议！请遵循以下步骤：

1. Fork本仓库
2. 创建功能分支 (`git checkout -b feature/AmazingFeature`)
3. 提交更改 (`git commit -m 'Add some AmazingFeature'`)
4. 推送到分支 (`git push origin feature/AmazingFeature`)
5. 开启Pull Request

## 联系方式

如有问题或建议，请通过以下方式联系：
- **GitHub Issues**: [项目Issues页面](https://github.com/Bai-WL/EB_Module/issues)
- **Email**: [1653034437@qq.com]

## 版本历史

- **v1.0** (初始版本): 实现基本状态机和通信协议，支持多种扩展模块
- **后续更新**: 添加新模块支持，优化性能，修复已知问题

---
*最后更新: 2026年4月*
