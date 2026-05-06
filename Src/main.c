/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : STM32F103C8T6 - LoRa Gateway 
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "usart.h"
#include "gpio.h"

/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "lcd_i2c.h"
#include "dht11.h"
#include "control.h"
#include "lora.h"
/* USER CODE END Includes */

/* USER CODE BEGIN PD */
#define DEVICE_ID            "stm32_2"

#define THRESH_SOIL_LOW      30
#define THRESH_SOIL_HIGH     60
#define THRESH_TEMP_HIGH     32.0f
#define THRESH_TEMP_LOW      29.0f
#define THRESH_LIGHT_DARK    2800
#define THRESH_LIGHT_BRIGHT  2200

#define SEND_INTERVAL_MS     15000
#define DHT11_INTERVAL_MS    2000
/* USER CODE END PD */

/* USER CODE BEGIN PV */
uint16_t adc_buffer[4];

DHT11_Data_TypeDef DHT11_Data;

typedef struct {
    uint8_t mode;    /* 0 = manual, 1 = auto */
    uint8_t status;  /* 0 = off,    1 = on   */
} ActorState_t;

ActorState_t pump  = {1, 0};
ActorState_t fan   = {1, 0};
ActorState_t light = {1, 0};

static uint32_t last_send_tick   = 0;
static uint32_t last_dht_tick    = 0;
static char     lcd_str[32];

static float g_temp     = 25.0f;
static float g_humi     = 50.0f;
static int   g_soil_avg = 50;
static int   g_light    = 2000;
/* USER CODE END PV */

void SystemClock_Config(void);

/* USER CODE BEGIN PFP */
static int  Calc_Moisture_Pct(uint16_t adc_val);
static void Parse_LoRa_JSON(const char *json);
static void Apply_Auto_Control(void);
static void Apply_Actor_Output(void);
static void Send_JSON_LoRa(void);
static void Update_LCD(void);
static int  json_get_int(const char *json, const char *key);
static int  json_get_string(const char *json, const char *key,
                             char *out, int out_len);
/* USER CODE END PFP */

/* USER CODE BEGIN 0 */

static int Calc_Moisture_Pct(uint16_t adc_val)
{
    int pct = (int)((4095.0f - (float)adc_val) / 4095.0f * 100.0f);
    if (pct < 0)   return 0;
    if (pct > 100) return 100;
    return pct;
}

static int json_get_string(const char *json, const char *key,
                            char *out, int out_len)
{
    char search[64];
    snprintf(search, sizeof(search), "\"%s\"", key);
    const char *pos = strstr(json, search);
    if (!pos) return 0;

    pos += strlen(search);
    while (*pos == ' ' || *pos == ':') pos++;
    if (*pos != '"') return 0;
    pos++;

    int i = 0;
    while (*pos && *pos != '"' && i < out_len - 1)
        out[i++] = *pos++;
    out[i] = '\0';
    return 1;
}

static int json_get_int(const char *json, const char *key)
{
    char search[64];
    snprintf(search, sizeof(search), "\"%s\"", key);
    const char *pos = strstr(json, search);
    if (!pos) return -999;

    pos += strlen(search);
    while (*pos == ' ' || *pos == ':') pos++;
    if (*pos == '\0') return -999;

    return (int)strtol(pos, NULL, 10);
}

static void Parse_LoRa_JSON(const char *json)
{
    char id_dev[32]   = {0};
    char id_actor[32] = {0};

    if (json == NULL || json[0] != '{') return;

    if (!json_get_string(json, "idDevice", id_dev, sizeof(id_dev))) return;
    if (strcmp(id_dev, DEVICE_ID) != 0) return;

    if (!json_get_string(json, "idActor", id_actor, sizeof(id_actor))) return;

    int mode   = json_get_int(json, "mode");
    int status = json_get_int(json, "status");

    if (mode == -999) return;

    ActorState_t *actor = NULL;
    if      (strcmp(id_actor, "pump2")  == 0) actor = &pump;
    else if (strcmp(id_actor, "fan2")   == 0) actor = &fan;
    else if (strcmp(id_actor, "light2") == 0) actor = &light;
    if (actor == NULL) return;

    actor->mode = (uint8_t)mode;

    if (mode == 0 && status != -999)
        actor->status = (uint8_t)(status > 0 ? 1 : 0);
}

static void Apply_Auto_Control(void)
{
    if (pump.mode == 1) {
        if      (g_soil_avg < THRESH_SOIL_LOW)  pump.status = 1;
        else if (g_soil_avg > THRESH_SOIL_HIGH) pump.status = 0;
    }
    if (fan.mode == 1) {
        if      (g_temp > THRESH_TEMP_HIGH) fan.status = 1;
        else if (g_temp < THRESH_TEMP_LOW)  fan.status = 0;
    }
    if (light.mode == 1) {
        /* So sanh ADC tho: gia tri cao = toi -> bat den */
        if      (g_light > THRESH_LIGHT_DARK)   light.status = 1;
        else if (g_light < THRESH_LIGHT_BRIGHT) light.status = 0;
    }
}

static void Apply_Actor_Output(void)
{
    Control_Pump(pump.status);
    Control_Fan(fan.status);
    Control_Light(light.status);
}

static void Send_JSON_LoRa(void)
{
    static char buf[512];

    int lux = (int)((4095 - g_light) / 4095.0f * 1000.0f);
    if (lux < 0)    lux = 0;
    if (lux > 1000) lux = 1000;

    int len = snprintf(buf, sizeof(buf),
        "{"
          "\"idDevice\":\"%s\","
          "\"actors\":["
            "{\"idActor\":\"pump2\",\"typeActor\":\"pump\","
             "\"mode\":%d,\"status\":%d},"
            "{\"idActor\":\"fan2\",\"typeActor\":\"fan\","
             "\"mode\":%d,\"status\":%d},"
            "{\"idActor\":\"light2\",\"typeActor\":\"light\","
             "\"mode\":%d,\"status\":%d}"
          "],"
          "\"sensors\":["
            "{\"idSensor\":\"soil2\",\"value\":%d,\"unit\":\"%%\"},"
            "{\"idSensor\":\"temp_dht11_2\",\"value\":%.1f,\"unit\":\"C\"},"
            "{\"idSensor\":\"humi_dht11_2\",\"value\":%.1f,\"unit\":\"%%\"},"
            "{\"idSensor\":\"light_ss_2\",\"value\":%d,\"unit\":\"lx\"}"
          "]"
        "}\n",
        DEVICE_ID,
        pump.mode,  pump.status,
        fan.mode,   fan.status,
        light.mode, light.status,
        g_soil_avg, g_temp, g_humi, lux
    );

    LoRa_SendData((uint8_t *)buf, (uint16_t)len);
}

static void Update_LCD(void)
{
    snprintf(lcd_str, sizeof(lcd_str), "T:%02dC H:%02d%% S:%02d%%",
             (int)g_temp, (int)g_humi, g_soil_avg);
    lcd_goto_xy(0, 0);
    lcd_send_string(lcd_str);

    snprintf(lcd_str, sizeof(lcd_str), "P:%d F:%d L:%d",
             pump.status, fan.status, light.status);
    lcd_goto_xy(1, 0);
    lcd_send_string(lcd_str);
}

/* USER CODE END 0 */

/* ============================================================
 *  MAIN
 * ============================================================ */
int main(void)
{
    HAL_Init();
    SystemClock_Config();

    MX_GPIO_Init();
    MX_DMA_Init();
    MX_ADC1_Init();
    MX_USART1_UART_Init();
    MX_I2C1_Init();

    /* USER CODE BEGIN 2 */
    HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_buffer, 4);

    lcd_init();
    lcd_goto_xy(0, 0);
    lcd_send_string("System Starting..");
    HAL_Delay(1000);
    lcd_clear();

    DHT11_Init();

    LoRa_Init();

    if (DHT11_Read(&DHT11_Data) == DHT11_OK) {
        g_temp = DHT11_Data.Temperature;
        g_humi = DHT11_Data.Humidity;
    }

    last_send_tick = HAL_GetTick();
    last_dht_tick  = HAL_GetTick();
    /* USER CODE END 2 */

    while (1)
    {
        uint32_t now = HAL_GetTick();

        /* BUOC 1: Kiem tra ban tin LoRa moi */
        if (LoRa_IsDataReady())
        {
            static char rx_json[LORA_RX_BUF_SIZE];
            LoRa_GetData(rx_json, sizeof(rx_json));
            Parse_LoRa_JSON(rx_json);
        }

        /* BUOC 2: Doc cam bien ADC */
        g_light    = (int)adc_buffer[0];
        g_soil_avg = ( Calc_Moisture_Pct(adc_buffer[1])
                     + Calc_Moisture_Pct(adc_buffer[2])
                     + Calc_Moisture_Pct(adc_buffer[3]) ) / 3;

        /* BUOC 2b: Doc DHT11 moi 2s */
        if (now - last_dht_tick >= DHT11_INTERVAL_MS)
        {
            last_dht_tick = now;
            if (DHT11_Read(&DHT11_Data) == DHT11_OK)
            {
                g_temp = DHT11_Data.Temperature;
                g_humi = DHT11_Data.Humidity;
            }
            /* Neu loi: giu nguyen gia tri cu, khong ghi de bang 0 */
        }

        /* BUOC 3: Dieu khien AUTO (chi anh huong mode==1) */
        Apply_Auto_Control();

        /* BUOC 4: Xuat GPIO */
        Apply_Actor_Output();

        /* BUOC 5: Cap nhat LCD */
        Update_LCD();

        /* BUOC 6: Gui JSON len LoRa moi 15s */
        if (now - last_send_tick >= SEND_INTERVAL_MS)
        {
            last_send_tick = now;
            Send_JSON_LoRa();
        }

        HAL_Delay(100);
    }
}

/* USER CODE BEGIN 4 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == huart1.Instance)
        LoRa_RxCallback();
}
/* USER CODE END 4 */

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef       RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef       RCC_ClkInitStruct = {0};
    RCC_PeriphCLKInitTypeDef PeriphClkInit     = {0};

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
    RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    RCC_OscInitStruct.HSIState       = RCC_HSI_ON;
    RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL     = RCC_PLL_MUL9;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) Error_Handler();

    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                     | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) Error_Handler();

    PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
    PeriphClkInit.AdcClockSelection    = RCC_ADCPCLK2_DIV6;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK) Error_Handler();
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line) {}
#endif
