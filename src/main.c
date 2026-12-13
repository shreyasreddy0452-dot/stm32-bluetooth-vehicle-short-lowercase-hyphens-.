#include "header.h"
#include <stdio.h>

#define CMD_POWER_ON     'S'
#define CMD_POWER_OFF    'd'
#define CMD_FORWARD      '2'
#define CMD_BACKWARD     '4'
#define CMD_RIGHT        '1'
#define CMD_LEFT         '3'
#define CMD_STOP         '0'

#define MOTOR_SPEED      60U
#define SLOW_SPEED       20U
#define SPEED_STEP       5U
#define LDR_THRESHOLD    1800U
#define ACCEL_TOLERANCE  15      /* counts from rest, tune on the car */
#define ACCEL_SAMPLES    3U      /* consecutive samples to change state */

static uint8_t vehicle_power = 0U;
static uint8_t requested_direction = DIR_STOP;
static uint8_t current_direction = DIR_STOP;
static uint8_t current_speed = 0U;
static uint8_t indicator_phase = 0U;

static uint8_t accel_ok = 0U;
static uint8_t warning = 0U;
static uint8_t warning_count = 0U;
static int8_t accel_x, accel_y, accel_z;
static int32_t accel_magnitude, accel_rest;

static char lcd_text[4][21];
static uint8_t lcd_pos = 0U;

static char tx_text[64];
static uint8_t tx_pos = 0U;
static uint32_t max_loop_us = 0U;

static int32_t IntegerSqrt(int32_t n)
{
    int32_t root = 0;
    while ((root + 1) * (root + 1) <= n)
        root++;
    return root;
}

static void ReadAccel(void)
{
    Accel_ReadXYZ(&accel_x, &accel_y, &accel_z);
    accel_magnitude = IntegerSqrt((int32_t)accel_x * accel_x +
                                  (int32_t)accel_y * accel_y +
                                  (int32_t)accel_z * accel_z);
}

/* Board must be still: average the magnitude at rest */
static void CalibrateAccel(void)
{
    int32_t sum = 0;
    for (uint8_t i = 0U; i < 20U; i++)
    {
        ReadAccel();
        sum += accel_magnitude;
        Delay_ms(10U);
    }
    accel_rest = sum / 20;
}

static void HandleCommand(char command)
{
    if (command == CMD_POWER_ON)
    {
        if (!vehicle_power)
            requested_direction = DIR_STOP;
        vehicle_power = 1U;
    }
    else if (command == CMD_POWER_OFF)      /* immediate stop */
    {
        vehicle_power = 0U;
        requested_direction = DIR_STOP;
        current_direction = DIR_STOP;
        current_speed = 0U;
        Motor_AllStop();
        StatusLED_Set(LEFT_LED, 0U);
        StatusLED_Set(RIGHT_LED, 0U);
    }
    else if (vehicle_power)
    {
        switch (command)
        {
            case CMD_FORWARD:  requested_direction = DIR_FORWARD;  break;
            case CMD_BACKWARD: requested_direction = DIR_BACKWARD; break;
            case CMD_RIGHT:    requested_direction = DIR_RIGHT;    break;
            case CMD_LEFT:     requested_direction = DIR_LEFT;     break;
            case CMD_STOP:     requested_direction = DIR_STOP;     break;
            default:                                               break;
        }
    }
}

/* Ramp up and down; change direction only at zero speed */
static void UpdateMotor(void)
{
    uint8_t target = 0U;

    if (requested_direction != DIR_STOP &&
        requested_direction == current_direction)
        target = warning ? SLOW_SPEED : MOTOR_SPEED;

    if (current_speed < target)
    {
        current_speed += SPEED_STEP;
        if (current_speed > target) current_speed = target;
    }
    else if (current_speed > target)
    {
        current_speed = (current_speed > target + SPEED_STEP)
                        ? (uint8_t)(current_speed - SPEED_STEP) : target;
    }

    Motor_SetSpeed(current_speed, current_speed);

    if (current_speed == 0U && current_direction != requested_direction)
    {
        current_direction = requested_direction;
        Motor_SetDirection(current_direction);
    }
}

static void UpdateSensors(void)
{
    uint8_t dark = (ADC_ReadLDR() < LDR_THRESHOLD);

    StatusLED_Set(HEADLIGHT_LED, vehicle_power && dark);

    if (!accel_ok)
        return;

    ReadAccel();

    int32_t diff = accel_magnitude - accel_rest;
    if (diff < 0) diff = -diff;

    uint8_t rough = (diff > ACCEL_TOLERANCE);

    if (rough == warning)
        warning_count = 0U;
    else if (++warning_count >= ACCEL_SAMPLES)
    {
        warning = rough;
        warning_count = 0U;
    }
}

static void UpdateIndicators(void)
{
    indicator_phase ^= 1U;
    StatusLED_Set(LEFT_LED,
                  requested_direction == DIR_LEFT && indicator_phase);
    StatusLED_Set(RIGHT_LED,
                  requested_direction == DIR_RIGHT && indicator_phase);
}

static void SetLine(uint8_t row, const char *text)
{
    (void)snprintf(lcd_text[row], sizeof(lcd_text[row]), "%-20.20s", text);
}

/* Only builds the text; no I2C traffic here */
static void ComposeLCD(void)
{
    static const char *const names[] =
        {"STOP", "FORWARD", "BACK", "RIGHT", "LEFT"};
    char line[32];

    SetLine(0U, vehicle_power ? "Active Mode" : "Standby Mode");

    (void)snprintf(line, sizeof(line), "Direction: %s",
                   names[requested_direction]);
    SetLine(1U, line);

    (void)snprintf(line, sizeof(line), "MAG: %ld", (long)accel_magnitude);
    SetLine(2U, accel_ok ? line : "Accel error");

    SetLine(3U, warning ? "SLOW DOWN" : "System Normal");
}

/* One character per loop pass, so the loop never stalls for long */
static void ServiceLCD(void)
{
    uint8_t row = lcd_pos / 20U;
    uint8_t col = lcd_pos % 20U;

    if (col == 0U)
        LCD_SetCursor(row, 0U);
    LCD_PutChar(lcd_text[row][col]);

    lcd_pos = (uint8_t)((lcd_pos + 1U) % 80U);
}

static void QueueTelemetry(void)
{
    if (tx_text[tx_pos] != '\0')
        return;                         /* previous line still sending */

    (void)snprintf(tx_text, sizeof(tx_text),
                   "X=%d Y=%d Z=%d MAG=%ld loop=%luus\r\n",
                   accel_x, accel_y, accel_z, (long)accel_magnitude,
                   (unsigned long)max_loop_us);
    tx_pos = 0U;
}

static void ServiceUART(void)
{
    if (tx_text[tx_pos] != '\0' && UART_TrySend(tx_text[tx_pos]))
        tx_pos++;
}

/* Returns 1 each time 'period' ms have passed */
static int Due(uint32_t *last, uint32_t period)
{
    if ((uint32_t)(system_ms - *last) < period)
        return 0;
    *last = system_ms;
    return 1;
}

int main(void)
{
    uint32_t t_motor = 0U, t_sensor = 0U, t_blink = 0U;
    uint32_t t_lcd = 0U, t_tx = 0U;

    System_Init();
    int wdt_reset = Watchdog_CausedReset();

    accel_ok = (uint8_t)Accel_Init();
    if (accel_ok)
        CalibrateAccel();

    ComposeLCD();
    if (wdt_reset)
        SetLine(3U, "Recovered: watchdog");
    for (uint8_t i = 0U; i < 80U; i++)
        ServiceLCD();
    Delay_ms(1000U);

    Watchdog_Init();

    while (1)
    {
        uint32_t start = DWT_CYCCNT;
        int c;

        while ((c = UART_ReadChar()) >= 0)
            HandleCommand((char)c);

        if (!Link_IsUp())                       /* link-loss failsafe */
            requested_direction = DIR_STOP;

        if (Due(&t_motor, 50U))   UpdateMotor();
        if (Due(&t_sensor, 50U))  UpdateSensors();
        if (Due(&t_blink, 250U))  UpdateIndicators();
        if (Due(&t_lcd, 300U))    ComposeLCD();
        if (Due(&t_tx, 500U))     QueueTelemetry();

        ServiceLCD();
        ServiceUART();
        Watchdog_Kick();

        uint32_t us = (DWT_CYCCNT - start) / 16U;
        if (us > max_loop_us) max_loop_us = us;
    }
}
