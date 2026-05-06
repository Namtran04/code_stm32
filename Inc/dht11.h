#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f1xx_hal.h"



/* Struct chua du lieu doc tu DHT11 */
typedef struct {
    float Temperature;   
    float Humidity;      
} DHT11_Data_TypeDef;

/* Ma tra ve */
#define DHT11_OK            1
#define DHT11_ERROR         0

/* API */
void    DHT11_Init(void);
uint8_t DHT11_Read(DHT11_Data_TypeDef *DHT_Data);

#endif /* __DHT11_H */
