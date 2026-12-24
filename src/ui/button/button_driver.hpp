/**
 * @file    button_driver.hpp
 * @brief   Low-level driver for a push-button connected to a digital pin.
 * @author  Lucas Pichon
 * @date    2026-12-24
 */


#pragma once

#include <Arduino.h>

// ============================================================
// Button Driver class definition
// ============================================================

class ButtonDriver
{
    // ── Public interface ────────────────────────────────────────────────────
    public:
        /**
         * @brief Construct a new Button Driver object.
         * @param pin The digital pin to which the button is connected.
         */
        explicit ButtonDriver(uint8_t pin);

        /**
         * @brief Initialize the button driver (configure the pin mode).
         */
        void begin();

        /**
         * @brief Read the current state of the button.
         * @return true if the button is pressed, false otherwise.
         */
        bool read() const;

    // ── Private members ─────────────────────────────────────────────────────
    private:
        uint8_t pin;
};

inline ButtonDriver::ButtonDriver(uint8_t pin) : pin(pin) {}

inline void ButtonDriver::begin()
{
    pinMode(pin, INPUT_PULLUP);
}

inline bool ButtonDriver::read() const
{
    return digitalRead(pin);
}