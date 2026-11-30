#pragma once
/* BLE GATT service (all access requires an encrypted, passkey-authenticated link).
 *   Service  5ea10001-0000-4000-8000-00155d000001
 *   Config   5ea10002-...  write  : text commands (see app_prov.c)
 *   Status   5ea10003-...  read/notify : text lines
 * Pairing: the device shows a 6-digit passkey on its screen; enter it on the phone. */
typedef void (*app_ble_cmd_cb_t)(const char *cmd);
void app_ble_start(app_ble_cmd_cb_t on_cmd);
/* Value returned when the status characteristic is read. */
void app_ble_set_status(const char *status);
/* Sends a text line to the connected, subscribed phone (no-op otherwise). */
void app_ble_notify(const char *msg);
