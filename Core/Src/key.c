#include "main.h"
#include "key.h"

//k1长按，若执行器为LED，则切换增/减
//若执行器为舵机，则切换扫描/摇杆
static void key1_long(uint8_t *executor,
  uint8_t *led_change_direction,uint8_t *servo_mode)
{
  if(*executor == executor_LED)
  {
    if(*led_change_direction == DOWN) *led_change_direction = UP;
    else *led_change_direction = DOWN;
  }
  else
  {
    if(*servo_mode == servo_scan) *servo_mode = servo_adc;
    else *servo_mode = servo_scan;
  }
}
//k1短按，若执行器为LED，呼吸灯在0-3四个档位间循环切换
//若执行器为舵机，舵机加10度，直至180度；再次按K1，舵机减10度，直至0度。

static void key1_short(uint8_t *executor,uint8_t *breath_level)
{
  if(*executor == executor_LED)
  {
    if(*breath_level == 3) *breath_level = 0;
    else (*breath_level) ++;
  }
  else
  {
    servo_angle_k1();  //定义在主程序
  }
}

//k2按下，切换控制器
static void key2_press(uint8_t *controllor)
{
    if(*controllor == controllor_k1) *controllor = controllor_joystick;
    else *controllor = controllor_k1;
}

//k3按下，切换执行器
static void key3_press(uint8_t *executor)
{
    if(*executor == executor_LED) *executor = executor_servo;
    else *executor = executor_LED;
}

//采样法。10ms记一次，5<cnt<100为有效按下，>100为有效长按
void key_scan(uint16_t *key_cnt,
    uint8_t *controllor,
    uint8_t *executor,
    uint8_t *led_change_direction,
    uint8_t *breath_level,
    uint8_t *servo_mode)
{
  if(*controllor == controllor_k1)   //若控制器不为k1，则失能
    {
        if(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_4) == GPIO_PIN_RESET)
        {
        key_cnt[0]++;
        }else{
        if(key_cnt[0]>=100)
        {
            //k1长按执行
            key1_long(executor,led_change_direction,servo_mode);
        }
        else if(key_cnt[0]>5)
        {
            //k1短按执行
            key1_short(executor,breath_level);
        }
        key_cnt[0] = 0;
        }
    }
  
    if(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_5) == GPIO_PIN_RESET)
    {
      key_cnt[1]++;
    }else{
      if(key_cnt[1]>5)
      {
        //k2短按执行
        key2_press(controllor);
      }
      key_cnt[1] = 0;
    }
  
    if(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_6) == GPIO_PIN_RESET)
    {
      key_cnt[2]++;
    }else{
      if(key_cnt[2]>5)
      {
        //k3短按执行
        key3_press(executor);
      }
      key_cnt[2] = 0;
    }
  
}
