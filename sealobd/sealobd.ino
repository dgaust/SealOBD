/*
 * Simplified BYD Seal OBD Monitor
 * Reads battery data and publishes to MQTT
 * All operations have timeouts to prevent hanging
 */

#include <M5AtomS3.h>
#include "Config.h"
#include "Logger.h"
#include "OBDManager.h"
#include "MQTTNetworkManager.h"

// Global Objects
OBDManager obdManager;
MQTTNetworkManager networkManager;

// Timing
unsigned long lastUpdateTime = 0;
const unsigned long UPDATE_INTERVAL = 300000; // 5 minutes
const unsigned long ERROR_RETRY = 60000;      // 1 minute
bool inErrorState = false;
bool firstRun = true;                         // do the first read right away

// Simple LED control (no need for complex manager)
void setLED(uint32_t color) {
    if (LED_ENABLED) {
        AtomS3.dis.drawpix(color);
        AtomS3.update();
    }
}

void blinkLED(uint32_t color, int times = 2) {
    if (!LED_ENABLED) return;
    for (int i = 0; i < times; i++) {
        setLED(color);
        delay(200);
        setLED(0x000000);
        if (i < times - 1) delay(200);
    }
}

// Get current timestamp with timeout
String getTimestamp() {
    static bool timeSynced = false;
    
    if (!timeSynced) {
        LOG_INFO("Syncing time...");
        configTime(0, 0, NTP::SERVER1, NTP::SERVER2, NTP::SERVER3);
        setenv("TZ", NTP::TIMEZONE, 1);
        tzset();
        
        // Wait for sync with timeout
        time_t now = 0;
        struct tm timeinfo = {0};
        int retries = 0;
        const int maxRetries = Timeouts::NTP_SYNC / 1000; // one try per second

        while (timeinfo.tm_year < (2024 - 1900) && retries < maxRetries) {
            delay(1000);
            time(&now);
            localtime_r(&now, &timeinfo);
            retries++;
        }
        
        if (timeinfo.tm_year >= (2024 - 1900)) {
            timeSynced = true;
            LOG_INFO("Time synced");
        } else {
            LOG_WARNING("Time sync failed");
            return "TIME_NOT_SYNCED";
        }
    }
    
    char buffer[64];
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S %Z", &timeinfo);
    
    return String(buffer);
}

// Main data reading function - returns true if successful
bool readAndPublishData() {
    VehicleData data;
    bool success = false;
    
    // STEP 1: Connect to OBD
    LOG_INFO("Connecting to OBD...");
    setLED(0x800080); // Purple - connecting
    
    if (!obdManager.connect()) {
        LOG_ERROR("OBD connection failed");
        setLED(0xFF0000); // Red - error
        return false;
    }
    
    // STEP 2: Read all data
    LOG_INFO("Reading vehicle data...");
    setLED(0x00FF00); // Green - reading
    
    if (!obdManager.readAllData(data)) {
        LOG_ERROR("Failed to read vehicle data");
        obdManager.disconnect();
        setLED(0xFF0000); // Red - error
        return false;
    }
    
    LOG_INFO("Vehicle data read successfully");
    
    // STEP 3: Connect to WiFi
    LOG_INFO("Connecting to WiFi...");
    setLED(0x0000FF); // Blue - network
    
    if (!networkManager.connectWiFi()) {
        LOG_ERROR("WiFi connection failed");
        obdManager.disconnect();
        setLED(0xFF0000); // Red - error
        return false;
    }
    
    // STEP 4: Get timestamp
    String timestamp = getTimestamp();
    
    // STEP 5: Connect to MQTT
    LOG_INFO("Connecting to MQTT...");
    
    if (!networkManager.connectMQTT()) {
        LOG_ERROR("MQTT connection failed");
        networkManager.disconnectWiFi();
        obdManager.disconnect();
        setLED(0xFF0000); // Red - error
        return false;
    }
    
    // STEP 6: Publish data
    LOG_INFO("Publishing data...");
    
    success = networkManager.publishFloat(MQTT::TOPIC_SOC, data.stateOfCharge);
    success &= networkManager.publishFloat(MQTT::TOPIC_TEMP, data.batteryTemperature);
    success &= networkManager.publishFloat(MQTT::TOPIC_VOLTAGE, data.batteryVoltage);
    success &= networkManager.publishFloat(MQTT::TOPIC_CHARGES_UPDATE, data.totalCharges);
    success &= networkManager.publishFloat(MQTT::TOPIC_KWH_CHARGED_UPDATE, data.totalKwhCharged);
    success &= networkManager.publishFloat(MQTT::TOPIC_KWH_DISCHARGED_UPDATE, data.totalKwhDischarged);
    success &= networkManager.publishStatus(ErrorMessages::CONNECTED);
    success &= networkManager.publishLastUpdate(timestamp.c_str());
    
    if (success) {
        LOG_INFO("=== Data Published ===");
        LOG_INFO_F("SoC: %.2f%%", data.stateOfCharge);
        LOG_INFO_F("Temp: %.1f°C", data.batteryTemperature);
        LOG_INFO_F("Voltage: %.2fV", data.batteryVoltage);
        LOG_INFO_F("Charges: %.0f", data.totalCharges);
        LOG_INFO_F("kWh Charged: %.2f", data.totalKwhCharged);
        LOG_INFO_F("kWh Discharged: %.2f", data.totalKwhDischarged);
        LOG_INFO("====================");
        
        blinkLED(0x00FF00, 3); // Green blink - success
    }
    
    // STEP 7: Cleanup
    networkManager.disconnectMQTT();
    networkManager.disconnectWiFi();
    obdManager.disconnect();
    
    return success;
}

void setup() {
    // Initialize hardware
    AtomS3.begin(true);
    delay(500);
    
    // Initialize logger (non-blocking)
    Logger::begin(DEBUG_BAUD_RATE);
    Logger::setLevel(LogLevel::INFO);
    
    LOG_INFO("=================================");
    LOG_INFO("SealOBD Starting (Simplified)");
    LOG_INFO("=================================");
    
    // Startup indication
    blinkLED(0x0000FF, 2); // Blue blink
    
    // Initial LED state
    setLED(0xFFFF00); // Yellow - waiting
    
    LOG_INFO("Setup complete");
}

void loop() {
    AtomS3.update();
    
    unsigned long currentTime = millis();
    unsigned long interval = inErrorState ? ERROR_RETRY : UPDATE_INTERVAL;
    
    // Check if it's time for an update (the first one runs immediately at boot)
    if (firstRun || currentTime - lastUpdateTime >= interval) {
        firstRun = false;
        LOG_INFO("Starting update cycle...");
        
        // Try to read and publish data
        if (readAndPublishData()) {
            LOG_INFO("Update cycle successful");
            inErrorState = false;
            setLED(0xFFFF00); // Yellow - waiting
        } else {
            LOG_ERROR("Update cycle failed");
            inErrorState = true;
            setLED(0xFF0000); // Red - error
            delay(2000); // Show error briefly
            setLED(0xFFFF00); // Back to yellow
        }
        
        lastUpdateTime = currentTime;
        
        LOG_INFO_F("Next update in %lu seconds", interval / 1000);
    }
    
    delay(100); // Small delay to prevent tight loop
}