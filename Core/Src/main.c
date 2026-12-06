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
#include "OLED.h"
//#include "datalist.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define adc_mid  2048
#define low_limit   1248
#define high_limit   2482



/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static uint16_t adc_val[2];                 //摇杆x、y轴 0~4095
static uint8_t tx[10];
static uint32_t tx_tick = 0;
static uint32_t oled_tick = 0;
static uint8_t comm = 0;

static uint16_t breath_duty = 0;            //占空比
static uint16_t blink_duty = 0;             //闪烁计时，摇杆时启用
static uint8_t breath_direction = UP;       //1=正在变亮，0=正在变暗
static uint8_t breath_level = 0;            //呼吸挡位
static int8_t breath_index = 0;             //此时呼吸的LED灯编号，A板为0、1，B板为2、3
static int8_t breath_circular = 0;          //LED轮流呼吸次数
static uint8_t led_change_direction = UP;   //UP表示1->4,DOWN表示4->1

static uint8_t servo_mode = servo_adc;     //舵机模式
static uint8_t servo_angle = 90;             //当前舵机度数
static uint8_t servo_direction = UP;        //UP代表0->180

static uint16_t key_cnt[3];                 //10ms记一次，5<cnt<100为有效按下，>100为有效长按
static uint8_t joystick_mode = 0;           //0=不推 1=X前 2=X后 3=Y前 4=Y后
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

//灯的行为：0灭 1呼吸 2闪D1D2 3闪D3D4
static uint8_t get_led_mode(void)
{
  if(executor == executor_servo)
  {
    return 0;                          //舵机模式，灯灭
  }

  if(controllor == controllor_k1)
  {
    if(breath_level == 0)
    {
      return 0;                        //0档 = 灭
    }
    return 1;                          //其余档位 = 呼吸
  }

  switch(joystick_mode)                //摇杆模式
  {
    case 1:
    case 2:  return 1;                 //X轴 = 呼吸
    case 3:  return 2;                 //Y前 = D1D2闪
    case 4:  return 3;                 //Y后 = D3D4闪
    default: return 0;                 //不推 = 灭
  }
}


//k1短按改变舵机角度函数
void k1_servo_10(void){
  servo_mode = servo_k1;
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

// x、y轴优先级判断
// 0=无 1=X前 2=X后 3=Y前 4=Y后
static uint8_t joystick_dir(void)
{
  int16_t dx = (int16_t)adc_val[0] - adc_mid;
  int16_t dy = (int16_t)adc_val[1] - adc_mid;
  //取正
  int16_t ax = (dx >= 0) ? dx : -dx;
  int16_t ay = (dy >= 0) ? dy : -dy;

  if(adc_val[0] > low_limit && adc_val[0] < high_limit) ax = 0;
  if(adc_val[1] > low_limit && adc_val[1] < high_limit) ay = 0;

  // 两轴都在阈值内，都无效
  if(ax == 0 && ay == 0) return 0;
  // 只有一边有效，直接给那一边
  if(ax == 0) return (dy > 0) ? 4 : 3;
  if(ay == 0) return (dx > 0) ? 1 : 2;
  // 两轴都推了，防止多次触发
  if(ay > ax + 200)
  {
    return (dy > 0) ? 4 : 3;
  }
  return (dx > 0) ? 1 : 2;
}

//摇杆控灯函数
static void joystick_led_tick(void)
{
  switch(joystick_mode)
  {
    case 0:
      breath_duty = 0;
      breath_direction = UP;
      __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_3, 0);
      __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 0);
      break;

    case 1:
    case 2:
      if(joystick_mode == 1)
      {
        led_change_direction = UP;   //D1→D4，计数加
      }
      else
      {
        led_change_direction = DOWN; //D4→D1，计数减
      }
      breath_level = 2;
      breath_tick();
      breath_tick();                 //2档：每ms两次 = 999ms一周期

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
      else
      {
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_3, 0);
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 0);
      }
      break;

    case 3:
    case 4:
      blink_duty ++;
      if(blink_duty >= 1000)
      {
        blink_duty = 0;              //1秒一轮
      }

      if(joystick_mode == 3 && blink_duty < 500)
      {
        //前半秒亮：D1、D2 同亮
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_3, 999);
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 999);

      }
      else
      {
        //后半秒灭；case 4 时 A 板没有 D3/D4，全程灭
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_3, 0);
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 0);
      }
      break;
  }
}

//摇杆控舵机，1ms调用一次
static void joystick_servo(void)
{
  static uint8_t div = 0;
  static uint8_t last_mode = 0;

  //刚推入 Y 轴时，决定扫描的起步方向
  if(joystick_mode != last_mode)
  {
    last_mode = joystick_mode;

    if(joystick_mode == 3)
    {
      servo_direction = UP;                 //Y前：90→180→0…
    }
    if(joystick_mode == 4)
    {
      servo_direction = DOWN;               //Y后：90→0→180…
    }
  }

  if(++div < 5)
  {
    return;                                 //每5ms才走一度
  }
  div = 0;

  switch(joystick_mode)
  {
    case 0:                                 //不推：回中 90
      if(servo_angle > 90)
      {
        servo_angle --;
      }
      else if(servo_angle < 90)
      {
        servo_angle ++;
      }
      break;

    case 1:                                 //X前：加，到 180 停
      if(servo_angle < 180)
      {
        servo_angle ++;
      }
      break;

    case 2:                                 //X后：减，到 0 停
      if(servo_angle > 0)
      {
        servo_angle --;
      }
      break;

    case 3:                                 //Y前：往返扫描
    case 4:                                 //Y后：往返扫描
      if(servo_direction == UP)
      {
        if(servo_angle >= 180)
        {
          servo_direction = DOWN;
        }
        else
        {
          servo_angle ++;
        }
      }
      else
      {
        if(servo_angle <= 0)
        {
          servo_direction = UP;
        }
        else
        {
          servo_angle --;
        }
      }
      break;
  }
}

//K1长按触发的舵机扫描
static void k1_servo_scan(void)
{
  static uint8_t div = 0;
  static uint8_t last_servo_mode = servo_adc;

  if(servo_mode != last_servo_mode)      //刚进入扫描
  {
    last_servo_mode = servo_mode;
    if(servo_mode == servo_scan)
    {
      servo_direction = UP;              //90→180 起
    }
  }

  if(++div < 5)
  {
    return;
  }
  div = 0;

  if(servo_direction == UP)
  {
    if(servo_angle >= 180)
    {
      servo_direction = DOWN;
    }
    else
    {
      servo_angle ++;
    }
  }
  else
  {
    if(servo_angle <= 0)
    {
      servo_direction = UP;
    }
    else
    {
      servo_angle --;
    }
  }
}

//TIM2
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) //每1ms执行一次
{
  if(htim->Instance == TIM2)
  {
    if(controllor == controllor_joystick){
      if(executor == executor_LED)          //摇杆+LED
      {
        joystick_led_tick();
      }
      else if(executor == executor_servo)     //摇杆+舵机
      {
        joystick_servo();
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_3, 0);
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 0);
      }
    }
    else if(executor == executor_servo)       //K1 + 舵机
    {
      if(servo_mode == servo_k1) {}
       else if(servo_mode == servo_scan)
      {
        k1_servo_scan();                      //长按切换后：持续扫描
      }
      __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_3, 0);
      __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 0);
    }                                         //k1 + LED
    else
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
      }else
      {
        //3、4号灯时，12灯不动
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_3, 0);
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 0);
      }
    }
  }
}

//uart组帧、发送
void uart_send_state(void)
{

  tx[0] = 0xAA;
  tx[1] = 0x55;
  tx[2] = get_led_mode();               //0灭 1呼吸 2闪D1D2 3闪D3D4
  tx[3] = breath_level;                 //呼吸灯挡位
  tx[4] = (uint8_t)breath_index;        //当前呼吸的led
  tx[5] = led_change_direction;         //UP=1 DOWN=0
  tx[6] = (uint8_t)breath_circular;     //0~9
  tx[7] = controllor;                   //k1是0，摇杆是1
  tx[8] = executor;                     //led是0，舵机是1
  tx[9] = servo_angle;                  //0~180


  HAL_UART_Transmit(&huart1, tx, 10, 10);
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
  OLED_init();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)                             //每秒100次
  {
    key_scan(key_cnt, &controllor, &executor, &led_change_direction, &breath_level, &servo_mode);
    if(controllor == controllor_joystick)
    {
        joystick_mode = joystick_dir();
    }

    if(HAL_GetTick() - oled_tick >= 200)    //200ms刷一次oled
    {
      oled_tick = HAL_GetTick();
      OLED_operate_gram(PEN_CLEAR);

      OLED_printf(0, 0, "LEVEL:%d CYC:%d", breath_level, breath_circular);
      OLED_printf(1, 0, "CTRL :%s", (controllor == controllor_k1) ? "K1" : "JOY");
      OLED_printf(2, 0, "EXEC :%s", (executor == executor_LED) ? "LED" : "SERVO");
      OLED_printf(3, 0, "ANG  :%3d", servo_angle);
      OLED_printf(4, 0, "COMM :%c", comm ? 'Y' : 'N');

      OLED_refresh_gram(); 
    }

    if(HAL_GetTick() - tx_tick >= 100)      //100ms传一次数据
    {
      tx_tick = HAL_GetTick();
      uart_send_state();
    }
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
