// ==========================================================
//   HT32F52352 Noise Detector + UART (Fixed Version)
//   ??: UART1 ???????PA4 ????
// ==========================================================

#include "ht32.h"
#include "ht32f5xxxx_conf.h"
#include "ht32f5xxxx_adc.h"
#include "ht32f5xxxx_gpio.h"
#include "ht32f5xxxx_tm.h"
#include "ht32f5xxxx_ckcu.h"
#include "ht32f5xxxx_usart.h"
#include <stdio.h>

// ==========================================================
//                  ???? (Pin Definition)
// ==========================================================

// 1. Microphone (ADC) - PA0
#define MIC_ADC_GPIO_ID       (GPIO_PA)
#define MIC_ADC_PIN           (AFIO_PIN_0)
#define MIC_ADC_AFIO_MODE     (AFIO_FUN_ADC0)
#define MIC_ADC_CH            (ADC_CH_0)

// 2. Buzzer (PWM) - ?? PA6 ???? UART TX (PA4) ??
#define BUZZER_AFIO_ID        (GPIO_PA)
#define BUZZER_PIN            (AFIO_PIN_6)         // <--- [??] ?? PA6
#define BUZZER_AFIO_MODE      (AFIO_FUN_GPTM0)
#define BUZZER_TIMER          (HT_GPTM0)
#define BUZZER_TIMER_CH       (TM_CH_2)            // <--- [??] PA6 ? Channel 2

// 3. UART (printf) - ?? USART1 (PA4/PA5)
#define UART_PORT             (HT_USART1)
#define UART_GPIO_ID          (GPIO_PA)
#define UART_TX_PIN           (AFIO_PIN_4)
#define UART_RX_PIN           (AFIO_PIN_5)
#define UART_AFIO_MODE        (AFIO_FUN_USART_UART)

// 4. LEDs - PC0, PC1, PC2
#define LED_GPIO_PORT         (HT_GPIOC)
#define LED_PIN_GREEN         (GPIO_PIN_0)
#define LED_PIN_BLUE          (GPIO_PIN_1)
#define LED_PIN_RED           (GPIO_PIN_2)

// 5. 7-Segment - PB0 ~ PB7
#define SEG_GPIO_PORT         (HT_GPIOB)
#define SEG_GPIO_PIN_ALL      (0xFF)

// ==========================================================

u32 gADC_Average = 0; 
u8  gNoise_Level = 0;

void ADC_Configuration(void);
void GPIO_Configuration(void);
void PWM_Configuration(void);
void UART_Configuration(void); 
void Buzzer_Sound(u32 freq);
void Buzzer_Stop(void);
void Show_7Seg(u8 num);
void Delay(u32 count);

int fputc(int ch, FILE *f) {
    while (USART_GetFlagStatus(UART_PORT, USART_FLAG_TXDE) == RESET);
    USART_SendData(UART_PORT, ch);
    return ch;
}

int main(void)
{
    SystemCoreClockUpdate();
    GPIO_Configuration();
    ADC_Configuration();
    PWM_Configuration();
    UART_Configuration();

    // ?????
    Buzzer_Sound(2000); 
    Delay(2000000);      
    Buzzer_Stop();
    
    ADC_Cmd(HT_ADC0, ENABLE);

    printf("\r\n=== Noise Detector System Start ===\r\n");

    while (1)
    {
        u32 sum = 0;
        for(int i = 0; i < 10; i++)
        {
            ADC_SoftwareStartConvCmd(HT_ADC0, ENABLE);
            while (ADC_GetFlagStatus(HT_ADC0, ADC_FLAG_CYCLE_EOC) == RESET);
            sum += ADC_GetConversionData(HT_ADC0, ADC_REGULAR_DATA0);
            for(int j=0; j<500; j++); 
        }
        gADC_Average = sum / 10;

        // ???? 0~9
        gNoise_Level = gADC_Average / 300;
        if (gNoise_Level > 9) gNoise_Level = 9;

        Show_7Seg(gNoise_Level);
        printf("ADC: %d (Level: %d)\r\n", (int)gADC_Average, gNoise_Level);

        // --- ???????? ---
        GPIO_WriteOutBits(LED_GPIO_PORT, LED_PIN_GREEN | LED_PIN_BLUE | LED_PIN_RED, RESET);

        if (gADC_Average > 2100) 
        {
            // ?? + ??
            GPIO_WriteOutBits(LED_GPIO_PORT, LED_PIN_RED, SET);
            Buzzer_Sound(2000); 
        }
        else if (gADC_Average > 1200)
        {
            // ??
            GPIO_WriteOutBits(LED_GPIO_PORT, LED_PIN_BLUE, SET);
            Buzzer_Stop();
        }
        else
        {
            // ??
            GPIO_WriteOutBits(LED_GPIO_PORT, LED_PIN_GREEN, SET);
            Buzzer_Stop();
        }

        Delay(2000000);
    }
}

// ==========================================================

void UART_Configuration(void)
{
    CKCU_PeripClockConfig_TypeDef CKCUClock = {{0}};
    CKCUClock.Bit.PA = 1;
    CKCUClock.Bit.USART1 = 1; // <--- [??] ???? USART1 ??,???? USART0
    CKCUClock.Bit.AFIO = 1;
    CKCU_PeripClockConfig(CKCUClock, ENABLE);

    AFIO_GPxConfig(UART_GPIO_ID, UART_TX_PIN, UART_AFIO_MODE);
    AFIO_GPxConfig(UART_GPIO_ID, UART_RX_PIN, UART_AFIO_MODE);

    USART_InitTypeDef USART_InitStructure;
    USART_InitStructure.USART_BaudRate = 115200;
    USART_InitStructure.USART_WordLength = USART_WORDLENGTH_8B;
    USART_InitStructure.USART_StopBits = USART_STOPBITS_1;
    USART_InitStructure.USART_Parity = USART_PARITY_NO;
    USART_InitStructure.USART_Mode = USART_MODE_NORMAL;
    
    USART_Init(UART_PORT, &USART_InitStructure);
    USART_TxCmd(UART_PORT, ENABLE);
    USART_RxCmd(UART_PORT, ENABLE);
}

void ADC_Configuration(void)
{
    CKCU_PeripClockConfig_TypeDef CKCUClock = {{0}};
    CKCUClock.Bit.AFIO = 1;
    CKCUClock.Bit.ADC0 = 1;
    CKCUClock.Bit.PA = 1;
    CKCU_PeripClockConfig(CKCUClock, ENABLE);

    AFIO_GPxConfig(MIC_ADC_GPIO_ID, MIC_ADC_PIN, MIC_ADC_AFIO_MODE);

    ADC_RegularGroupConfig(HT_ADC0, ONE_SHOT_MODE, 1, 0);
    ADC_RegularChannelConfig(HT_ADC0, MIC_ADC_CH, 0);
    ADC_RegularTrigConfig(HT_ADC0, ADC_TRIG_SOFTWARE);
}

void GPIO_Configuration(void)
{
    CKCU_PeripClockConfig_TypeDef CKCUClock = {{0}};
    CKCUClock.Bit.PC = 1;
    CKCUClock.Bit.PB = 1;
    CKCU_PeripClockConfig(CKCUClock, ENABLE);

    GPIO_DirectionConfig(LED_GPIO_PORT, LED_PIN_GREEN | LED_PIN_BLUE | LED_PIN_RED, GPIO_DIR_OUT);
    GPIO_DirectionConfig(SEG_GPIO_PORT, SEG_GPIO_PIN_ALL, GPIO_DIR_OUT);
}

void PWM_Configuration(void)
{
    CKCU_PeripClockConfig_TypeDef CKCUClock = {{0}};
    CKCUClock.Bit.AFIO = 1;
    CKCUClock.Bit.PA = 1;
    CKCUClock.Bit.GPTM0 = 1;
    CKCU_PeripClockConfig(CKCUClock, ENABLE);

    AFIO_GPxConfig(BUZZER_AFIO_ID, BUZZER_PIN, BUZZER_AFIO_MODE);

    TM_TimeBaseInitTypeDef TimeBaseInit;
    TM_TimeBaseStructInit(&TimeBaseInit);
    TimeBaseInit.Prescaler = 48 - 1;
    TimeBaseInit.CounterReload = 1000 - 1;
    TM_TimeBaseInit(BUZZER_TIMER, &TimeBaseInit);

    TM_OutputInitTypeDef OutInit;
    TM_OutputStructInit(&OutInit);
    OutInit.Channel = BUZZER_TIMER_CH; // <--- [??] ?? Channel 2 (PA6)
    OutInit.OutputMode = TM_OM_PWM1;
    OutInit.Control = TM_CHCTL_ENABLE;
    OutInit.Compare = 500;
    TM_OutputInit(BUZZER_TIMER, &OutInit);

    TM_Cmd(BUZZER_TIMER, ENABLE);
}

void Buzzer_Sound(u32 freq)
{
    if (freq == 0) return;
    u32 reload = 1000000 / freq;
    TM_SetCounterReload(BUZZER_TIMER, reload - 1);
    
    // <--- [??] ?? Channel 2 ???
    TM_SetCaptureCompare2(BUZZER_TIMER, reload / 2); 
    TM_ChannelConfig(BUZZER_TIMER, BUZZER_TIMER_CH, TM_CHCTL_ENABLE);
}

void Buzzer_Stop(void)
{
    // <--- [??] ?? Channel 2
    TM_ChannelConfig(BUZZER_TIMER, BUZZER_TIMER_CH, TM_CHCTL_DISABLE);
}

void Show_7Seg(u8 num)
{
    const u8 seg_code[10] = {
        0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
    };
    if (num > 9) num = 9;

    u32 val = GPIO_ReadOutData(SEG_GPIO_PORT);
    val &= 0xFFFFFF00;
    val |= seg_code[num];
    GPIO_WriteOutData(SEG_GPIO_PORT, val);
}

void Delay(u32 count)
{
    while (count--);
}