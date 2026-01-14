/*
 * Copyright (c) 2016 Intel Corporation
 * Copyright (c) 2020 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Sample app with AD5940 integration on SPI0
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include "ad5940.h"
#include "ad5940_platform.h"
#include "ble_service.h"
#include "spi_diagnostic.h"
#include "spi_scope_test.h"

/* LED definitions from devicetree */
static const struct gpio_dt_spec led0 = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec led1 = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static const struct gpio_dt_spec led2 = GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);

static const struct gpio_dt_spec leds[] = {led0, led1, led2};

int main(void)
{
	int ret;
	int i;
	bool led_ok[3] = {false, false, false};

	printk("\n========================================\n");
	printk("Zephyr with AD5940 on SPI0\n");
	printk("Firmware Version: 3.1.0 (2026-01-13)\n");
	printk("Build: %s %s\n", __DATE__, __TIME__);
	printk("TEST: CS toggle + Mode 0/3 comparison\n");
	printk("========================================\n\n");
	
	/* Initialize BLE service */
	ret = ble_service_init();
	if (ret != 0) {
		printk("BLE service initialization failed: %d\n", ret);
	} else {
		printk("BLE service initialized successfully\n");
	}

	/* Initialize AD5940 properly using library */
	printk("\n=== CS Toggle Test ===\n");
	
	ret = AD5940_PlatformInit();
	if (ret != 0) {
		printk("Platform init failed: %d\n", ret);
		return 0;
	}
	
	extern struct spi_config spi_cfg;
	
	/* Toggle CS 5 times to verify it works */
	printk("Toggling CS pin 5 times (watch with scope/LED):\n");
	for (int i = 0; i < 5; i++) {
		printk("  CS LOW...");
		AD5940_CsClr();
		k_msleep(500);
		printk(" CS HIGH\n");
		AD5940_CsSet();
		k_msleep(500);
	}
	printk("CS toggle complete.\n\n");
	
	/* Try Mode 0 (CPOL=0 CPHA=0) - standard for many SPI chips */
	printk("=== Testing Mode 0 ===\n");
	spi_cfg.operation = SPI_WORD_SET(8) | SPI_TRANSFER_MSB;
	
	uint32_t chip_id = AD5940_ReadReg(REG_AFECON_CHIPID);
	printk("Mode 0 ChipID: 0x%04X\n", chip_id & 0xFFFF);
	
	if ((chip_id & 0xFFFF) == 0x5502 || (chip_id & 0xFFFF) == 0x5501) {
		printk("*** SUCCESS with Mode 0! ***\n\n");
		goto init_complete;
	}
	
	/* Try Mode 3 (CPOL=1 CPHA=1) */
	printk("\n=== Testing Mode 3 ===\n");
	spi_cfg.operation = SPI_WORD_SET(8) | SPI_TRANSFER_MSB | 
	                    SPI_MODE_CPOL | SPI_MODE_CPHA;
	
	chip_id = AD5940_ReadReg(REG_AFECON_CHIPID);
	printk("Mode 3 ChipID: 0x%04X\n", chip_id & 0xFFFF);
	
	if ((chip_id & 0xFFFF) == 0x5502 || (chip_id & 0xFFFF) == 0x5501) {
		printk("*** SUCCESS with Mode 3! ***\n\n");
		goto init_complete;
	}
	
	printk("\n*** ERROR: Neither mode worked ***\n");
	printk("Mode 0: 0x%04X, Mode 3: 0x%04X\n", chip_id & 0xFFFF, chip_id & 0xFFFF);
	printk("Expected: 0x5502 or 0x5501\n\n");
	return 0;
	
init_complete:
	AD5940_Initialize();
	printk("AD5940 initialized\n\n");
	
	printk("Reading registers:\n");
	chip_id = AD5940_ReadReg(REG_AFECON_CHIPID);
	printk("  CHIPID: 0x%08X\n", chip_id);
	
	uint32_t adi_id = AD5940_ReadReg(REG_AFECON_ADIID);
	printk("  ADIID (0x0400): 0x%08X (expect 0x4144 'AD')\n", adi_id);
	
	uint32_t clkcon = AD5940_ReadReg(REG_AFECON_CLKCON0);
	printk("  CLKCON0 (0x0408): 0x%08X\n", clkcon);
	
	printk("\n=== AD5940 Ready for Operation ===\n\n");

	/* Check if all LEDs are ready */
	for (i = 0; i < 3; i++) {
		if (!gpio_is_ready_dt(&leds[i])) {
			printk("Error: LED %d GPIO device not ready\n", i);
			led_ok[i] = false;
		} else {
			led_ok[i] = true;
		}
	}

	/* Configure all LED pins as outputs */
	for (i = 0; i < 3; i++) {
		if (!led_ok[i]) {
			continue;
		}
		ret = gpio_pin_configure_dt(&leds[i], GPIO_OUTPUT_INACTIVE);
		if (ret != 0) {
			printk("Error %d: failed to configure LED %d on pin %d\n", 
			       ret, i, leds[i].pin);
			led_ok[i] = false;
		} else {
			printk("Configured LED %d on pin P0.%d\n", i, leds[i].pin);
		}
	}

	/* Blink all LEDs and report AD5940 data over BLE */
	while (1) {
		/* Turn on all LEDs */
		for (i = 0; i < 3; i++) {
			if (led_ok[i]) {
				gpio_pin_set_dt(&leds[i], 1);
			}
		}
		printk("LEDs on\n");
		
		/* Wake up AD5940 if it was sleeping, then read chip ID */
		uint32_t wakeup_result = AD5940_WakeUp(10);
		if (wakeup_result != 0) {
			printk("AD5940 wake-up failed or wasn't needed: %d\n", wakeup_result);
		}
		
		uint32_t chip_id = AD5940_ReadReg(REG_AFECON_CHIPID);
		printk("Reading AD5940 Chip ID: 0x%08X", chip_id);
		if ((chip_id & 0xFFFF) == 0x5502) {
			printk(" - Valid!\n");
		} else {
			printk(" - WARNING: Expected 0x5502\n");
		}
		ble_service_send_chip_data(chip_id);
		
		k_msleep(500);

		/* Turn off all LEDs */
		for (i = 0; i < 3; i++) {
			if (led_ok[i]) {
				gpio_pin_set_dt(&leds[i], 0);
			}
		}
		printk("LEDs off\n");
		k_msleep(500);
	}

	return 0;
}
