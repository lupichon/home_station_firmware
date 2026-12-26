/**
 * @file    station_tasks.cpp
 * @brief   Periodic tasks (handleXxx) executed by Station::loop().
 * @author  Lucas Pichon
 * @date    2026-11-16
 */

#include "station.hpp"

#include <esp_task_wdt.h>

// Handle the alarm manager update
void Station::handleAlarmManager()
{
    alarmManager.update();
}

// Handle the screen update with the latest measurement data
void Station::handleScreen()
{
    screen.update(measurement, updateApi.isUpdating(), updateApi.getFilename(), updateApi.getProgress());
}

// Handle the buzzer update
void Station::handleBuzzer()
{
    buzzer.update();

    constexpr uint32_t DOOR_ALERT_MAX_DELAY_MS = 300000; // 5 minutes max delay for door alert (start after doorAlertThresholdMs)

    uint32_t doorOpenDuration = isSensorEnabled(deviceConfig.enabledSensorsMask, REED_SWITCH_BIT) && doorSensor.isInitialized() ? doorSensor.getOpenDurationMs() : 0;
    uint32_t doorAlertThresholdMs = static_cast<uint32_t>(deviceConfig.doorAlertDelaySeconds) * 1000U;
    
    bool doorAlert  = doorOpenDuration >= doorAlertThresholdMs && doorOpenDuration <= doorAlertThresholdMs + DOOR_ALERT_MAX_DELAY_MS;
    bool alarmAlert = alarmManager.isRinging();

    if (!doorAlert)
    {
        buzzerDoorAlertMuted = false;
    }
    if (!alarmAlert)
    {
        buzzerAlarmAlertMuted = false;
    }

    if (!buzzerAlarmAlertMuted && alarmAlert)           // Priority 1: Alarm alert
    {
        if (!buzzer.isPlaying(Buzzer::Sound::ALARM))
        {
            buzzer.start(Buzzer::Sound::ALARM);
        }
    }
    else if (!buzzerDoorAlertMuted && doorAlert)        // Priority 2: Door alert
    {
        if (!buzzer.isPlaying(Buzzer::Sound::DOOR_ALERT))
        {
            buzzer.start(Buzzer::Sound::DOOR_ALERT);
        }
    }
    else if (updateResultSoundPending)                   // Priority 3: Update success sound
    {
        if (!buzzer.isPlaying(Buzzer::Sound::UPDATE_SUCCESS))
        {
            buzzer.start(Buzzer::Sound::UPDATE_SUCCESS);
        }
        updateResultSoundPending = false;
    }
    else if (buzzer.isActive() && !buzzer.isPlaying(Buzzer::Sound::UPDATE_SUCCESS))
    {
        buzzer.stop();
    }
}

// Handle the background sampling of the sensors that need it (sound, VOC/NOx)
void Station::handleSensorsUpdate()
{
    sensorManager.update(deviceConfig.enabledSensorsMask);
}

// Handle the WiFi communication loop
void Station::handleWifi()
{
    bool wifiEnabled = isCommEnabled(deviceConfig.enabledCommsMask, WIFI_BIT);
    if (wifiEnabled)
    {
        wifi.loop();
    }

    if (updateApi.isUpdating() && (!wifiEnabled || !wifi.isInitialized() || wifi.isSleeping()))
    {
        updateApi.cancel();
    }
    else
    {
        updateApi.loop();
    }
}

// Handle the LoRaWAN communication loop
void Station::handleLoRaWAN()
{
    if (isCommEnabled(deviceConfig.enabledCommsMask, LORAWAN_BIT))
    {
        lorawan.loop();
    }
}

// Handle the status LED update based on the current system status and indicators
void Station::handleLED()
{
    statusLED.update();

    constexpr unsigned long UPDATE_RESULT_DISPLAY_MS = 30000;
    
    bool updating = updateApi.isUpdating();
    bool showUpdateResult = updateResultLedActive && millis() - updateResultAtMs < UPDATE_RESULT_DISPLAY_MS;
    status.lorawanOK = !isCommEnabled(deviceConfig.enabledCommsMask, LORAWAN_BIT) || (lorawan.isInitialized() && lorawan.isJoined());
    status.wifiOK = !isCommEnabled(deviceConfig.enabledCommsMask, WIFI_BIT) || wifi.isInitialized();

    if (updating)
    {
        statusLED.setState(StatusLED::State::UPDATE);
    }
    else if (showUpdateResult)
    {
        if(updateResultSuccess)
        {
            statusLED.setState(StatusLED::State::UPDATE_SUCCESS);
        }
        else
        {
            statusLED.setState(StatusLED::State::UPDATE_FAILED);
        }
    }
    else if (!status.sensorOK && !status.lorawanOK)
    {
        statusLED.setState(StatusLED::State::ERROR);
    }
    else if (!status.sensorOK)
    {
        statusLED.setState(StatusLED::State::WARNING_SENSOR);
    }
    else if (!status.bluetoothOK || !status.lorawanOK || !status.wifiOK)
    {
        statusLED.setState(StatusLED::State::WARNING_COMMUNICATION);
    }
    else
    {
        statusLED.setState(StatusLED::State::OK);
    }

    if (updating || showUpdateResult)
    {
        statusLED.setIndicator(StatusLED::Indicator::BLUETOOTH_CONNECTED, false);
        statusLED.setIndicator(StatusLED::Indicator::WIFI_CONNECTED, false);
        statusLED.setIndicator(StatusLED::Indicator::ALARM_TRIGGERED, false);
        statusLED.setIndicator(StatusLED::Indicator::ALARM_ARMED, false);
        statusLED.setIndicator(StatusLED::Indicator::BUTTON_HELD, false);
        statusLED.setIndicator(StatusLED::Indicator::TIME_SYNCED, false);
        statusLED.setIndicator(StatusLED::Indicator::LORAWAN_TX, false);
    }
    else
    {
        statusLED.setIndicator(StatusLED::Indicator::BLUETOOTH_CONNECTED, bluetooth.hasConnectedClient());
        statusLED.setIndicator(StatusLED::Indicator::WIFI_CONNECTED, wifi.hasConnectedClient());
        statusLED.setIndicator(StatusLED::Indicator::ALARM_TRIGGERED, alarmManager.isRinging());
        statusLED.setIndicator(StatusLED::Indicator::ALARM_ARMED, alarmManager.isArmed());
        statusLED.setIndicator(StatusLED::Indicator::BUTTON_HELD, button.isHeld());
        statusLED.setIndicator(StatusLED::Indicator::TIME_SYNCED, systemClock.isSynchronized() && systemClock.isSynchronizedSince() <= 30);
        statusLED.setIndicator(StatusLED::Indicator::LORAWAN_TX, lorawan.getLastLoRaTwMs() > 0 && (millis() - lorawan.getLastLoRaTwMs() < 30000));
    }
}

// Handle the button press and hold events, including reboot on long press
void Station::handleButton()
{
    constexpr unsigned long START_WIFI          = 5000;
    constexpr unsigned long REBOOT_HOLD_TIME_MS = 10000;

    button.update();

    if (button.wasPressed())
    {
        if (buzzer.isActive())
        {
            if (buzzer.isPlaying(Buzzer::Sound::ALARM))
            {
                alarmManager.dismiss();
                buzzerAlarmAlertMuted = true;
            }
            else if(buzzer.isPlaying(Buzzer::Sound::DOOR_ALERT))
            {
                buzzerDoorAlertMuted = true;
            }
        }
        else
        {
            screen.interact();
        }
    }

    if (button.isHeld())
    {
        if (buttonPressStartMs == 0)
        {
            buttonPressStartMs    = millis();
            buttonWifiTriggered   = false;
            buttonRebootTriggered = false;
        }

        unsigned long holdTime = millis() - buttonPressStartMs;

        if (!buttonWifiTriggered && !wifi.isInitialized() && holdTime >= START_WIFI)
        {
            buttonWifiTriggered = true;

            wifi.configure(deviceConfig.wifiApSSID, deviceConfig.wifiApPassword);
            setWifiCallbacks();
            wifi.begin();
            configManager.saveCommsMask(deviceConfig.enabledCommsMask | static_cast<uint8_t>(CommsBit::WIFI_BIT));

            DEBUG_PRINTLN("WiFi started");
        }

        if (!buttonRebootTriggered && holdTime >= REBOOT_HOLD_TIME_MS)
        {
            buttonRebootTriggered = true;

            DEBUG_PRINTLN("Rebooting system due to long button press.");

            delay(1000);
            ESP.restart();
        }
    }
    else
    {
        buttonPressStartMs    = 0;
        buttonWifiTriggered   = false;
        buttonRebootTriggered = false;
    }
}

// Handle the measurement acquisition from all enabled sensors
void Station::handleMeasurements()
{
    clearMeasurement(measurement);

    bool success = sensorManager.readAll(measurement, deviceConfig.enabledSensorsMask);

    #if DEBUG_ENABLE
    for (size_t i = 0; i < sensorManager.count(); i++)
    {
        if (!sensorManager.isEnabled(i, deviceConfig.enabledSensorsMask)) continue;

        const Sensor& sensor = sensorManager.at(i);
        DEBUG_PRINTLN(sensorManager.lastReadSucceeded(i) ? sensor.displayValue(measurement)
                                                          : (String(sensor.getName()) + ": failed to read").c_str());
    }
    #endif

    measurement.timestamp  = systemClock.now();
    measurement.acquiredMs = millis();

    status.sensorOK = success;

    dataSize          = serialize(measurement, buffer, sizeof(buffer));
    encryptedDataSize = encrypt(buffer, dataSize, deviceConfig.aesKey, encryptedBuffer, measurement.timestamp);
}

// Handle the accumulation of measurements for later processing
void Station::handleAccumulator()
{
    accumulator.add(measurement);
}

// Handle the Bluetooth communication loop, including sending data to connected clients
void Station::handleBluetooth()
{
    bluetooth.clearScanResults();   // Clear any previous Bluetooth scan results before starting a new scan

    if (!isCommEnabled(deviceConfig.enabledCommsMask, BLUETOOTH_BIT))
    {
        status.bluetoothOK = !bluetoothDroppedEventsActive;
        return;
    }

    if (!bluetooth.isInitialized() || dataSize == 0)
    {
        status.bluetoothOK = false;
        return;
    }

    if (!bluetooth.hasConnectedClient())
    {
        status.bluetoothOK = !bluetoothDroppedEventsActive;
        return;
    }

    if (bluetoothCharacteristics.empty())
    {
        status.bluetoothOK = false;
        DEBUG_PRINTLN("Bluetooth: measurement characteristic not configured");
        return;
    }
    bool sent = bluetooth.send(bluetoothCharacteristics.front(), encryptedBuffer, encryptedDataSize);
    status.bluetoothOK = sent && !bluetoothDroppedEventsActive;

    DEBUG_PRINTLN(sent ? "Data sent over Bluetooth : " + String(encryptedDataSize) + " bytes" : "Failed to send data over Bluetooth.");
}

// Handle incoming Bluetooth events, such as advertisements and write requests
void Station::handleBluetoothEvents()
{
    if(!isCommEnabled(deviceConfig.enabledCommsMask, BLUETOOTH_BIT))
        return;

    uint32_t dropped = bluetooth.consumeDroppedEvents();
    if (dropped > 0) 
    {
        bluetoothLastDroppedMs = static_cast<uint32_t>(millis());
        bluetoothDroppedEventsActive = true;
        DEBUG_PRINTLN("Bluetooth: " + String(dropped) + " event(s) dropped");
    }
    else if (bluetoothDroppedEventsActive && static_cast<uint32_t>(millis() - bluetoothLastDroppedMs) >= 60000U)
    {
        bluetoothDroppedEventsActive = false;
    }

    BluetoothEvent event;
    for (size_t processed = 0; processed < BluetoothEvent::QUEUE_CAPACITY && bluetooth.receiveEvent(event); ++processed)
    {
        BLEUUID uuid(event.uuid);
        if (event.type == BluetoothEvent::Type::Advertisement)
        {
            if (uuid.equals(BLEUUID(deviceConfig.doorOpenUUID.c_str())))
            {
                doorSensor.onStateReceived(true, event.receivedAtMs);
                DEBUG_PRINTLN("Door open.");
            }
        }
        else if (event.type == BluetoothEvent::Type::Write)
        {
            if (uuid.equals(BLEUUID(deviceConfig.timeSyncUUID.c_str())))
            {
                if (event.length != sizeof(uint32_t))
                {
                    DEBUG_PRINTLN("Bluetooth: invalid time value length.");
                    continue;
                }
                uint32_t value;
                memcpy(&value, event.value, sizeof(value));
                systemClock.sync(value + (static_cast<uint32_t>(millis()) - event.receivedAtMs) / 1000U);
                DEBUG_PRINTLN("Bluetooth: time synchronized.");
            }
            else if (uuid.equals(BLEUUID(deviceConfig.alarmTargetUUID.c_str())))
            {
                if (event.length != sizeof(uint32_t))
                {
                    DEBUG_PRINTLN("Bluetooth: invalid alarm target value length.");
                    continue;
                }
                uint32_t value;
                memcpy(&value, event.value, sizeof(value));
                alarmManager.setAlarm(value);
                DEBUG_PRINTLN("Bluetooth: alarm target set.");
            }
            else if (uuid.equals(BLEUUID(deviceConfig.wifiControlUUID.c_str())))
            {
                if (event.length != 1)
                {
                    DEBUG_PRINTLN("Bluetooth: invalid WiFi control value length.");
                    continue;
                }
                if (event.value[0] == 1)
                {
                    if (isCommEnabled(deviceConfig.enabledCommsMask, WIFI_BIT))
                    {
                        wifi.begin();
                        DEBUG_PRINTLN("Bluetooth: WiFi started.");
                    }
                }
                else
                {
                    wifi.stop();
                    DEBUG_PRINTLN("Bluetooth: WiFi stopped.");
                }
            }
            else
            {
                DEBUG_PRINTLN("Bluetooth: unknown write event");
            }
        }
        else
        {
            DEBUG_PRINTLN("Bluetooth: unknown event");
        }
    }
}

void Station::handleWatchdog()
{
    esp_task_wdt_reset();
}

// Restart the device once a scheduled reboot is due
void Station::handleReboot()
{
    if (rebootAtMs != 0 && millis() >= rebootAtMs)
    {
        ESP.restart();
    }
}