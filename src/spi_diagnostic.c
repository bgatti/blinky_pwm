/**
 * @file spi_diagnostic.c
 * @brief SPI diagnostic tests for AD5940 troubleshooting
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/gpio.h>
#include "ad5940.h"
#include "ad5940_platform.h"

/* External access to platform config */
extern struct spi_config spi_cfg;
extern const struct device *spi_dev;

/**
 * @brief Test different CS timing to see if AD5940 needs longer setup
 */
static void test_cs_timing_variants(void)
{
    uint8_t tx[3] = {0x20, 0x04, 0x04}; /* SETADDR 0x0404 (chip ID) */
    uint8_t rx[3] = {0};
    
    printk("\n--- Test 1: CS Timing Variants ---\n");
    
    uint32_t delays_us[] = {1, 10, 50, 100, 500, 1000};
    
    for (int i = 0; i < sizeof(delays_us)/sizeof(delays_us[0]); i++) {
        printk("Testing CS delay: %d us\n", delays_us[i]);
        
        AD5940_CsClr();
        k_usleep(delays_us[i]);
        AD5940_ReadWriteNBytes(tx, rx, 3);
        k_usleep(delays_us[i]);
        AD5940_CsSet();
        
        printk("  RX: %02X %02X %02X\n", rx[0], rx[1], rx[2]);
        k_msleep(10);
    }
}

/**
 * @brief Test if AD5940 needs multiple dummy clocks to wake up
 */
static void test_dummy_clock_cycles(void)
{
    printk("\n--- Test 2: Dummy Clock Cycles ---\n");
    printk("Sending dummy bytes with CS high (might wake chip)...\n");
    
    uint8_t dummy[32];
    memset(dummy, 0xFF, sizeof(dummy));
    
    /* CS high, send clocks */
    AD5940_CsSet();
    k_msleep(1);
    AD5940_ReadWriteNBytes(dummy, dummy, 16);
    k_msleep(10);
    
    /* Now try normal command */
    printk("After dummy clocks, trying chip ID read:\n");
    uint32_t id = AD5940_ReadReg(REG_AFECON_CHIPID);
    printk("Chip ID: 0x%08X\n", id);
}

/**
 * @brief Test software reset via register write
 */
static void test_software_reset(void)
{
    printk("\n--- Test 3: Software Reset Sequence ---\n");
    
    /* Try writing to AFE control to reset */
    printk("Attempting software reset via AFECON...\n");
    AD5940_WriteReg(REG_AFE_AFECON, 0);
    k_msleep(100);
    
    printk("After reset, reading chip ID:\n");
    uint32_t id = AD5940_ReadReg(REG_AFECON_CHIPID);
    printk("Chip ID: 0x%08X\n", id);
}

/**
 * @brief Test SPI frequency variants
 */
static void test_frequency_variants(void)
{
    printk("\n--- Test 4: SPI Frequency Variants ---\n");
    
    uint32_t freqs[] = {100000, 500000, 1000000, 2000000, 4000000};
    
    for (int i = 0; i < sizeof(freqs)/sizeof(freqs[0]); i++) {
        spi_cfg.frequency = freqs[i];
        printk("Testing @ %d Hz:\n", freqs[i]);
        
        uint32_t id = AD5940_ReadReg(REG_AFECON_CHIPID);
        printk("  Chip ID: 0x%08X\n", id);
        k_msleep(10);
    }
    
    /* Restore default */
    spi_cfg.frequency = 1000000;
}

/**
 * @brief Test if MISO pin is physically stuck or floating
 */
static void test_miso_electrical(void)
{
    printk("\n--- Test 5: MISO Electrical Test ---\n");
    printk("Reading with different data patterns to check for stuck bits:\n");
    
    uint8_t patterns[] = {0x00, 0x55, 0xAA, 0xFF};
    
    for (int i = 0; i < sizeof(patterns); i++) {
        uint8_t tx[4], rx[4];
        memset(tx, patterns[i], 4);
        memset(rx, 0, 4);
        
        AD5940_ReadWriteNBytes(tx, rx, 4);
        printk("  TX: %02X -> RX: %02X %02X %02X %02X\n", 
               patterns[i], rx[0], rx[1], rx[2], rx[3]);
    }
}

/**
 * @brief Run comprehensive SPI diagnostic tests
 */
void spi_diagnostic_run(void)
{
    int ret;
    
    printk("\n");
    printk("╔════════════════════════════════════════════════════════╗\n");
    printk("║    AD5940 MISO DEBUG - Solution Space Exploration     ║\n");
    printk("╚════════════════════════════════════════════════════════╝\n");
    
    /* CRITICAL: Initialize platform before running tests */
    printk("\nInitializing AD5940 platform (SPI + GPIO)...\n");
    ret = AD5940_PlatformInit();
    if (ret != 0) {
        printk("ERROR: Platform init failed (%d). Cannot run diagnostics.\n", ret);
        return;
    }
    
    printk("\nCONFIRMED WORKING:\n");
    printk("  ✓ SPI Clock (SCK) toggling\n");
    printk("  ✓ MOSI transmitting data\n");
    printk("  ✓ CS assertion/deassertion\n");
    printk("\nPROBLEM:\n");
    printk("  ✗ MISO not responding (reads constant value)\n");
    printk("\nPOSSIBLE CAUSES:\n");
    printk("  1. AD5940 not powered (check VDD = 1.8V or 3.3V)\n");
    printk("  2. AD5940 in sleep/shutdown mode\n");
    printk("  3. MISO pin not connected\n");
    printk("  4. Wrong initialization sequence\n");
    printk("  5. Incorrect SPI timing/mode\n\n");
    
    printk("Starting diagnostic tests...\n");
    k_msleep(1000);
    
    test_miso_electrical();
    test_cs_timing_variants();
    test_dummy_clock_cycles();
    test_frequency_variants();
    test_software_reset();
    
    printk("\n╔════════════════════════════════════════════════════════╗\n");
    printk("║                  DIAGNOSTIC COMPLETE                   ║\n");
    printk("╚════════════════════════════════════════════════════════╝\n\n");
    
    printk("NEXT STEPS:\n");
    printk("1. Check AD5940 power supply voltage with multimeter\n");
    printk("2. Verify MISO has physical connection with continuity test\n");
    printk("3. If still failing, check AD5940 datasheet for power-up sequence\n\n");
}

