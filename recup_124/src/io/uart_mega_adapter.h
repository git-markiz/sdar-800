#ifndef UART_MEGA_ADAPTER_H
#define UART_MEGA_ADAPTER_H

#include <Arduino.h>
#include <GParser.h>
#include "external_command.h"
#include "io_feature_flags.h"

// UART packet types from MEGA
enum class UartPacketType {
  TEMP_DATA,        // TempData;st0;st1;st2;...;st11
  ANALOG_DATA,      // AnalogData;AI1;AI2;AI3;AI4;mega_start;heap
  DIGITAL_DATA,     // DigitalData;dig10;dig11;dig12;dig13;dig9;dig14
  COMPRESSORS_DATA, // CompressorsData;currentHz1;currentHz2;cdrT;cdrI;cdrTm;setHz
  UNKNOWN
};

// Parsed UART data structures
struct TempDataPacket {
  float temperatures[12]; // st0 to st11
  bool valid;
  
  TempDataPacket() : valid(false) {
    for (int i = 0; i < 12; i++) {
      temperatures[i] = 0.0;
    }
  }
};

struct AnalogDataPacket {
  int analog_inputs[4]; // AI1 to AI4
  bool mega_start;      // Mega restart flag
  int mega_heap;        // Free heap on MEGA
  bool valid;
  
  AnalogDataPacket() : mega_start(false), mega_heap(0), valid(false) {
    for (int i = 0; i < 4; i++) {
      analog_inputs[i] = 0;
    }
  }
};

struct DigitalDataPacket {
  int digital_inputs[6]; // dig10, dig11, dig12, dig13, dig9, dig14
  bool valid;
  
  DigitalDataPacket() : valid(false) {
    for (int i = 0; i < 6; i++) {
      digital_inputs[i] = 0;
    }
  }
};

struct CompressorsDataPacket {
  int current_hz1;      // Current compressor 1 frequency
  int current_hz2;      // Current compressor 2 frequency (unused)
  int cdr_temp;         // Compressor driver temperature
  float cdr_current;    // Compressor driver current
  int cdr_temp_module;  // Driver module temperature
  int set_hz;           // Set frequency
  bool valid;
  
  CompressorsDataPacket() : current_hz1(0), current_hz2(0), cdr_temp(0), 
                           cdr_current(0.0), cdr_temp_module(0), set_hz(0), valid(false) {}
};

// UART Mega Adapter class
class UartMegaAdapter {
public:
  UartMegaAdapter();
  
  // Initialize adapter
  void init();
  
  // Process incoming UART data
  void processIncoming();
  
  // Parse received line
  bool parseLine(const String& line);
  
  // Send commands to MEGA
  bool sendRelaySet(const bool relays[14]);
  bool sendDigitalOut(int dig6, int dig7, int dig8);
  bool sendERV(int step);
  bool sendAnalogOut(uint8_t ao1, uint8_t ao2, uint8_t ao3, uint8_t ao4);
  bool sendCompressorSpeed(int hz);
  
  // Get parsed data
  const TempDataPacket& getTempData() const { return temp_data_; }
  const AnalogDataPacket& getAnalogData() const { return analog_data_; }
  const DigitalDataPacket& getDigitalData() const { return digital_data_; }
  const CompressorsDataPacket& getCompressorsData() const { return compressors_data_; }
  
  // Check if all data packets received (for synchronization)
  bool isDataComplete() const;
  
  // Reset data complete flag
  void resetDataComplete();
  
  // Statistics
  uint32_t getPacketsReceived() const { return packets_received_; }
  uint32_t getParseErrors() const { return parse_errors_; }
  uint32_t getPacketsSent() const { return packets_sent_; }
  
  // Error handling
  const String& getLastError() const { return last_error_; }

  // ---------------------------------------------------------------------------
  // Wave 2 Phase C — legacy Mega transport (byte parity with former var.ino)
  // All framing goes through here; domain code calls var.ino wrappers only.
  // ---------------------------------------------------------------------------
  void sendRelaySetLegacy();
  void sendDigitalOutLegacy();
  void sendERVLegacy(int step);
  void sendAnalogOUTLegacy();
  void sendComp1Legacy(int hz);
  void sendComp2Legacy(int hz);
  void processIncomingMegaLegacy();

private:
  // Parse specific packet types
  bool parseTempData(GParser& parser);
  bool parseAnalogData(GParser& parser);
  bool parseDigitalData(GParser& parser);
  bool parseCompressorsData(GParser& parser);
  
  // Convert parsed data to external commands
  ExternalCommand createTempDataCommand(const TempDataPacket& data);
  ExternalCommand createAnalogDataCommand(const AnalogDataPacket& data);
  ExternalCommand createDigitalDataCommand(const DigitalDataPacket& data);
  ExternalCommand createCompressorsDataCommand(const CompressorsDataPacket& data);
  
  // Legacy bridge functions - update global variables
  void bridgeToLegacyTempData(const TempDataPacket& data);
  void bridgeToLegacyAnalogData(const AnalogDataPacket& data);
  void bridgeToLegacyDigitalData(const DigitalDataPacket& data);
  void bridgeToLegacyCompressorsData(const CompressorsDataPacket& data);
  
  // Validation
  bool validateTempData(const TempDataPacket& data);
  bool validateAnalogData(const AnalogDataPacket& data);
  
  // Send helper
  bool sendUartCommand(const String& command);
  
  // Input buffer management
  String input_buffer_;
  bool string_complete_;
  
  // Parsed data storage
  TempDataPacket temp_data_;
  AnalogDataPacket analog_data_;
  DigitalDataPacket digital_data_;
  CompressorsDataPacket compressors_data_;
  
  // Data synchronization flags
  bool temp_data_received_;
  bool analog_data_received_;
  bool digital_data_received_;
  bool compressors_data_received_;
  
  // Statistics
  uint32_t packets_received_;
  uint32_t parse_errors_;
  uint32_t packets_sent_;
  
  // Error tracking
  String last_error_;
  
  // Buffer overflow protection
  static const size_t MAX_BUFFER_SIZE = 500;
};

// Global adapter instance
extern UartMegaAdapter g_uart_adapter;

#endif // UART_MEGA_ADAPTER_H