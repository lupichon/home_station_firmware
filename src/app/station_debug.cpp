/**
 * @file    station_debug.cpp
 * @brief   Debug information printed on Serial at startup (DEBUG_ENABLE only).
 * @author  Lucas Pichon
 * @date    2026-11-16
 */

#include "station.hpp"
#include "../utils/debug.hpp"

#if DEBUG_ENABLE

#include <Wire.h>
#include <WiFi.h>

#include "firmware_version.hpp"

void Station::printDebugInfo()
{
    DEBUG_PRINTLN("========  HomeStation Firmware  ========");

    DEBUG_PRINTLN("--- Firmware Version ---");
    DEBUG_PRINTLN(FIRMWARE_VERSION_STRING);
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("--- Time ---");
    DEBUG_PRINT("UTC offset (hours): "); DEBUG_PRINTLN(static_cast<int>(deviceConfig.utcOffset));
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("--- Alarm ---");
    DEBUG_PRINT("Armed: ");        DEBUG_PRINTLN(deviceConfig.alarmArmed ? "true" : "false");
    DEBUG_PRINT("Target epoch: "); DEBUG_PRINTLN(deviceConfig.alarmTargetEpoch);
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("--- Sensors ---");
    DEBUG_PRINT("Number of sensors: ");               DEBUG_PRINTLN(sensorManager.count());
    DEBUG_PRINT("Enabled sensors mask: ");            DEBUG_PRINTLN(deviceConfig.enabledSensorsMask, BIN);
    DEBUG_PRINT("Sound threshold (raw): ");           DEBUG_PRINTLN(deviceConfig.soundThresholdRaw);
    DEBUG_PRINT("Door alert delay (seconds): ");      DEBUG_PRINTLN(deviceConfig.doorAlertDelaySeconds);
    DEBUG_PRINT("Motion event threshold: ");          DEBUG_PRINTLN(deviceConfig.motionEventThreshold);
    DEBUG_PRINT("Obstacle event threshold: ");        DEBUG_PRINTLN(deviceConfig.obstacleEventThreshold);
    DEBUG_PRINT("Vibration event threshold: ");       DEBUG_PRINTLN(deviceConfig.vibrationEventThreshold);
    DEBUG_PRINT("Door open event threshold: ");       DEBUG_PRINTLN(deviceConfig.doorOpenEventThreshold);
    DEBUG_PRINT("Sound duration threshold (ms): ");   DEBUG_PRINTLN(deviceConfig.soundDurationThresholdMs);
    DEBUG_PRINT("Pressure adjusted to sea level: ");  DEBUG_PRINTLN(deviceConfig.pressureAtSeaLevel ? "true" : "false");
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("--- Location ---");
    DEBUG_PRINT("Altitude (m): "); DEBUG_PRINTLN(deviceConfig.altitudeM);
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("--- Communication ---");
    DEBUG_PRINT("Enabled communications mask: "); DEBUG_PRINTLN(deviceConfig.enabledCommsMask, BIN);
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("--- LoRaWAN ---");
    DEBUG_PRINTLN(lorawan.isInitialized() ? "Status: initialized" : "Status: not initialized");
    DEBUG_PRINT("devEui: ");
    for (int i = 0; i < 8; i++) { DEBUG_PRINTF("%02X", static_cast<unsigned int>(deviceConfig.devEui[i])); if (i < 7) DEBUG_PRINT(":"); }
    DEBUG_PRINTLN();
    DEBUG_PRINT("appEui: ");
    for (int i = 0; i < 8; i++) { DEBUG_PRINTF("%02X", static_cast<unsigned int>(deviceConfig.appEui[i])); if (i < 7) DEBUG_PRINT(":"); }
    DEBUG_PRINTLN();
    DEBUG_PRINT("appKey: ");
    for (int i = 0; i < 16; i++) { DEBUG_PRINTF("%02X", static_cast<unsigned int>(deviceConfig.appKey[i])); if (i < 15) DEBUG_PRINT(":"); }
    DEBUG_PRINTLN();
    DEBUG_PRINT("Uplink interval (minutes): "); DEBUG_PRINTLN(deviceConfig.lorawanUplinkIntervalMinutes);
    #if defined(CFG_eu868)
    DEBUG_PRINTLN("Region: EU868");
    #elif defined(CFG_us915)
    DEBUG_PRINTLN("Region: US915");
    #else
    DEBUG_PRINTLN("Region: unknown");
    #endif
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("--- Bluetooth ---");
    DEBUG_PRINTLN(bluetooth.isInitialized() ? "Status: initialized" : "Status: not initialized");
    DEBUG_PRINT("Device name: ");         DEBUG_PRINTLN(deviceConfig.bleDeviceName);
    DEBUG_PRINT("Service UUID: ");        DEBUG_PRINTLN(deviceConfig.serviceUUID);
    DEBUG_PRINT("Characteristic UUID: "); DEBUG_PRINTLN(deviceConfig.characteristicUUID);
    DEBUG_PRINT("Time sync UUID: ");      DEBUG_PRINTLN(deviceConfig.timeSyncUUID);
    DEBUG_PRINT("Alarm target UUID: ");   DEBUG_PRINTLN(deviceConfig.alarmTargetUUID);
    DEBUG_PRINT("WiFi control UUID: ");   DEBUG_PRINTLN(deviceConfig.wifiControlUUID);
    DEBUG_PRINT("Door open UUID: ");      DEBUG_PRINTLN(deviceConfig.doorOpenUUID);
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("--- WiFi AP ---");
    DEBUG_PRINTLN(wifi.isInitialized() ? "Status: initialized" : "Status: not initialized");
    if (wifi.isInitialized())
    {
        DEBUG_PRINT("IP: "); DEBUG_PRINTLN(WiFi.softAPIP().toString());
    }
    DEBUG_PRINT("SSID: "); DEBUG_PRINTLN(deviceConfig.wifiApSSID);
    DEBUG_PRINT("Password: "); DEBUG_PRINTLN(deviceConfig.wifiApPassword);
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("--- Crypto ---");
    DEBUG_PRINT("AES key: ");
    for (int i = 0; i < 16; i++) { DEBUG_PRINTF("%02X", static_cast<unsigned int>(deviceConfig.aesKey[i])); if (i < 15) DEBUG_PRINT(":"); }
    DEBUG_PRINTLN();
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("--- I2C Scan ---");
    for (uint8_t addr = 1; addr < 127; addr++)
    {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0)
        {
            DEBUG_PRINT("(I2C) Found peripheral at 0x");
            DEBUG_PRINTLN(addr, HEX);
        }
    }
    DEBUG_PRINTLN();

    DEBUG_PRINTLN("========================================");
}

#endif // DEBUG_ENABLE