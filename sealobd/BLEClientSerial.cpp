#include "BLEClientSerial.h"
#include "Config.h"

// Verbose BLE tracing, gated by DEBUG_BLE in Config.h. When off these compile to
// nothing so the Bluetooth path stays quiet in production builds.
#if DEBUG_BLE
    #define BLE_LOG(...)   Serial.print(__VA_ARGS__)
    #define BLE_LOGLN(...) Serial.println(__VA_ARGS__)
    #define BLE_LOGF(...)  Serial.printf(__VA_ARGS__)
#else
    #define BLE_LOG(...)
    #define BLE_LOGLN(...)
    #define BLE_LOGF(...)
#endif

static boolean doConnect = false;
static boolean connected = false;
static boolean doScan = false;
static std::string staticBuffer = "";

std::string targetDeviceName = "OBDLink CX"; // Target BLE device
BLEUUID serviceUUID_FFF0("FFF0"); 
BLEUUID rxUUID("FFF1");
BLEUUID txUUID("FFF2");

static BLEAdvertisedDevice *myDevice;

#if DEBUG_BLE
static void printFriendlyResponse(uint8_t *pData, size_t length)
{
    for (int i = 0; i < length; i++)
    {
        char recChar = (char)pData[i];
        if (recChar == '\f')
            BLE_LOG(F("\\f"));
        else if (recChar == '\n')
            BLE_LOG(F("\\n"));
        else if (recChar == '\r')
            BLE_LOG(F("\\r"));
        else if (recChar == '\t')
            BLE_LOG(F("\\t"));
        else if (recChar == '\v')
            BLE_LOG(F("\\v"));
        // convert spaces to underscore, easier to see in debug output
        else if (recChar == ' ')
            BLE_LOG(F("_"));
        // display regular printable
        else
            BLE_LOG(recChar);
    }
    BLE_LOGLN("");
}
#endif

static void notifyCallback(
    BLERemoteCharacteristic *pBLERemoteCharacteristic,
    uint8_t *pData,
    size_t length,
    bool isNotify)
{
#if DEBUG_BLE
    Serial.print("[DEBUG] ELM RESPONSE > ");
    printFriendlyResponse(pData, length);
#endif

    // Append everything we receive. (The old code tried to skip chunks whose
    // bytes matched the tail of the buffer to avoid "duplicates", but that
    // silently dropped legitimate repeated data — ELM framing is handled by the
    // '>' prompt downstream, so the correct Stream behaviour is to append.)
    staticBuffer.append((char*)pData, length);
}

class MyClientCallback : public BLEClientCallbacks
{

    void onConnect(BLEClient *pclient)
    {
        connected = true;
    }

    void onDisconnect(BLEClient *pclient)
    {
        connected = false;
    }
};

class MySecurity : public BLESecurityCallbacks
{

    uint32_t onPassKeyRequest()
    {
        return 123456;
    }
    void onPassKeyNotify(uint32_t pass_key)
    {
        BLE_LOGF("The passkey Notify number: %d", pass_key);
    }
    bool onConfirmPIN(uint32_t pass_key)
    {
        BLE_LOGF("The passkey YES/NO number: %d", pass_key);
        vTaskDelay(5000);
        return true;
    }
    bool onSecurityRequest()
    {
        BLE_LOGF("Security Request");
        return true;
    }
    void onAuthenticationComplete(esp_ble_auth_cmpl_t auth_cmpl)
    {
        if (auth_cmpl.success)
        {
            BLE_LOGF("remote BD_ADDR: ");
            BLE_LOGF("address type = %d ", auth_cmpl.addr_type);
        }
        BLE_LOGF("pair status = %s ", auth_cmpl.success ? "success" : "fail");
    }
};

class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks
{
    /**
     * Called for each advertising BLE server.
     */
    void onResult(BLEAdvertisedDevice advertisedDevice)
    {
        if (advertisedDevice.getName() == targetDeviceName)
        {
            BLE_LOG(targetDeviceName.c_str());
            BLE_LOGLN(" found.");
            BLEDevice::getScan()->stop();
            // Free any device captured on a previous scan before replacing it.
            if (myDevice != nullptr) {
                delete myDevice;
            }
            myDevice = new BLEAdvertisedDevice(advertisedDevice);
            doConnect = true;
            doScan = true;
        }
    }
};

// Reusable singleton callbacks. These used to be heap-allocated on every
// begin()/connect() and never freed, leaking memory on each 5-minute cycle.
static MyClientCallback clientCallback;
static MySecurity securityCallback;
static MyAdvertisedDeviceCallbacks advertisedDeviceCallback;

// Constructor

BLEClientSerial::BLEClientSerial()
{
    // nothing
}

// Destructor

BLEClientSerial::~BLEClientSerial(void)
{
    // clean up
}

// Begin bluetooth serial

bool BLEClientSerial::begin(char *localName)
{
    targetDeviceName = localName;

    // BLEDevice::init() must run exactly once for the lifetime of the program;
    // calling it on every cycle leaked stack/heap inside the BLE stack.
    static bool bleInitialized = false;
    if (!bleInitialized) {
        BLEDevice::init("");
        bleInitialized = true;
    }

    // Reset per-scan state and release any device left over from a prior scan.
    doConnect = false;
    connected = false;
    staticBuffer.clear();
    if (myDevice != nullptr) {
        delete myDevice;
        myDevice = nullptr;
    }

    BLEScan* pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(&advertisedDeviceCallback);
    pBLEScan->setInterval(1349);
    pBLEScan->setWindow(449);
    pBLEScan->setActiveScan(true);
    pBLEScan->start(5, false);   // blocking 5s scan; onResult() sets doConnect
    pBLEScan->clearResults();    // free the scan result cache

    // Only report success if the target adapter was actually discovered, so the
    // caller never proceeds to connect() with a null myDevice (a guaranteed crash).
    return doConnect && myDevice != nullptr;
}

int BLEClientSerial::available(void)
{
    // reply with data available
    return staticBuffer.length();
}

int BLEClientSerial::peek(void)
{
    // return first character available
    // but don't remove it from the buffer
    if ((staticBuffer.length() > 0))
    {
        uint8_t c = staticBuffer[0];
        return c;
    }
    else
        return -1;
}

bool BLEClientSerial::connect(void)
{
    return connect(15000); // Default 15 second timeout
}

bool BLEClientSerial::connect(unsigned long timeout_ms)
{
    unsigned long start_time = millis();

    // Defensive: begin() should already guarantee this, but never dereference null.
    if (myDevice == nullptr) {
        BLE_LOGLN("No device discovered to connect to");
        return false;
    }

    BLE_LOGLN("Forming a connection to ");
    BLE_LOGLN(myDevice->getAddress().toString().c_str());

    // Security parameters are global to the BLE stack — configure them once.
    static bool securityConfigured = false;
    if (!securityConfigured) {
        BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT);
        BLEDevice::setSecurityCallbacks(&securityCallback);

        BLESecurity security;   // applies params immediately; no need to keep it
        security.setKeySize();
        security.setStaticPIN(123456);
        security.setAuthenticationMode(ESP_LE_AUTH_BOND);
        security.setCapability(ESP_IO_CAP_NONE);
        securityConfigured = true;
    }

    BLEClient *pClient = BLEDevice::createClient();
    pClient->setClientCallbacks(&clientCallback);

    // Add timeout to the actual connection attempt
    BLE_LOGLN("Attempting BLE client connection...");
    unsigned long connect_start = millis();

    // Try to connect with timeout monitoring
    while (!pClient->connect(myDevice)) {
        if (millis() - connect_start > timeout_ms) {
            BLE_LOGLN("BLE connection timeout!");
            delete pClient;
            return false;
        }
        delay(100);
        BLE_LOG(".");
    }

    BLE_LOGLN("\nBLE client connected successfully!");

    // Check for overall timeout
    if (millis() - start_time > timeout_ms) {
        BLE_LOGLN("Overall connection setup timeout!");
        pClient->disconnect();
        delete pClient;
        return false;
    }

    std::map<std::string, BLERemoteService *> *pRemoteServices = pClient->getServices();
    if (pRemoteServices == nullptr)
    {
        BLE_LOGLN(" - No services");
        pClient->disconnect();
        delete pClient;
        return false;
    }

    BLERemoteService *pService = pClient->getService(serviceUUID_FFF0);
    if (pService)
    {
        BLE_LOGLN("[DEBUG] Service FFF0 found.");

        pRxCharacteristic = pService->getCharacteristic(rxUUID);
        if (!pRxCharacteristic) {
            BLE_LOGLN("[DEBUG] CHAR rxUUID NOT found.");
            pClient->disconnect();
            delete pClient;
            return false;
        }
        BLE_LOGLN("[DEBUG] CHAR rxUUID found.");
        BLE_LOG("[DEBUG] canNotify ");
        BLE_LOGLN(pRxCharacteristic->canNotify());

        pTxCharacteristic = pService->getCharacteristic(txUUID);
        if (!pTxCharacteristic) {
            BLE_LOGLN("[DEBUG] CHAR txUUID NOT found.");
            pClient->disconnect();
            delete pClient;
            return false;
        }
        BLE_LOGLN("[DEBUG] CHAR txUUID found.");
        BLE_LOG("[DEBUG] canWrite ");
        BLE_LOGLN(pTxCharacteristic->canWrite());

        // Check and setup Rx notification
        if (pRxCharacteristic->canNotify())
        {
            BLE_LOGLN("[DEBUG] RX subscribed");
            pRxCharacteristic->registerForNotify(notifyCallback, true);
        }

        // Store client reference for cleanup
        pBLEClient = pClient;
        connected = true;
        return true;
    }
    else
    {
        BLE_LOGLN("[DEBUG] Service FFF0 NOT found.");
        pClient->disconnect();
        delete pClient;
        return false;
    }
}

bool BLEClientSerial::isConnected(void)
{
    return connected;
}

int BLEClientSerial::read(void)
{   
    // read a character
    if ((staticBuffer.length() > 0))
    {
        uint8_t c = staticBuffer[0];
        staticBuffer.erase(0, 1); // remove it from the buffer
        return c;
    }
    else
        return -1;
}

size_t BLEClientSerial::write(uint8_t c)
{
    if (connected && pTxCharacteristic) {
        pTxCharacteristic->writeValue(c, true);
        delay(10); 
        return 1;
    }
    return 0;
}

size_t BLEClientSerial::write(const uint8_t *buffer, size_t size)
{   
    if (connected && pTxCharacteristic) {
        for (size_t i = 0; i < size; i++)
        {
            pTxCharacteristic->writeValue(buffer[i], false);
            delay(10);   // pace bytes so a slow adapter doesn't drop them
        }
        return size;
    }
    return 0;
}

void BLEClientSerial::flush()
{
    staticBuffer.clear();
}

void BLEClientSerial::end()
{
    if (connected && pBLEClient) {
        BLE_LOGLN("Ending BLE connection...");
        pBLEClient->disconnect();
        delete pBLEClient;
        pBLEClient = nullptr;
        connected = false;
    }

    // Release the advertised-device handle captured during scanning.
    if (myDevice != nullptr) {
        delete myDevice;
        myDevice = nullptr;
    }
}