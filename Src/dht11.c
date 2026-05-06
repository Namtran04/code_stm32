#include "dht11.h"

/* ============================================================
 *
 * ============================================================ */
#define DHT11_PORT          GPIOA
#define DHT11_PIN           GPIO_PIN_4
#define DHT11_GPIO_CLK_EN() __HAL_RCC_GPIOA_CLK_ENABLE()

/* Timeout cho cac vong cho */
#define DHT11_TIMEOUT       10000

/* ============================================================
 * Delay micro giay dung DWT (chinh xac, khong can Timer)
 * ============================================================ */
static void delay_us_init(void) {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;  // Bat trace
    DWT->CYCCNT = 0;                                 // Reset bo dem
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;            // Bat DWT counter
}

static void delay_us(uint32_t us) {
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000UL);
    while ((DWT->CYCCNT - start) < ticks);
}

/* ============================================================
 * Cau hinh GPIO Output / Input
 * ============================================================ */
static void Set_Pin_Output(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin   = GPIO_Pin;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOx, &GPIO_InitStruct);
}

static void Set_Pin_Input(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin  = GPIO_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOx, &GPIO_InitStruct);
}

/* ============================================================
 * Doc 1 byte (8 bit) tu DHT11
 * Tra ve 0xFF neu timeout
 * ============================================================ */
static uint8_t read_byte(void) {
    uint8_t  data    = 0;
    uint32_t timeout = 0;

    for (int j = 0; j < 8; j++) {
        /* Cho chan len HIGH (bat dau bit) */
        timeout = DHT11_TIMEOUT;
        while (!HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN)) {
            if (--timeout == 0) return 0xFF; // Timeout
        }

        /* Doi 40us roi sample */
        delay_us(40);

        if (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN)) {
            data |= (1 << (7 - j));  // Bit = 1

            /* Cho chan xuong LOW de ket thuc bit 1 */
            timeout = DHT11_TIMEOUT;
            while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN)) {
                if (--timeout == 0) return 0xFF; // Timeout
            }
        }
        /* Bit = 0: khong can cho them, vong lap tiep theo tu cho HIGH */
    }
    return data;
}

/* ============================================================
 * DHT11_Init - Khoi tao GPIO va DWT
 * Goi 1 lan trong main() truoc khi dung DHT11_Read()
 * ============================================================ */
void DHT11_Init(void) {
    DHT11_GPIO_CLK_EN();          // Bat clock GPIOA
    delay_us_init();              // Khoi tao DWT delay

    Set_Pin_Output(DHT11_PORT, DHT11_PIN);
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET); // Idle HIGH
    HAL_Delay(1000);              // Cho cam bien on dinh sau khi cap nguon
}

/* ============================================================
 * DHT11_Read - Doc nhiet do va do am
 * Tra ve DHT11_OK (1) neu thanh cong, DHT11_ERROR (0) neu loi
 * ============================================================ */
uint8_t DHT11_Read(DHT11_Data_TypeDef *DHT_Data) {
    uint8_t  rh_int   = 0, rh_dec   = 0;
    uint8_t  temp_int = 0, temp_dec = 0;
    uint8_t  checksum = 0;
    uint32_t timeout  = 0;

    /* ----------------------------------------------------------
     * BUOC 1: MCU gui Start Signal
     * Keo thap = 18ms, sau do tha (pull-up)
     * ---------------------------------------------------------- */
    Set_Pin_Output(DHT11_PORT, DHT11_PIN);
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_RESET);
    HAL_Delay(18);
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    delay_us(20);                 // Cho 20-40us roi chuyen sang Input

    Set_Pin_Input(DHT11_PORT, DHT11_PIN);

    /* ----------------------------------------------------------
     * BUOC 2: Cho DHT11 keo thap (Response LOW ~80us)
     * ---------------------------------------------------------- */
    timeout = DHT11_TIMEOUT;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN)) {
        if (--timeout == 0) return DHT11_ERROR;
    }

    /* ----------------------------------------------------------
     * BUOC 3: Cho DHT11 keo cao (Response HIGH ~80us)
     * ---------------------------------------------------------- */
    timeout = DHT11_TIMEOUT;
    while (!HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN)) {
        if (--timeout == 0) return DHT11_ERROR;
    }

    /* ----------------------------------------------------------
     * BUOC 4: Cho ket thuc Response HIGH, bat dau truyen data
     * ---------------------------------------------------------- */
    timeout = DHT11_TIMEOUT;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN)) {
        if (--timeout == 0) return DHT11_ERROR;
    }

    /* ----------------------------------------------------------
     * BUOC 5: Doc 40 bit du lieu (5 byte)
     * ---------------------------------------------------------- */
    rh_int   = read_byte();   // Byte 1: Humidity integer
    rh_dec   = read_byte();   // Byte 2: Humidity decimal (DHT11 = 0)
    temp_int = read_byte();   // Byte 3: Temperature integer
    temp_dec = read_byte();   // Byte 4: Temperature decimal (DHT11 = 0)
    checksum = read_byte();   // Byte 5: Checksum

    /* Kiem tra timeout trong read_byte */
    if (rh_int == 0xFF || rh_dec == 0xFF ||
        temp_int == 0xFF || temp_dec == 0xFF || checksum == 0xFF) {
        return DHT11_ERROR;
    }

    /* ----------------------------------------------------------
     * BUOC 6: Kiem tra Checksum
     * ---------------------------------------------------------- */
    if (checksum != (uint8_t)(rh_int + rh_dec + temp_int + temp_dec)) {
        return DHT11_ERROR;
    }

    /* ----------------------------------------------------------
     * BUOC 7: Luu ket qua
     * DHT11: byte decimal luon = 0, nhung van cong cho tuong thich
     * ---------------------------------------------------------- */
    DHT_Data->Humidity    = (float)rh_int   + (float)rh_dec   / 10.0f;
    DHT_Data->Temperature = (float)temp_int + (float)temp_dec / 10.0f;

    /* Tra chan ve Idle HIGH */
    Set_Pin_Output(DHT11_PORT, DHT11_PIN);
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);

    return DHT11_OK;
}
