#include "main.h"

#include <stdio.h>
#include <string.h>
#include "ssd1306.h"
#include "keypad.h"

ADC_HandleTypeDef hadc1;
I2C_HandleTypeDef hi2c1;
TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;

#define TRIG_PIN GPIO_PIN_9
#define TRIG_PORT GPIOA
#define ECHO_PIN GPIO_PIN_8
#define ECHO_PORT GPIOA

#define TRIG2_PIN  GPIO_PIN_12
#define TRIG2_PORT GPIOA
#define ECHO2_PIN  GPIO_PIN_11
#define ECHO2_PORT GPIOA

uint16_t Distance = 0;
uint16_t ExitDistance = 0;

char password[] = "1234";
char input_pass[5];
int pass_index = 0;
uint8_t dht11_data[5];
uint8_t temp = 0, hum = 0;
uint16_t soil_moisture = 0;
char buf[32];
uint8_t anim = 0;

void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM2_Init(void);

void Ultrasonic_Read(void);
void Ultrasonic_Read_Exit(void);
void Read_Soil(void);
void DHT11_Read(void);
void Servo_Write(int angle);
void ShowStatus(void);
void ShowSecurity(uint8_t stars, uint16_t current_dist);
void ShowResult(uint8_t success);

void delay_us(uint16_t us) {
    __HAL_TIM_SET_COUNTER(&htim1, 0);

    while(__HAL_TIM_GET_COUNTER(&htim1) < us * 8);
}
void Servo_Write(int angle) {
    if(angle < 0) angle = 0;
    if(angle > 180) angle = 180;
    uint16_t pulse_us = 500 + (angle * 2000 / 180);
    uint16_t pulse = pulse_us / 2;
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, pulse);
}

void DHT11_Read(void) {
    uint8_t i, j;
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin = GPIO_PIN_2;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_2, 0); HAL_Delay(18);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_2, 1); delay_us(20);

    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    uint32_t t = 0;
    while(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2)) { t++; delay_us(1); if(t>100) return; }
    t=0; while(!HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2)) { t++; delay_us(1); if(t>100) return; }
    t=0; while(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2)) { t++; delay_us(1); if(t>100) return; }
    for(j = 0; j < 5; j++) {
        uint8_t result = 0;
        for(i = 0; i < 8; i++) {
            t=0; while(!(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2))) { t++; delay_us(1); if(t>100) break; }
            delay_us(40);
            if(!(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2))) result &= ~(1 << (7 - i));
            else {
                result |= (1 << (7 - i));
                t=0; while((HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2))) { t++; delay_us(1); if(t>100) break; }
            }
        }
        dht11_data[j] = result;
    }
    hum = dht11_data[0];
    temp = dht11_data[2];
}

void Ultrasonic_Read(void) {
    HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, 0);
    delay_us(2);
    HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, 1);
    delay_us(10);
    HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, 0);
    uint32_t timeout = 20000;
    __HAL_TIM_SET_COUNTER(&htim1, 0);
    while(HAL_GPIO_ReadPin(ECHO_PORT, ECHO_PIN) == 0){
        if(__HAL_TIM_GET_COUNTER(&htim1) > timeout){
            Distance = 0;
            return;
        }
    }
    __HAL_TIM_SET_COUNTER(&htim1, 0);
    timeout = 30000;
    while(HAL_GPIO_ReadPin(ECHO_PORT, ECHO_PIN) == 1){
        if(__HAL_TIM_GET_COUNTER(&htim1) > timeout){
            Distance = 0;
            return;
        }
    }
    uint32_t ticks = __HAL_TIM_GET_COUNTER(&htim1);
    Distance = (ticks * 17) / 8000;
}

void Ultrasonic_Read_Exit(void)
{
    HAL_GPIO_WritePin(TRIG2_PORT, TRIG2_PIN, 0);
    delay_us(2);

    HAL_GPIO_WritePin(TRIG2_PORT, TRIG2_PIN, 1);
    delay_us(10);
    HAL_GPIO_WritePin(TRIG2_PORT, TRIG2_PIN, 0);

    uint32_t timeout = 20000;
    __HAL_TIM_SET_COUNTER(&htim1, 0);

    while(HAL_GPIO_ReadPin(ECHO2_PORT, ECHO2_PIN) == 0) {
        if(__HAL_TIM_GET_COUNTER(&htim1) > timeout){
            ExitDistance = 0;
            return;
        }
    }

    __HAL_TIM_SET_COUNTER(&htim1, 0);
    timeout = 30000;

    while(HAL_GPIO_ReadPin(ECHO2_PORT, ECHO2_PIN) == 1) {
        if(__HAL_TIM_GET_COUNTER(&htim1) > timeout){
            ExitDistance = 0;
            return;
        }
    }

    uint32_t ticks = __HAL_TIM_GET_COUNTER(&htim1);
    ExitDistance = (ticks * 17) / 8000;
}

void Read_Soil(void) {
    HAL_ADC_Start(&hadc1);
    if(HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK){
        soil_moisture = HAL_ADC_GetValue(&hadc1);
    }
}

void HLine(uint8_t x, uint8_t y, uint8_t w) {
    for(uint8_t i = 0; i < w; i++) SSD1306_DrawPixel(x + i, y, 1);
}
void VLine(uint8_t x, uint8_t y, uint8_t h) {
    for(uint8_t i = 0; i < h; i++) SSD1306_DrawPixel(x, y + i, 1);
}
void Box(uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
    HLine(x, y, w);
    HLine(x, y + h - 1, w);
    VLine(x, y, h);
    VLine(x + w - 1, y, h);
}
void FillBox(uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
    for(uint8_t i = 0; i < h; i++) HLine(x, y + i, w);
}
void Bar(uint8_t x, uint8_t y, uint8_t w, uint8_t pct) {
    Box(x, y, w, 6);
    uint8_t fill = (w - 4) * pct / 100;
    if(fill > 0) FillBox(x + 2, y + 2, fill, 2);
}

void ShowStatus(void) {
    SSD1306_Fill(0);

    FillBox(0, 0, 128, 10);
    SSD1306_GotoXY(15, 1);
    SSD1306_Puts("GREENHOUSE", &Font_7x10, 0);

    SSD1306_GotoXY(2, 14);
    sprintf(buf, "T:%d C", temp);
    SSD1306_Puts(buf, &Font_7x10, 1);

    SSD1306_GotoXY(65, 14);
    sprintf(buf, "H:%d%%", hum);
    SSD1306_Puts(buf, &Font_7x10, 1);

    SSD1306_GotoXY(2, 28);
    SSD1306_Puts((soil_moisture > 3000) ? "Soil:DRY" : "Soil:WET", &Font_7x10, 1);
    SSD1306_GotoXY(65, 28);
    if(soil_moisture > 3000) SSD1306_Puts("P:ON", &Font_7x10, 1);
    else SSD1306_Puts("P:OFF", &Font_7x10, 1);
    HLine(0, 40, 128);

    SSD1306_GotoXY(5, 48);
    SSD1306_Puts("Dist:", &Font_7x10, 1);
    sprintf(buf, "%d cm", Distance);
    SSD1306_GotoXY(50, 48);
    SSD1306_Puts(buf, &Font_7x10, 1);
    SSD1306_UpdateScreen();
}
void ShowSecurity(uint8_t stars, uint16_t current_dist) {
    SSD1306_Fill(0);

    Box(0, 0, 128, 64);

    Box(57, 5, 7, 5);
    VLine(58, 3, 3); VLine(62, 3, 3);

    SSD1306_GotoXY(15, 12);
    SSD1306_Puts("SECURITY CHECK", &Font_7x10, 1);

    sprintf(buf, "Person: %dcm", current_dist);
    SSD1306_GotoXY(20, 25);
    SSD1306_Puts(buf, &Font_7x10, 1);
    SSD1306_GotoXY(28, 38);
    SSD1306_Puts("Enter PIN:", &Font_7x10, 1);

    Box(30, 50, 68, 10);
    for(uint8_t i = 0; i < stars; i++) {
        FillBox(38 + (i * 14), 53, 4, 4);
    }
    SSD1306_UpdateScreen();
}
void ShowResult(uint8_t success) {
    SSD1306_Fill(0);

    Box(2, 10, 124, 40);
    Box(4, 12, 120, 36);
    if(success) {
        SSD1306_GotoXY(15, 25);
        SSD1306_Puts("ACCESS GRANTED", &Font_7x10, 1);
    } else {
        SSD1306_GotoXY(15, 25);
        SSD1306_Puts("ACCESS DENIED!", &Font_7x10, 1);
    }

    SSD1306_UpdateScreen();
    HAL_Delay(2000);
}

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();

  __HAL_AFIO_REMAP_SWJ_NOJTAG();
  HAL_TIM_Base_Start(&htim1);
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);

  SSD1306_Init();
  SSD1306_Fill(0);
  SSD1306_GotoXY(20, 22);
  SSD1306_Puts("SYSTEM", &Font_11x18, 1);
  SSD1306_GotoXY(40, 45);
  SSD1306_Puts("STARTING", &Font_7x10, 1);
  SSD1306_UpdateScreen();
  HAL_Delay(2000);

  Servo_Write(0);
  uint32_t last_check = 0;

  while (1)
  {
    uint32_t current_tick = HAL_GetTick();
    if(current_tick - last_check > 500){
        last_check = current_tick;
        DHT11_Read();
        Read_Soil();
        Ultrasonic_Read();
        Ultrasonic_Read_Exit();
    }

    if(Distance > 2 && Distance < 30){
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, 1);
        pass_index = 0;
        memset(input_pass, 0, sizeof(input_pass));
        uint8_t attempts = 3;

        uint32_t security_start_time = HAL_GetTick();
        while(attempts > 0){
            Ultrasonic_Read();

            if((HAL_GetTick() - security_start_time) > 10000) {
                 break;
            }

            if(Distance > 40) break;
            ShowSecurity(pass_index, Distance);

            char key = KEYPAD_Read();
            if(key){
                if(key >= '0' && key <= '9'){
                    if(pass_index < 4){
                        input_pass[pass_index] = key;
                        pass_index++;
                    }
                    if(pass_index == 4){
                        if(strcmp(input_pass, password) == 0){
                            ShowResult(1);
                            Servo_Write(90);
                            HAL_Delay(5000);
                            Servo_Write(0);
                            attempts = 0;
                            break;
                        } else {
                            ShowResult(0);
                            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, 1);
                            HAL_Delay(1000);
                            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, 0);
                            pass_index = 0;
                            memset(input_pass, 0, sizeof(input_pass));
                            attempts--;
                        }
                    }
                } else if(key == 'C' || key == '*'){
                    pass_index = 0;
                    memset(input_pass, 0, sizeof(input_pass));
                }
                HAL_Delay(300);
            }
            HAL_Delay(50);
        }

        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, 0);

        ShowStatus();
        HAL_Delay(2000);
    } else {
        if(ExitDistance > 2 && ExitDistance < 30)
        {
            HAL_Delay(50);
            Ultrasonic_Read_Exit();
            if(ExitDistance > 2 && ExitDistance < 30) {
                Servo_Write(90);

                SSD1306_Fill(0);
                SSD1306_GotoXY(10, 20);
                SSD1306_Puts("EXIT OPEN", &Font_11x18, 1);
                SSD1306_UpdateScreen();

                HAL_Delay(3000);

                Servo_Write(0);

                HAL_Delay(2000);
            }
        }

        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_3, (soil_moisture > 3000) ? GPIO_PIN_RESET : GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, (temp > 30) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, (temp < 20) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, (20 < temp & temp < 30) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        ShowStatus();
        HAL_Delay(200);
    }
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) Error_Handler();
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK) Error_Handler();
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV2;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK) Error_Handler();
}
static void MX_ADC1_Init(void)
{
  ADC_ChannelConfTypeDef sConfig = {0};
  hadc1.Instance = ADC1;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&hadc1) != HAL_OK) Error_Handler();
  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_1CYCLE_5;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK) Error_Handler();
}
static void MX_I2C1_Init(void)
{
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK) Error_Handler();
}
static void MX_TIM1_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 0;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 65535;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK) Error_Handler();
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK) Error_Handler();
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK) Error_Handler();
}
static void MX_TIM2_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 15;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 9999;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK) Error_Handler();
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK) Error_Handler();
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK) Error_Handler();
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK) Error_Handler();
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK) Error_Handler();
  HAL_TIM_MspPostInit(&htim2);
}
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_6|GPIO_PIN_9, GPIO_PIN_RESET);

  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_10|GPIO_PIN_12
                          |GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15, GPIO_PIN_RESET);

  GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_6|GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_5|GPIO_PIN_8;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_10|GPIO_PIN_12
                          |GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_8;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_12;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_11;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}
void Error_Handler(void)
{
  __disable_irq();
  while (1) {}
}