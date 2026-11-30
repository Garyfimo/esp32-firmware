#pragma once
/* Phone provisioning protocol over the BLE config characteristic.
 * Commands (one per write, UTF-8 text):
 *   scan            -> device lists nearby WiFi networks as "ap:<rssi>:<ssid>" notifications
 *   ssid=<name>     remember SSID (RAM only until "connect")
 *   pass=<password> remember password
 *   connect         save + connect using the SSID/password above
 *   gkey=<apikey>   store the Gemini API key
 *   status          device replies "wifi:..." and "key:set|missing"
 *   forget          erase saved WiFi credentials
 *   model=<name>    Gemini model to use first (default tries a few automatically)
 *   avatar=<id>     switch avatar ("chicken" | "monkey" | "bee"); device replies "avatar:<id>"
 *   expr=<name>     show an expression for a few seconds with its sound:
 *                   smile | cry | love | listen | speak | idle (clears it)
 *   love            heart eyes + happy peeps
 *   cluck           avatar talks for a moment
 *   ping            device replies "pong" */
void app_prov_init(void);                 /* call before app_wifi_start() */
void app_prov_on_cmd(const char *cmd);   /* pass to app_ble_start() */
