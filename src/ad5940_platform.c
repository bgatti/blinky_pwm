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

/* CS GPIO from devicetree - for manual control with proper timing */
static struct gpio_dt_spec cs_gpio = GPIO_DT_SPEC_GET_BY_IDX(DT_NODELABEL(spi0), cs_gpios, 0);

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
    
//    printk("GPIO0 Device: %s\n", cs_gpio.port->name);
//    printk("  Status: %s\n", device_is_ready(cs_gpio.port) ? "READY" : "NOT READY");
    
    printk("CS Pin Configuration:\n");
    printk("  GPIO Port: gpio0\n");
//    printk("  Pin Number: %d (P0.%d)\n", cs_gpio.pin, cs_gpio.pin);
//    printk("  Flags: GPIO_ACTIVE_HIGH (0x%x)\n", cs_gpio.dt_flags);

    /* Check if SPI device is ready */
    if (!device_is_ready(spi_dev)) {
        printk("ERROR: SPI device not ready\n");
        return -1;
    }

    /* Configure SPI - Manual CS control for AD5940 timing requirements */
    spi_cfg.frequency = 1000000; /* 1 MHz - standard speed */
    /* AD5940 uses SPI Mode 0: CPOL=0 (idle low), CPHA=0 (sample on leading edge) */
    spi_cfg.operation = SPI_WORD_SET(8) | SPI_TRANSFER_MSB;
    spi_cfg.slave = 0;
    /* No hardware CS control - library handles CS timing */
    spi_cfg.cs.gpio.port = NULL;
    spi_cfg.cs.delay = 0;
    
    printk("SPI Configuration:\n");
    printk("  Frequency: %d Hz\n", spi_cfg.frequency);
    printk("  Operation: 0x%04X\n", spi_cfg.operation);
    printk("    CPOL: %d, CPHA: %d (Mode %d)\n", 
           (spi_cfg.operation & SPI_MODE_CPOL) ? 1 : 0,
           (spi_cfg.operation & SPI_MODE_CPHA) ? 1 : 0,
           ((spi_cfg.operation & SPI_MODE_CPOL) ? 2 : 0) + ((spi_cfg.operation & SPI_MODE_CPHA) ? 1 : 0));
    printk("  Word Size: %d bits\n", SPI_WORD_SIZE_GET(spi_cfg.operation));
    printk("  CS Control: Manual GPIO with delays for AD5940 timing\n");
    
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
//    printk("  CS    (P0.%d) -> AD5940 CS (manual GPIO)\n", cs_gpio.pin);
    printk("\nDEBUG: Testing SPI config per Zephyr FRAM example\n");

    /* Initialize CS GPIO */
    if (!device_is_ready(cs_gpio.port)) {
        printk("ERROR: CS GPIO device not ready\n");
        return -1;
    }
    
    ret = gpio_pin_configure_dt(&cs_gpio, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) {
        printk("ERROR: Failed to configure CS GPIO (ret=%d)\n", ret);
        return ret;
    }
    
    printk("CS GPIO initialized: P0.%d (manual control with delays)\n", cs_gpio.pin);
    printk("Note: RESET pin is tied HIGH (hardware)\n");

    printk("=== AD5940 Platform Initialized Successfully ===\n\n");
    return 0;
}

/**
 * @brief Clear (assert) chip select signal
 * @note CS is active-low, so setting to 1 asserts it (DT flag handles polarity)
 */
void AD5940_CsClr(void)
{
    gpio_pin_set_dt(&cs_gpio, 1); /* Assert CS (active) */
}

/**
 * @brief Set (deassert) chip select signal
 * @note CS is active-low, so setting to 0 deasserts it (DT flag handles polarity)
 *       AD5940 requires minimum 100ns CS high time between transactions
 */
void AD5940_CsSet(void)
{
    gpio_pin_set_dt(&cs_gpio, 0); /* Deassert CS (inactive) */
    /* Add delay to meet AD5940 timing: min 100ns CS high between transactions */
    k_busy_wait(1); /* 1us delay to ensure >100ns CS high time */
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

    /* CS is controlled by AD5940 library via CsClr/CsSet functions */
    int ret = spi_transceive(spi_dev, &spi_cfg, &tx, &rx);
    if (ret < 0) {
        printk("SPI transceive failed: %d\n", ret);
    }
    
    /* SPI debug disabled - uncomment below to enable TX/RX logging */
    #if 0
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
    #endif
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
