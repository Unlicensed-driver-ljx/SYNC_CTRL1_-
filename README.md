# SYNC_CTRL1

基于 **STM32F103C8T6**（STM32Cube HAL）的轻量控制固件：通过 **USART2** 接收单字节命令，控制 **PB5** 电平以驱动外接继电器/选路，**PB1** 用于板载 LED 指示/调试。适用于同步控制、路径切换等场景。

## 技术栈

| 项 | 说明 |
|----|------|
| MCU | STM32F103C8Tx，LQFP48 |
| 固件包 | STM32Cube FW_F1 V1.8.7（HAL） |
| 工程工具 | **STM32CubeIDE**、`.ioc` 工程描述 `SYNC_CTRL1.ioc` |
| 语言 | C（ARM GCC） |

## 目录结构

```
SYNC_CTRL1/
├── Core/                 # 应用与启动代码
│   ├── Inc/              # main.h 等
│   └── Src/              # main.c, stm32f1xx_hal_msp.c, stm32f1xx_it.c, system_stm32f1xx.c …
├── Drivers/              # CMSIS + HAL 库（与 Cube 工程一致，勿手改 License 声明）
├── STM32F103C8TX_FLASH.ld
├── SYNC_CTRL1.ioc        # Pinout/时钟/外设（CubeMX/CubeIDE 可打开重生成代码）
├── .cproject / .project  # Eclipse / CubeIDE 工程
├── .gitignore            # 已忽略 Debug/ 等构建产物
└── README.md             # 本说明
```

## 硬件与引脚

| 引脚 | 功能 | 方向 | 应用说明 |
|------|------|------|----------|
| **PA2** | USART2_TX | 输出 | 与上位机/ USB 转串口 **TX 对接方 RX** 相连 |
| **PA3** | USART2_RX | 输入 | 与上位机 **RX 对接方 TX** 相连 |
| **PA0** | `[KEY]` 按键/开关 | 输入（内部上拉） | `PA0 -- 按键/开关 -- GND`；**接地=吸合(同H)**，**悬空=释放(同L)** |
| **PB1** | 用户 LED | 输出 | **低电平点亮**，初始化后置为高（灯灭） |
| **PB5** | `LOW_SEL` 继电器/选路 | 输出 | 经三极管等驱动继电器；**高电平** 表示吸合侧（代码注释中对应 3-4 支路），**低电平** 为释放/另一路（2-3 支路） |
| **PD0/PD1** | HSE | 外接晶振 | 与 `SystemClock_Config()` 中 16MHz HSE 配置一致 |

### ioc 已占用 vs 可用（与 PA2/PA3 同类 GPIO）

| 类别 | 引脚 |
|------|------|
| **ioc 已占用** | PA2、PA3、PB1、PB5、PA0(按键)、PA13、PA14、PD0、PD1 |
| **GPIOA 仍空闲（与串口同口）** | PA1、PA4~PA12、PA15 等（换脚时只改 `KEY_PIN`/`KEY_PORT`） |
| **勿占用** | PA13/PA14（SWD 下载调试）、PD0/PD1（晶振） |

> **注意**：`PB5` 在 `SYNC_CTRL1.ioc` 中先被配置为输入，运行时在 `MX_GPIO_Init()` 用户段再改为推挽输出；上电后软件会将 **ODR 预置为低**，默认不吸合（以 `Core/Src/main.c` 中 `MX_GPIO_Init_2` 实际实现为准，旧方案「默认吸合」以注释块保留，便于切换）。

按键相关代码在 `main.c` 中一律用 `========== [KEY] ... ==========` 块与原串口逻辑分隔；原逻辑用 `[原代码]` 注释保留。  
**总开关**：`KEY_FEATURE_ENABLE`（`1` 启用 / `0` 关闭，关闭后行为同加按键前）。  
**改动记录与复原步骤**：见 [`docs/KEY_CHANGELOG.md`](docs/KEY_CHANGELOG.md)；整文件备份：`*.pre_key.bak`。
## 时钟

- 外部 **HSE = 16 MHz**（`SYNC_CTRL1.ioc` 中 `RCC.HSE_VALUE`）  
- **HSE 先 2 分频** 后进入 **PLL×9** → 系统主频约 **72 MHz**  
- **APB1** 为 **36 MHz**（HCLK/2，满足 F103 的 APB1 外设最大频率）

## 行为说明

1. 上电：`HAL_Init` → `SystemClock_Config` → `MX_GPIO_Init`（含 `[KEY] KEY_GPIO_Init`）→ `MX_USART2_UART_Init`  
2. `main` 中调用 `HAL_UART_Receive_IT(&huart2, &rx, 1)`，**每收到 1 个字节**进入 `HAL_UART_RxCpltCallback` 解析，并再次启动接收。  
3. 主循环调用 `[KEY] KEY_Scan()`：PA0 稳定接地→吸合、悬空→释放（消抖约 20ms）；串口 `H`/`L`/`T` 不变。`KEY_MODE_LEVEL=0` 时为按一次翻转。
## 串口配置

| 参数 | 值 |
|------|-----|
| 外设 | USART2 |
| 波特率 | **115200** |
| 数据位 | 8 |
| 停止位 | 1 |
| 校验 | 无 |
| 流控 | 无 |

## 单字节协议（大写 ASCII）

| 收到字符 | 行为 |
|----------|------|
| **H** | `PB5` 置**高**（高电平保持，继电器按硬件定义吸合 / 选 3-4 支路，见下表与原理图） |
| **L** | `PB5` 置**低**（低电平保持，释放 / 选 2-3 支路） |
| **T** | 仅 **翻转 PB1**（试灯，与继电器无关） |
| 其他 | 忽略，不影响 GPIO |

> 协议无帧头/校验，逐字节处理；小写 `h`/`l`/`t` 当前**不会**匹配，需发大写。

## 在 STM32CubeIDE 中打开与编译

1. 启动 **STM32CubeIDE**  
2. `File` → `Open Projects from File System` → 选择本仓库根目录（含 `.project` 的 `SYNC_CTRL1` 文件夹）  
3. 选中 `SYNC_CTRL1` 工程 → **Build Project**（生成物在 `Debug/`，本仓库已用 `.gitignore` 排除，不提交二进制构建输出）  
4. 通过 **ST-LINK** 等连接目标板，使用 **Run/Debug** 烧录/调试

若重新从 `SYNC_CTRL1.ioc` 生成代码，请确认 `Keep User Code` 已启用，并检查 `Core/Src/main.c` 中用户区修改是否被保留。

## 版本与维护

- 应用逻辑主要位于 `Core/Src/main.c`  
- 与 UART GPIO 及 NVIC 相关的中低层设置见 `Core/Src/stm32f1xx_hal_msp.c`  
- 全片 **AFIO 重映射、PWR** 等见 `HAL_MspInit`。调试模式须为 **Serial Wire（保留 SWD）**，勿选 **No Debug**（会 `__HAL_AFIO_REMAP_SWJ_DISABLE()`，复位后 OpenOCD 报 `DP initialisation failed`，无法再连）。当前为 `__HAL_AFIO_REMAP_SWJ_NOJTAG()`（关 JTAG、留 SWD）。

## 许可与声明

- **ST** 的 HAL、CMSIS 等文件以各自目录内 **LICENSE** 及文件头声明为准。  
- 本仓库**应用层**代码（如 `Core/Src/main.c` 中用户实现）在仓库未另行声明时，以仓库所有者/贡献者选择的开源协议为准；使用前请与维护者确认。

## 相关链接

- 若已推送到 GitHub，远程见：`origin` 指向的 **SYNC_CTRL1_-** 仓库。  
- ST 资料：[RM0008 STM32F103 参考手册](https://www.st.com/resource/en/reference_manual/rm0008-stm32f101xx-stm32f102xx-stm32f103xx-stm32f105xx-stm32f107xx-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)（版本以官网为准）
