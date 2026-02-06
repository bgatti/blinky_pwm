/**
 * @file potentiostat.h
 * @brief AD5940 Potentiostat measurement functions
 */

#ifndef POTENTIOSTAT_H
#define POTENTIOSTAT_H

#include <stdint.h>
#include "ad5940.h"

/**
 * @brief Measurement results structure
 */
typedef struct {
    float voltage_v;        /* Applied voltage in volts */
    float current_ua;       /* Measured current in microamps */
    uint32_t timestamp_ms;  /* Timestamp in milliseconds */
    uint32_t adc_code;      /* Raw ADC code */
} MeasurementResult_Type;

/**
 * @brief Initialize the potentiostat for measurements
 * @return 0 on success, negative on error
 */
int potentiostat_init(void);

/**
 * @brief Perform a single chronoamperometry measurement
 * 
 * This applies a DC voltage and measures the resulting current.
 * 
 * @param voltage_mv Applied voltage in millivolts (e.g., 200 for 0.2V)
 * @param result Pointer to store measurement result
 * @return 0 on success, negative on error
 */
int potentiostat_measure_single(int16_t voltage_mv, MeasurementResult_Type *result);

/**
 * @brief Perform continuous amperometric measurements
 * 
 * @param voltage_mv Applied voltage in millivolts
 * @param num_samples Number of samples to collect
 * @param interval_ms Interval between samples in milliseconds
 * @param results Array to store results (must be pre-allocated)
 * @return Number of samples collected, negative on error
 */
int potentiostat_measure_continuous(int16_t voltage_mv, 
                                   uint32_t num_samples,
                                   uint32_t interval_ms,
                                   MeasurementResult_Type *results);

/**
 * @brief Power down the potentiostat
 */
void potentiostat_shutdown(void);

#endif /* POTENTIOSTAT_H */
