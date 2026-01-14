/**
 * @file spi_scope_test.h
 * @brief Continuous SPI test for oscilloscope observation
 */

#ifndef SPI_SCOPE_TEST_H
#define SPI_SCOPE_TEST_H

/**
 * @brief Run continuous alternating Mode 0/3 test
 */
void spi_scope_continuous_test(void);

/**
 * @brief Run single slow transaction repeatedly
 */
void spi_scope_single_slow(void);

#endif /* SPI_SCOPE_TEST_H */
