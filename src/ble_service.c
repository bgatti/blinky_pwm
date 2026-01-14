#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/random/random.h>
#include <zephyr/logging/log.h>

#include "ble_service.h"

LOG_MODULE_REGISTER(ble_service, LOG_LEVEL_DBG);

/* Custom Service UUID: 12345678-1234-5678-1234-56789abcdef0 */
#define BT_UUID_CUSTOM_SERVICE_VAL \
	BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef0)

/* Test Characteristic UUID: 12345678-1234-5678-1234-56789abcdef1 */
#define BT_UUID_TEST_CHAR_VAL \
	BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef1)

#define BT_UUID_CUSTOM_SERVICE BT_UUID_DECLARE_128(BT_UUID_CUSTOM_SERVICE_VAL)
#define BT_UUID_TEST_CHAR      BT_UUID_DECLARE_128(BT_UUID_TEST_CHAR_VAL)

/* Test data structure */
static uint8_t test_data[4] = {0x00, 0x00, 0x00, 0x00};
static bool notify_enabled = false;

/* Read callback for test characteristic */
static ssize_t read_test_char(struct bt_conn *conn,
			      const struct bt_gatt_attr *attr,
			      void *buf, uint16_t len, uint16_t offset)
{
	const uint8_t *value = attr->user_data;

	LOG_INF("Test characteristic read: %02x %02x %02x %02x",
		value[0], value[1], value[2], value[3]);

	return bt_gatt_attr_read(conn, attr, buf, len, offset, value,
				 sizeof(test_data));
}

/* CCC (Client Characteristic Configuration) changed callback */
static void test_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	notify_enabled = (value == BT_GATT_CCC_NOTIFY);
	LOG_INF("Notifications %s", notify_enabled ? "enabled" : "disabled");
}

/* GATT Service Definition */
BT_GATT_SERVICE_DEFINE(test_svc,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_CUSTOM_SERVICE),
	BT_GATT_CHARACTERISTIC(BT_UUID_TEST_CHAR,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_READ,
			       read_test_char, NULL, test_data),
	BT_GATT_CCC(test_ccc_cfg_changed,
		    BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

/* BLE Advertisement data */
static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_CUSTOM_SERVICE_VAL),
};

/* BLE Scan response data */
static const struct bt_data sd[] = {
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, 
		sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

/* Connection callbacks */
static void connected(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		LOG_ERR("Connection failed (err %u)", err);
		return;
	}

	LOG_INF("Connected");
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	LOG_INF("Disconnected (reason %u)", reason);
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
};

/* Advertising parameters */
static struct bt_le_adv_param adv_param = {
	.id = BT_ID_DEFAULT,
	.sid = 0,
	.secondary_max_skip = 0,
	.options = BT_LE_ADV_OPT_CONN,
	.interval_min = BT_GAP_ADV_FAST_INT_MIN_2,
	.interval_max = BT_GAP_ADV_FAST_INT_MAX_2,
	.peer = NULL,
};

int ble_service_update_test_data(void)
{
	/* Generate mock random data */
	uint32_t random_value = sys_rand32_get();
	
	test_data[0] = (random_value >> 24) & 0xFF;
	test_data[1] = (random_value >> 16) & 0xFF;
	test_data[2] = (random_value >> 8) & 0xFF;
	test_data[3] = random_value & 0xFF;

	LOG_INF("Updated test data: %02x %02x %02x %02x",
		test_data[0], test_data[1], test_data[2], test_data[3]);

	/* Send notification if enabled */
	if (notify_enabled) {
		int err = bt_gatt_notify(NULL, &test_svc.attrs[1], 
					 test_data, sizeof(test_data));
		if (err) {
			LOG_ERR("Notification failed (err %d)", err);
			return err;
		}
		LOG_INF("Notification sent");
	}

	return 0;
}

int ble_service_send_chip_data(uint32_t chip_id)
{
	/* Pack chip ID into test_data array (big-endian format) */
	test_data[0] = (chip_id >> 24) & 0xFF;
	test_data[1] = (chip_id >> 16) & 0xFF;
	test_data[2] = (chip_id >> 8) & 0xFF;
	test_data[3] = chip_id & 0xFF;

	LOG_INF("AD5940 Chip ID: 0x%08X", chip_id);
	LOG_INF("Sending as BLE data: %02x %02x %02x %02x",
		test_data[0], test_data[1], test_data[2], test_data[3]);

	/* Send notification if enabled */
	if (notify_enabled) {
		int err = bt_gatt_notify(NULL, &test_svc.attrs[1], 
					 test_data, sizeof(test_data));
		if (err) {
			LOG_ERR("Notification failed (err %d)", err);
			return err;
		}
		LOG_INF("AD5940 chip data notification sent");
	} else {
		LOG_INF("Notifications not enabled, data ready for read");
	}

	return 0;
}

int ble_service_init(void)
{
	int err;

	LOG_INF("Initializing BLE service");

	/* Initialize random data */
	ble_service_update_test_data();

	/* Enable Bluetooth */
	err = bt_enable(NULL);
	if (err) {
		LOG_ERR("Bluetooth init failed (err %d)", err);
		return err;
	}

	LOG_INF("Bluetooth initialized");

	/* Start advertising */
	err = bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
	if (err) {
		LOG_ERR("Advertising failed to start (err %d)", err);
		return err;
	}

	LOG_INF("BLE advertising started");

	return 0;
}
