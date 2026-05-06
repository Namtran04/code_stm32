#ifndef __LORA_H
#define __LORA_H

#include "stm32f1xx_hal.h"
#include <string.h>
#include <stdint.h>

/* ==============================================================
 *  CAU HINH
 *  M0, M1 da cam GND cung -> NORMAL mode mac dinh phan cung
 * ============================================================== */

/* UART ket noi voi LoRa E32 */
#define LORA_UART           huart1

/* Timeout truyen UART (ms) */
#define LORA_TX_TIMEOUT     3000

/* Kich thuoc buffer nhan 1 goi JSON */
#define LORA_RX_BUF_SIZE    512

/* ==============================================================
 *  API PUBLIC
 * ============================================================== */

/* Khoi tao: xoa buffer, bat dau nhan ngat UART */
void    LoRa_Init(void);

/* Gui chuoi ky tu qua UART */
void    LoRa_SendString(const char *str);

/* Gui mang byte qua UART */
void    LoRa_SendData(const uint8_t *data, uint16_t len);

/* Goi tu HAL_UART_RxCpltCallback de gom byte */
void    LoRa_RxCallback(void);

/* Tra ve 1 neu da nhan xong 1 goi JSON, 0 neu chua */
uint8_t LoRa_IsDataReady(void);

/* Sao chep du lieu nhan ra out_buf va reset buffer noi bo */
void    LoRa_GetData(char *out_buf, uint16_t buf_size);

#endif /* __LORA_H */
