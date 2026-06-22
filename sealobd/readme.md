# BYD Seal OBD Monitor - Simplified

**Simple, robust BYD Seal battery monitor for M5Stack AtomS3 Lite**

## What Changed in This Version

This is a **simplified and more robust** version that:
- ✅ Has proper timeouts on ALL operations (no hanging!)
- ✅ Simpler code structure (no complex state machine)
- ✅ Built-in LED provides status feedback
- ✅ Works without serial monitor connected
- ✅ Handles connection failures gracefully

## What It Does

Reads battery data from your BYD Seal every 5 minutes and publishes to MQTT:
- Battery State of Charge (%)
- Battery Temperature (°C)
- Battery Voltage (V)
- Total Charges
- Total kWh Charged
- Total kWh Discharged

## LED Status Indicators

| Color | Status |
|-------|--------|
| 🟣 Purple | Connecting to car |
| 🟢 Green | Reading data from car |
| 🔵 Blue | Network operations (WiFi/MQTT) |
| 🟡 Yellow | Waiting for next update |
| 🔴 Red | Error (will retry in 1 minute) |
| 🟢 Blinks | Success - data published |

## Hardware Needed

- M5Stack AtomS3 Lite (ESP32-S3)
- OBDLink CX Bluetooth adapter
- BYD Seal or similar vehicle

## Setup

### 1. Create `arduino_secrets.h`

```cpp
#define SECRET_SSID "Your_WiFi"
#define SECRET_PASS "Your_Password"
#define SECRET_MQTT_USER "mqtt_user"
#define SECRET_MQTT_PASS "mqtt_pass"
#define SECRET_MQTT_IP "192.168.1.100"
#define SECRET_MQTT_PORT 1883
```

### 2. Install Libraries

In Arduino IDE Library Manager:
- ELMDuino
- ArduinoMqttClient
- M5AtomS3

### 3. Upload

1. Select board: "M5Stack AtomS3"
2. Upload code
3. Plug into car's OBD port
4. Watch the LED for status

## How It Works

Every 5 minutes:
1. **Connect to car** (purple LED) → Connect via Bluetooth to OBDLink CX
2. **Read data** (green LED) → Read all battery information
3. **Connect WiFi** (blue LED) → Join your network
4. **Sync time** (blue LED) → Get current time
5. **Publish** (blue LED) → Send data to MQTT
6. **Success** (green blinks) → Data published
7. **Wait** (yellow LED) → Sleep for 5 minutes

If anything fails: red LED + retry in 1 minute

## Timeouts (Guaranteed No Hanging)

All operations have timeouts:
- BLE Connection: 15 seconds
- ELM Init: 15 seconds
- Each OBD command: 10 seconds
- WiFi: 30 seconds
- MQTT: 10 seconds
- NTP: 10 seconds

**The device will NEVER hang waiting indefinitely.**

## Troubleshooting

### Purple LED stuck?
- Check OBDLink CX is plugged in
- Make sure car is on
- Try resetting device

### Red LED?
- Check serial monitor for error details
- Verify WiFi credentials
- Check MQTT broker is running

### Blue LED stuck?
- WiFi or MQTT connection issue
- Check network settings

## MQTT Topics

```
bydseal/soc                  - Battery percentage
bydseal/battery_temp         - Temperature (°C)
bydseal/battery_voltage      - Voltage (V)
bydseal/total_charges        - Number of charges
bydseal/kwh_charged          - Total kWh charged
bydseal/kwh_discharged       - Total kWh discharged
bydseal/status              - "CONNECTED" or error
bydseal/last_update         - Timestamp
```

## Home Assistant Example

```yaml
sensor:
  - platform: mqtt
    name: "BYD Battery Level"
    state_topic: "bydseal/soc"
    unit_of_measurement: "%"
    device_class: battery
    
  - platform: mqtt
    name: "BYD Battery Temperature"
    state_topic: "bydseal/battery_temp"
    unit_of_measurement: "°C"
    device_class: temperature
```

## Files Structure

- **sealobd.ino** - Main program (simple, linear flow)
- **Config.h** - All settings and timeouts
- **OBDManager** - Car communication (with timeouts)
- **MQTTNetworkManager** - WiFi/MQTT (with timeouts)
- **Logger** - Debug output
- **BLEClientSerial** - Bluetooth communication

## Key Improvements Over Previous Version

1. **No state machine** - Simple sequential execution
2. **All timeouts enforced** - Never hangs
3. **Simpler LED control** - Direct LED functions, no complex manager
4. **Better error handling** - Fails fast, retries quickly
5. **Cleaner code** - Easier to understand and modify

## Customization

### Change update interval
In main `.ino` file:
```cpp
const unsigned long UPDATE_INTERVAL = 300000; // 5 minutes
const unsigned long ERROR_RETRY = 60000;      // 1 minute
```

### Adjust timeouts
In `Config.h`:
```cpp
namespace Timeouts {
    constexpr unsigned long BLE_CONNECTION = 15000;
    constexpr unsigned long ELM_INIT = 15000;
    constexpr unsigned long ELM_COMMAND = 10000;
}
```

### Change MQTT topics
Edit in `Config.h` under `MQTT` namespace

## Power Usage

- Active: ~100mA
- Waiting: ~20mA
- Can be powered from car USB

## License

Open source - use and modify as needed!