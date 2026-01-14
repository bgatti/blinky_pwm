/**
 * @file spi_scope_test.c
 * @brief Continuous SPI test for oscilloscope observation
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include "ad5940.h"
#include "ad5940_platform.h"

extern struct spi_config spi_cfg;
extern const struct device *spi_dev;

/**
 * @brief Continuous alternating test between Mode 0 and Mode 3
 * This cycles slowly so you can observe on oscilloscope
 * 
 * CRITICAL: AD5940 protocol requires:
 * 1. Transaction 1: [0x20] [AddrHi] [AddrLo] with CS toggle
 * 2. Transaction 2: [0x6D] [Dummy=0x00] [Data bytes...] with CS toggle
 */
void spi_scope_continuous_test(void)
{
    int cycle = 0;
    
    printk("\n");
    printk("╔════════════════════════════════════════════════════════╗\n");
    printk("║    SLOW SPI TEST - AD5940 Protocol at 400kHz         ║\n");
    printk("╚════════════════════════════════════════════════════════╝\n\n");
    
    printk("Initialize platform first...\n");
    if (AD5940_PlatformInit() != 0) {
        printk("Platform init failed!\n");
        return;
    }
    
    /* SLOW DOWN TO 400kHz */
    printk("\n*** Setting SPI to 400kHz (very slow for scope) ***\n");
    spi_cfg.frequency = 400000;
    
    printk("\nAD5940 SPI Protocol:\n");
    printk("  Step 1: CS LOW, send [0x20 0x04 0x04], CS HIGH\n");
    printk("           (SETADDR command, address 0x0404 = CHIPID)\n");
    printk("  Step 2: CS LOW, send [0x6D 0x00], read 2 bytes, CS HIGH\n");
    printk("           (READREG command, dummy byte, then data)\n");
    printk("  Expected: 0x5502 or 0x5501\n\n");
    
    printk("Starting continuous test:\n");
    printk("  Even cycles: SPI Mode 3 (CPOL=1 CPHA=1) - AD5940 spec\n");
    printk("  Odd cycles:  SPI Mode 0 (CPOL=0 CPHA=0) - Test alternate\n");
    printk("  PROBE NOW: SCK=P0.16, MOSI=P0.14, MISO=P0.15, CS=P0.18\n");
    printk("  400kHz = 2.5us per bit, easy to see on scope\n\n");
    
    k_msleep(3000); /* Give time to attach probes */
    
    while (1) {
        bool use_mode3 = (cycle % 2 == 0);
        uint8_t tx_setaddr[3] = {0x20, 0x04, 0x04}; /* SETADDR for chip ID */
        uint8_t rx_setaddr[3] = {0};
        uint8_t tx_readreg[3] = {0x6D, 0x00, 0x00}; /* READREG + dummy + data */
        uint8_t rx_readreg[3] = {0};
        
        /* Reconfigure SPI mode */
        if (use_mode3) {
            spi_cfg.operation = SPI_WORD_SET(8) | SPI_TRANSFER_MSB | 
                               SPI_MODE_CPOL | SPI_MODE_CPHA; /* Mode 3 */
            printk("\n[Cycle %d] === MODE 3 (CPOL=1 CPHA=1) @ 400kHz ===\n", cycle);
        } else {
            spi_cfg.operation = SPI_WORD_SET(8) | SPI_TRANSFER_MSB; /* Mode 0 */
            printk("\n[Cycle %d] === MODE 0 (CPOL=0 CPHA=0) @ 400kHz ===\n", cycle);
        }
        
        /* Run 5 read attempts for this mode */
        for (int i = 0; i < 5; i++) {
            /* === TRANSACTION 1: SETADDR === */
            AD5940_CsClr();
            k_usleep(100); /* Long CS setup for scope visibility */
            AD5940_ReadWriteNBytes(tx_setaddr, rx_setaddr, 3);
            k_usleep(100); /* Long CS hold */
            AD5940_CsSet();
            k_usleep(200); /* Inter-transaction gap */
            
            /* === TRANSACTION 2: READREG === */
            AD5940_CsClr();
            k_usleep(100);
            AD5940_ReadWriteNBytes(tx_readreg, rx_readreg, 3);
            k_usleep(100);
            AD5940_CsSet();
            
            /* Decode chip ID from rx_readreg[1] and rx_readreg[2] */
            uint16_t chip_id = (rx_readreg[1] << 8) | rx_readreg[2];
            
            printk("  [%d] SETADDR RX: %02X %02X %02X | READREG RX: %02X %02X %02X -> ChipID=0x%04X",
                   i, rx_setaddr[0], rx_setaddr[1], rx_setaddr[2],
                   rx_readreg[0], rx_readreg[1], rx_readreg[2], chip_id);
            
            if (chip_id == 0x5502 || chip_id == 0x5501) {
                printk(" *** VALID! ***\n");
            } else if (chip_id == 0x0101) {
                printk(" (still getting 0x01)\n");
            } else if (chip_id == 0x0000) {
                printk(" (no response)\n");
            } else {
                printk(" (unexpected)\n");
            }
            
            k_msleep(500); /* Very slow - 2 seconds per transaction */
        }
        
        printk("Mode cycle complete. Pausing 2 seconds...\n");
        k_msleep(2000);
        cycle++;
    }
}

/**
 * @brief Single slow transaction for detailed scope capture
 */
void spi_scope_single_slow(void)
{
    uint8_t tx[3] = {0x20, 0x04, 0x04};
    uint8_t rx[3] = {0};
    
    printk("\n");
    printk("╔════════════════════════════════════════════════════════╗\n");
    printk("║        SINGLE SLOW TRANSACTION - Scope Capture        ║\n");
    printk("╚════════════════════════════════════════════════════════╝\n\n");
    
    printk("Initialize platform...\n");
    if (AD5940_PlatformInit() != 0) {
        printk("Platform init failed!\n");
        return;
    }
    
    printk("\nAttach oscilloscope probes:\n");
    printk("  SCK  = P0.16\n");
    printk("  MOSI = P0.14\n");
    printk("  MISO = P0.15\n");
    printk("  CS   = P0.18\n\n");
    
    printk("Starting in 5 seconds...\n");
    k_msleep(5000);
    
    while (1) {
        printk("\n>>> TRANSACTION STARTING <<<\n");
        printk("TX: %02X %02X %02X\n", tx[0], tx[1], tx[2]);
        
        k_msleep(500); /* Long pre-delay */
        
        AD5940_CsClr();
        k_msleep(100); /* CS setup time - visible on scope */
        
        AD5940_ReadWriteNBytes(tx, rx, 3);
        
        k_msleep(100); /* CS hold time */
        AD5940_CsSet();
        
        printk("RX: %02X %02X %02X\n", rx[0], rx[1], rx[2]);
        printk(">>> TRANSACTION COMPLETE <<<\n");
        
        k_msleep(2000); /* Long pause between transactions */
    }
}
