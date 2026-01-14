/**
 * @file ad5940_platform.c
 * @brief AD5940 Platform-specific implementation for Zephyr RTOS
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>

/* Define the SPI device */
#define SPI_NODE DT_NODELABEL(spi0)

/* Check if SPI is enabled */
#if !DT_NODE_HAS_STATUS(SPI_NODE, okay)
#error "SPI0 is not enabled in devicetree"
#endif

/* AD5940 SPI device */
const struct device *spi_dev = DEVICE_DT_GET(SPI_NODE);
struct spi_config spi_cfg;

/* nRF52810 GPIO pins for AD5940 */
/* CS: P0.18 (manual control), RESET: tied HIGH (no GPIO needed) */
static struct gpio_dt_spec cs_gpio = {
    .port = DEVICE_DT_GET(DT_NODELABEL(gpio0)),
    .pin = 18,
    .dt_flags = GPIO_ACTIVE_HIGH  /* Use HIGH flag for explicit control */
};

/* Forward declarations */
void AD5940_CsClr(void);
void AD5940_CsSet(void);

/**
 * @brief Initialize the platform-specific hardware for AD5940
 * @return 0 on success, negative errno code on failure
 */
int AD5940_PlatformInit(void)
{
    int ret;

    printk("\n=== AD5940 Platform Initialization ===\n");
    
    /* Print device tree information */
    printk("SPI0 Device: %s\n", spi_dev->name);
    printk("  Status: %s\n", device_is_ready(spi_dev) ? "READY" : "NOT READY");
    
    printk("GPIO0 Device: %s\n", cs_gpio.port->name);
    printk("  Status: %s\n", device_is_ready(cs_gpio.port) ? "READY" : "NOT READY");
    
    printk("CS Pin Configuration:\n");
    printk("  GPIO Port: gpio0\n");
    printk("  Pin Number: %d (P0.%d)\n", cs_gpio.pin, cs_gpio.pin);
    printk("  Flags: GPIO_ACTIVE_HIGH (0x%x)\n", cs_gpio.dt_flags);

    /* Check if SPI device is ready */
    if (!device_is_ready(spi_dev)) {
        printk("ERROR: SPI device not ready\n");
        return -1;
    }

    /* Configure SPI - AD5940 standard protocol */
    spi_cfg.frequency = 1000000; /* 1 MHz - standard speed */
    spi_cfg.operation = SPI_WORD_SET(8) | SPI_TRANSFER_MSB; /* Mode 0: CPOL=0, CPHA=0 */
    spi_cfg.slave = 0;
    /* Leave spi_cfg.cs uninitialized - will use manual GPIO CS control */
    
    printk("SPI Configuration:\n");
    printk("  Frequency: %d Hz\n", spi_cfg.frequency);
    printk("  Operation: 0x%04X\n", spi_cfg.operation);
    printk("    CPOL: %d, CPHA: %d (Mode %d)\n", 
           (spi_cfg.operation & SPI_MODE_CPOL) ? 1 : 0,
           (spi_cfg.operation & SPI_MODE_CPHA) ? 1 : 0,
           ((spi_cfg.operation & SPI_MODE_CPOL) ? 2 : 0) + ((spi_cfg.operation & SPI_MODE_CPHA) ? 1 : 0));
    printk("  Word Size: %d bits\n", SPI_WORD_SIZE_GET(spi_cfg.operation));
    printk("  CS Control: Manual GPIO (P0.%d)\n", cs_gpio.pin);
    
    /* Extract actual pin assignments from devicetree */
    printk("\nACTUAL SPI Pin Configuration from DTS:\n");
#if DT_NODE_HAS_PROP(DT_NODELABEL(spi0), pinctrl_0)
    printk("  Pinctrl-0: Configured\n");
    /* Note: Pin numbers decoded from build/zephyr/zephyr.dts */
    printk("  Check build/blinky_pwm/zephyr/zephyr.dts for actual psels values\n");
#else
    printk("  WARNING: No pinctrl-0 configuration found!\n");
#endif
    
    printk("\n*** PCB WIRING (confirmed correct) ***\n");
    printk("  SCK   (P0.16) -> AD5940 SCLK\n");
    printk("  MOSI  (P0.14) -> AD5940 MOSI\n");
    printk("  MISO  (P0.15) -> AD5940 MISO\n");
    printk("  CS    (P0.%d) -> AD5940 CS (manual GPIO)\n", cs_gpio.pin);
    printk("\nDEBUG: Testing SPI config per Zephyr FRAM example\n");

    /* Check if CS GPIO device is ready */
    if (!device_is_ready(cs_gpio.port)) {
        printk("ERROR: CS GPIO device not ready\n");
        return -1;
    }

    /* Configure CS as output, start HIGH (inactive) */
    ret = gpio_pin_configure_dt(&cs_gpio, GPIO_OUTPUT_HIGH);
    if (ret < 0) {
        printk("ERROR: Failed to configure CS GPIO (ret=%d)\n", ret);
        return ret;
    }
    
    /* Force CS HIGH explicitly */
    ret = gpio_pin_set_dt(&cs_gpio, 1);
    if (ret < 0) {
        printk("ERROR: Failed to set CS HIGH (ret=%d)\n", ret);
        return ret;
    }
    
    /* Wait a bit then verify */
    k_usleep(100);
    
    
    /* Verify CS state */
    int cs_state = gpio_pin_get_dt(&cs_gpio);
    printk("CS GPIO initialized:\n");
    printk("  CS pin physical state: %s\n", cs_state ? "HIGH" : "LOW");
    printk("  Expected: HIGH (inactive)\n");
    if (!cs_state) {
        printk("  *** ERROR: CS stuck LOW! Check hardware! ***\n");
    }
    printk("Note: RESET pin is tied HIGH (hardware)\n");

    printk("=== AD5940 Platform Initialized Successfully ===\n\n");
    return 0;
}

/**
 * @brief Clear (assert) chip select signal
 * CS active LOW: gpio_pin_set_dt(&cs_gpio, 0) drives pin LOW
 */
void AD5940_CsClr(void)
{
    int ret = gpio_pin_set_dt(&cs_gpio, 0);  /* 0 = LOW = CS active */
    if (ret != 0) printk("CS_CLR_ERR ");
}

/**
 * @brief Set (deassert) chip select signal  
 * CS inactive HIGH: gpio_pin_set_dt(&cs_gpio, 1) drives pin HIGH
 */
void AD5940_CsSet(void)
{
    int ret = gpio_pin_set_dt(&cs_gpio, 1);  /* 1 = HIGH = CS inactive */
    if (ret != 0) printk("CS_SET_ERR ");
}

/**
 * @brief Clear (assert) reset signal - NOT USED (tied HIGH)
 */
void AD5940_RstClr(void)
{
    /* Reset is tied HIGH - no GPIO control available */
}

/**
 * @brief Set (deassert) reset signal - NOT USED (tied HIGH)
 */
void AD5940_RstSet(void)
{
    /* Reset is tied HIGH - no GPIO control available */
}

/**
 * @brief Delay function with 10us granularity
 * @param time: Number of 10us intervals to delay
 */
void AD5940_Delay10us(uint32_t time)
{
    k_usleep(time * 10);
}

/**
 * @brief Read/Write N bytes over SPI
 * @param pSendBuffer: Pointer to transmit buffer
 * @param pRecvBuff: Pointer to receive buffer
 * @param length: Number of bytes to transfer
 */
void AD5940_ReadWriteNBytes(unsigned char *pSendBuffer, 
                            unsigned char *pRecvBuff, 
                            unsigned long length)
{
    struct spi_buf tx_buf = {
        .buf = pSendBuffer,
        .len = length
    };
    struct spi_buf rx_buf = {
        .buf = pRecvBuff,
        .len = length
    };
    const struct spi_buf_set tx = {
        .buffers = &tx_buf,
        .count = 1
    };
    const struct spi_buf_set rx = {
        .buffers = &rx_buf,
        .count = 1
    };

    /* Assert CS before transaction */
    AD5940_CsClr();
    AD5940_Delay10us(10); /* Increased delay for AD5940 wakeup (100µs) */

    int ret = spi_transceive(spi_dev, &spi_cfg, &tx, &rx);
    if (ret < 0) {
        printk("SPI transceive failed: %d\n", ret);
    }

    AD5940_Delay10us(10); /* Increased delay before CS release (100µs) */
    /* Release CS after transaction */
    AD5940_CsSet();
    
    /* Debug: Print first few bytes of transaction */
    if (length <= 8) {
        printk("TX:");
        for (int i = 0; i < length && i < 8; i++) {
            printk("%02X ", pSendBuffer[i]);
        }
        printk("RX:");
        for (int i = 0; i < length && i < 8; i++) {
            printk("%02X ", pRecvBuff[i]);
        }
        printk("\n");
    }
}

/**
 * @brief Get current system time in milliseconds
 * @return Current time in milliseconds
 */
uint32_t AD5940_GetMCUIntFlag(void)
{
    /* Not implemented - return 0 if no interrupt handling needed */
    return 0;
}

/**
 * @brief Clear MCU interrupt flag
 * @return 0 on success
 */
uint32_t AD5940_ClrMCUIntFlag(void)
{
    /* Not implemented - return 0 if no interrupt handling needed */
    return 0;
}
