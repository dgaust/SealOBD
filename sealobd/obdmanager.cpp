/*
 * Simplified OBD Manager with robust timeouts
 */

#include "OBDManager.h"
#include <string.h>

OBDManager::OBDManager() : connected(false) {
}

OBDManager::~OBDManager() {
    disconnect();
}

bool OBDManager::connect() {
    LOG_INFO("Connecting to OBDLink CX...");
    
    // Initialize BLE and scan for the adapter. begin() now returns false if the
    // device wasn't discovered, so we never call connect() with a null device.
    if (!bleSerial.begin(const_cast<char*>(OBD::DEVICE_NAME))) {
        LOG_ERROR("OBD adapter not found during scan");
        return false;
    }
    delay(1000); // Give BLE time to settle after the scan

    // Connect with timeout
    if (!bleSerial.connect(Timeouts::BLE_CONNECTION)) {
        LOG_ERROR("BLE connection timeout");
        bleSerial.end();
        return false;
    }
    
    LOG_INFO("BLE connected, initializing ELM327...");
    
    // Initialize ELM327 with timeout
    unsigned long startTime = millis();
    while (!elm327.begin(bleSerial, true, 2000)) {
        if (millis() - startTime > Timeouts::ELM_INIT) {
            LOG_ERROR("ELM327 init timeout");
            bleSerial.end();
            return false;
        }
        delay(1000);
    }
    
    LOG_INFO("Sending init commands...");
    
    // Send init commands with timeout check
    for (int i = 0; i < OBD::INIT_COMMANDS_COUNT; i++) {
        elm327.sendCommand_Blocking(OBD::INIT_COMMANDS[i]);
        delay(100);
        
        // Check for overall timeout
        if (millis() - startTime > Timeouts::ELM_INIT) {
            LOG_ERROR("Init commands timeout");
            bleSerial.end();
            return false;
        }
    }
    
    connected = true;
    LOG_INFO("OBD ready");
    return true;
}

void OBDManager::disconnect() {
    if (connected) {
        LOG_DEBUG("Disconnecting OBD");
        elm327.sendCommand_Blocking("ATZ");
        delay(100);
        bleSerial.end();
        connected = false;
    }
}

bool OBDManager::readWithTimeout(const char* command, float& result, 
                                  const char* errorMsg, 
                                  bool (*parseFunc)(ELM327&, float&)) {
    if (!connected) {
        LOG_ERROR("Not connected");
        return false;
    }
    
    LOG_DEBUG_F("Sending: %s", command);
    elm327.sendCommand(command);
    
    unsigned long startTime = millis();
    while (elm327.nb_rx_state == ELM_GETTING_MSG) {
        if (millis() - startTime > Timeouts::ELM_COMMAND) {
            LOG_ERROR_F("%s - timeout", errorMsg);
            return false;
        }
        elm327.get_response();
        delay(50);
    }
    
    if (elm327.nb_rx_state == ELM_SUCCESS) {
        if (parseFunc(elm327, result)) {
            return true;
        }
    }
    
    LOG_ERROR_F("%s - read failed", errorMsg);
    elm327.printError();
    return false;
}

// All responses we parse pack their data into payload bytes 11..14, so a valid
// frame must be at least 15 characters long. Anything shorter is an error/short
// frame and the raw bytes would otherwise be read out of bounds and published as
// if they were real readings.
static bool payloadHasBytes(ELM327& elm, size_t needLen) {
    return strlen(elm.payload) >= needLen;
}

// Decode the two-nibble byte at payload[index..index+1].
static int byteAt(ELM327& elm, int index) {
    return (OBDManager::charToInt(elm.payload[index]) << 4) |
           OBDManager::charToInt(elm.payload[index + 1]);
}

// Parse functions
static bool parseSOC(ELM327& elm, float& value) {
    if (!payloadHasBytes(elm, 15)) return false;
    int A = byteAt(elm, 11);
    int B = byteAt(elm, 13);
    value = float(A + B * 256) / 100.0;
    // SoC is a percentage; reject obviously bogus frames.
    return value >= 0.0 && value <= 100.0;
}

static bool parseTemp(ELM327& elm, float& value) {
    if (!payloadHasBytes(elm, 13)) return false;
    int A = byteAt(elm, 11);
    value = float(A) - 40.0;
    return value > -40.0 && value < 120.0;
}

static bool parseVoltage(ELM327& elm, float& value) {
    if (!payloadHasBytes(elm, 15)) return false;
    int A = byteAt(elm, 11);
    int B = byteAt(elm, 13);
    value = float(A + B * 256);
    return value > 0.0;
}

static bool parseStandard(ELM327& elm, float& value) {
    if (!payloadHasBytes(elm, 15)) return false;
    int A = byteAt(elm, 11);
    int B = byteAt(elm, 13);
    value = float(A + B * 256);
    return value >= 0.0;
}

bool OBDManager::readAllData(VehicleData& data) {
    data.isValid = false;
    
    if (!readWithTimeout(OBD::CMD_SOC, data.stateOfCharge, 
                        "SOC", parseSOC)) return false;
    
    if (!readWithTimeout(OBD::CMD_TEMP, data.batteryTemperature, 
                        "Temp", parseTemp)) return false;
    
    if (!readWithTimeout(OBD::CMD_VOLTAGE, data.batteryVoltage, 
                        "Voltage", parseVoltage)) return false;
    
    if (!readWithTimeout(OBD::CMD_TOTALCHARGES, data.totalCharges, 
                        "Charges", parseStandard)) return false;
    
    if (!readWithTimeout(OBD::CMD_TOTALKWHCHARGE, data.totalKwhCharged, 
                        "kWh Charged", parseStandard)) return false;
    
    if (!readWithTimeout(OBD::CMD_TOTALKWHDISCHARGE, data.totalKwhDischarged, 
                        "kWh Discharged", parseStandard)) return false;
    
    data.isValid = true;
    return true;
}

uint8_t OBDManager::charToInt(uint8_t value) {
    if (value >= '0' && value <= '9')
        return value - '0';
    else if (value >= 'A' && value <= 'F')
        return value - 'A' + 10;
    else if (value >= 'a' && value <= 'f')
        return value - 'a' + 10;
    else
        return 0;
}