#ifndef BLE_PROVISIONING_H
#define BLE_PROVISIONING_H

class BleProvisioning {
public:
  // Starts legacy BLE transport and opens BLE permit.
  static void start();

  // Sends BLE notification payload (legacy tick behavior).
  static void notifyTick();
};

#endif // BLE_PROVISIONING_H

