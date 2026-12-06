#ifndef KEY_H
#define KEY_H

#define controllor_k1 0
#define controllor_joystick 1
#define executor_LED 0
#define executor_servo 1
#define servo_adc 0
#define servo_scan 1
#define servo_k1 2

void key_scan(uint16_t *key_cnt,
    uint8_t *controllor,
    uint8_t *executor,
    uint8_t *change_direction,
    uint8_t *breath_level,
    uint8_t *servo_mode);

#endif