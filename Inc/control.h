#ifndef __CONTROL_H
#define __CONTROL_H

#include "stm32f1xx_hal.h"

typedef struct {
    uint8_t fan;
    uint8_t light;
    uint8_t pump;
} DeviceState;

// Khai báo hàm
void Control_Fan(uint8_t state);
void Control_Light(uint8_t state);
void Control_Pump(uint8_t state);

#endif
