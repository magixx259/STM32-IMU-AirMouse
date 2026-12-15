#include "mouse_logic.h"
#include "stm32h7xx_hal.h"
#include "usb_mouse.h"

#include <string.h>

enum {
    ACCEL_CS = GPIO_PIN_0, GYRO_CS = GPIO_PIN_3,
    CHIP_ID = 0x00, ACCEL_ID = 0x1E, GYRO_ID = 0x0F,
    ACCEL_X_LSB = 0x12, ACCEL_CONF = 0x40, ACCEL_RANGE = 0x41,
    ACCEL_POWER_MODE = 0x7C, ACCEL_POWER_CTRL = 0x7D, ACCEL_RESET = 0x7E,
    GYRO_RATE_X_LSB = 0x02, GYRO_RANGE = 0x0F,
    GYRO_BANDWIDTH = 0x10, GYRO_POWER = 0x11, GYRO_RESET = 0x14,
    SAMPLE_MS = 2, IMU_RETRY_MS = 1000,
};

static SPI_HandleTypeDef spi;
static MouseLogic mouse;
volatile uint32_t mouse_boot_error;
volatile uint32_t imu_ready;
volatile uint32_t mouse_calibrated;

static bool clocks_init(void)
{
    if (HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY) != HAL_OK) {
        return false;
    }
    RCC_OscInitTypeDef osc = {
        .OscillatorType = RCC_OSCILLATORTYPE_HSI48,
        .HSI48State = RCC_HSI48_ON,
        .PLL = {.PLLState = RCC_PLL_NONE},
    };
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        return false;
    }
    /* The MC02 USB example uses HSI48 for the embedded full-speed PHY. */
    RCC_PeriphCLKInitTypeDef peripheral = {
        .PeriphClockSelection = RCC_PERIPHCLK_USB | RCC_PERIPHCLK_SPI2 | RCC_PERIPHCLK_CKPER,
        .UsbClockSelection = RCC_USBCLKSOURCE_HSI48,
        .Spi123ClockSelection = RCC_SPI123CLKSOURCE_CLKP,
        .CkperClockSelection = RCC_CLKPSOURCE_HSI,
    };
    return HAL_RCCEx_PeriphCLKConfig(&peripheral) == HAL_OK;
}

static bool gpio_spi_init(void)
{
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_SPI2_CLK_ENABLE();
    HAL_SYSCFG_AnalogSwitchConfig(SYSCFG_SWITCH_PC2, SYSCFG_SWITCH_PC2_CLOSE);
    HAL_SYSCFG_AnalogSwitchConfig(SYSCFG_SWITCH_PC3, SYSCFG_SWITCH_PC3_CLOSE);

    const GPIO_InitTypeDef buttons = {
        .Pin = GPIO_PIN_14 | GPIO_PIN_15, .Mode = GPIO_MODE_INPUT, .Pull = GPIO_PULLUP,
    };
    GPIO_InitTypeDef pins = buttons;
    HAL_GPIO_Init(GPIOD, &pins);
    HAL_GPIO_WritePin(GPIOC, ACCEL_CS | GYRO_CS, GPIO_PIN_SET);
    pins = (GPIO_InitTypeDef){
        .Pin = ACCEL_CS | GYRO_CS, .Mode = GPIO_MODE_OUTPUT_PP, .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_LOW,
    };
    HAL_GPIO_Init(GPIOC, &pins);
    pins = (GPIO_InitTypeDef){
        .Pin = GPIO_PIN_1 | GPIO_PIN_2, .Mode = GPIO_MODE_AF_PP, .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_HIGH, .Alternate = GPIO_AF5_SPI2,
    };
    HAL_GPIO_Init(GPIOC, &pins);
    pins.Pin = GPIO_PIN_13;
    HAL_GPIO_Init(GPIOB, &pins);

    spi.Instance = SPI2;
    spi.Init = (SPI_InitTypeDef){
        .Mode = SPI_MODE_MASTER, .Direction = SPI_DIRECTION_2LINES, .DataSize = SPI_DATASIZE_8BIT,
        .CLKPolarity = SPI_POLARITY_HIGH, .CLKPhase = SPI_PHASE_2EDGE, .NSS = SPI_NSS_SOFT,
        .BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16, .FirstBit = SPI_FIRSTBIT_MSB,
        .TIMode = SPI_TIMODE_DISABLE, .CRCCalculation = SPI_CRCCALCULATION_DISABLE,
        .NSSPMode = SPI_NSS_PULSE_DISABLE, .FifoThreshold = SPI_FIFO_THRESHOLD_01DATA,
        .MasterReceiverAutoSusp = SPI_MASTER_RX_AUTOSUSP_DISABLE,
        .MasterKeepIOState = SPI_MASTER_KEEP_IO_STATE_ENABLE, .IOSwap = SPI_IO_SWAP_DISABLE,
    };
    return HAL_SPI_Init(&spi) == HAL_OK;
}

static bool imu_transfer(uint16_t select, uint8_t *tx, uint8_t *rx, uint16_t count)
{
    HAL_GPIO_WritePin(GPIOC, select, GPIO_PIN_RESET);
    const HAL_StatusTypeDef result = HAL_SPI_TransmitReceive(&spi, tx, rx, count, 4);
    HAL_GPIO_WritePin(GPIOC, select, GPIO_PIN_SET);
    return result == HAL_OK;
}

static bool imu_read_registers(uint16_t select, uint8_t address, uint8_t *data, uint16_t count)
{
    uint8_t tx[8] = {0x80U | address};
    uint8_t rx[8];
    /* BMI088 acceleration reads have one additional dummy byte after the address. */
    const uint16_t offset = select == ACCEL_CS ? 2U : 1U;
    if (!imu_transfer(select, tx, rx, count + offset)) {
        return false;
    }
    memcpy(data, rx + offset, count);
    return true;
}

static bool imu_write(uint16_t select, uint8_t address, uint8_t value)
{
    uint8_t tx[2] = {address, value};
    uint8_t rx[2];
    const bool ok = imu_transfer(select, tx, rx, sizeof(tx));
    HAL_Delay(1);
    return ok;
}

static bool gyro_init(void)
{
    uint8_t id;
    if (!imu_read_registers(GYRO_CS, CHIP_ID, &id, 1) || id != GYRO_ID ||
        !imu_write(GYRO_CS, GYRO_RESET, 0xB6)) {
        return false;
    }
    HAL_Delay(35);
    return imu_write(GYRO_CS, GYRO_POWER, 0x00) && imu_write(GYRO_CS, GYRO_RANGE, 0x02) &&
           imu_write(GYRO_CS, GYRO_BANDWIDTH, 0x82);
}

static bool accel_spi_ready(void)
{
    uint8_t id;
    /* The first chip-select pulse switches the accelerometer from I2C to SPI. */
    if (!imu_read_registers(ACCEL_CS, CHIP_ID, &id, 1)) {
        return false;
    }
    HAL_Delay(1);
    return imu_read_registers(ACCEL_CS, CHIP_ID, &id, 1) && id == ACCEL_ID;
}

static bool accel_init(void)
{
    if (!accel_spi_ready() || !imu_write(ACCEL_CS, ACCEL_RESET, 0xB6)) {
        return false;
    }
    HAL_Delay(50);
    if (!accel_spi_ready() || !imu_write(ACCEL_CS, ACCEL_POWER_CTRL, 0x04)) {
        return false;
    }
    HAL_Delay(5);
    return imu_write(ACCEL_CS, ACCEL_POWER_MODE, 0x00) &&
           imu_write(ACCEL_CS, ACCEL_CONF, 0xAB) && /* 800 Hz, normal bandwidth. */
           imu_write(ACCEL_CS, ACCEL_RANGE, 0x00);   /* +/-3 g. */
}

static bool imu_read_xyz(uint16_t select, uint8_t address, float full_scale, float values[3])
{
    uint8_t raw[6];
    if (!imu_read_registers(select, address, raw, sizeof(raw))) {
        return false;
    }
    for (unsigned i = 0; i < 3; ++i) {
        const int16_t sample = (int16_t)((uint16_t)raw[2U*i+1U] << 8U | raw[2U*i]);
        values[i] = sample * (full_scale / 32768.0f);
    }
    return true;
}

static uint8_t read_buttons(void)
{
    const uint32_t pins = GPIOD->IDR;
    return ((pins & GPIO_PIN_15) == 0U ? 1U : 0U) | ((pins & GPIO_PIN_14) == 0U ? 2U : 0U);
}

int main(void)
{
    HAL_Init();
    if (!clocks_init()) {
        mouse_boot_error = 1;
        for (;;) { __WFI(); }
    }
    bool have_imu_bus = gpio_spi_init();
    if (!usb_mouse_init()) {
        mouse_boot_error = 2;
        for (;;) { __WFI(); }
    }
    bool imu_ok = have_imu_bus && gyro_init() && accel_init();
    imu_ready = imu_ok;
    uint32_t previous = HAL_GetTick();
    uint32_t attempt = previous;
    uint8_t last_buttons = 0xFF;
    for (;;) {
        const uint32_t now = HAL_GetTick();
        const uint32_t elapsed = now - previous;
        if (elapsed < SAMPLE_MS) {
            /* Sleeping here prevents the MC02 from enumerating as a USB device. */
            continue;
        }
        previous = now;
        mouse_buttons(&mouse, now, read_buttons());
        if (imu_ok) {
            float rate[3], accel[3];
            imu_ok = imu_read_xyz(GYRO_CS, GYRO_RATE_X_LSB, 500.0f, rate) &&
                     imu_read_xyz(ACCEL_CS, ACCEL_X_LSB, 3.0f, accel);
            if (imu_ok) {
                mouse_motion(&mouse, rate, accel, elapsed * 0.001f);
            } else {
                imu_ready = 0;
                mouse.calibrated = false;
                mouse.samples = 0;
                mouse_clear_motion(&mouse);
                attempt = now;
            }
        } else if (have_imu_bus && now - attempt >= IMU_RETRY_MS) {
            attempt = now;
            imu_ok = gyro_init() && accel_init();
            imu_ready = imu_ok;
            previous = HAL_GetTick();
        }
        mouse_calibrated = mouse.calibrated;
        if (!usb_mouse_connected()) {
            last_buttons = 0xFF;
            mouse_clear_motion(&mouse);
            continue;
        }
        const MouseReport report = mouse_report(&mouse);
        if ((report.buttons != last_buttons || report.x || report.y) && usb_mouse_send(report)) {
            mouse_report_sent(&mouse, report);
            last_buttons = report.buttons;
        }
    }
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}
