// Minimal BLE GATT service: one characteristic that notifies a JSON blob
// per completed measurement. Uses the ESP32 Arduino core's built-in BLE
// stack (BLEDevice.h), no extra lib_deps needed.
#pragma once
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

class BLETransport {
public:
    // Locally-administered random UUIDs -- fine for a hobby project;
    // regenerate if you ever want to avoid colliding with another DIY
    // build's characteristic on the same network.
    static constexpr const char *SERVICE_UUID = "b7e4a000-0001-4a6e-9c1e-8f2b6c9a10e1";
    static constexpr const char *CHAR_UUID    = "b7e4a000-0002-4a6e-9c1e-8f2b6c9a10e1";

    void begin(const char *deviceName) {
        BLEDevice::init(deviceName);
        BLEServer *server = BLEDevice::createServer();
        service_ = server->createService(SERVICE_UUID);

        characteristic_ = service_->createCharacteristic(
            CHAR_UUID,
            BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
        characteristic_->addDescriptor(new BLE2902());

        service_->start();
        BLEDevice::getAdvertising()->addServiceUUID(SERVICE_UUID);
        BLEDevice::getAdvertising()->start();
    }

    void sendJson(const String &json) {
        characteristic_->setValue(json.c_str());
        characteristic_->notify();
    }

private:
    BLEServer *server_ = nullptr;
    BLEService *service_ = nullptr;
    BLECharacteristic *characteristic_ = nullptr;
};
