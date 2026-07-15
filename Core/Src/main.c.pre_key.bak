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
 * 3) MX_GPIO_Init() 配置 PB1(LED)、PB5(LOW_SEL/继电器驱动)
 * 4) MX_USART2_UART_Init() 配置 USART2，115200 8N1
 * 5) HAL_UART_Receive_IT() 启动每接收 1 字节进中断回调
 * 6) while(1) 空循环，实际工作在中断里完成
 * 7) 收到 1 字节 → USART2 中断 → HAL_UART_RxCpltCallback() 解析 H/L/T 并再次启动接收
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
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);   /* 配置 RCC 时钟树 */
static void MX_GPIO_Init(void); /* 配置 GPIO */
static void MX_USART2_UART_Init(void); /* 配置 USART2 */
/* USER CODE BEGIN PFP */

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

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1) /* 主循环：无阻塞任务，串口在后台中断处理 */
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    /* 可在此添加周期任务；当前为空 */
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
