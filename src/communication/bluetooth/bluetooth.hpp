/**
 * @file    bluetooth.hpp
 * @brief   Bluetooth communication interface for the HomeStation device.
 * @author  Lucas Pichon
 * @date    2026-07-25
 */

#pragma once

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <atomic>
#include <vector>

#include "../communication.hpp"
#include "bluetooth_config.hpp"

// ============================================================
// BluetoothCommunication class definition
// ============================================================

class BluetoothCommunication : public Communication, public BLEServerCallbacks, public BLECharacteristicCallbacks, public BLEAdvertisedDeviceCallbacks
{
    // ── Private members ───────────────────────────────────────────────────
    private:
        String deviceName;          // Bluetooth device name
        String serviceUUID;         // Bluetooth service UUID

        std::vector<BluetoothCharacteristicConfig>* characteristics = nullptr;

        QueueHandle_t events = nullptr;   // FreeRTOS queue for incoming Bluetooth events
        std::atomic<uint32_t> droppedEvents{0};

        BLEServer* server;      // Pointer to the BLE server
        BLEService* service;    // Pointer to the BLE service

        /**
         * @brief Enqueue an incoming Bluetooth event into the FreeRTOS queue.
         * @param event The Bluetooth event to enqueue.
         * @return true if the event was queued, false if the queue is unavailable or full.
         */
        bool enqueueEvent(const BluetoothEvent& event);

    // ── Public interface ────────────────────────────────────────────────────
    public:
        /**
         * @brief Constructor for BluetoothCommunication.
         */
        BluetoothCommunication();

        /**
         * @brief Configure the BLE communication parameters before initialization.
         * @param deviceName         BLE device name.
         * @param serviceUUID        BLE service UUID.
         * @param characteristics Characteristic definitions, kept alive by the caller.
         */
        void configure(const String& deviceName, const String& serviceUUID,
                       std::vector<BluetoothCharacteristicConfig>& characteristics);

        /**
         * @brief Initialize the Bluetooth communication.
         * @return true if initialization was successful, false otherwise.
         */
        bool begin() override;

        /**
         * @brief Send data over Bluetooth.
         * @param characteristic Target characteristic configuration.
         * @param data Pointer to the data buffer.
         * @param dataSize Size of the data to send.
         * @return true if data was sent successfully, false otherwise.
         */
        bool send(const BluetoothCharacteristicConfig& characteristic, uint8_t* data, size_t dataSize);

        /**
         * @brief Check if there is a connected Bluetooth client.
         * @return true if a client is connected, false otherwise.
         */
        bool hasConnectedClient() const;

        /**
         * @brief Clear the results of the last BLE scan.
         */
        void clearScanResults();

        /** @brief Remove one incoming event from the queue, without waiting. */
        bool receiveEvent(BluetoothEvent& event);

        /** @brief Get and clear the count of events rejected because the queue was full. */
        uint32_t consumeDroppedEvents();

        void onConnect(BLEServer* server) override;
        void onDisconnect(BLEServer* server) override;
        void onWrite(BLECharacteristic* characteristic) override;
        void onResult(BLEAdvertisedDevice advertisedDevice) override;
};

// ============================================================
// implementations of BluetoothCommunication methods
// ============================================================

// ─────────────────────────────────────────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────────────────────────────────────────

inline BluetoothCommunication::BluetoothCommunication()
    :
      server(nullptr),
      service(nullptr),
      Communication()
{

}

// ─────────────────────────────────────────────────────────────────────────────
// Configuration
// ─────────────────────────────────────────────────────────────────────────────

inline void BluetoothCommunication::configure(const String& deviceName, const String& serviceUUID,
                                               std::vector<BluetoothCharacteristicConfig>& characteristics)
{
    // Store the provided configuration parameters
    this->deviceName = deviceName;
    this->serviceUUID = serviceUUID;
    this->characteristics = &characteristics;
}

// ─────────────────────────────────────────────────────────────────────────────
// Initialization
// ─────────────────────────────────────────────────────────────────────────────

inline bool BluetoothCommunication::begin()
{
    if (!characteristics)
    {
        Serial.println("Bluetooth: characteristics not configured");
        return false;
    }
    // Initialize the BLE device
    BLEDevice::init(deviceName.c_str());
    
    // Create the BLE server
    server = BLEDevice::createServer();
    if (server == nullptr) return false;

    // Create the BLE service 
    service = server->createService(BLEUUID(serviceUUID.c_str()));
    if (service == nullptr) return false;

    // Set the server callbacks to handle client connections and disconnections
    server->setCallbacks(this);

    for (auto& config : *characteristics)
    {
        config.characteristic = service->createCharacteristic(BLEUUID(config.uuid.c_str()), config.properties);
        if (!config.characteristic) return false;
        if (config.properties & BLECharacteristic::PROPERTY_NOTIFY) config.characteristic->addDescriptor(new BLE2902());
        if (config.properties & BLECharacteristic::PROPERTY_WRITE) config.characteristic->setCallbacks(this);
    }

    events = xQueueCreate(BluetoothEvent::QUEUE_CAPACITY, sizeof(BluetoothEvent));
    if (!events)
    {
        Serial.println("Bluetooth: unable to create event queue");
        return false;
    }

    // Start the BLE service
    service->start();

    // Start advertising the BLE service
    BLEAdvertising* advertising = BLEDevice::getAdvertising();
    advertising->addServiceUUID(BLEUUID(serviceUUID.c_str()));
    advertising->setScanResponse(true);
    advertising->setMinPreferred(0x06);
    advertising->setMinPreferred(0x12);
    BLEDevice::startAdvertising();

    // Configure and start the BLE scan to detect advertised devices
    BLEScan* scan = BLEDevice::getScan();
    scan->setAdvertisedDeviceCallbacks(this, true); // Set this class as the callback handler for advertised devices (onResult)
    scan->setActiveScan(false);                     // Disable active scanning, only listen for advertising packets
    scan->setInterval(100);                         // Set the scan interval (time between scan windows)  
    scan->setWindow(99);                            // Set the scan window (duration of each scan)
    scan->start(0, nullptr, false);                 // Start scanning indefinitely without a callback on completion and without stopping automatically

    initialized = true;
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Data Transmission
// ─────────────────────────────────────────────────────────────────────────────

inline bool BluetoothCommunication::send(const BluetoothCharacteristicConfig& characteristic, uint8_t* data, size_t dataSize)
{
    // Check if the Bluetooth communication is initialized and the data is valid
    if (!initialized || !characteristic.characteristic || data == nullptr || dataSize == 0)
    {
        return false;
    }

    characteristic.characteristic->setValue(data, dataSize);
    if (characteristic.properties & BLECharacteristic::PROPERTY_NOTIFY) characteristic.characteristic->notify();
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Client Connection Check
// ─────────────────────────────────────────────────────────────────────────────

inline bool BluetoothCommunication::hasConnectedClient() const
{
    if (!initialized || server == nullptr)
    {
        return false;
    }

    // Check if there is at least one connected client
    return server->getConnectedCount() > 0;
}

inline void BluetoothCommunication::clearScanResults()
{
    if (initialized) BLEDevice::getScan()->clearResults();
}

// ─────────────────────────────────────────────────────────────────────────────
// Incoming event queue
// ─────────────────────────────────────────────────────────────────────────────

inline bool BluetoothCommunication::receiveEvent(BluetoothEvent& event)
{
    // Attempt to receive an event from the queue without blocking
    return events && xQueueReceive(events, &event, 0) == pdTRUE;
}

inline uint32_t BluetoothCommunication::consumeDroppedEvents()
{
    return droppedEvents.exchange(0, std::memory_order_relaxed);
}

inline bool BluetoothCommunication::enqueueEvent(const BluetoothEvent& event)
{
    // Attempt to enqueue an event into the queue without blocking
    if (events && xQueueSend(events, &event, 0) == pdTRUE) return true;
    droppedEvents.fetch_add(1, std::memory_order_relaxed);
    return false;
}


// ─────────────────────────────────────────────────────────────────────────────
// BLE Server Callbacks
// ─────────────────────────────────────────────────────────────────────────────

inline void BluetoothCommunication::onConnect(BLEServer* server)
{
    // Handle client connection
    BLEServerCallbacks::onConnect(server);
}

inline void BluetoothCommunication::onDisconnect(BLEServer* server)
{
    // Handle client disconnection and restart advertising
    BLEServerCallbacks::onDisconnect(server);
    BLEDevice::startAdvertising(); 
}

inline void BluetoothCommunication::onWrite(BLECharacteristic* characteristic)
{
    const auto value = characteristic->getValue();
    if (value.length() > BluetoothEvent::MAX_VALUE_SIZE)
    {
        Serial.println("Bluetooth: write value too long");
        return;
    }
    BluetoothEvent event{};
    event.type = BluetoothEvent::Type::Write;
    const auto uuid = characteristic->getUUID().toString();
    if (uuid.length() >= sizeof(event.uuid))
    {
        Serial.println("Bluetooth: characteristic UUID too long");
        return;
    }
    memcpy(event.uuid, uuid.c_str(), uuid.length() + 1);
    event.length = value.length();
    event.receivedAtMs = millis();
    memcpy(event.value, value.c_str(), event.length);
    enqueueEvent(event);
}

inline void BluetoothCommunication::onResult(BLEAdvertisedDevice advertisedDevice)
{
    const uint32_t receivedAtMs = millis();
    const int count = advertisedDevice.getServiceUUIDCount();
    for (int i = 0; i < count; ++i)
    {
        BluetoothEvent event{};
        event.type = BluetoothEvent::Type::Advertisement;
        const auto uuid = advertisedDevice.getServiceUUID(i).toString();
        if (uuid.length() >= sizeof(event.uuid))
        {
            Serial.println("Bluetooth: service UUID too long");
            continue;
        }
        memcpy(event.uuid, uuid.c_str(), uuid.length() + 1);
        event.receivedAtMs = receivedAtMs;
        enqueueEvent(event);
    }
}