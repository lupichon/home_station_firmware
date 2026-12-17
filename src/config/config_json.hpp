/**
 * @file    config_json.hpp
 * @brief   Conversion between DeviceConfig and its JSON representation, with validation.
 * @author  Lucas Pichon
 * @date    2026-11-16
 */

#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "device_config.hpp"
#include "../utils/hex.hpp"

/**
 * @brief Write every field of a configuration into a JSON document.
 */
inline void configToJson(const DeviceConfig& config, JsonDocument& doc)
{
    doc["utcOffset"]          = static_cast<int>(config.utcOffset);
    doc["altitudeM"]          = static_cast<int>(config.altitudeM);
    doc["enabledSensorsMask"] = static_cast<unsigned int>(config.enabledSensorsMask);
    doc["enabledCommsMask"]   = static_cast<unsigned int>(config.enabledCommsMask);
    doc["pressureAtSeaLevel"] = config.pressureAtSeaLevel;
    doc["soundThresholdRaw"]  = static_cast<unsigned int>(config.soundThresholdRaw);
    doc["doorAlertDelaySeconds"] = static_cast<unsigned int>(config.doorAlertDelaySeconds);
    doc["motionEventThreshold"]     = config.motionEventThreshold;
    doc["obstacleEventThreshold"]   = config.obstacleEventThreshold;
    doc["vibrationEventThreshold"]  = config.vibrationEventThreshold;
    doc["doorOpenEventThreshold"]   = config.doorOpenEventThreshold;
    doc["soundDurationThresholdMs"] = config.soundDurationThresholdMs;
    doc["lorawanUplinkIntervalMinutes"] = config.lorawanUplinkIntervalMinutes;

    doc["devEui"] = bytesToHex(config.devEui, sizeof(config.devEui));
    doc["appEui"] = bytesToHex(config.appEui, sizeof(config.appEui));
    doc["appKey"] = bytesToHex(config.appKey, sizeof(config.appKey));

    doc["bleDeviceName"]      = config.bleDeviceName;
    doc["serviceUUID"]        = config.serviceUUID;
    doc["characteristicUUID"] = config.characteristicUUID;
    doc["timeSyncUUID"]       = config.timeSyncUUID;
    doc["alarmTargetUUID"]    = config.alarmTargetUUID;
    doc["wifiControlUUID"]    = config.wifiControlUUID;
    doc["doorOpenUUID"]       = config.doorOpenUUID;

    doc["wifiApSSID"]     = config.wifiApSSID;
    doc["wifiApPassword"] = config.wifiApPassword;

    doc["aesKey"] = bytesToHex(config.aesKey, sizeof(config.aesKey));
}

/**
 * @brief Validate a JSON configuration and apply it to a DeviceConfig.
 *
 * All fields written by configToJson are required and must have valid types.
 * The configuration is left untouched if validation fails.
 *
 * @param json   JSON object submitted by the client.
 * @param config Configuration to update.
 * @return An empty string on success, otherwise the description of the first error.
 */
inline String configFromJson(JsonVariantConst json, DeviceConfig& config)
{
    JsonVariantConst utcOffset                  = json["utcOffset"];
    JsonVariantConst altitudeM                  = json["altitudeM"];
    JsonVariantConst enabledSensorsMask         = json["enabledSensorsMask"];
    JsonVariantConst enabledCommsMask           = json["enabledCommsMask"];
    JsonVariantConst pressureAtSeaLevel         = json["pressureAtSeaLevel"];
    JsonVariantConst soundThresholdRaw          = json["soundThresholdRaw"];
    JsonVariantConst doorAlertDelay             = json["doorAlertDelaySeconds"];
    JsonVariantConst motionEventThreshold       = json["motionEventThreshold"];
    JsonVariantConst obstacleEventThreshold     = json["obstacleEventThreshold"];
    JsonVariantConst vibrationEventThreshold    = json["vibrationEventThreshold"];
    JsonVariantConst doorOpenEventThreshold     = json["doorOpenEventThreshold"];
    JsonVariantConst soundDurationThresholdMs   = json["soundDurationThresholdMs"];
    JsonVariantConst lorawanUplinkIntervalMinutes = json["lorawanUplinkIntervalMinutes"];
    JsonVariantConst devEui                     = json["devEui"];
    JsonVariantConst appEui                     = json["appEui"];
    JsonVariantConst appKey                     = json["appKey"];
    JsonVariantConst bleDeviceName              = json["bleDeviceName"];
    JsonVariantConst serviceUUID                = json["serviceUUID"];
    JsonVariantConst characteristicUUID         = json["characteristicUUID"];
    JsonVariantConst timeSyncUUID               = json["timeSyncUUID"];
    JsonVariantConst alarmTargetUUID            = json["alarmTargetUUID"];
    JsonVariantConst wifiControlUUID            = json["wifiControlUUID"];
    JsonVariantConst doorOpenUUID               = json["doorOpenUUID"];
    JsonVariantConst wifiApSSID                 = json["wifiApSSID"];
    JsonVariantConst wifiApPassword             = json["wifiApPassword"];
    JsonVariantConst aesKey                     = json["aesKey"];

    if (!utcOffset.is<int8_t>() || utcOffset.as<int8_t>() < -12 || utcOffset.as<int8_t>() > 14) return "utcOffset out of range";
    if (!altitudeM.is<int16_t>() || altitudeM.as<int16_t>() < -500 || altitudeM.as<int16_t>() > 9000) return "altitudeM out of range";
    if (!enabledSensorsMask.is<uint16_t>()) return "enabledSensorsMask out of range";
    if (!enabledCommsMask.is<uint8_t>()) return "enabledCommsMask out of range";
    if (!pressureAtSeaLevel.is<bool>()) return "pressureAtSeaLevel must be a boolean";
    if (!soundThresholdRaw.is<uint16_t>() || soundThresholdRaw.as<uint16_t>() > 4095) return "soundThresholdRaw out of range";
    if (!doorAlertDelay.is<uint16_t>() || doorAlertDelay.as<uint16_t>() == 0) return "doorAlertDelaySeconds out of range";
    if (!motionEventThreshold.is<uint16_t>() || motionEventThreshold.as<uint16_t>() == 0) return "motionEventThreshold out of range";
    if (!obstacleEventThreshold.is<uint16_t>() || obstacleEventThreshold.as<uint16_t>() == 0) return "obstacleEventThreshold out of range";
    if (!vibrationEventThreshold.is<uint16_t>() || vibrationEventThreshold.as<uint16_t>() == 0) return "vibrationEventThreshold out of range";
    if (!doorOpenEventThreshold.is<uint16_t>() || doorOpenEventThreshold.as<uint16_t>() == 0) return "doorOpenEventThreshold out of range";
    if (!soundDurationThresholdMs.is<uint16_t>() || soundDurationThresholdMs.as<uint16_t>() == 0) return "soundDurationThresholdMs out of range";
    if (!lorawanUplinkIntervalMinutes.is<uint16_t>() || lorawanUplinkIntervalMinutes.as<uint16_t>() < 1 || lorawanUplinkIntervalMinutes.as<uint16_t>() > 720) return "lorawanUplinkIntervalMinutes out of range";
    if (!devEui.is<const char*>() || !isHexString(devEui.as<String>(), 16)) return "devEui must be 16 hex characters";
    if (!appEui.is<const char*>() || !isHexString(appEui.as<String>(), 16)) return "appEui must be 16 hex characters";
    if (!appKey.is<const char*>() || !isHexString(appKey.as<String>(), 32)) return "appKey must be 32 hex characters";
    if (!bleDeviceName.is<const char*>() || bleDeviceName.as<String>().length() == 0) return "bleDeviceName cannot be empty";

    if (!serviceUUID.is<const char*>() || serviceUUID.as<String>().length() == 0 ||
        !characteristicUUID.is<const char*>() || characteristicUUID.as<String>().length() == 0 ||
        !timeSyncUUID.is<const char*>() || timeSyncUUID.as<String>().length() == 0 ||
        !alarmTargetUUID.is<const char*>() || alarmTargetUUID.as<String>().length() == 0 ||
        !wifiControlUUID.is<const char*>() || wifiControlUUID.as<String>().length() == 0 ||
        !doorOpenUUID.is<const char*>() || doorOpenUUID.as<String>().length() == 0)
    {
        return "Bluetooth UUID fields cannot be empty";
    }

    if (!wifiApSSID.is<const char*>() || wifiApSSID.as<String>().length() == 0) return "wifiApSSID cannot be empty";
    if (!wifiApPassword.is<const char*>() || wifiApPassword.as<String>().length() == 0) return "wifiApPassword cannot be empty";
    if (!aesKey.is<const char*>() || !isHexString(aesKey.as<String>(), 32)) return "aesKey must be 32 hex characters";

    config.utcOffset                = utcOffset.as<int8_t>();
    config.altitudeM                = altitudeM.as<int16_t>();
    config.enabledSensorsMask       = enabledSensorsMask.as<uint16_t>();
    config.enabledCommsMask         = enabledCommsMask.as<uint8_t>();
    config.pressureAtSeaLevel       = pressureAtSeaLevel.as<bool>();
    config.soundThresholdRaw        = soundThresholdRaw.as<uint16_t>();
    config.doorAlertDelaySeconds    = doorAlertDelay.as<uint16_t>();
    config.motionEventThreshold     = motionEventThreshold.as<uint16_t>();
    config.obstacleEventThreshold   = obstacleEventThreshold.as<uint16_t>();
    config.vibrationEventThreshold  = vibrationEventThreshold.as<uint16_t>();
    config.doorOpenEventThreshold   = doorOpenEventThreshold.as<uint16_t>();
    config.soundDurationThresholdMs = soundDurationThresholdMs.as<uint16_t>();
    config.lorawanUplinkIntervalMinutes = lorawanUplinkIntervalMinutes.as<uint16_t>();

    hexToBytes(devEui.as<const char*>(), config.devEui, sizeof(config.devEui));
    hexToBytes(appEui.as<const char*>(), config.appEui, sizeof(config.appEui));
    hexToBytes(appKey.as<const char*>(), config.appKey, sizeof(config.appKey));
    hexToBytes(aesKey.as<const char*>(), config.aesKey, sizeof(config.aesKey));

    config.bleDeviceName      = bleDeviceName.as<String>();
    config.serviceUUID        = serviceUUID.as<String>();
    config.characteristicUUID = characteristicUUID.as<String>();
    config.timeSyncUUID       = timeSyncUUID.as<String>();
    config.alarmTargetUUID    = alarmTargetUUID.as<String>();
    config.wifiControlUUID    = wifiControlUUID.as<String>();
    config.doorOpenUUID       = doorOpenUUID.as<String>();
    config.wifiApSSID         = wifiApSSID.as<String>();
    config.wifiApPassword     = wifiApPassword.as<String>();

    return String();
}
