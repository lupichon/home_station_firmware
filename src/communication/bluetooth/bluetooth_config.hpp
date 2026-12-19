/**
 * @file    bluetooth_config.hpp
 * @brief   Bluetooth characteristic, scan and incoming event definitions.
 * @author  Lucas Pichon
 * @date    2026-12-18
 * 
 */

#pragma once

#include <Arduino.h>
#include <BLECharacteristic.h>
#include <stdint.h>
#include <type_traits>

/**
 * @brief   Bluetooth characteristic configuration structure.
 * @details Contains the UUID, properties, and the associated BLE characteristic pointer.
 */
struct BluetoothCharacteristicConfig
{
    String uuid;
    uint32_t properties;
    BLECharacteristic* characteristic = nullptr;
};

/**
 * @brief   Bluetooth event structure.
 * @details A write has a UUID and value; an advertisement carries a service UUID.
 */
struct BluetoothEvent
{
    enum class Type : uint8_t { Write, Advertisement };
    static constexpr size_t MAX_VALUE_SIZE = 64;
    static constexpr size_t QUEUE_CAPACITY = 32;

    Type type;
    char uuid[37];
    uint8_t value[MAX_VALUE_SIZE];
    size_t length;
    uint32_t receivedAtMs;
};

// Ensure that BluetoothEvent is safe to copy into a FreeRTOS queue.
static_assert(std::is_trivially_copyable<BluetoothEvent>::value, "Bluetooth events must be safe to copy into a FreeRTOS queue");
