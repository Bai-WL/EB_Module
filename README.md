# EB_Module

基于 **GD32F502CCT6** 的 PLC 扩展模块从站固件。项目通过经典 CAN 实现 CCBus
通信，使用统一模块接口支持数字量输入、数字量输出和模拟量输入输出模块。

> 仓库中部分 BSP 文件仍保留 `gd32f303xx` 历史命名，但当前工程、CMSIS 和标准外设库
> 均面向 GD32F50x，Keil 目标器件为 `GD32F502CC`。

## 当前状态

- 当前默认编译模块：`EB4A4D`
- MCU：GD32F502CCT6，Cortex-M33
- 工程：Keil MDK-ARM
- 通信：CAN 2.0 标准数据帧，1 Mbit/s
- 状态机：`INIT`、`CONFIG`、`STOP`、`RUN`
- 默认站号：15
- 默认输入发送周期：5 ms

## 支持的模块

| 模块 | Module-ID | 输入长度 | 输出长度 | 应用参数长度 |
| --- | ---: | ---: | ---: | ---: |
| EB16X | `0x1002` | 2 字节 | 0 | 1 字节 |
| EB16YT | `0x1020` | 0 | 2 字节 | 4 字节 |
| EB16YTP | `0x1120` | 0 | 2 字节 | 4 字节 |
| EB8X8YT | `0x1011` | 1 字节 | 1 字节 | 3 字节 |
| EB8X8YTP | `0x1111` | 1 字节 | 1 字节 | 3 字节 |
| EB8YT | `0x1010` | 0 | 1 字节 | 2 字节 |
| EB8YR | `0x1210` | 0 | 1 字节 | 2 字节 |
| EB4A4D | `0x2044` | 8 字节 | 8 字节 | 44 字节 |

`EB4T` 目前只有类型枚举，没有模块接口实现，不应作为可用模块选择。

## 目录结构

```text
EB_Module/
├── Drivers/
│   ├── CMSIS/                         # GD32F50x CMSIS、启动文件和系统时钟
│   ├── GD32F50x_standard_peripheral/  # GD32F50x 标准外设库
│   ├── gd32f30x_bsp/                  # CCBus、定时器、LED 等 BSP（历史目录名）
│   └── Module_joint/                  # 模块统一接口及各模块实现
├── Middlewares/
├── Projects/
│   └── MDK-ARM/
│       └── 20251219_EB.uvprojx        # Keil 工程
├── User/
│   ├── main.c                         # 程序入口和模块选择
│   ├── gd32f50x_it.c                  # 中断处理
│   └── gd32f50x_libopt.h              # 标准外设库配置
└── README.md
```

## 构建与下载

### 环境

- Keil MDK-ARM
- GigaDevice GD32F50x Device Family Pack
- J-Link 或其他支持 GD32F502 的调试器

### 选择模块

在 `User/main.c` 中只保留一个 `MODULE_TYPE` 定义。例如：

```c
#define MODULE_TYPE MODULE_TYPE_EB4A4D
```

可选值见 `Drivers/Module_joint/bsp_gd32f303xx_module.h`。如果未定义，
固件默认使用 `MODULE_TYPE_EB16X`。

### 编译

1. 使用 Keil 打开 `Projects/MDK-ARM/20251219_EB.uvprojx`。
2. 确认目标器件为 `GD32F502CC`。
3. 编译工程并通过调试器下载到目标板。

仓库当前未提供命令行构建脚本，也没有 EIDE 工程配置。

## CCBus 通信

### CAN 配置

- 控制器：`CAN0`
- 引脚：PA11/CAN_RX、PA12/CAN_TX，复用功能 `GPIO_AF_1`
- 帧类型：经典 CAN 标准数据帧
- 波特率：1 Mbit/s
- 采样点：87.5%
- 接收过滤器：当前接收全部报文

### COB-ID

11 位标准标识符当前使用低 8 位：

```text
Bit10..8  保留，固定为 0
Bit7..4   指令码
Bit3..0   站号
```

站号 0 为广播地址。由于 COB-ID 只分配了 4 位站号，实际从站地址应使用
`1..15`。

### 指令码

| 指令码 | 方向 | 功能 |
| ---: | --- | --- |
| `0x0` | 主站 -> 从站 | 设置通信参数 |
| `0x1` | 主站 -> 从站 | 读取从站信息 |
| `0x2` | 主站 -> 从站 | 设置从站状态 |
| `0x3` | 主站 -> 从站 | 配置应用参数 |
| `0x4` | 主站 -> 从站 | 写入 I/O 输出数据 |
| `0x8` | 从站 -> 主站 | 回复通信参数设置 |
| `0x9` | 从站 -> 主站 | 回复从站信息 |
| `0xA` | 从站 -> 主站 | 回复当前状态 |
| `0xB` | 从站 -> 主站 | 回复应用参数配置 |
| `0xC` | 从站 -> 主站 | 周期发送 I/O 输入数据 |

应用参数采用分帧传输：`data[0]` 为帧序号，`data[1..6]` 每帧最多携带
6 字节参数。最后一帧是否完成按当前模块的实际参数总长度判断。

## EB4A4D

EB4A4D 提供 4 路模拟输入和 4 路模拟输出。输入与输出过程数据均为 8 字节，
每通道占 2 字节。

### 工作模式

AD 模式：

| 值 | 模式 |
| ---: | --- |
| 0 | 4~20 mA |
| 1 | 0~20 mA |
| 2 | 0~10 V |
| 3 | 0~5 V |
| 4 | 1~5 V |

DA 模式：

| 值 | 模式 |
| ---: | --- |
| 0 | 0~10 V |
| 1 | 0~5 V |
| 2 | 1~5 V |
| 3 | 0~20 mA |
| 4 | 4~20 mA |

### 应用参数

多字节参数采用小端序。当前参数总长为 44 字节：

| 字节位置 | 参数 | 说明 |
| --- | --- | --- |
| byte0 | AD 通道使能 | bit0~bit3 对应 AD0~AD3 |
| byte1 | 保留 | 默认值 0，当前固件忽略 |
| byte2~byte5 | AD0~AD3 工作模式 | 取值 0~4 |
| byte6~byte13 | AD0~AD3 检测上限 | 每通道 2 字节，范围 100~30000 |
| byte14~byte17 | AD0~AD3 偏移修正 | 每通道 1 字节，有符号值 -128~127 |
| byte18~byte21 | AD0~AD3 滤波时间 | 每通道 1 字节，范围 1~50 ms |
| byte22~byte25 | DA0~DA3 工作模式 | 取值 0~4 |
| byte26~byte33 | DA0~DA3 输出上限 | 每通道 2 字节，范围 100~30000 |
| byte34 | DA 通道使能 | bit0~bit3 对应 DA0~DA3 |
| byte35 | STOP 状态输出配置 | bit0~bit3 对应 DA0~DA3 |
| byte36~byte43 | STOP 状态设定值 | 每通道 2 字节，不得超过对应输出上限 |

### 实现说明

- ADC 固定扫描 AD0~AD3、DA0_IN~DA3_IN 和 VREFINT，共 9 个通道。
- ADC 数据通过 DMA/DMAMUX 循环搬运。
- VREFINT 用于动态计算 VDDA，修正 AD 映射和 DA 输出。
- AD 软件滤波使用 EMA，并在通道首次使能时直接初始化滤波状态。
- DA 电流输出支持开路检测，当前判定阈值为 1.6 V。
- DA 通道禁用、进入 INIT 或通信超时时会清零 PWM，进入安全输出状态。

## 运行流程

典型主站配置顺序：

1. 设置站号、后级电源和输入发送周期。
2. 读取 Module-ID 与固件版本。
3. 发送当前模块的完整应用参数。
4. 将从站从 `INIT` 切换到 `CONFIG`。
5. 再切换到 `STOP` 或 `RUN`。
6. 在 `RUN` 状态周期写入输出数据并接收输入数据。

从站在 `STOP` 和 `RUN` 状态启用通信超时检测；超时后退回 `INIT`。

## 关键代码入口

- `User/main.c`：模块选择和主循环
- `Drivers/Module_joint/bsp_gd32f303xx_module.c`：模块接口分发
- `Drivers/gd32f30x_bsp/bsp_gd32f303xx_ccbus.c`：CAN、协议和状态机
- `Drivers/Module_joint/bsp_gd32f303xx_eb4a4d.c`：EB4A4D 的 ADC、DMA、PWM 和参数处理

## 已知限制

- 当前没有自动化单元测试或硬件在环测试。
- EB4A4D 的模拟量精度与开路检测仍需在目标板上按电压、电流测试点校准验证。
- 仓库未提供 `LICENSE` 文件，不应在补充许可证前对外声明具体开源许可。
