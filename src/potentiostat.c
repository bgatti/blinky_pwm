/**
 * @file potentiostat.c
 * @brief AD5940 Potentiostat measurement implementation
 * 
 * This provides basic chronoamperometry (constant voltage) measurements
 * using the AD5940's Low Power (LP) loop for electrochemical sensing.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include "potentiostat.h"
#include "ad5940.h"

/* Reference voltage for calculations */
#define VREF_1P82V      1.82f
#define ADC_RESOLUTION  (1 << 16)  /* 16-bit ADC */

/* LPTIA gain resistor values (ohms) */
#define LPTIA_RTIA_200R     200.0f
#define LPTIA_RTIA_1K       1000.0f
#define LPTIA_RTIA_5K       5000.0f
#define LPTIA_RTIA_10K      10000.0f
#define LPTIA_RTIA_20K      20000.0f
#define LPTIA_RTIA_40K      40000.0f
#define LPTIA_RTIA_80K      80000.0f
#define LPTIA_RTIA_160K     160000.0f

/* Selected RTIA for measurements (can be changed) */
static float current_rtia = LPTIA_RTIA_10K;

/**
 * @brief Initialize the potentiostat for measurements
 */
int potentiostat_init(void)
{
    printk("\n=== Potentiostat Initialization ===\n");
    
    /* Make sure AD5940 is awake */
    AD5940_WakeUp(10);
    
    /* Configure AFE for LP mode measurements */
    AFERefCfg_Type ref_cfg;
    LPLoopCfg_Type lp_loop_cfg;
    DSPCfg_Type dsp_cfg;
    
    /* Initialize structures */
    AD5940_StructInit(&ref_cfg, sizeof(ref_cfg));
    AD5940_StructInit(&lp_loop_cfg, sizeof(lp_loop_cfg));
    AD5940_StructInit(&dsp_cfg, sizeof(dsp_cfg));
    
    /* Configure reference buffers */
    ref_cfg.HpBandgapEn = bTRUE;
    ref_cfg.Hp1V1BuffEn = bTRUE;
    ref_cfg.Hp1V8BuffEn = bTRUE;
    ref_cfg.Disc1V1Cap = bFALSE;
    ref_cfg.Disc1V8Cap = bFALSE;
    ref_cfg.Hp1V8ThemBuff = bFALSE;
    ref_cfg.Hp1V8Ilimit = bFALSE;
    ref_cfg.Lp1V1BuffEn = bTRUE;
    ref_cfg.Lp1V8BuffEn = bTRUE;
    ref_cfg.LpBandgapEn = bTRUE;
    ref_cfg.LpRefBufEn = bTRUE;
    ref_cfg.LpRefBoostEn = bFALSE;
    AD5940_REFCfgS(&ref_cfg);
    
    /* Configure LP Loop for amperometry */
    lp_loop_cfg.LpDacCfg.LpdacSel = LPDAC0;
    lp_loop_cfg.LpDacCfg.DacData12Bit = 0x800;  /* Mid-scale (0V vs VZERO) */
    lp_loop_cfg.LpDacCfg.DacData6Bit = 0x20;    /* VZERO at mid-scale */
    lp_loop_cfg.LpDacCfg.DataRst = bFALSE;
    lp_loop_cfg.LpDacCfg.LpDacSW = LPDACSW_VBIAS2LPPA | LPDACSW_VBIAS2PIN | LPDACSW_VZERO2LPTIA | LPDACSW_VZERO2PIN;
    lp_loop_cfg.LpDacCfg.LpDacRef = LPDACREF_2P5;
    lp_loop_cfg.LpDacCfg.LpDacSrc = LPDACSRC_MMR;
    lp_loop_cfg.LpDacCfg.LpDacVbiasMux = LPDACVBIAS_12BIT;
    lp_loop_cfg.LpDacCfg.LpDacVzeroMux = LPDACVZERO_6BIT;
    lp_loop_cfg.LpDacCfg.PowerEn = bTRUE;
    
    /* Configure LPTIA (transimpedance amplifier) */
    lp_loop_cfg.LpAmpCfg.LpAmpPwrMod = LPAMPPWR_NORM;
    lp_loop_cfg.LpAmpCfg.LpPaPwrEn = bTRUE;
    lp_loop_cfg.LpAmpCfg.LpTiaPwrEn = bTRUE;
    lp_loop_cfg.LpAmpCfg.LpTiaRf = LPTIARF_1M;      /* 1M feedback resistor */
    lp_loop_cfg.LpAmpCfg.LpTiaRload = LPTIARLOAD_SHORT;
    lp_loop_cfg.LpAmpCfg.LpTiaRtia = LPTIARTIA_10K;  /* 10k transimpedance */
    lp_loop_cfg.LpAmpCfg.LpTiaSW = LPTIASW(5) | LPTIASW(6) | LPTIASW(7) | LPTIASW(8) | LPTIASW(9);
    
    AD5940_LPLoopCfgS(&lp_loop_cfg);
    
    /* Configure DSP (ADC and filters) */
    dsp_cfg.ADCBaseCfg.ADCMuxN = ADCMUXN_LPTIA0_N;
    dsp_cfg.ADCBaseCfg.ADCMuxP = ADCMUXP_LPTIA0_P;
    dsp_cfg.ADCBaseCfg.ADCPga = ADCPGA_1P5;  /* 1.5x gain */
    
    dsp_cfg.ADCFilterCfg.ADCAvgNum = ADCAVGNUM_16;  /* Average 16 samples */
    dsp_cfg.ADCFilterCfg.ADCRate = ADCRATE_800KHZ;  /* 800kHz ADC rate */
    dsp_cfg.ADCFilterCfg.ADCSinc2Osr = ADCSINC2OSR_1333;
    dsp_cfg.ADCFilterCfg.ADCSinc3Osr = ADCSINC3OSR_4;
    dsp_cfg.ADCFilterCfg.BpNotch = bTRUE;
    dsp_cfg.ADCFilterCfg.BpSinc3 = bFALSE;
    dsp_cfg.ADCFilterCfg.Sinc2NotchEnable = bTRUE;
    dsp_cfg.ADCFilterCfg.Sinc3ClkEnable = bTRUE;
    
    AD5940_DSPCfgS(&dsp_cfg);
    
    /* Enable LP mode */
    AD5940_LPModeEnS(bTRUE);
    
    printk("Potentiostat initialized:\n");
    printk("  RTIA: %.0f ohms\n", current_rtia);
    printk("  ADC PGA: 1.5x\n");
    printk("  Mode: LP Amperometry\n");
    
    return 0;
}

/**
 * @brief Set the LPDAC voltage
 * 
 * @param voltage_mv Voltage in millivolts (-2500 to +2500)
 */
static void set_dac_voltage(int16_t voltage_mv)
{
    /* LPDAC 12-bit code calculation
     * Reference is 2.5V, code 0x800 = 0V (mid-scale)
     * Code range: 0x000 to 0xFFF
     * Voltage = (code - 0x800) * 2500 / 2048 mV
     */
    
    int32_t code = 0x800 + ((int32_t)voltage_mv * 2048) / 2500;
    
    /* Clamp to valid range */
    if (code < 0) code = 0;
    if (code > 0xFFF) code = 0xFFF;
    
    /* Write to LPDAC */
    AD5940_LPDAC0WriteS((uint16_t)code, 0x20);
    
    printk("  Set DAC: %d mV (code 0x%03X)\n", voltage_mv, (unsigned int)code);
}

/**
 * @brief Read ADC and convert to current
 * 
 * @param result Pointer to store measurement result
 * @return 0 on success
 */
static int read_adc_current(MeasurementResult_Type *result)
{
    uint32_t fifo_count;
    uint32_t adc_code;
    
    /* Trigger ADC conversion */
    AD5940_AFECtrlS(AFECTRL_ADCPWR | AFECTRL_ADCCNV, bTRUE);
    
    /* Wait for conversion (typical: 1-10 ms depending on filter) */
    k_msleep(10);
    
    /* Check if data is ready */
    if (AD5940_INTCTestFlag(AFEINTC_0, AFEINTSRC_ADCRDY) == bFALSE) {
        printk("  ADC not ready\n");
        return -1;
    }
    
    /* Clear interrupt flag */
    AD5940_INTCClrFlag(AFEINTSRC_ADCRDY);
    
    /* Read FIFO data */
    fifo_count = AD5940_FIFOGetCnt();
    if (fifo_count == 0) {
        printk("  FIFO empty\n");
        return -1;
    }
    
    /* Read ADC data from FIFO */
    adc_code = AD5940_ReadReg(REG_AFE_SINC3DAT);
    
    /* Store raw ADC code */
    result->adc_code = adc_code;
    
    /* Convert ADC code to voltage
     * ADC is 16-bit, referenced to 1.82V with PGA gain
     * Voltage at ADC = (code - 32768) / 32768 * VREF / PGA_GAIN
     */
    float adc_voltage = ((int32_t)adc_code - 32768) / 32768.0f * VREF_1P82V / 1.5f;
    
    /* Convert voltage to current using Ohm's law
     * Current = Voltage / RTIA
     * Convert to microamps
     */
    result->current_ua = (adc_voltage / current_rtia) * 1000000.0f;
    
    result->timestamp_ms = k_uptime_get_32();
    
    return 0;
}

/**
 * @brief Perform a single chronoamperometry measurement
 */
int potentiostat_measure_single(int16_t voltage_mv, MeasurementResult_Type *result)
{
    int ret;
    
    if (result == NULL) {
        return -1;
    }
    
    printk("\n--- Single Measurement ---\n");
    
    /* Set the voltage */
    set_dac_voltage(voltage_mv);
    result->voltage_v = voltage_mv / 1000.0f;
    
    /* Allow settling time */
    k_msleep(50);
    
    /* Read current */
    ret = read_adc_current(result);
    if (ret == 0) {
        printk("  Voltage: %.3f V\n", result->voltage_v);
        printk("  Current: %.3f µA\n", result->current_ua);
        printk("  ADC Code: 0x%08X\n", result->adc_code);
    }
    
    return ret;
}

/**
 * @brief Perform continuous amperometric measurements
 */
int potentiostat_measure_continuous(int16_t voltage_mv, 
                                   uint32_t num_samples,
                                   uint32_t interval_ms,
                                   MeasurementResult_Type *results)
{
    uint32_t i;
    int ret;
    int success_count = 0;
    
    if (results == NULL) {
        return -1;
    }
    
    printk("\n--- Continuous Measurement ---\n");
    printk("  Voltage: %d mV\n", voltage_mv);
    printk("  Samples: %u\n", num_samples);
    printk("  Interval: %u ms\n", interval_ms);
    
    /* Set the voltage */
    set_dac_voltage(voltage_mv);
    
    /* Allow settling time */
    k_msleep(100);
    
    printk("\nCollecting samples...\n");
    printk("Sample | Time (ms) | Current (µA) | ADC Code\n");
    printk("-------|-----------|--------------|----------\n");
    
    for (i = 0; i < num_samples; i++) {
        results[i].voltage_v = voltage_mv / 1000.0f;
        
        ret = read_adc_current(&results[i]);
        if (ret == 0) {
            printk("%6u | %9u | %12.3f | 0x%08X\n", 
                   i + 1,
                   results[i].timestamp_ms,
                   results[i].current_ua,
                   results[i].adc_code);
            success_count++;
        } else {
            printk("%6u | ERROR\n", i + 1);
        }
        
        /* Wait for next sample */
        if (i < num_samples - 1) {
            k_msleep(interval_ms);
        }
    }
    
    printk("\nCompleted: %d/%u samples\n", success_count, num_samples);
    
    return success_count;
}

/**
 * @brief Power down the potentiostat
 */
void potentiostat_shutdown(void)
{
    printk("\nPotentiostat shutdown\n");
    
    /* Disable LP mode */
    AD5940_LPModeEnS(bFALSE);
    
    /* Turn off DAC */
    AD5940_AFECtrlS(AFECTRL_DACPWR, bFALSE);
    
    /* Turn off ADC */
    AD5940_AFECtrlS(AFECTRL_ADCPWR, bFALSE);
    
    /* Put AD5940 to sleep */
    AD5940_EnterSleepS();
}
