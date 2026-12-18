/**
 * @file    sensor.hpp
 * @brief   Door state received from the remote reed switch node (over Bluetooth).
 * @author  Lucas Pichon
 * @date    2026-11-16
 */

#pragma once

#include <stdio.h>
#include "../sensor.hpp"


// ============================================================
// ReedSwitchSensor class definition
// ============================================================

/**
 * @brief Latches "door opened" events pushed by the remote node, so that an opening
 *        shorter than the read interval is not lost.
 */
class ReedSwitchSensor : public Sensor
{
    // ── Private members ───────────────────────────────────────────────────
    private:
        bool doorOpened = false;  // Set when an advertisement is processed, cleared by read()
        uint32_t doorOpenEventCountSinceLastRead = 0;  // Number of door open events since the last read

        bool trackingOpen = false;                                 // True if the door is currently being tracked as open
        bool hasOpenMessage = false;                              // Retain timestamps when a queued message is processed late
        uint32_t openSinceMs = 0;                                 // Timestamp when the door was first detected as open
        uint32_t lastOpenMessageMs = 0;                           // Timestamp when the last "door open" message was received
        constexpr static uint32_t OPEN_MESSAGE_TIMEOUT_MS = 2000;  // Timeout for considering the door as no longer open after the last message

    // ── Public interface ────────────────────────────────────────────────────
    public:

        ReedSwitchSensor();

        /**
         * @brief Clear any pending event.
         * @return true always: the sensor has no local hardware.
         */
        bool begin() override;

        /**
         * @brief Record the door state received from the remote node.
         * @param open true if the door is open.
         * @param receivedAtMs millis() timestamp when the advertisement arrived.
         */
        void onStateReceived(bool open, uint32_t receivedAtMs);

        /**
         * @brief Read and consume the "door opened" event.
         * @param m Measurement that receives the door state.
         * @return true always.
         */
        bool read(Measurement& m) override;

        /**
         * @brief Update the internal tracking state based on the elapsed time since the last "door open" message.
         */
        void update();

        /**
         * @brief Get the duration for which the door has been open.
         * @return Duration in milliseconds since the door was first detected as open, or 0 if not open.
         */
        uint32_t getOpenDurationMs() const;

        /**
         * @brief Format the door state of a measurement for display.
         * @param m Measurement containing the door state.
         * @return Pointer to a formatted null-terminated string.
         */
        const char* displayValue(const Measurement& m) const override;
};


// ============================================================
// Implementations of ReedSwitchSensor methods
// ============================================================

inline ReedSwitchSensor::ReedSwitchSensor()
    : Sensor("Reed switch", "", REED_SWITCH_BIT)
{
}

inline bool ReedSwitchSensor::begin()
{
    doorOpened = false;
    initialized = true;

    return true;
}

inline void ReedSwitchSensor::onStateReceived(bool open, uint32_t receivedAtMs)
{
    // Update the tracking state based on the received door state.
    if (open)
    {
        uint32_t now = receivedAtMs;

        if (!hasOpenMessage || now - lastOpenMessageMs >= OPEN_MESSAGE_TIMEOUT_MS)
        {
            openSinceMs = now;
            doorOpenEventCountSinceLastRead++;
        }
        trackingOpen = true;
        hasOpenMessage = true;
        // Update the timestamp of the last "door open" message.
        lastOpenMessageMs = now;

        doorOpened = true;
    }
}

inline bool ReedSwitchSensor::read(Measurement& m)
{
    m.doorOpen = doorOpened;
    m.doorOpenCount = doorOpenEventCountSinceLastRead;

    // Reset the event flag after it has been consumed
    doorOpened = false;
    doorOpenEventCountSinceLastRead = 0;

    return true;
}

inline void ReedSwitchSensor::update()
{
    // Check if the door has been open for longer than the allowed timeout and reset tracking if necessary.
    if (trackingOpen && millis() - lastOpenMessageMs >= OPEN_MESSAGE_TIMEOUT_MS)
    {
        trackingOpen = false;
    }
}

inline uint32_t ReedSwitchSensor::getOpenDurationMs() const
{
    // Return the duration for which the door has been open, or 0 if not open.
    if (trackingOpen)
    {
        return lastOpenMessageMs - openSinceMs;
    }
    return 0;
}

inline const char* ReedSwitchSensor::displayValue(const Measurement& m) const
{
    static char buffer[64];

    snprintf(buffer, sizeof(buffer), "%s: %s", getName(), m.doorOpen ? "Door opened" : "Door closed");

    return buffer;
}
