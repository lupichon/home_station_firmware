/**
 * @file    station_callbacks.cpp
 * @brief   Callbacks wiring the modules together (Alarm, WiFi, Bluetooth, LoRaWAN).
 * @author  Lucas Pichon
 * @date    2026-11-16
 */

#include "station.hpp"

#include "firmware_version.hpp"
#include "utils/helpers.hpp"
#include "utils/json_fields.hpp"

// Set up the callback for the alarm manager to persist changes
void Station::setAlarmManagerCallbacks()
{
    alarmManager.onAlarmChanged([this](bool armed, uint32_t targetEpoch)
    {
        configManager.saveAlarm(armed, targetEpoch);
        DEBUG_PRINTLN("Alarm changed: armed=" + String(armed) + ", targetEpoch=" + String(targetEpoch));
    });
}

// Set up the callbacks for WiFi communication to handle configuration saving and sensor information requests
void Station::setWifiCallbacks()
{
    wifi.setSensorInfoProvider([this]() -> String
    {
        String json = "[";
        for (size_t i = 0; i < sensorManager.count(); i++)
        {
            if (i > 0) json += ",";
            json += "\"" + String(sensorManager.at(i).getName()) + "\"";
        }
        json += "]";
        return json;
    });


    configApi.setOnSaved([this](const DeviceConfig& newDeviceConfig)
    {
        configManager.save(newDeviceConfig);
        scheduleReboot(300);
        DEBUG_PRINTLN("Device configuration updated.");
    });

    updateApi.setOnStart([this](bool success, const String& filename)
    {
        handleWatchdog();
        updateResultLedActive = false;
        if (!success)
        {
            updateResultSuccess = false;
            updateResultAtMs = millis();
            updateResultLedActive = true;
        }

        DEBUG_PRINTLN("Update started: success=" + String(success) + ", filename=" + filename);
    });
    updateApi.setOnProgress([this](bool success, size_t bytesWritten)
    {
        handleWatchdog();
        if (!success)
        {
            updateResultSuccess = false;
            updateResultAtMs = millis();

            updateResultLedActive = true;
        }

        DEBUG_PRINTLN("Update progress: success=" + String(success) + ", bytesWritten=" + String(bytesWritten));
    });
    updateApi.setOnEnd([this](bool success)
    {
        handleWatchdog();
        if (!success)
        {
            updateResultSuccess = false;
            updateResultAtMs = millis();

            updateResultLedActive = true;
        }

        DEBUG_PRINTLN("Update ended: success=" + String(success));
    });
    updateApi.setOnFinished([this](bool success) 
    { 
        handleWatchdog();

        updateResultSuccess = success;
        updateResultAtMs = millis();

        updateResultLedActive = true;

        if(success)
        {
            updateResultSoundPending = true;
            scheduleReboot(500); 
        }
        DEBUG_PRINTLN("Update finished: success=" + String(success));
    });
    updateApi.setOnUploadAborted([this]()
    {
        handleWatchdog();

        updateResultSuccess = false;
        updateResultAtMs = millis();

        updateResultLedActive = true;

        DEBUG_PRINTLN("Update aborted.");
    });

    wifi.addRoutes([this](WebServer& server) { configApi.install(server); });
    wifi.addRoutes([this](WebServer& server) { updateApi.install(server); });

    wifi.setMeasurementProvider([this]() -> String
    {
        String json = "{";
        json += "\"timestamp\":" + String(measurement.timestamp)   + ",";
        json += floatField("temperature", measurement.temperature) + ",";
        json += floatField("humidity",    measurement.humidity)    + ",";
        json += floatField("luminosity",  measurement.luminosity)  + ",";
        json += floatField("pressure",    measurement.pressure)    + ",";
        json += intField("co2",           measurement.co2)         + ",";
        json += intField("gasRaw",        measurement.gasRaw)      + ",";
        json += intField("vocIndex",      measurement.vocIndex)    + ",";
        json += intField("noxIndex",      measurement.noxIndex)    + ",";
        json += boolField("motion",       measurement.motion)      + ",";
        json += boolField("sound",        measurement.sound)       + ",";
        json += boolField("obstacle",     measurement.obstacle)    + ",";
        json += boolField("vibration",    measurement.vibration)   + ",";
        json += boolField("doorOpen",     measurement.doorOpen);
        json += "}";

        DEBUG_PRINTLN("Value sent over WiFi : " + json);

        return json;
    });

    wifi.setStatusProvider([this]() -> String
    {
        String json = "{";

        // --- System ---
        json += "\"system\":{";
        json += "\"uptimeMs\":" + String(millis()) + ",";
        json += "\"firmwareVersion\":\"" + String(FIRMWARE_VERSION_STRING) + "\",";
        json += "\"resetReason\":\"" + getResetReasonString() + "\",";
        json += "\"chipModel\":\"" + String(ESP.getChipModel()) + "\",";
        json += "\"chipRevision\":" + String(ESP.getChipRevision()) + ",";
        json += "\"chipCores\":" + String(ESP.getChipCores()) + ",";
        json += "\"cpuFreqMHz\":" + String(ESP.getCpuFreqMHz()) + ",";
        json += "\"sdkVersion\":\"" + String(ESP.getSdkVersion()) + "\"";
        json += "},";

        // --- Memory ---
        json += "\"memory\":{";
        json += "\"freeHeap\":" + String(ESP.getFreeHeap()) + ",";
        json += "\"heapSize\":" + String(ESP.getHeapSize()) + ",";
        json += "\"minFreeHeap\":" + String(ESP.getMinFreeHeap()) + ",";
        json += "\"maxAllocHeap\":" + String(ESP.getMaxAllocHeap());
        json += "},";

        // --- Flash ---
        json += "\"flash\":{";
        json += "\"flashChipSize\":" + String(ESP.getFlashChipSize()) + ",";
        json += "\"sketchSize\":" + String(ESP.getSketchSize()) + ",";
        json += "\"freeSketchSpace\":" + String(ESP.getFreeSketchSpace());
        json += "},";

        // --- Clock ---
        json += "\"clock\":{";
        json += "\"synchronized\":" + String(systemClock.isSynchronized() ? 1 : 0) + ",";
        json += "\"synchronizedSinceS\":" + String(systemClock.isSynchronized() ? systemClock.isSynchronizedSince() : 0);
        json += "},";

        // --- Alarm ---
        json += "\"alarm\":{";
        json += "\"armed\":" + String(alarmManager.isArmed() ? 1 : 0) + ",";
        json += "\"ringing\":" + String(alarmManager.isRinging() ? 1 : 0) + ",";
        json += "\"targetEpoch\":" + String(deviceConfig.alarmTargetEpoch);
        json += "},";

        // --- Sensors ---
        json += "\"sensors\":[";
        for (size_t i = 0; i < sensorManager.count(); i++)
        {
            if (i > 0) json += ",";
            bool enabled = sensorManager.isEnabled(i, deviceConfig.enabledSensorsMask);
            json += "{\"name\":\"" + String(sensorManager.at(i).getName()) + "\",";
            json += "\"enabled\":" + String(enabled ? 1 : 0) + ",";
            json += "\"initialized\":" + String(sensorManager.at(i).isInitialized() ? 1 : 0) + ",";
            json += "\"lastReadOK\":" + String(sensorManager.lastReadSucceeded(i) ? 1 : 0) + "}";
        }
        json += "],";

        // --- Communications ---
        json += "\"comms\":{";

        json += "\"wifi\":{";
        json += "\"enabled\":" + String(isCommEnabled(deviceConfig.enabledCommsMask, WIFI_BIT) ? 1 : 0) + ",";
        json += "\"clients\":" + String(WiFi.softAPgetStationNum());
        json += "},";

        json += "\"bluetooth\":{";
        json += "\"enabled\":" + String(isCommEnabled(deviceConfig.enabledCommsMask, BLUETOOTH_BIT) ? 1 : 0) + ",";
        json += "\"initialized\":" + String(bluetooth.isInitialized() ? 1 : 0) + ",";
        json += "\"connected\":" + String(bluetooth.hasConnectedClient() ? 1 : 0) + ",";
        json += "\"lastOK\":" + String(status.bluetoothOK ? 1 : 0);
        json += "},";

        json += "\"lorawan\":{";
        json += "\"enabled\":" + String(isCommEnabled(deviceConfig.enabledCommsMask, LORAWAN_BIT) ? 1 : 0) + ",";
        json += "\"initialized\":" + String(lorawan.isInitialized() ? 1 : 0) + ",";
        json += "\"joined\":" + String(lorawan.isJoined() ? 1 : 0) + ",";
        json += "\"lastOK\":" + String(status.lorawanOK ? 1 : 0);
        json += "}";

        json += "}"; // comms
        json += "}"; // root

        return json;
    });
}

// Set up the callbacks for Bluetooth communication to handle time synchronization and alarm target updates
void Station::setBluetoothCallbacks()
{
    
}

// Set up the callbacks for LoRaWAN communication to handle join events and transmission completion
void Station::setLoRaWANCallbacks()
{
    lorawan.onJoining([]()
    {
        DEBUG_PRINTLN("LoRaWAN : joining...");
    });

    lorawan.onJoined([]()
    {
        DEBUG_PRINTLN("LoRaWAN : joined successfully!");
    });

    lorawan.onJoinFailed([]()
    {
        DEBUG_PRINTLN("LoRaWAN : join failed.");
    });

    lorawan.onRejoinFailed([]()
    {
        DEBUG_PRINTLN("LoRaWAN : rejoin failed.");
    });

    lorawan.onTxStart([]()
    {
        DEBUG_PRINTLN("LoRaWAN : transmission started.");
    });

    lorawan.onTxComplete([this](bool hasDownlink)
    {
        lorawan.setLastLoRaTwMs(millis());

        DEBUG_PRINTLN("LoRaWAN : transmission complete.");
        if (hasDownlink)
            DEBUG_PRINTLN("LoRaWAN : downlink received.");
    });

    lorawan.onAutoUplinkResult([this](bool acked)
    {
        // Keep the accumulated data until the network acknowledged it
        if (acked)
        {
            accumulator.reset();
        }

        DEBUG_PRINTLN(acked ? "LoRaWAN : uplink acknowledged." : "LoRaWAN : uplink not acknowledged, will retry.");
    });

    lorawan.onDownlink([](uint8_t port, const uint8_t* data, uint8_t length)
    {
        DEBUG_PRINTLN("LoRaWAN : downlink on port " + String(port) + " (" + String(length) + " bytes)");
    });

    lorawan.onLinkDead([]()
    {
        DEBUG_PRINTLN("LoRaWAN : link dead.");
    });

    lorawan.onLinkAlive([]()
    {
        DEBUG_PRINTLN("LoRaWAN : link alive.");
    });
}