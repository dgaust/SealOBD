/*
 * Simplified OBD Manager Header
 */

#ifndef OBD_MANAGER_H
#define OBD_MANAGER_H

#include <Arduino.h>
#include "ELMduino.h"
#include "BLEClientSerial.h"
#include "Config.h"
#include "Logger.h"

struct VehicleData {
    float stateOfCharge = 0.0;
    float batteryTemperature = 0.0;
    float batteryVoltage = 0.0;
    float totalCharges = 0.0;
    float totalKwhCharged = 0.0;
    float totalKwhDischarged = 0.0;
    bool isValid = false;
};

class OBDManager {
public:
    OBDManager();
    ~OBDManager();
    
    bool connect();
    void disconnect();
    bool isConnected() const { return connected; }
    
    bool readAllData(VehicleData& data);
    
    static uint8_t charToInt(uint8_t value);
    
private:
    BLEClientSerial bleSerial;
    ELM327 elm327;
    bool connected;
    
    bool readWithTimeout(const char* command, float& result, 
                        const char* errorMsg, 
                        bool (*parseFunc)(ELM327&, float&));
};

#endif