#ifndef BLE_SERVICE_H
#define BLE_SERVICE_H

#include <zephyr/types.h>

/**
 * @brief Initialize BLE service with test characteristic
 * 
 * @return 0 on success, negative error code otherwise
 */
int ble_service_init(void);

/**
 * @brief Update the test characteristic with new random data
 * 
 * @return 0 on success, negative error code otherwise
 */
int ble_service_update_test_data(void);

/**
 * @brief Send AD5940 chip data over BLE
 * 
 * @param chip_id The chip ID value read from AD5940
 * @return 0 on success, negative error code otherwise
 */
int ble_service_send_chip_data(uint32_t chip_id);

#endif /* BLE_SERVICE_H */
