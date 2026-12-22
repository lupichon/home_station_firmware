/**
 * @file    interrupt_input.hpp
 * @brief   Low-level digital input that latches an edge through a GPIO interrupt.
 * @author  Lucas Pichon
 * @date    2026-11-16
 */

#pragma once

#include <Arduino.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>


// ============================================================
// InterruptInput class definition
// ============================================================

/**
 * @brief Digital input whose "active" level signals an event (motion, vibration...).
 *
 * An interrupt is attached on the active edge, so that events shorter than the
 * polling interval are not lost.
 */
class InterruptInput
{
    // ── Private members ───────────────────────────────────────────────────
    private:
        int pin;          // GPIO pin connected to the digital output
        int activeLevel;  // Output level signalling an event (HIGH or LOW)
        bool useLevel;    // Whether a pin still at its active level counts as an event
        uint32_t debounceMs; // Debounce time in milliseconds to ignore subsequent events

        volatile bool eventDetected = false;  // Set by the interrupt, cleared by consumeEvent()
        volatile uint32_t eventCountSinceLastRead;  // Number of events since the last read
        volatile uint64_t lastAcceptedUs = 0;       // Timestamp of the last accepted event for debounce purposes
        volatile bool hasAcceptedEvent = false;     // Whether an event has been accepted after debounce
        portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED; // Mutex for protecting access to eventDetected and eventCountSinceLastRead

        static void IRAM_ATTR handleInterrupt(void* arg);

    // ── Public interface ────────────────────────────────────────────────────
    public:

        /**
         * @param pin         GPIO pin connected to the digital output.
         * @param activeLevel Output level signalling an event (HIGH or LOW).
         * @param useLevel    Also report an event while the pin stays at its active level.
         */
        InterruptInput(int pin, int activeLevel, bool useLevel, uint32_t debounceMs = 0);

        /**
         * @brief Configure the GPIO and attach the interrupt on the active edge.
         * @return true if the GPIO supports interrupts, false otherwise.
         */
        bool begin();

        /**
         * @brief Atomically consume the event state and counter.
         * @param count Receives the number of events since the previous read.
         * @return true if an event occurred since the previous call, or if the
         *         output is still at its active level (when useLevel is set).
         */
        bool consumeEvent(uint32_t& count);
};


// ============================================================
// Implementations of InterruptInput methods
// ============================================================

inline InterruptInput::InterruptInput(int pin, int activeLevel, bool useLevel, uint32_t debounceMs)
    : pin(pin),
      activeLevel(activeLevel),
      useLevel(useLevel),
      debounceMs(debounceMs),
      eventCountSinceLastRead(0)
{
}

inline bool InterruptInput::begin()
{
    pinMode(pin, INPUT);

    int interruptPin = digitalPinToInterrupt(pin);

    if (interruptPin == NOT_AN_INTERRUPT)
    {
        return false;
    }

    // Trigger on the edge leading to the active level
    attachInterruptArg(
        interruptPin,
        handleInterrupt,
        this,
        (activeLevel == HIGH) ? RISING : FALLING
    );

    return true;
}

inline void IRAM_ATTR InterruptInput::handleInterrupt(void* arg)
{
    InterruptInput* self = static_cast<InterruptInput*>(arg);
    portENTER_CRITICAL_ISR(&self->mux);                         // Enter critical section to safely update event state and counter
    if (self->debounceMs != 0)
    {
        uint64_t now = static_cast<uint64_t>(esp_timer_get_time());     // Get the current time in an interrupt-safe manner (microseconds)
        if (self->hasAcceptedEvent && now - self->lastAcceptedUs < static_cast<uint64_t>(self->debounceMs) * 1000U)
        {
            portEXIT_CRITICAL_ISR(&self->mux);
            return;
        }
        self->lastAcceptedUs = now;
        self->hasAcceptedEvent = true;
    }
    self->eventDetected = true;
    self->eventCountSinceLastRead++;
    portEXIT_CRITICAL_ISR(&self->mux);                          // Exit critical section
}

inline bool InterruptInput::consumeEvent(uint32_t& count)
{
    portENTER_CRITICAL(&mux);                                   // Enter critical section to safely read and reset event state and counter        
    bool detected = eventDetected;
    count = eventCountSinceLastRead;
    eventDetected = false;
    eventCountSinceLastRead = 0;
    portEXIT_CRITICAL(&mux);                                    // Exit critical section

    return detected || (useLevel && digitalRead(pin) == activeLevel);
}
