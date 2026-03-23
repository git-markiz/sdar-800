#include "ble_provisioning.h"

#include <Arduino.h>

// We intentionally keep BLE behavior equivalent to legacy implementations:
//  - start(): StartingBLE(); BLE_permit=1;
//  - notifyTick(): legacy_ble_notify_tick_166ms body
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h>

extern void StartingBLE();

// Legacy globals used by legacy BLE notify tick.
extern bool BLE_permit;
extern String ssid;
extern String password;
extern String BLE_Data;
extern char BleString[60];
extern BLECharacteristic* pTxCharacteristic;

void BleProvisioning::start() {
  StartingBLE();
  BLE_permit = 1;
}

void BleProvisioning::notifyTick() {
  if (BLE_permit) {
    BLE_Data = String(ssid) + " " + String(password);
    BLE_Data.toCharArray(BleString, sizeof(BleString));
    String stringBLE(BleString);
    pTxCharacteristic->setValue(stringBLE);
    pTxCharacteristic->notify();
  }
}

