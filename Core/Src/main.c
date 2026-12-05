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
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "key.h"
//#include "datalist.h"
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

/* USER CODE BEGIN PV */
static uint16_t adc_val[2];                 //摇杆x、y轴 0~4095

static uint16_t breath_duty = 0;            //占空比
static uint8_t breath_direction = UP;        //1=正在变亮，0=正在变暗
static uint8_t breath_level = 0;            //呼吸挡位
static int8_t breath_index = 0;             //此时呼吸的LED灯编号，A板为0、1，B板为2、3
static int8_t breath_circular = 0;          //LED轮流呼吸次数
static uint8_t led_change_direction = UP;   //UP表示1->4,DOWN表示4->1

static uint8_t servo_mode = servo_scan;     //舵机模式
static int16_t servo_angle = 0;             //当前舵机度数
static uint8_t servo_direction = UP;        //UP代表0->180

static uint16_t key_cnt[3];                 //10ms记一次，5<cnt<100为有效按下，>100为有效长按
static uint8_t executor = executor_LED;     //执行器默认为LED
static uint8_t controllor = controllor_k1;  //控制器默认为k1


/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */


//LED切换函数
static void LED_change(void)
{
  if(led_change_direction == UP)
  {
    if(breath_index == 3)
    {
      breath_index = 0;
      if(breath_circular == 9) breath_circular = 0;
      else breath_circular++;
    }
    else
    {
      breath_index ++;
    }
  }
  else
  {
    if(breath_index == 0)
    {
      breath_index = 3;
      if(breath_circular == 0) breath_circular = 9;
      else breath_circular--;
    }else{
      breath_index --;
    }

  }
}


//呼吸灯呼吸函数
static void breath_tick(void)
{
  if(breath_direction == UP)
  {
    breath_duty ++;
    if(breath_duty == 999)
    {
      breath_direction = DOWN;
    }
  }else{
    breath_duty --;
    if(breath_duty == 0)
    {
      breath_direction = UP ;
      LED_change();
    }
  }
}

//servo，k1改变角度函数
void servo_angle_k1(){
  if(servo_direction == UP)
  {
    if(180 - servo_angle <= 10) 
    {
      servo_angle = 180;
      servo_direction = DOWN;
    }else{
      servo_angle += 10;
    }
  }
  else
  {
    if(servo_angle <= 10)
    {
      servo_angle = 0;
      servo_direction = UP;
    }else{
      servo_angle -= 10;
    }
  }
}

//TIM2控制不同挡位、舵机角度
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) //每1ms执行一次
{
  if(htim->Instance == TIM2)
  {
    //呼吸灯闪烁
    switch(breath_level){
      case 0:
      breath_duty = 0;
      breath_direction = UP;   //防止重启时0--
      break;
      case 1:
      for(uint8_t i = 0; i < 4; i ++) breath_tick();
      break;
      case 2:
      for(uint8_t i = 0; i < 2; i ++) breath_tick();
      break;
      case 3:
      breath_tick();
      break;
    }
    if(breath_index == 0)
    {
      __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_3, breath_duty);
      __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 0);
    }
    else if(breath_index == 1)
    {
      __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, breath_duty);
      __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_3, 0);
    }
    //扫描模式
    if(servo_mode == servo_adc)
    {
      
    }
  }
}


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
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_USART1_UART_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
  HAL_ADC_Start_DMA(&hadc1, (uint32_t*)adc_val, 2); //把摇杆的数值传到adc_val
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_3);
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_4);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)//每秒100次
  {
    key_scan(key_cnt, &controllor, &executor, &led_change_direction, &breath_level, &servo_mode);
    
    HAL_Delay(10);

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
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
  __disable_irq();
  while (1)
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
