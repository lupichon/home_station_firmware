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

    DEBUG_PRINTLN("--- Sensors ---");
    DEBUG_PRINT("Number of sensors: ");
    DEBUG_PRINTLN(sensorManager.count());

    DEBUG_PRINTLN("--- Communication ---");
    DEBUG_PRINTLN(bluetooth.isInitialized()
        ? "Bluetooth started. Device Name: " + String(deviceConfig.bleDeviceName)
        : "Bluetooth not started.");

    DEBUG_PRINTLN(wifi.isInitialized()
        ? "WiFi AP started. IP: " + WiFi.softAPIP().toString()
        : "WiFi AP not started.");

    DEBUG_PRINTLN(lorawan.isInitialized() ? "LoRaWAN used." : "LoRaWAN not used.");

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

    DEBUG_PRINTLN("--- Memory ---");
    DEBUG_PRINT("devEui: ");
    for (int i = 0; i < 8; i++) { DEBUG_PRINT(deviceConfig.devEui[i], HEX); if (i < 7) DEBUG_PRINT(":"); }
    DEBUG_PRINTLN();
    DEBUG_PRINT("appEui: ");
    for (int i = 0; i < 8; i++) { DEBUG_PRINT(deviceConfig.appEui[i], HEX); if (i < 7) DEBUG_PRINT(":"); }
    DEBUG_PRINTLN();
    DEBUG_PRINT("appKey: ");
    for (int i = 0; i < 16; i++) { DEBUG_PRINT(deviceConfig.appKey[i], HEX); if (i < 15) DEBUG_PRINT(":"); }
    DEBUG_PRINTLN();
    DEBUG_PRINT("bleDeviceName: ");      DEBUG_PRINTLN(deviceConfig.bleDeviceName);
    DEBUG_PRINT("serviceUUID: ");        DEBUG_PRINTLN(deviceConfig.serviceUUID);
    DEBUG_PRINT("characteristicUUID: "); DEBUG_PRINTLN(deviceConfig.characteristicUUID);
    DEBUG_PRINT("timeSyncUUID: ");       DEBUG_PRINTLN(deviceConfig.timeSyncUUID);
    DEBUG_PRINT("alarmTargetUUID: ");    DEBUG_PRINTLN(deviceConfig.alarmTargetUUID);
    DEBUG_PRINT("doorStateUUID: ");      DEBUG_PRINTLN(deviceConfig.doorStateUUID);
    DEBUG_PRINT("alarmArmed: ");         DEBUG_PRINTLN(deviceConfig.alarmArmed ? "true" : "false");
    DEBUG_PRINT("alarmTargetEpoch: ");   DEBUG_PRINTLN(deviceConfig.alarmTargetEpoch);
    DEBUG_PRINT("utcOffset: ");          DEBUG_PRINTLN(deviceConfig.utcOffset);
    DEBUG_PRINT("wifiControlUUID: ");    DEBUG_PRINTLN(deviceConfig.wifiControlUUID);
    DEBUG_PRINT("enabledSensorsMask: "); DEBUG_PRINTLN(deviceConfig.enabledSensorsMask, BIN);
    DEBUG_PRINT("enabledCommsMask: ");   DEBUG_PRINTLN(deviceConfig.enabledCommsMask, BIN);
    DEBUG_PRINT("altitude: ");           DEBUG_PRINTLN(deviceConfig.altitudeM);
    DEBUG_PRINT("Sound threshold raw: ");DEBUG_PRINTLN(deviceConfig.soundThresholdRaw);
    DEBUG_PRINT("Pressure sea level: "); DEBUG_PRINTLN(deviceConfig.pressureAtSeaLevel);

    DEBUG_PRINTLN("--- LoRaWAN Region ---");
    #if defined(CFG_eu868)
    DEBUG_PRINTLN("Region: EU868");
    #elif defined(CFG_us915)
    DEBUG_PRINTLN("Region: US915");
    #else
    DEBUG_PRINTLN("Region: unknown");
    #endif

    DEBUG_PRINTLN("--- AES ---");
    for (int i = 0; i < 16; i++) { DEBUG_PRINT(deviceConfig.aesKey[i], HEX); if (i < 15) DEBUG_PRINT(":"); }
    DEBUG_PRINTLN("========================================");
}

#endif // DEBUG_ENABLE