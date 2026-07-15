/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * It is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/*
 * 程序执行顺序（上电后）：
 * 1) main() → HAL_Init() 初始化 HAL 库与 SysTick
 * 2) SystemClock_Config() 配置 HSE+PLL，系统时钟 72MHz
 * 3) MX_GPIO_Init() 配置 PB1(LED)、PB5(LOW_SEL/继电器驱动)；[KEY]可选初始化 PA0
 * 4) MX_USART2_UART_Init() 配置 USART2，115200 8N1
 * 5) HAL_UART_Receive_IT() 启动每接收 1 字节进中断回调
 * 6) while(1)：[KEY]启用时 KEY_Scan()；否则空循环（仅串口中断工作）
 * 7) 收到 1 字节 → USART2 中断 → HAL_UART_RxCpltCallback() 解析 H/L/T 并再次启动接收
 *
 * ---------- [原代码] 加按键前的执行说明（保留备查，勿删）----------
 * 3) MX_GPIO_Init() 配置 PB1(LED)、PB5(LOW_SEL/继电器驱动)
 * 6) while(1) 空循环，实际工作在中断里完成
 *
 * ---------- ioc 引脚占用 / 可用对照（STM32F103C8 LQFP48）----------
 * 已占用：PA2/PA3(USART2)、PB1(LED)、PB5(继电器)、PA13/PA14(SWD)、PD0/PD1(HSE)
 * 与 PA2/PA3 同口 GPIOA 且空闲：PA0(本工程按键)、PA1、PA4~PA12、PA15 等
 * 其它空闲示例：PB0、PB2、PB3、PB4、PB6~PB15、PC13 等（以板级飞线可达为准）
 *
 * 复原说明见：docs/KEY_CHANGELOG.md
 * 整文件备份：Core/Src/main.c.pre_key.bak
 */

/* Includes ------------------------------------------------------------------*/
#include "main.h" /* 板级头文件，内含 HAL 与引脚声明 */

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* ========== [KEY] 总开关：1=启用按键；0=关闭按键（行为同加按键前，仅串口）BEGIN ========== */
#define KEY_FEATURE_ENABLE  1
/* ========== [KEY] 总开关 END ========== */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart2; /* USART2 句柄，供 HAL 驱动使用 */

/* USER CODE BEGIN PV */
uint8_t rx; /* 串口中断每次只收 1 字节，暂存于此 */

/* PB1：LED（低电平亮）；PB5：LOW_SEL，控制继电器选 3-4 或 2-3 */
#define LOW_SEL_PIN     GPIO_PIN_5
#define LOW_SEL_PORT    GPIOB
#define LED_PIN         GPIO_PIN_1
#define LED_PORT        GPIOB

#if KEY_FEATURE_ENABLE
/* ========== [KEY] 按键扩展：宏与状态（与原串口逻辑独立）BEGIN ========== */
/* 接线：PA0 -- 按键/短接线 -- GND；芯片内部上拉，未按=高，按下=低 */
#define KEY_PIN           GPIO_PIN_0
#define KEY_PORT          GPIOA
#define KEY_DEBOUNCE_MS   20U   /* 消抖时间（毫秒） */
/* 1=电平跟随（接地=吸合/同H，松开=释放/同L）；0=按一次翻转一次（旧方案，见下方 #if 0） */
#define KEY_MODE_LEVEL    1
static uint8_t  key_stable = 1; /* 消抖后的稳定电平：1=松开，0=按下/接地 */
static uint8_t  key_sample = 1; /* 当前采样电平，用于消抖计时 */
static uint32_t key_tick = 0;   /* 电平变化时刻，用于消抖 */
/* ========== [KEY] 按键扩展：宏与状态 END ========== */
#endif /* KEY_FEATURE_ENABLE */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);   /* 配置 RCC 时钟树 */
static void MX_GPIO_Init(void); /* 配置 GPIO */
static void MX_USART2_UART_Init(void); /* 配置 USART2 */
/* USER CODE BEGIN PFP */
#if KEY_FEATURE_ENABLE
/* ========== [KEY] 按键扩展：函数声明 BEGIN ========== */
static void KEY_GPIO_Init(void); /* 配置 PA0 为内部上拉输入 */
static void KEY_Scan(void);      /* 主循环调用：消抖后控制继电器 */
/* ========== [KEY] 按键扩展：函数声明 END ========== */
#endif /* KEY_FEATURE_ENABLE */
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#include "stm32f1xx_hal.h" /* 显式包含 HAL，供本文件用户区 API 使用 */

#if 0
/* 以下为已弃用的微秒延时，保留备查；当前 H/L 为电平保持，不再调用 */
static void delay_us(uint32_t us)
{
  uint32_t count = us * 10; /* 粗略循环次数，非精确定时 */
  while (count--)           /* 空操作递减 */
    __NOP();                /* 单周期空指令 */
}
#endif

#if KEY_FEATURE_ENABLE
/* ========== [KEY] 按键扩展：实现 BEGIN ========== */
/**
 * @brief  初始化按键脚 PA0（输入 + 内部上拉）
 * @note   不改动 PB1/PB5/USART 原有配置；仅新增 PA0
 */
static void KEY_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE(); /* PA 口时钟（USART2 已开过，再开无害） */

  GPIO_InitStruct.Pin = KEY_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT; /* 数字输入 */
  GPIO_InitStruct.Pull = GPIO_PULLUP;     /* 内部上拉：松开=高，按下接 GND=低 */
  HAL_GPIO_Init(KEY_PORT, &GPIO_InitStruct);

  key_sample = (HAL_GPIO_ReadPin(KEY_PORT, KEY_PIN) == GPIO_PIN_SET) ? 1U : 0U;
  key_stable = key_sample;
  key_tick = HAL_GetTick();

#if KEY_MODE_LEVEL
  /* 上电即按 PA0 电平同步 PB5（短接测试/按住上电也有效） */
  if (key_stable == 0U)
    HAL_GPIO_WritePin(LOW_SEL_PORT, LOW_SEL_PIN, GPIO_PIN_SET);   /* 接地 → 同串口 H */
  else
    HAL_GPIO_WritePin(LOW_SEL_PORT, LOW_SEL_PIN, GPIO_PIN_RESET); /* 悬空 → 同串口 L */
#endif
}

/**
 * @brief  扫描 PA0：稳定低电平→吸合(H)，稳定高电平→释放(L)
 * @note   与串口 H/L 语义一致；PA0 接 GND 并保持 ≥20ms 即可（可直接短接，无需按键）
 */
static void KEY_Scan(void)
{
  uint8_t now = (HAL_GPIO_ReadPin(KEY_PORT, KEY_PIN) == GPIO_PIN_SET) ? 1U : 0U;

  /* 采样变化：重新计时消抖 */
  if (now != key_sample)
  {
    key_sample = now;
    key_tick = HAL_GetTick();
    return;
  }

  if ((HAL_GetTick() - key_tick) < KEY_DEBOUNCE_MS)
    return;

  if (now == key_stable)
    return;

  key_stable = now;

#if KEY_MODE_LEVEL
  if (key_stable == 0U)
    HAL_GPIO_WritePin(LOW_SEL_PORT, LOW_SEL_PIN, GPIO_PIN_SET);   /* 接地 → 吸合 */
  else
    HAL_GPIO_WritePin(LOW_SEL_PORT, LOW_SEL_PIN, GPIO_PIN_RESET); /* 松开 → 释放 */
#else
  /* [原代码] 翻转模式：按一次翻一次，须先松开再按；上电已接地不会触发 */
  static uint8_t fired = 0U;
  if (key_stable == 0U)
  {
    if (fired == 0U)
    {
      HAL_GPIO_TogglePin(LOW_SEL_PORT, LOW_SEL_PIN);
      fired = 1U;
    }
  }
  else
  {
    fired = 0U;
  }
#endif
}

#if 0
/* [原代码] 翻转模式 + LED 反馈（LED 未焊时可忽略） */
static void KEY_Scan_toggle_with_led(void)
{
  static uint8_t fired = 0U;
  uint8_t now = (HAL_GPIO_ReadPin(KEY_PORT, KEY_PIN) == GPIO_PIN_SET) ? 1U : 0U;
  if (now != key_sample) { key_sample = now; key_tick = HAL_GetTick(); return; }
  if ((HAL_GetTick() - key_tick) < KEY_DEBOUNCE_MS) return;
  if (now == key_stable) return;
  key_stable = now;
  if (key_stable == 0U && fired == 0U)
  {
    HAL_GPIO_TogglePin(LOW_SEL_PORT, LOW_SEL_PIN);
    HAL_GPIO_TogglePin(LED_PORT, LED_PIN);
    fired = 1U;
  }
  else if (key_stable == 1U) { fired = 0U; }
}
#endif
/* ========== [KEY] 按键扩展：实现 END ========== */
#endif /* KEY_FEATURE_ENABLE */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init(); /* 初始化 HAL、NVIC 优先级分组、SysTick 1ms 节拍 */

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config(); /* 使能 HSE/PLL，SYSCLK=72MHz，APB1=36MHz 等 */

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  /* Initialize all configured peripherals */
  /* MX_GPIO_Init();   GPIO：PB1 输出、PB5 输出默认高(吸合)等 */
  MX_GPIO_Init();        /* GPIO：PB1 输出、PB5 输出默认低(释放)等 */
  MX_USART2_UART_Init(); /* 串口：PA2/PA3，115200 */
  /* USER CODE BEGIN 2 */
  HAL_UART_Receive_IT(&huart2, &rx, 1); /* 开第一次中断接收：收到 1 字节后进入回调 */
  /* ========== [KEY] 按键扩展：启动后无需额外动作（GPIO 已在 MX_GPIO_Init 里初始化）========== */
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
#if KEY_FEATURE_ENABLE
  while (1) /* [KEY] 主循环：串口在中断处理；按键在此轮询 */
#else
  /* [原代码] 加按键前：主循环为空，仅串口中断工作
  while (1)
  {
  }
  */
  while (1) /* [原代码] 空循环，串口在后台中断处理 */
#endif
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
#if KEY_FEATURE_ENABLE
    /* ========== [KEY] 按键扩展：主循环扫描 BEGIN ========== */
    KEY_Scan(); /* 按下一次 → 翻转一次继电器；与串口 H/L 并存 */
    /* ========== [KEY] 按键扩展：主循环扫描 END ========== */
#else
    /* [原代码] 可在此添加周期任务；当前为空 */
#endif
  }
  /* USER CODE END 3 */
}

/**
  * @brief  UART 接收完成回调：每收到 1 个字节 HAL 自动调用一次
  * @note   必须在此再次调用 HAL_UART_Receive_IT，否则只能收第一个字节
  */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance != USART2) /* 只处理 USART2 */
    return;                      /* 其他 UART 直接返回 */

  switch (rx) /* 根据收到的 ASCII 字符分支 */
  {
  case 'H': /* 大写 H：PB5 拉高 → 三极管导通 → 继电器吸合 → 走 3-4 低压直通支路 */
    HAL_GPIO_WritePin(LOW_SEL_PORT, LOW_SEL_PIN, GPIO_PIN_SET);
    /* delay_us(10); */
    /* HAL_GPIO_WritePin(LOW_SEL_PORT, LOW_SEL_PIN, GPIO_PIN_RESET); */
    break;
  case 'L': /* 大写 L：PB5 拉低 → 三极管截止 → 继电器释放 → 走 2-3 高压串阻支路 */
    HAL_GPIO_WritePin(LOW_SEL_PORT, LOW_SEL_PIN, GPIO_PIN_RESET);
    break;
  case 'T': /* 大写 T：翻转 PB1，仅试灯，与继电器无关 */
    HAL_GPIO_TogglePin(LED_PORT, LED_PIN);
    break;
  default: /* 其他字符：忽略 */
    break;
  }
  HAL_UART_Receive_IT(&huart2, &rx, 1); /* 重新启动下一字节接收，形成连续接收 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0}; /* 振荡器/PLL 配置结构体，先清零 */
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0}; /* 总线分频配置结构体，先清零 */

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE; /* 使用外部高速晶振 HSE */
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;                   /* 打开 HSE */
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV2;  /* HSE 先 2 分频再进 PLL（与晶振/手册一致） */
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;                 /* HSI 保持开，作备用 */
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;             /* 使能 PLL */
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;     /* PLL 输入来自 HSE */
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;             /* PLL 倍频系数 x9，配合分频得到 72MHz */
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)       /* 写入振荡器配置 */
  {
    Error_Handler(); /* 配置失败则进死循环停机 */
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2; /* 要更新的时钟域 */
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK; /* 系统时钟选 PLL 输出 */
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;        /* AHB 不分频 */
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;         /* APB1 最大 36MHz，AHB/2 */
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;          /* APB2 与 AHB 同频 */

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) /* FLASH 等状态周期与 72MHz 匹配 */
  {
    Error_Handler(); /* 失败则停机 */
  }
}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;                        /* 硬件外设为 USART2 */
  huart2.Init.BaudRate = 115200;                   /* 波特率 */
  huart2.Init.WordLength = UART_WORDLENGTH_8B;     /* 8 位数据 */
  huart2.Init.StopBits = UART_STOPBITS_1;          /* 1 位停止位 */
  huart2.Init.Parity = UART_PARITY_NONE;           /* 无校验 */
  huart2.Init.Mode = UART_MODE_TX_RX;              /* 收发 */
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;   /* 无流控 */
  huart2.Init.OverSampling = UART_OVERSAMPLING_16; /* 16 倍过采样 */
  if (HAL_UART_Init(&huart2) != HAL_OK)            /* 初始化并打开时钟、GPIO、NVIC */
  {
    Error_Handler(); /* 失败则停机 */
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0}; /* GPIO 配置结构体清零 */
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE(); /* 打开 GPIOD 时钟（晶振脚等） */
  __HAL_RCC_GPIOA_CLK_ENABLE(); /* 打开 GPIOA（USART2 用 PA2/PA3） */
  __HAL_RCC_GPIOB_CLK_ENABLE(); /* 打开 GPIOB（PB1、PB5） */

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET); /* Cube 生成：先写 PB1 低（随后用户区会改为灭灯） */

  /*Configure GPIO pin : PB1 */
  GPIO_InitStruct.Pin = GPIO_PIN_1;                  /* LED 引脚 */
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;        /* 推挽输出 */
  GPIO_InitStruct.Pull = GPIO_NOPULL;                /* 无上下拉 */
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;       /* 低速足够 */
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);            /* 应用 PB1 配置 */

  /*Configure GPIO pin : PB5 */
  GPIO_InitStruct.Pin = GPIO_PIN_5;                  /* 继电器驱动脚 */
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;            /* Cube 先配成输入（随后用户区改为输出） */
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);              /* 应用 PB5 临时为输入 */

  /* USER CODE BEGIN MX_GPIO_Init_2 */
    /* 默认吸合：PB5 高 → 继电器 3-4；发 L 后 PB5 低 → 释放走 2-3 */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET); /* 输出数据寄存器预置高（切输出后生效） */
    /* 默认不吸合：PB5 低 → 继电器释放走 2-3；后续如需切回默认吸合，可恢复下面两行 SET 写法 */
    /* HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET); */   /* 旧方案：输出数据寄存器预置高（切输出后生效） */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET);       /* 新方案：输出数据寄存器预置低（切输出后生效） */
    GPIO_InitStruct.Pin = GPIO_PIN_5;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;        /* 改为推挽输出，真正驱动继电器 */
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);            /* 再次初始化 PB5 为输出 */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET); /* 确保上电 PB5=高 */
    /* HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET); */   /* 旧方案：确保上电 PB5=高，继电器默认吸合 */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_RESET);       /* 新方案：确保上电 PB5=低，继电器默认不吸合 */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET); /* 低有效 LED：高电平=灯灭 */

#if KEY_FEATURE_ENABLE
    /* ========== [KEY] 按键扩展：GPIO 初始化（原电路不动，仅新增 PA0）BEGIN ========== */
    KEY_GPIO_Init();
    /* ========== [KEY] 按键扩展：GPIO 初始化 END ========== */
#else
    /* [原代码] 此处无按键初始化；KEY_FEATURE_ENABLE=0 时保持加按键前行为 */
#endif
  /* USER CODE END MX_GPIO_Init_2 */
  }


/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq(); /* 关总中断，避免继续在错误状态下运行 */
  while (1)        /* 死循环停机，等待复位或调试器 */
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
