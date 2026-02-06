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
#include "potentiostat.h"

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
	printk("Firmware Version: 4.0.0 (2026-01-13)\n");
	printk("Build: %s %s\n", __DATE__, __TIME__);
	printk("MAJOR: Hardware CS control via DTS\n");
	printk("========================================\n\n");
	
	/* Initialize BLE service */
	ret = ble_service_init();
	if (ret != 0) {
		printk("BLE service initialization failed: %d\n", ret);
	} else {
		printk("BLE service initialized successfully\n");
	}

	/* Initialize AD5940 with hardware CS */
	printk("\n=== AD5940 Initialization (Hardware CS) ===\n");
	
	ret = AD5940_PlatformInit();
	if (ret != 0) {
		printk("Platform init failed: %d\n", ret);
		return 0;
	}
	
	printk("\nCalling AD5940_Initialize()...\n");
	AD5940_Initialize();
	printk("Initialization complete\n\n");
	
	printk("Reading AD5940 registers:\n");
	uint32_t chip_id = AD5940_ReadReg(REG_AFECON_CHIPID);
	printk("  CHIPID: 0x%08X ", chip_id);
	if ((chip_id & 0xFFFF) == 0x5502) {
		printk("*** AD5940 DETECTED! ***\n");
	} else if ((chip_id & 0xFFFF) == 0x5501) {
		printk("*** AD5940 S2 DETECTED! ***\n");
	} else {
		printk("(unexpected: 0x%04X)\n", chip_id & 0xFFFF);
	}
	
	uint32_t adi_id = AD5940_ReadReg(REG_AFECON_ADIID);
	printk("  ADIID (0x0400): 0x%08X (expect 0x4144 'AD')\n", adi_id);
	
	uint32_t clkcon = AD5940_ReadReg(REG_AFECON_CLKCON0);
	printk("  CLKCON0 (0x0408): 0x%08X\n", clkcon);
	
	printk("\n=== AD5940 Ready for Operation ===\n\n");

	/* Initialize potentiostat */
	ret = potentiostat_init();
	if (ret != 0) {
		printk("Potentiostat initialization failed: %d\n", ret);
		return 0;
	}
	printk("\n");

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

	/* Blink all LEDs and perform potentiostat measurements */
	MeasurementResult_Type single_result;
	MeasurementResult_Type continuous_results[5];
	int measurement_cycle = 0;
	
	while (1) {
		/* Turn on all LEDs */
		for (i = 0; i < 3; i++) {
			if (led_ok[i]) {
				gpio_pin_set_dt(&leds[i], 1);
			}
		}
		printk("\n========================================\n");
		printk("Measurement Cycle %d\n", measurement_cycle++);
		printk("========================================\n");
		printk("LEDs on\n");
		
		/* Wake up AD5940 if it was sleeping */
		uint32_t wakeup_result = AD5940_WakeUp(10);
		if (wakeup_result != 0) {
			printk("AD5940 wake-up failed or wasn't needed: %d\n", wakeup_result);
		}
		
		/* Verify chip ID */
		uint32_t chip_id = AD5940_ReadReg(REG_AFECON_CHIPID);
		printk("Reading AD5940 Chip ID: 0x%08X", chip_id);
		if ((chip_id & 0xFFFF) == 0x5502) {
			printk(" - Valid!\n");
		} else {
			printk(" - WARNING: Expected 0x5502\n");
		}
		ble_service_send_chip_data(chip_id);
		
		/* Perform potentiostat measurements */
		printk("\n=== Potentiostat Measurements ===\n");
		
		/* Single measurement at 0V */
		ret = potentiostat_measure_single(0, &single_result);
		if (ret == 0) {
			printk("✓ Single measurement successful\n");
			/* Send measurement data via BLE */
			uint8_t data[12];
			uint32_t current_bits;
			memcpy(&current_bits, &single_result.current_ua, sizeof(float));
			data[0] = (single_result.timestamp_ms >> 24) & 0xFF;
			data[1] = (single_result.timestamp_ms >> 16) & 0xFF;
			data[2] = (single_result.timestamp_ms >> 8) & 0xFF;
			data[3] = single_result.timestamp_ms & 0xFF;
			data[4] = (current_bits >> 24) & 0xFF;
			data[5] = (current_bits >> 16) & 0xFF;
			data[6] = (current_bits >> 8) & 0xFF;
			data[7] = current_bits & 0xFF;
			data[8] = (single_result.adc_code >> 24) & 0xFF;
			data[9] = (single_result.adc_code >> 16) & 0xFF;
			data[10] = (single_result.adc_code >> 8) & 0xFF;
			data[11] = single_result.adc_code & 0xFF;
			ble_service_send_data(data, 12);
		}
		
		k_msleep(500);
		
		/* Continuous measurements at +200mV */
		ret = potentiostat_measure_continuous(200, 5, 200, continuous_results);
		if (ret > 0) {
			printk("✓ Continuous measurements: %d samples\n", ret);
			/* Calculate and print statistics */
			float sum = 0, min_current = continuous_results[0].current_ua;
			float max_current = continuous_results[0].current_ua;
			for (i = 0; i < ret; i++) {
				sum += continuous_results[i].current_ua;
				if (continuous_results[i].current_ua < min_current) {
					min_current = continuous_results[i].current_ua;
				}
				if (continuous_results[i].current_ua > max_current) {
					max_current = continuous_results[i].current_ua;
				}
			}
			float avg_current = sum / ret;
			printk("\nStatistics:\n");
			printk("  Average: %.3f µA\n", avg_current);
			printk("  Min: %.3f µA\n", min_current);
			printk("  Max: %.3f µA\n", max_current);
			printk("  Range: %.3f µA\n", max_current - min_current);
		}
		
		k_msleep(500);

		/* Turn off all LEDs */
		for (i = 0; i < 3; i++) {
			if (led_ok[i]) {
				gpio_pin_set_dt(&leds[i], 0);
			}
		}
		printk("\nLEDs off - waiting 5 seconds...\n");
		k_msleep(5000);
	}

	return 0;
}
