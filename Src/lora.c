/* ==============================================================
 *  lora.c
 * ============================================================== */
#include "lora.h"
#include "usart.h"

static uint8_t  s_rx_byte;
static char     s_rx_buf[LORA_RX_BUF_SIZE];
static uint16_t s_rx_idx    = 0;
static uint8_t  s_rx_ready  = 0;
static uint8_t  s_in_packet = 0;

void LoRa_Init(void)
{
    memset(s_rx_buf, 0, sizeof(s_rx_buf));
    s_rx_idx    = 0;
    s_rx_ready  = 0;
    s_in_packet = 0;
    HAL_UART_Receive_IT(&LORA_UART, &s_rx_byte, 1);
}

void LoRa_SendString(const char *str)
{
    if (str == NULL) return;
    HAL_UART_Transmit(&LORA_UART,
                      (uint8_t *)str,
                      (uint16_t)strlen(str),
                      LORA_TX_TIMEOUT);
}

void LoRa_SendData(const uint8_t *data, uint16_t len)
{
    if (data == NULL || len == 0) return;
    HAL_UART_Transmit(&LORA_UART,
                      (uint8_t *)data,
                      len,
                      LORA_TX_TIMEOUT);
}

/* ==============================================================
 *  LoRa_RxCallback
 *  - '{' -> bat dau goi moi
 *  - '}' -> ket thuc goi, set ready
 *  - Chi ghi khi s_in_packet = 1
 * ============================================================== */
void LoRa_RxCallback(void)
{
    char c = (char)s_rx_byte;

    if (c == '{')
    {
        s_rx_idx    = 0;
        s_rx_ready  = 0;
        s_in_packet = 1;
        memset(s_rx_buf, 0, sizeof(s_rx_buf));
        s_rx_buf[s_rx_idx++] = c;
    }
    else if (c == '}' && s_in_packet)
    {
        if (s_rx_idx < LORA_RX_BUF_SIZE - 1)
        {
            s_rx_buf[s_rx_idx++] = c;
            s_rx_buf[s_rx_idx]   = '\0';
            s_rx_ready  = 1;
            s_rx_idx    = 0;
            s_in_packet = 0;
        }
        else
        {
            s_rx_idx    = 0;
            s_rx_ready  = 0;
            s_in_packet = 0;
            memset(s_rx_buf, 0, sizeof(s_rx_buf));
        }
    }
    else if (s_in_packet)
    {
        if (s_rx_idx < LORA_RX_BUF_SIZE - 1)
        {
            s_rx_buf[s_rx_idx++] = c;
        }
        else
        {
            s_rx_idx    = 0;
            s_rx_ready  = 0;
            s_in_packet = 0;
            memset(s_rx_buf, 0, sizeof(s_rx_buf));
        }
    }

    HAL_UART_Receive_IT(&LORA_UART, &s_rx_byte, 1);
}

uint8_t LoRa_IsDataReady(void)
{
    return s_rx_ready;
}

void LoRa_GetData(char *out_buf, uint16_t buf_size)
{
    if (out_buf == NULL) return;
    strncpy(out_buf, s_rx_buf, buf_size - 1);
    out_buf[buf_size - 1] = '\0';
    memset(s_rx_buf, 0, sizeof(s_rx_buf));
    s_rx_idx    = 0;
    s_rx_ready  = 0;
    s_in_packet = 0;
}
