/*
 * Simplified MQTT Network Manager with timeouts
 */

#include "MQTTNetworkManager.h"

MQTTNetworkManager::MQTTNetworkManager() : mqttClient(wifiClient) {
}

MQTTNetworkManager::~MQTTNetworkManager() {
    disconnectMQTT();
    disconnectWiFi();
}

bool MQTTNetworkManager::connectWiFi() {
    if (WiFi.status() == WL_CONNECTED) {
        LOG_DEBUG("WiFi already connected");
        return true;
    }
    
    LOG_INFO("Connecting to WiFi...");
    WiFi.mode(WIFI_STA);
    WiFi.begin(WiFi_Config::SSID, WiFi_Config::PASSWORD);
    
    unsigned long startTime = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - startTime > Timeouts::WIFI) {
            LOG_ERROR("WiFi timeout");
            WiFi.disconnect();
            return false;
        }
        delay(500);
    }
    
    LOG_INFO_F("WiFi connected: %s", WiFi.localIP().toString().c_str());
    return true;
}

void MQTTNetworkManager::disconnectWiFi() {
    if (WiFi.status() == WL_CONNECTED) {
        LOG_DEBUG("Disconnecting WiFi");
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    }
}

bool MQTTNetworkManager::connectMQTT() {
    if (mqttClient.connected()) {
        LOG_DEBUG("MQTT already connected");
        return true;
    }
    
    if (WiFi.status() != WL_CONNECTED) {
        LOG_ERROR("WiFi not connected");
        return false;
    }
    
    LOG_INFO("Connecting to MQTT...");
    mqttClient.setUsernamePassword(MQTT::USER, MQTT::PASS);
    
    // Set connection timeout
    mqttClient.setConnectionTimeout(Timeouts::MQTT_CONNECT);
    
    if (!mqttClient.connect(MQTT::BROKER, MQTT::PORT)) {
        LOG_ERROR_F("MQTT failed: %d", mqttClient.connectError());
        return false;
    }
    
    LOG_INFO("MQTT connected");
    return true;
}

void MQTTNetworkManager::disconnectMQTT() {
    if (mqttClient.connected()) {
        LOG_DEBUG("Disconnecting MQTT");
        mqttClient.stop();
    }
}

bool MQTTNetworkManager::publishFloat(const char* topic, float value, bool retain) {
    if (!mqttClient.connected()) {
        LOG_ERROR("MQTT not connected");
        return false;
    }
    
    mqttClient.beginMessage(topic, retain, MQTT::QOS);
    mqttClient.print(value);
    
    if (!mqttClient.endMessage()) {
        LOG_ERROR_F("Publish failed: %s", topic);
        return false;
    }
    
    LOG_DEBUG_F("Published %s: %.2f", topic, value);
    return true;
}

bool MQTTNetworkManager::publishString(const char* topic, const char* message, bool retain) {
    if (!mqttClient.connected()) {
        LOG_ERROR("MQTT not connected");
        return false;
    }
    
    mqttClient.beginMessage(topic, retain, MQTT::QOS);
    mqttClient.print(message);
    
    if (!mqttClient.endMessage()) {
        LOG_ERROR_F("Publish failed: %s", topic);
        return false;
    }
    
    LOG_DEBUG_F("Published %s: %s", topic, message);
    return true;
}

bool MQTTNetworkManager::publishStatus(const char* status) {
    return publishString(MQTT::TOPIC_STATUS, status, MQTT::RETAIN);
}

bool MQTTNetworkManager::publishLastUpdate(const char* timestamp) {
    return publishString(MQTT::TOPIC_LAST_UPDATE, timestamp, MQTT::RETAIN);
}