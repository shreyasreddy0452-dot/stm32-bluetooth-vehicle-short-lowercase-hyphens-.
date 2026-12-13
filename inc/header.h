#ifndef HEADER_H
#define HEADER_H

#include <stdint.h>

/* STM32F407 register-level project: assumes HSI = 16 MHz */

#define REG32(a)        (*(volatile uint32_t *)(a))

/* Set to 1 only after wiring HC-06 STATE to PB12 */
#define USE_LINK_STATE  0
#define LINK_STATE_PIN  12U

#define RCC_AHB1ENR     REG32(0x40023830U)
#define RCC_APB1ENR     REG32(0x40023840U)
#define RCC_APB2ENR     REG32(0x40023844U)
#define RCC_CSR         REG32(0x40023874U)

#define GPIOA_MODER     REG32(0x40020000U)
#define GPIOA_OTYPER    REG32(0x40020004U)
#define GPIOA_PUPDR     REG32(0x4002000CU)
#define GPIOA_IDR       REG32(0x40020010U)
#define GPIOA_ODR       REG32(0x40020014U)
#define GPIOA_AFRL      REG32(0x40020020U)

#define GPIOB_MODER     REG32(0x40020400U)
#define GPIOB_OTYPER    REG32(0x40020404U)
#define GPIOB_PUPDR     REG32(0x4002040CU)
#define GPIOB_IDR       REG32(0x40020410U)
#define GPIOB_ODR       REG32(0x40020414U)
#define GPIOB_AFRL      REG32(0x40020420U)

#define GPIOD_MODER     REG32(0x40020C00U)
#define GPIOD_OTYPER    REG32(0x40020C04U)
#define GPIOD_PUPDR     REG32(0x40020C0CU)
#define GPIOD_IDR       REG32(0x40020C10U)
#define GPIOD_ODR       REG32(0x40020C14U)
#define GPIOD_AFRL      REG32(0x40020C20U)

#define GPIOE_MODER     REG32(0x40021000U)
#define GPIOE_OTYPER    REG32(0x40021004U)
#define GPIOE_PUPDR     REG32(0x4002100CU)
#define GPIOE_IDR       REG32(0x40021010U)
#define GPIOE_ODR       REG32(0x40021014U)
#define GPIOE_AFRL      REG32(0x40021020U)

#define USART2_SR       REG32(0x40004400U)
#define USART2_DR       REG32(0x40004404U)
#define USART2_BRR      REG32(0x40004408U)
#define USART2_CR1      REG32(0x4000440CU)
#define USART2_CR2      REG32(0x40004410U)
#define USART2_CR3      REG32(0x40004414U)

#define TIM2_CR1        REG32(0x40000000U)
#define TIM2_EGR        REG32(0x40000014U)
#define TIM2_CCMR1      REG32(0x40000018U)
#define TIM2_CCER       REG32(0x40000020U)
#define TIM2_PSC        REG32(0x40000028U)
#define TIM2_ARR        REG32(0x4000002CU)
#define TIM2_CCR1       REG32(0x40000034U)
#define TIM2_CCR2       REG32(0x40000038U)

#define ADC1_SR         REG32(0x40012000U)
#define ADC1_CR1        REG32(0x40012004U)
#define ADC1_CR2        REG32(0x40012008U)
#define ADC1_SMPR2      REG32(0x40012010U)
#define ADC1_SQR1       REG32(0x4001202CU)
#define ADC1_SQR3       REG32(0x40012034U)
#define ADC1_DR         REG32(0x4001204CU)

#define SPI1_CR1        REG32(0x40013000U)
#define SPI1_CR2        REG32(0x40013004U)
#define SPI1_SR         REG32(0x40013008U)
#define SPI1_DR         REG32(0x4001300CU)

#define I2C1_CR1        REG32(0x40005400U)
#define I2C1_CR2        REG32(0x40005404U)
#define I2C1_DR         REG32(0x40005410U)
#define I2C1_SR1        REG32(0x40005414U)
#define I2C1_SR2        REG32(0x40005418U)
#define I2C1_CCR        REG32(0x4000541CU)
#define I2C1_TRISE      REG32(0x40005420U)

/* SysTick, NVIC, cycle counter, watchdog */
#define SYST_CSR        REG32(0xE000E010U)
#define SYST_RVR        REG32(0xE000E014U)
#define SYST_CVR        REG32(0xE000E018U)
#define NVIC_ISER1      REG32(0xE000E104U)
#define DEMCR           REG32(0xE000EDFCU)
#define DWT_CTRL        REG32(0xE0001000U)
#define DWT_CYCCNT      REG32(0xE0001004U)
#define DBGMCU_APB1_FZ  REG32(0xE0042008U)
#define IWDG_KR         REG32(0x40003000U)
#define IWDG_PR         REG32(0x40003004U)
#define IWDG_RLR        REG32(0x40003008U)

#define LEFT_IN1        0U
#define LEFT_IN2        1U
#define RIGHT_IN1       10U
#define RIGHT_IN2       11U

#define RIGHT_LED       12U
#define LEFT_LED        13U
#define HEADLIGHT_LED   14U

#define LCD_ADDRESS     0x27U
#define ACCEL_CS_PIN    3U

#define DIR_STOP        0U
#define DIR_FORWARD     1U
#define DIR_BACKWARD    2U
#define DIR_RIGHT       3U
#define DIR_LEFT        4U

extern volatile uint32_t system_ms;

void System_Init(void);
void Delay_ms(uint32_t ms);
void UART_Init(void);
int  UART_ReadChar(void);
int  UART_TrySend(char c);

void Watchdog_Init(void);
void Watchdog_Kick(void);
int  Watchdog_CausedReset(void);

void Motor_Init(void);
void Motor_SetSpeed(uint8_t left, uint8_t right);
void Motor_SetDirection(uint8_t direction);
void Motor_AllStop(void);

void ADC_Init(void);
uint16_t ADC_ReadLDR(void);

void SPI1_Init(void);
uint8_t Accel_ReadRegister(uint8_t reg);
void Accel_WriteRegister(uint8_t reg, uint8_t value);
int  Accel_Init(void);
void Accel_ReadXYZ(int8_t *x, int8_t *y, int8_t *z);

void I2C1_Init(void);
void LCD_Init(void);
void LCD_Clear(void);
void LCD_SetCursor(uint8_t row, uint8_t col);
void LCD_PutChar(char c);

void StatusLED_Init(void);
void StatusLED_Set(uint8_t pin, uint8_t state);

int  Link_IsUp(void);

#endif
