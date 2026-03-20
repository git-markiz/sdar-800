#include "uart_mega_adapter.h"
#include "command_dispatcher.h"
#include "command_trace.h"

// External references to legacy global variables
extern String inputUART2;
extern bool stringComplete;
extern bool flagArduino1, flagArduino2, flagArduino3, flagArduino4;
extern bool flagArd;
extern int count_Mega;
extern int AI1, AI2, AI3, AI4;
extern int Mega_heap;
extern float st0, st1, st2, st3, st4, st5, st6, st7, st8, st9, st10, st11;
extern int dig10, dig11, dig12, dig13, dig9, dig14;
extern int currentHz1, cdrT, cdrTm, setHz;
extern float cdrI;
extern bool flagBreak, flagBreak_a;
extern String errorCode;
extern bool isT0, isT1, isT2, isT3, isT4, isT5, isT6, isT7, isT8, isT9, isT10, isT11;
extern bool is_PLo;
extern float fPL, OverheatData;

// Legacy functions
extern void RaportFill(String msg);
extern float calcTemp(float pressure);

// Global adapter instance
UartMegaAdapter g_uart_adapter;

UartMegaAdapter::UartMegaAdapter() 
  : string_complete_(false), temp_data_received_(false), analog_data_received_(false),
    digital_data_received_(false), compressors_data_received_(false),
    packets_received_(0), parse_errors_(0), packets_sent_(0) {
}

void UartMegaAdapter::init() {
  input_buffer_.reserve(MAX_BUFFER_SIZE);
  resetDataComplete();
  
  packets_received_ = 0;
  parse_errors_ = 0;
  packets_sent_ = 0;
  last_error_ = "";
  
  Serial.println("UartMegaAdapter initialized");
}

void UartMegaAdapter::processIncoming() {
  // Read incoming data from Serial2
  while (Serial2.available()) {
    char inChar = (char)Serial2.read();
    
    // Buffer overflow protection
    if (input_buffer_.length() < MAX_BUFFER_SIZE) {
      input_buffer_ += inChar;
    } else {
      // Buffer overflow - reset and log error
      input_buffer_ = "";
      last_error_ = "Buffer overflow";
      parse_errors_++;
      Serial.println("UART buffer overflow - resetting");
      continue;
    }
    
    if (inChar == '\n') {
      string_complete_ = true;
    }
  }
  
  if (string_complete_) {
    string_complete_ = false;
    input_buffer_.replace("\n", "");
    
    // Skip empty lines
    if (input_buffer_.length() == 0) {
      input_buffer_ = "";
      return;
    }
    
    // Parse the line
    bool parse_success = parseLine(input_buffer_);
    
    if (!parse_success) {
      parse_errors_++;
      Serial.println("UART parse error: " + input_buffer_);
    } else {
      packets_received_++;
    }
    
    // Clear buffer for next packet
    input_buffer_ = "";
  }
}

bool UartMegaAdapter::parseLine(const String& line) {
  int str_len = line.length() + 1;
  char char_array[str_len];
  line.toCharArray(char_array, str_len);
  
  GParser parser(char_array, ';');
  int field_count = parser.split();
  
  if (field_count < 1) {
    last_error_ = "No fields in packet";
    return false;
  }
  
  // Determine packet type
  if (parser.equals(0, "TempData")) {
    bool success = parseTempData(parser);
    if (success) {
      temp_data_received_ = true;
      
      #if FF_S2_UART_ADAPTER
      // Send through command dispatcher
      ExternalCommand cmd = createTempDataCommand(temp_data_);
      dispatchUartCommand(cmd);
      #else
      // Bridge to legacy globals
      bridgeToLegacyTempData(temp_data_);
      #endif
    }
    return success;
    
  } else if (parser.equals(0, "AnalogData")) {
    bool success = parseAnalogData(parser);
    if (success) {
      analog_data_received_ = true;
      
      #if FF_S2_UART_ADAPTER
      ExternalCommand cmd = createAnalogDataCommand(analog_data_);
      dispatchUartCommand(cmd);
      #else
      bridgeToLegacyAnalogData(analog_data_);
      #endif
    }
    return success;
    
  } else if (parser.equals(0, "DigitalData")) {
    bool success = parseDigitalData(parser);
    if (success) {
      digital_data_received_ = true;
      
      #if FF_S2_UART_ADAPTER
      ExternalCommand cmd = createDigitalDataCommand(digital_data_);
      dispatchUartCommand(cmd);
      #else
      bridgeToLegacyDigitalData(digital_data_);
      #endif
    }
    return success;
    
  } else if (parser.equals(0, "CompressorsData")) {
    bool success = parseCompressorsData(parser);
    if (success) {
      compressors_data_received_ = true;
      
      #if FF_S2_UART_ADAPTER
      ExternalCommand cmd = createCompressorsDataCommand(compressors_data_);
      dispatchUartCommand(cmd);
      #else
      bridgeToLegacyCompressorsData(compressors_data_);
      #endif
    }
    return success;
    
  } else {
    last_error_ = "Unknown packet type: " + String(parser[0]);
    return false;
  }
}

bool UartMegaAdapter::parseTempData(GParser& parser) {
  if (parser.amount() < 13) { // TempData + 12 temperature values
    last_error_ = "TempData packet too short";
    return false;
  }
  
  temp_data_.valid = false;
  
  for (int i = 0; i < 12; i++) {
    temp_data_.temperatures[i] = parser.getFloat(i + 1);
  }
  
  temp_data_.valid = validateTempData(temp_data_);
  return temp_data_.valid;
}

bool UartMegaAdapter::parseAnalogData(GParser& parser) {
  if (parser.amount() < 7) { // AnalogData + 4 analog + mega_start + heap
    last_error_ = "AnalogData packet too short";
    return false;
  }
  
  analog_data_.valid = false;
  
  for (int i = 0; i < 4; i++) {
    analog_data_.analog_inputs[i] = parser.getInt(i + 1);
  }
  
  analog_data_.mega_start = (parser.getInt(5) == 1);
  analog_data_.mega_heap = parser.getInt(6);
  
  analog_data_.valid = validateAnalogData(analog_data_);
  return analog_data_.valid;
}

bool UartMegaAdapter::parseDigitalData(GParser& parser) {
  if (parser.amount() < 7) { // DigitalData + 6 digital inputs
    last_error_ = "DigitalData packet too short";
    return false;
  }
  
  digital_data_.valid = false;
  
  // dig10, dig11, dig12, dig13, dig9, dig14
  digital_data_.digital_inputs[0] = parser.getInt(1); // dig10
  digital_data_.digital_inputs[1] = parser.getInt(2); // dig11
  digital_data_.digital_inputs[2] = parser.getInt(3); // dig12
  digital_data_.digital_inputs[3] = parser.getInt(4); // dig13
  digital_data_.digital_inputs[4] = parser.getInt(5); // dig9
  digital_data_.digital_inputs[5] = parser.getInt(6); // dig14
  
  digital_data_.valid = true;
  return true;
}

bool UartMegaAdapter::parseCompressorsData(GParser& parser) {
  if (parser.amount() < 7) { // CompressorsData + 6 values
    last_error_ = "CompressorsData packet too short";
    return false;
  }
  
  compressors_data_.valid = false;
  
  compressors_data_.current_hz1 = parser.getInt(1);
  compressors_data_.current_hz2 = parser.getInt(2); // Unused
  compressors_data_.cdr_temp = parser.getInt(3);
  compressors_data_.cdr_current = parser.getFloat(4);
  compressors_data_.cdr_temp_module = parser.getInt(5);
  compressors_data_.set_hz = parser.getInt(6);
  
  compressors_data_.valid = true;
  return true;
}

// Legacy bridge implementations
void UartMegaAdapter::bridgeToLegacyTempData(const TempDataPacket& data) {
  if (!data.valid) return;
  
  // Update legacy global temperature variables
  st0 = data.temperatures[0];
  st1 = data.temperatures[1];
  st2 = data.temperatures[2];
  st3 = data.temperatures[3];
  st4 = data.temperatures[4];
  st5 = data.temperatures[5];
  st6 = data.temperatures[6];
  st7 = data.temperatures[7];
  st8 = data.temperatures[8];
  st9 = data.temperatures[9];
  st10 = data.temperatures[10];
  st11 = data.temperatures[11];
  
  // Legacy error detection logic
  flagBreak_a = 0;
  flagBreak = 0;
  errorCode = "";
  
  if (st0 == 202 && isT0) {flagBreak = 1; errorCode += "Обрыв датчика T0 "; }
  if (st1 == 202 && isT1) {flagBreak = 1; errorCode += "Обрыв датчика T1 "; }
  if (st2 == 202 && isT2) {flagBreak = 1; errorCode += "Обрыв датчика T2 "; }
  if (st3 == 202 && isT3) {flagBreak = 1; errorCode += "Обрыв датчика T3 "; }
  if (st4 == 202 && isT4) {flagBreak = 1; errorCode += "Обрыв датчика T4 "; }
  if (st5 == 202 && isT5) {flagBreak = 1; errorCode += "Обрыв датчика T5 "; }
  if (st6 == 202 && isT6) {flagBreak = 1; errorCode += "Обрыв датчика T6 "; }
  if (st7 == 202 && isT7) {flagBreak = 1; errorCode += "Обрыв датчика T7 "; }
  if (st8 == 202 && isT8) {flagBreak = 1; errorCode += "Обрыв датчика T8 "; }
  if (st9 == 202 && isT9) {flagBreak = 1; errorCode += "Обрыв датчика T9 "; }
  if (st10 == 202 && isT10) {flagBreak = 1; errorCode += "Обрыв датчика T10 "; }
  if (st11 == 202 && isT11) {flagBreak = 1; errorCode += "Обрыв датчика T11 "; }
  
  if (errorCode.length() > 0) {
    Serial.println(errorCode);
    RaportFill(errorCode);
  }
  
  flagArduino2 = 1;
}

void UartMegaAdapter::bridgeToLegacyAnalogData(const AnalogDataPacket& data) {
  if (!data.valid) return;
  
  AI1 = data.analog_inputs[0];
  AI2 = data.analog_inputs[1];
  AI3 = data.analog_inputs[2];
  AI4 = data.analog_inputs[3];
  
  if (data.mega_start) {
    RaportFill("Mega Start ");
  }
  
  Mega_heap = data.mega_heap;
  
  // Legacy overheat calculation
  if (is_PLo) {
    fPL = float(map(AI1, 190, 545, 0, 1400)) * 0.01;
    float T = calcTemp(fPL);
    OverheatData = st4 - T;
  } else if (isT2 && isT3) {
    OverheatData = st3 - st2;
    fPL = 0;
  } else {
    OverheatData = 5.0;
    fPL = 0;
  }
  
  flagArduino1 = 1;
}

void UartMegaAdapter::bridgeToLegacyDigitalData(const DigitalDataPacket& data) {
  if (!data.valid) return;
  
  dig10 = data.digital_inputs[0];
  dig11 = data.digital_inputs[1];
  dig12 = data.digital_inputs[2];
  dig13 = data.digital_inputs[3];
  dig9 = data.digital_inputs[4];
  dig14 = data.digital_inputs[5];
  
  flagArduino3 = 1;
}

void UartMegaAdapter::bridgeToLegacyCompressorsData(const CompressorsDataPacket& data) {
  if (!data.valid) return;
  
  currentHz1 = data.current_hz1;
  cdrT = data.cdr_temp;
  cdrI = data.cdr_current;
  cdrTm = data.cdr_temp_module;
  setHz = data.set_hz;
  
  flagArduino4 = 1;
}

bool UartMegaAdapter::isDataComplete() const {
  return temp_data_received_ && analog_data_received_ && 
         digital_data_received_ && compressors_data_received_;
}

void UartMegaAdapter::resetDataComplete() {
  temp_data_received_ = false;
  analog_data_received_ = false;
  digital_data_received_ = false;
  compressors_data_received_ = false;
}

// Validation functions
bool UartMegaAdapter::validateTempData(const TempDataPacket& data) {
  // Check for reasonable temperature ranges
  for (int i = 0; i < 12; i++) {
    if (data.temperatures[i] < -50.0 || data.temperatures[i] > 150.0) {
      // Allow sensor error value 202
      if (data.temperatures[i] != 202.0) {
        last_error_ = "Temperature " + String(i) + " out of range: " + String(data.temperatures[i]);
        return false;
      }
    }
  }
  return true;
}

bool UartMegaAdapter::validateAnalogData(const AnalogDataPacket& data) {
  // Basic validation - analog inputs should be in reasonable range
  for (int i = 0; i < 4; i++) {
    if (data.analog_inputs[i] < 0 || data.analog_inputs[i] > 1024) {
      last_error_ = "Analog input " + String(i) + " out of range: " + String(data.analog_inputs[i]);
      return false;
    }
  }
  return true;
}

// Command creation functions
ExternalCommand UartMegaAdapter::createTempDataCommand(const TempDataPacket& data) {
  ExternalCommand cmd(CommandSource::UART_MEGA, CommandType::SENSOR_TEMP_DATA);
  cmd.setRawData("TempData packet");
  return cmd;
}

ExternalCommand UartMegaAdapter::createAnalogDataCommand(const AnalogDataPacket& data) {
  ExternalCommand cmd(CommandSource::UART_MEGA, CommandType::SENSOR_ANALOG_DATA);
  cmd.setRawData("AnalogData packet");
  return cmd;
}

ExternalCommand UartMegaAdapter::createDigitalDataCommand(const DigitalDataPacket& data) {
  ExternalCommand cmd(CommandSource::UART_MEGA, CommandType::SENSOR_DIGITAL_DATA);
  cmd.setRawData("DigitalData packet");
  return cmd;
}

ExternalCommand UartMegaAdapter::createCompressorsDataCommand(const CompressorsDataPacket& data) {
  ExternalCommand cmd(CommandSource::UART_MEGA, CommandType::SENSOR_COMPRESSOR_DATA);
  cmd.setRawData("CompressorsData packet");
  return cmd;
}

// Send functions (to MEGA)
bool UartMegaAdapter::sendRelaySet(const bool relays[14]) {
  String cmd = "RelaySet;";
  for (int i = 0; i < 14; i++) {
    cmd += String(relays[i] ? 1 : 0) + ";";
  }
  return sendUartCommand(cmd);
}

bool UartMegaAdapter::sendDigitalOut(int dig6, int dig7, int dig8) {
  String cmd = "digitalOut;" + String(dig6) + ";" + String(dig7) + ";" + String(dig8) + ";";
  return sendUartCommand(cmd);
}

bool UartMegaAdapter::sendERV(int step) {
  String cmd = "erv;" + String(step) + ";";
  return sendUartCommand(cmd);
}

bool UartMegaAdapter::sendAnalogOut(uint8_t ao1, uint8_t ao2, uint8_t ao3, uint8_t ao4) {
  String cmd = "analogOUT;" + String(ao1) + ";" + String(ao2) + ";" + String(ao3) + ";" + String(ao4) + ";";
  return sendUartCommand(cmd);
}

bool UartMegaAdapter::sendCompressorSpeed(int hz) {
  String cmd = "COMP1;" + String(hz) + ";";
  return sendUartCommand(cmd);
}

bool UartMegaAdapter::sendUartCommand(const String& command) {
  if (Serial2) {
    Serial2.println(command);
    packets_sent_++;
    
    #if FF_S2_TRACE_COMPARE
    Serial.println("UART TX: " + command);
    #endif
    
    return true;
  }
  
  last_error_ = "Serial2 not available";
  return false;
}

// Legacy fallback is centralized in io_integration_hooks.cpp.