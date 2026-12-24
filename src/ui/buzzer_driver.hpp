/**
 * @file    buzzer_driver.hpp
 * @brief   Buzzer driver for the HomeStation device.
 * @author  Lucas Pichon
 * @date    2026-12-24
 */

#pragma once

#include <Arduino.h>

/**
 * @brief   Type of buzzer (active or passive).
 */
enum class BuzzerType
{
    ACTIVE,
    PASSIVE
};

// ============================================================
// Buzzer Driver class definition
// ============================================================

class BuzzerDriver
{
    // ── Public interface ────────────────────────────────────────────────────
    public:
        /**
         * @brief   Construct a new Buzzer Driver object.
         * 
         * @param pin           GPIO pin connected to the buzzer.
         * @param type          Type of the buzzer (active or passive).
         * @param toneChannel   Tone channel for passive buzzers (default: 0).
         */
        BuzzerDriver(uint8_t pin, BuzzerType type, uint8_t toneChannel = 0);

        /**
         * @brief   Initialize the buzzer driver.
         */
        void begin();

        /**
         * @brief   Set the frequency of the buzzer.
         * 
         * @param frequencyHz   Frequency in Hertz.
         */
        void setFrequency(uint32_t frequencyHz);

    // ── Private members ───────────────────────────────────────────────────
    private:
        uint8_t pin;
        BuzzerType type;
        uint8_t toneChannel;
};

inline BuzzerDriver::BuzzerDriver(uint8_t pin, BuzzerType type, uint8_t toneChannel)
    : pin(pin), type(type), toneChannel(toneChannel) {}

inline void BuzzerDriver::begin()
{
    pinMode(pin, OUTPUT);
    setFrequency(0);
    if (type == BuzzerType::PASSIVE)
    {
        setToneChannel(toneChannel);
    }
}

inline void BuzzerDriver::setFrequency(uint32_t frequencyHz)
{
    if (type == BuzzerType::ACTIVE)
    {
        digitalWrite(pin, frequencyHz != 0 ? HIGH : LOW);
    }
    else if (type == BuzzerType::PASSIVE)
    {
        if (frequencyHz != 0)
        {
            tone(pin, frequencyHz);
        }
        else
        {
            noTone(pin);
        }
    }
}