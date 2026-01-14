/**
 * @file ad5940_platform.h
 * @brief AD5940 Platform-specific header for Zephyr RTOS
 */

#ifndef AD5940_PLATFORM_H
#define AD5940_PLATFORM_H

#include <stdint.h>
#include <zephyr/drivers/spi.h>

/**
 * @brief Initialize the platform-specific hardware for AD5940
 * @return 0 on success, negative errno code on failure
 */
int AD5940_PlatformInit(void);

/* SPI and GPIO access for diagnostics */
extern struct spi_config spi_cfg;
extern const struct device *spi_dev;

#endif /* AD5940_PLATFORM_H */
