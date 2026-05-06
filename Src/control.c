#include "control.h"

// Ham dieu khien Quat (Relay 1 - PB0)
void Control_Fan(uint8_t state) {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

// Ham dieu khien Den (Relay 2 - PB1)
void Control_Light(uint8_t state) {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

// Ham dieu khien Bom (Relay 3 - PB10)
void Control_Pump(uint8_t state) {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
