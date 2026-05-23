// OTA: HTTP (HA / LAN) → SD /update.bin → Update API → reboot
#include "ha_config.h"
#include <HTTPClient.h>
#include <Update.h>
#include <WiFi.h>

extern String version;

static const size_t OTA_FIRMWARE_MIN_BYTES = 1500000;
static int otaLastProgressPct = -1;

void publishOtaState(const char* state) {
  if (!mqttClient.connected()) return;
  String base = String(mqttConfig.base_topic);
  mqttClient.publish((base + "system/ota_state").c_str(), state, true);
}

void publishOtaProgress(int percent) {
  if (!mqttClient.connected()) return;
  percent = constrain(percent, 0, 100);
  if (percent == otaLastProgressPct) return;
  otaLastProgressPct = percent;
  String base = String(mqttConfig.base_topic);
  mqttClient.publish((base + "system/ota_progress").c_str(), String(percent).c_str());
}

void publishOtaError(const char* msg) {
  if (!mqttClient.connected()) return;
  String base = String(mqttConfig.base_topic);
  mqttClient.publish((base + "system/ota_error").c_str(), msg, true);
}

void publishFirmwareVersion() {
  if (!mqttClient.connected()) return;
  String base = String(mqttConfig.base_topic);
  mqttClient.publish((base + "firmware/version").c_str(), version.c_str());
}

bool canStartOta(String& reason) {
  if (!mqttConfig.ota_enabled) {
    reason = "ota_disabled";
    return false;
  }
  if (WiFi.status() != WL_CONNECTED) {
    reason = "no_wifi";
    return false;
  }
  if (SET_ON != 0) {
    reason = "set_on_active";
    return false;
  }
  if (currentHz1 > 0) {
    reason = "compressor_running";
    return false;
  }
  if (Flag_OttaikaON) {
    reason = "defrost_active";
    return false;
  }
  if (!SD.exists("/")) {
    reason = "sd_not_ready";
    return false;
  }
  reason = "";
  return true;
}

static bool isValidOtaUrl(const char* url) {
  if (url == nullptr || url[0] == '\0') return false;
  String u(url);
  if (!u.startsWith("http://") && !u.startsWith("https://")) return false;
  if (u.length() > 120) return false;
  return true;
}

void progressCallBack(size_t currSize, size_t totalSize) {
  Serial.printf("OTA flash %u / %u\n", (unsigned)currSize, (unsigned)totalSize);
  if (totalSize > 0) {
    int pct = (int)((currSize * 100) / totalSize);
    publishOtaProgress(50 + pct / 2);
  }
}

static bool OTAFromSD() {
  File firmware = SD.open("/update.bin");
  if (!firmware) {
    publishOtaState("error");
    publishOtaError("firmware_file_missing");
    return false;
  }

  size_t fwSize = firmware.size();
  Serial.printf("OTA flash size=%u\n", (unsigned)fwSize);

  Update.onProgress(progressCallBack);
  if (!Update.begin(fwSize, U_FLASH)) {
    Serial.printf("Update.begin failed: %u\n", Update.getError());
    firmware.close();
    publishOtaState("error");
    publishOtaError("update_begin_failed");
    return false;
  }

  size_t written = Update.writeStream(firmware);
  firmware.close();

  if (written != fwSize) {
    Serial.printf("writeStream %u != %u\n", (unsigned)written, (unsigned)fwSize);
    Update.abort();
    publishOtaState("error");
    publishOtaError("write_incomplete");
    return false;
  }

  if (!Update.end(true)) {
    Serial.printf("Update.end failed: %u\n", Update.getError());
    publishOtaState("error");
    publishOtaError("update_end_failed");
    return false;
  }

  deleteFile(SD, "/update.bin");
  publishOtaProgress(100);
  publishOtaState("rebooting");
  Serial.println(F("OTA OK, restarting"));
  delay(500);
  ESP.restart();
  return true;
}

bool UpdateSoftFromUrl(const char* url) {
  if (!isValidOtaUrl(url)) {
    publishOtaState("error");
    publishOtaError("invalid_url");
    return false;
  }

  otaLastProgressPct = -1;
  publishOtaState("downloading");
  publishOtaProgress(0);
  Serial.print(F("OTA download: "));
  Serial.println(url);

  deleteFile(SD, "/update.bin");
  File file = SD.open("/update.bin", FILE_WRITE);
  if (!file) {
    publishOtaState("error");
    publishOtaError("sd_open_write_failed");
    return false;
  }

  HTTPClient http;
  http.setTimeout(120000);
  if (!http.begin(url)) {
    file.close();
    publishOtaState("error");
    publishOtaError("http_begin_failed");
    return false;
  }

  int httpCode = http.GET();
  int expectedLen = http.getSize();

  if (httpCode != HTTP_CODE_OK) {
    Serial.printf("OTA HTTP %d %s\n", httpCode, http.errorToString(httpCode).c_str());
    file.close();
    deleteFile(SD, "/update.bin");
    http.end();
    publishOtaState("error");
    publishOtaError("http_get_failed");
    return false;
  }

  int total = 0;
  uint8_t buff[128] = {0};
  WiFiClient* stream = http.getStreamPtr();
  int contentLen = expectedLen;

  while (http.connected() && (contentLen > 0 || contentLen == -1)) {
    size_t avail = stream->available();
    if (avail) {
      int c = stream->readBytes(buff, avail > sizeof(buff) ? sizeof(buff) : avail);
      file.write(buff, c);
      total += c;
      if (contentLen > 0) {
        contentLen -= c;
        if (expectedLen > 0) {
          int pct = (int)((total * 50L) / expectedLen);
          publishOtaProgress(pct);
        }
      }
    }
    delay(1);
  }

  file.close();
  http.end();

  Serial.printf("OTA downloaded %d bytes (expected %d)\n", total, expectedLen);

  if (total < (int)OTA_FIRMWARE_MIN_BYTES) {
    deleteFile(SD, "/update.bin");
    publishOtaState("error");
    publishOtaError("file_too_small");
    return false;
  }
  if (expectedLen > 0 && total != expectedLen) {
    deleteFile(SD, "/update.bin");
    publishOtaState("error");
    publishOtaError("size_mismatch");
    return false;
  }

  publishOtaProgress(50);
  publishOtaState("flashing");
  return OTAFromSD();
}

void handleFirmwareUpdateCommand(const String& message) {
  String reason;
  if (!canStartOta(reason)) {
    publishOtaState("rejected");
    publishOtaError(reason.c_str());
    Serial.print(F("OTA rejected: "));
    Serial.println(reason);
    return;
  }

  String cmd = message;
  cmd.trim();
  String url;

  if (cmd.startsWith("http://") || cmd.startsWith("https://")) {
    url = cmd;
  } else if (cmd == "START" || cmd.length() == 0) {
    if (mqttConfig.ota_url[0] == '\0') {
      publishOtaState("error");
      publishOtaError("ota_url_empty");
      return;
    }
    url = String(mqttConfig.ota_url);
  } else {
    publishOtaState("error");
    publishOtaError("bad_command");
    return;
  }

  UpdateSoftFromUrl(url.c_str());
}
