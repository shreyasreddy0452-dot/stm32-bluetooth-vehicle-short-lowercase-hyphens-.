#include "header.h"

/* ---------- GPIO helpers ---------- */
static void GPIO_Mode(volatile uint32_t *moder, uint8_t pin, uint8_t mode)
{
    *moder &= ~(3U << (pin * 2U));
    *moder |= ((uint32_t)mode << (pin * 2U));
}

static void GPIO_AF(volatile uint32_t *afrl, uint8_t pin, uint8_t af)
{
    *afrl &= ~(0xFU << (pin * 4U));
    *afrl |= ((uint32_t)af << (pin * 4U));
}

static void GPIO_Write(volatile uint32_t *odr, uint8_t pin, uint8_t state)
{
    if (state) *odr |= (1U << pin);
    else       *odr &= ~(1U << pin);
}

/* ---------- 1 ms tick ---------- */
volatile uint32_t system_ms = 0U;

void SysTick_Handler(void)
{
    system_ms++;
}

void Delay_ms(uint32_t ms)
{
    uint32_t start = system_ms;
    while ((uint32_t)(system_ms - start) < ms)
        __asm volatile ("nop");
}

void System_Init(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 1) | (1U << 3) | (1U << 4);
    RCC_APB1ENR |= (1U << 0) | (1U << 17) | (1U << 21);
    RCC_APB2ENR |= (1U << 8) | (1U << 12);
    (void)RCC_AHB1ENR;

    Motor_Init();               /* motors safe first */

    SYST_RVR = 15999U;
    SYST_CVR = 0U;
    SYST_CSR = 7U;

    DEMCR |= (1U << 24);        /* enable cycle counter */
    DWT_CYCCNT = 0U;
    DWT_CTRL |= 1U;

    /* PB12: HC-06 STATE input with pull-down */
    GPIO_Mode(&GPIOB_MODER, LINK_STATE_PIN, 0U);
    GPIOB_PUPDR &= ~(3U << (LINK_STATE_PIN * 2U));
    GPIOB_PUPDR |=  (2U << (LINK_STATE_PIN * 2U));

    UART_Init();
    ADC_Init();
    SPI1_Init();
    I2C1_Init();
    StatusLED_Init();
    LCD_Init();
}

int Link_IsUp(void)
{
#if USE_LINK_STATE
    return (GPIOB_IDR & (1U << LINK_STATE_PIN)) != 0U;
#else
    return 1;
#endif
}

/* ---------- Independent watchdog, about 2 s ---------- */
void Watchdog_Init(void)
{
    DBGMCU_APB1_FZ |= (1U << 12);   /* freeze while debugging */
    IWDG_KR = 0xCCCCU;              /* start */
    IWDG_KR = 0x5555U;              /* unlock PR and RLR */
    IWDG_PR = 4U;                   /* LSI (~32 kHz) / 64 */
    IWDG_RLR = 999U;
    Watchdog_Kick();
}

void Watchdog_Kick(void)
{
    IWDG_KR = 0xAAAAU;
}

int Watchdog_CausedReset(void)
{
    int result = (RCC_CSR & (1U << 29)) != 0U;
    RCC_CSR |= (1U << 24);          /* clear reset flags */
    return result;
}

/* ---------- UART2: interrupt-driven RX with ring buffer ---------- */
#define RX_SIZE 64U                 /* must be a power of two */

static volatile uint8_t rx_buf[RX_SIZE];
static volatile uint8_t rx_head = 0U;   /* written by ISR only */
static volatile uint8_t rx_tail = 0U;   /* written by main only */

void UART_Init(void)
{
    GPIO_Mode(&GPIOA_MODER, 2U, 2U);
    GPIO_Mode(&GPIOA_MODER, 3U, 2U);
    GPIO_AF(&GPIOA_AFRL, 2U, 7U);
    GPIO_AF(&GPIOA_AFRL, 3U, 7U);

    USART2_BRR = 0x0683U;           /* 9600 baud at 16 MHz */
    USART2_CR2 = 0U;
    USART2_CR3 = 0U;
    USART2_CR1 = (1U << 13) | (1U << 5) | (1U << 3) | (1U << 2);
    NVIC_ISER1 = (1U << (38U - 32U));
}

void USART2_IRQHandler(void)
{
    /* Reading SR then DR also clears an overrun error */
    if (USART2_SR & ((1U << 5) | (1U << 3)))
    {
        uint8_t byte = (uint8_t)USART2_DR;
        uint8_t next = (uint8_t)((rx_head + 1U) & (RX_SIZE - 1U));

        if (next != rx_tail)        /* drop the byte if full */
        {
            rx_buf[rx_head] = byte;
            rx_head = next;
        }
    }
}

int UART_ReadChar(void)
{
    uint8_t byte;

    if (rx_tail == rx_head)
        return -1;

    byte = rx_buf[rx_tail];
    rx_tail = (uint8_t)((rx_tail + 1U) & (RX_SIZE - 1U));
    return (int)byte;
}

int UART_TrySend(char c)
{
    if (!(USART2_SR & (1U << 7)))
        return 0;
    USART2_DR = (uint8_t)c;
    return 1;
}

/* ---------- Motor PWM: TIM2 CH1 PA0, CH2 PA1 ---------- */
void Motor_Init(void)
{
    GPIO_Mode(&GPIOB_MODER, LEFT_IN1, 1U);
    GPIO_Mode(&GPIOB_MODER, LEFT_IN2, 1U);
    GPIO_Mode(&GPIOB_MODER, RIGHT_IN1, 1U);
    GPIO_Mode(&GPIOB_MODER, RIGHT_IN2, 1U);

    TIM2_PSC = 15U;                 /* 1 MHz timer clock */
    TIM2_ARR = 999U;                /* 1 kHz PWM */
    TIM2_CCMR1 = (6U << 4) | (1U << 3) | (6U << 12) | (1U << 11);
    TIM2_CCR1 = 0U;
    TIM2_CCR2 = 0U;
    TIM2_CCER = (1U << 0) | (1U << 4);
    TIM2_EGR = 1U;
    TIM2_CR1 = (1U << 7) | 1U;

    GPIO_AF(&GPIOA_AFRL, 0U, 1U);
    GPIO_AF(&GPIOA_AFRL, 1U, 1U);
    GPIO_Mode(&GPIOA_MODER, 0U, 2U);
    GPIO_Mode(&GPIOA_MODER, 1U, 2U);
    Motor_AllStop();
}

void Motor_SetSpeed(uint8_t left, uint8_t right)
{
    if (left > 100U) left = 100U;
    if (right > 100U) right = 100U;
    TIM2_CCR1 = (uint32_t)left * 10U;
    TIM2_CCR2 = (uint32_t)right * 10U;
}

static void Motor_Pins(uint8_t l1, uint8_t l2, uint8_t r1, uint8_t r2)
{
    GPIO_Write(&GPIOB_ODR, LEFT_IN1, l1);
    GPIO_Write(&GPIOB_ODR, LEFT_IN2, l2);
    GPIO_Write(&GPIOB_ODR, RIGHT_IN1, r1);
    GPIO_Write(&GPIOB_ODR, RIGHT_IN2, r2);
}

void Motor_SetDirection(uint8_t direction)
{
    switch (direction)
    {
        case DIR_FORWARD:  Motor_Pins(1U, 0U, 1U, 0U); break;
        case DIR_BACKWARD: Motor_Pins(0U, 1U, 0U, 1U); break;
        case DIR_RIGHT:    Motor_Pins(1U, 0U, 0U, 1U); break;  /* pivot */
        case DIR_LEFT:     Motor_Pins(0U, 1U, 1U, 0U); break;  /* pivot */
        default:           Motor_AllStop();            break;
    }
}

void Motor_AllStop(void)
{
    TIM2_CCR1 = 0U;
    TIM2_CCR2 = 0U;
    Motor_Pins(0U, 0U, 0U, 0U);
}

/* ---------- ADC1 channel 4 on PA4 (LDR) ---------- */
void ADC_Init(void)
{
    GPIO_Mode(&GPIOA_MODER, 4U, 3U);
    GPIOA_PUPDR &= ~(3U << 8);

    ADC1_CR1 = 0U;
    ADC1_CR2 = 0U;
    ADC1_SMPR2 &= ~(7U << 12);
    ADC1_SMPR2 |= (4U << 12);
    ADC1_SQR1 = 0U;
    ADC1_SQR3 = 4U;
    ADC1_CR2 |= 1U;
}

uint16_t ADC_ReadLDR(void)
{
    uint32_t timeout = 100000U;
    ADC1_SR = 0U;
    ADC1_CR2 |= (1U << 30);
    while (!(ADC1_SR & (1U << 1)))
        if (--timeout == 0U) return 0U;
    return (uint16_t)(ADC1_DR & 0x0FFFU);
}

/* ---------- SPI1 accelerometer: PA5/6/7, CS PE3 ---------- */
void SPI1_Init(void)
{
    GPIO_Write(&GPIOE_ODR, ACCEL_CS_PIN, 1U);
    GPIO_Mode(&GPIOE_MODER, ACCEL_CS_PIN, 1U);

    for (uint8_t pin = 5U; pin <= 7U; pin++)
    {
        GPIO_AF(&GPIOA_AFRL, pin, 5U);
        GPIO_Mode(&GPIOA_MODER, pin, 2U);
    }

    /* Mode 3, master, software NSS, clock /4 = 4 MHz */
    SPI1_CR1 = (1U << 0) | (1U << 1) | (1U << 2) | (1U << 3) |
               (1U << 8) | (1U << 9);
    SPI1_CR2 = 0U;
    SPI1_CR1 |= (1U << 6);
}

static uint8_t SPI1_Transfer(uint8_t data)
{
    uint32_t timeout = 100000U;
    while (!(SPI1_SR & (1U << 1)))
        if (--timeout == 0U) return 0U;

    *(volatile uint8_t *)&SPI1_DR = data;

    timeout = 100000U;
    while (!(SPI1_SR & (1U << 0)))
        if (--timeout == 0U) return 0U;

    return *(volatile uint8_t *)&SPI1_DR;
}

uint8_t Accel_ReadRegister(uint8_t reg)
{
    uint8_t value;
    GPIO_Write(&GPIOE_ODR, ACCEL_CS_PIN, 0U);
    (void)SPI1_Transfer((uint8_t)(reg | 0x80U));
    value = SPI1_Transfer(0x00U);
    GPIO_Write(&GPIOE_ODR, ACCEL_CS_PIN, 1U);
    return value;
}

void Accel_WriteRegister(uint8_t reg, uint8_t value)
{
    GPIO_Write(&GPIOE_ODR, ACCEL_CS_PIN, 0U);
    (void)SPI1_Transfer((uint8_t)(reg & 0x3FU));
    (void)SPI1_Transfer(value);
    GPIO_Write(&GPIOE_ODR, ACCEL_CS_PIN, 1U);
}

/* Detects LIS302DL or LIS3DSH. Returns 0 if neither answers. */
int Accel_Init(void)
{
    uint8_t id;

    Delay_ms(10U);
    id = Accel_ReadRegister(0x0FU);

    if (id == 0x3BU)      Accel_WriteRegister(0x20U, 0x47U);
    else if (id == 0x3FU) Accel_WriteRegister(0x20U, 0x67U);
    else                  return 0;

    Delay_ms(50U);
    return 1;
}

void Accel_ReadXYZ(int8_t *x, int8_t *y, int8_t *z)
{
    *x = (int8_t)Accel_ReadRegister(0x29U);
    *y = (int8_t)Accel_ReadRegister(0x2BU);
    *z = (int8_t)Accel_ReadRegister(0x2DU);
}

/* ---------- I2C1: PB6 SCL, PB7 SDA, 100 kHz ---------- */
void I2C1_Init(void)
{
    for (uint8_t pin = 6U; pin <= 7U; pin++)
    {
        GPIOB_OTYPER |= (1U << pin);
        GPIOB_PUPDR &= ~(3U << (pin * 2U));
        GPIOB_PUPDR |=  (1U << (pin * 2U));
        GPIO_AF(&GPIOB_AFRL, pin, 4U);
        GPIO_Mode(&GPIOB_MODER, pin, 2U);
    }

    I2C1_CR1 = (1U << 15);
    I2C1_CR1 = 0U;
    I2C1_CR2 = 16U;
    I2C1_CCR = 80U;
    I2C1_TRISE = 17U;
    I2C1_CR1 = 1U;
}

/* Wait for an SR1 flag; fail on NACK or timeout */
static int I2C_Wait(uint32_t flag)
{
    uint32_t timeout = 20000U;
    while (!(I2C1_SR1 & flag))
        if ((I2C1_SR1 & (1U << 10)) || --timeout == 0U)
            return 0;
    return 1;
}

static void I2C_WriteByte(uint8_t data)
{
    uint32_t timeout = 20000U;

    while (I2C1_SR2 & (1U << 1))
        if (--timeout == 0U) return;

    I2C1_CR1 |= (1U << 8);                  /* START */
    if (I2C_Wait(1U << 0))
    {
        I2C1_DR = (uint32_t)(LCD_ADDRESS << 1);
        if (I2C_Wait(1U << 1))
        {
            (void)I2C1_SR2;                 /* clear ADDR */
            I2C1_DR = data;
            (void)I2C_Wait(1U << 2);
        }
    }
    I2C1_SR1 &= ~(1U << 10);                /* clear NACK flag */
    I2C1_CR1 |= (1U << 9);                  /* STOP */
}

/* ---------- HD44780 LCD with PCF8574 backpack ---------- */
static void LCD_ExpanderWrite(uint8_t data)
{
    I2C_WriteByte((uint8_t)(data | 0x08U)); /* backlight on */
}

/* Each I2C write takes about 200 us, longer than the LCD needs */
static void LCD_SendNibble(uint8_t nibble, uint8_t rs)
{
    uint8_t data = (uint8_t)((nibble & 0xF0U) | (rs ? 0x01U : 0U));
    LCD_ExpanderWrite(data);
    LCD_ExpanderWrite((uint8_t)(data | 0x04U));
    LCD_ExpanderWrite(data);
}

static void LCD_Send(uint8_t value, uint8_t rs)
{
    LCD_SendNibble(value, rs);
    LCD_SendNibble((uint8_t)(value << 4), rs);
}

void LCD_Init(void)
{
    Delay_ms(50U);
    LCD_SendNibble(0x30U, 0U);
    Delay_ms(5U);
    LCD_SendNibble(0x30U, 0U);
    Delay_ms(2U);
    LCD_SendNibble(0x30U, 0U);
    Delay_ms(2U);
    LCD_SendNibble(0x20U, 0U);
    Delay_ms(2U);
    LCD_Send(0x28U, 0U);
    LCD_Send(0x0CU, 0U);
    LCD_Send(0x06U, 0U);
    LCD_Clear();
}

void LCD_Clear(void)
{
    LCD_Send(0x01U, 0U);
    Delay_ms(2U);
}

void LCD_SetCursor(uint8_t row, uint8_t col)
{
    static const uint8_t base[4] = {0x00U, 0x40U, 0x14U, 0x54U};
    LCD_Send((uint8_t)(0x80U | (base[row & 3U] + col)), 0U);
}

void LCD_PutChar(char c)
{
    LCD_Send((uint8_t)c, 1U);
}

/* ---------- Status LEDs ---------- */
void StatusLED_Init(void)
{
    GPIO_Mode(&GPIOD_MODER, RIGHT_LED, 1U);
    GPIO_Mode(&GPIOD_MODER, LEFT_LED, 1U);
    GPIO_Mode(&GPIOD_MODER, HEADLIGHT_LED, 1U);
    StatusLED_Set(RIGHT_LED, 0U);
    StatusLED_Set(LEFT_LED, 0U);
    StatusLED_Set(HEADLIGHT_LED, 0U);
}

void StatusLED_Set(uint8_t pin, uint8_t state)
{
    GPIO_Write(&GPIOD_ODR, pin, state);
}
