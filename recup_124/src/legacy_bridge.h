#ifndef LEGACY_BRIDGE_H
#define LEGACY_BRIDGE_H

// Мостовые функции для интеграции с legacy кодом

void bridge_updateHumidityCalculations();
void bridge_updateAirflow();
void bridge_sendMQTTData();
void bridge_reconnectMQTT();

#endif // LEGACY_BRIDGE_H