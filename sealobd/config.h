/*
 * Simplified Configuration
 */

#ifndef CONFIG_H
#define CONFIG_H

#include "arduino_secrets.h"

// Debug
#define DEBUG_ENABLED true
#define DEBUG_PORT Serial
#define DEBUG_BAUD_RATE 115200

// Verbose BLE tracing (raw ELM responses, connection steps). Off by default;
// set to true when troubleshooting the Bluetooth link.
#define DEBUG_BLE false

// LED (simple on/off)
#define LED_ENABLED true

// Timeouts (milliseconds)
namespace Timeouts {
    constexpr unsigned long BLE_CONNECTION = 15000;   // 15 seconds
    constexpr unsigned long ELM_INIT = 15000;         // 15 seconds
    constexpr unsigned long ELM_COMMAND = 10000;      // 10 seconds
    constexpr unsigned long WIFI = 30000;             // 30 seconds
    constexpr unsigned long MQTT_CONNECT = 10000;     // 10 seconds
    constexpr unsigned long NTP_SYNC = 10000;         // 10 seconds (10 x 1s tries)
}

// MQTT Configuration
namespace MQTT {
    const char* const BROKER = SECRET_MQTT_IP;
    const int PORT = SECRET_MQTT_PORT;
    const char* const USER = SECRET_MQTT_USER;
    const char* const PASS = SECRET_MQTT_PASS;
    
    // Topics
    const char* const TOPIC_SOC = "bydseal/soc";
    const char* const TOPIC_TEMP = "bydseal/battery_temp";
    const char* const TOPIC_VOLTAGE = "bydseal/battery_voltage";
    const char* const TOPIC_STATUS = "bydseal/status";
    const char* const TOPIC_LAST_UPDATE = "bydseal/last_update";
    const char* const TOPIC_CHARGES_UPDATE = "bydseal/total_charges";
    const char* const TOPIC_KWH_CHARGED_UPDATE = "bydseal/kwh_charged";
    const char* const TOPIC_KWH_DISCHARGED_UPDATE = "bydseal/kwh_discharged";
    
    const bool RETAIN = true;
    const int QOS = 1;
}

// WiFi
namespace WiFi_Config {
    const char* const SSID = SECRET_SSID;
    const char* const PASSWORD = SECRET_PASS;
}

// NTP
namespace NTP {
    const char* const SERVER1 = "pool.ntp.org";
    const char* const SERVER2 = "time.nist.gov";
    const char* const SERVER3 = "time.google.com";
    const char* const TIMEZONE = "AEST-10AEDT,M10.1.0,M4.1.0/3";
}

// OBD
namespace OBD {
    const char* const DEVICE_NAME = "OBDLink CX";
    
    // Commands
    const char* const CMD_SOC = "221FFC";
    const char* const CMD_TEMP = "220032";
    const char* const CMD_VOLTAGE = "220008";
    const char* const CMD_TOTALCHARGES = "22000B";
    const char* const CMD_TOTALKWHCHARGE = "220011";
    const char* const CMD_TOTALKWHDISCHARGE = "220012";

    // Init commands
    inline const char* INIT_COMMANDS[] = {
        "ATZ", "ATD", "ATD0", "ATH1", "ATSP6", "ATE0", 
        "ATM0", "ATS0", "ATAT1", "ATAL", "STCSEGT1", "ATST96", "ATSH7E7"
    };
    const int INIT_COMMANDS_COUNT = 13;
}

// Error Messages
namespace ErrorMessages {
    const char* const CONNECTED = "CONNECTED";
    const char* const NO_CAR = "No Car Connection";
    const char* const TIME_NOT_SYNCED = "TIME_NOT_SYNCED";
}

#endif