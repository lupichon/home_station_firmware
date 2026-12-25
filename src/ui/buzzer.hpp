/**
 * @file    buzzer.hpp
 * @brief   Sound profile buzzer interface for the HomeStation device.
 * @author  Lucas Pichon
 * @date    2026-08-16
 */

#pragma once

#include <Arduino.h>

/**
 * @brief Type of buzzer wired to the device.
 */
enum class BuzzerType
{
    ACTIVE,   // Buzzer with its own internal oscillator (driven with digitalWrite)
    PASSIVE   // Buzzer requiring an external tone signal (driven with tone/noTone)
};

// ============================================================
// Buzzer class definition
// ============================================================

class Buzzer
{
    // ── Public interface ────────────────────────────────────────────────────
    public:
        enum class Sound
        {
            ALARM,
            DOOR_ALERT,
            UPDATE_SUCCESS
        };

        /**
         * @brief Constructor for Buzzer.
         * @param pin  GPIO pin connected to the buzzer.
         * @param type Type of buzzer (ACTIVE or PASSIVE).
         * @param toneChannel PWM channel to use for the PASSIVE buzzer (ignored for ACTIVE buzzers).
         */
        Buzzer(uint8_t pin, BuzzerType type, uint8_t toneChannel=0);

        /**
         * @brief Configure the GPIO pin and ensure the buzzer is silent.
         */
        void begin();

        /**
         * @brief Start the selected beep pattern from the beginning.
         * @param sound Sound profile to play.
         */
        void start(Sound sound);

        /**
         * @brief Stop the beep pattern immediately and silence the buzzer.
         */
        void stop();

        /**
         * @brief Advance the beep pattern state machine.
         *        Must be called regularly (e.g. in the main loop).
         */
        void update();

        /**
         * @brief Check whether the beep pattern is currently running.
         * @return true if the pattern is active, false otherwise.
         */
        bool isActive() const;

        /**
         * @brief Check whether the specified sound is currently playing.
         */
        bool isPlaying(Sound sound) const;

    // ── Private members ───────────────────────────────────────────────────
    private:
        uint8_t pin;              // GPIO pin connected to the buzzer
        BuzzerType type;          // Type of buzzer (ACTIVE or PASSIVE)
        uint8_t toneChannel;      // PWM channel for PASSIVE buzzer (ignored for ACTIVE buzzers)

        bool running = false;           // Whether the buzzer is currently active
        Sound currentSound = Sound::ALARM;
        unsigned long stepStartMs = 0;  // Timestamp when the current step started
        uint32_t completedCycles = 0;   // Number of completed playback cycles
        uint8_t stepIndex = 0;          // Index of the current step within the sequence

        /**
         * @brief Value adjusted after each progression interval and clamped at its limit.
         */
        struct Progression
        {
            uint32_t initial; // Starting value
            int32_t change;   // Signed change per interval; zero keeps the value fixed
            uint32_t limit;   // Maximum for a positive change, minimum for a negative change
        };

        /**
         * @brief One timed sound or silence in a sequence.
         */
        struct SoundStep
        {
            Progression durationMs;  // Duration in milliseconds; zero holds the step until stopped
            Progression frequencyHz; // Frequency in hertz; zero means silence
        };

        /**
         * @brief Sequence of sound steps and its playback settings.
         */
        struct SoundProfile
        {
            const SoundStep* steps;       // Array of steps, which must outlive playback
            uint8_t stepCount;            // Number of steps in the array
            uint32_t progressEveryCycles; // Completed sequences per change; zero disables progression
            bool repeat;                  // Repeat the sequence, or stop after its final step
        };

        SoundProfile profile = {};

        /**
         * @brief Drive the buzzer at the requested frequency, or silence it at zero.
         * @param frequencyHz Frequency for a passive buzzer, or zero for silence.
         */
        void setPin(uint32_t frequencyHz);

        /**
         * @brief Compute a step value from the number of completed cycles.
         */
        uint32_t currentValue(const Progression& progression) const;

        /**
         * @brief Apply the current step and start its timer.
         */
        void beginStep(unsigned long now);

        /**
         * @brief Retrieve the sound profile for a given sound type.
         * @param sound The sound type.
         * @return The corresponding sound profile.
         */
        SoundProfile profileFor(Sound sound) const;
};

// ============================================================
// implementations of Buzzer methods
// ============================================================

// ─────────────────────────────────────────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────────────────────────────────────────

inline Buzzer::Buzzer(uint8_t pin, BuzzerType type, uint8_t toneChannel) : pin(pin), type(type), toneChannel(toneChannel) {}

// ─────────────────────────────────────────────────────────────────────────────
// Initialization
// ─────────────────────────────────────────────────────────────────────────────

inline void Buzzer::begin()
{
    pinMode(pin, OUTPUT);
    setPin(0);
    if (type == BuzzerType::PASSIVE)
    {
        setToneChannel(toneChannel);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Pattern Control
// ─────────────────────────────────────────────────────────────────────────────

inline void Buzzer::start(Sound sound)
{
    setPin(0);
    profile = profileFor(sound);
    currentSound = sound;
    running = true;
    completedCycles = 0;
    stepIndex = 0;
    beginStep(millis());
}

inline void Buzzer::stop()
{
    running = false;
    setPin(0);
}

// ─────────────────────────────────────────────────────────────────────────────
// State Update
// ─────────────────────────────────────────────────────────────────────────────

inline void Buzzer::update()
{
    if (!running) return;

    unsigned long now = millis();
    uint32_t durationMs = currentValue(profile.steps[stepIndex].durationMs);
    if (durationMs == 0 || now - stepStartMs < durationMs) return;

    ++stepIndex;
    if (stepIndex >= profile.stepCount)
    {
        if (!profile.repeat)
        {
            stop();
            return;
        }
        stepIndex = 0;
        if (completedCycles < UINT32_MAX) ++completedCycles;
    }
    beginStep(now);
}

// ─────────────────────────────────────────────────────────────────────────────
// Hardware Drive
// ─────────────────────────────────────────────────────────────────────────────

inline void Buzzer::setPin(uint32_t frequencyHz)
{
    if (type == BuzzerType::ACTIVE)
    {
        digitalWrite(pin, frequencyHz != 0 ? HIGH : LOW);
    }
    else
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

// ─────────────────────────────────────────────────────────────────────────────
// Escalation Helpers
// ─────────────────────────────────────────────────────────────────────────────

inline uint32_t Buzzer::currentValue(const Progression& progression) const
{
    if (profile.progressEveryCycles == 0 || progression.change == 0) return progression.initial;

    uint32_t increments = completedCycles / profile.progressEveryCycles;
    uint64_t magnitude = progression.change > 0
        ? static_cast<uint64_t>(progression.change)
        : static_cast<uint64_t>(-static_cast<int64_t>(progression.change));
    uint64_t adjustment = magnitude * increments;

    if (progression.change > 0)
    {
        if (progression.limit <= progression.initial || adjustment >= progression.limit - progression.initial)
            return progression.limit;
        return progression.initial + static_cast<uint32_t>(adjustment);
    }

    if (progression.limit >= progression.initial || adjustment >= progression.initial - progression.limit)
        return progression.limit;
    return progression.initial - static_cast<uint32_t>(adjustment);
}

inline void Buzzer::beginStep(unsigned long now)
{
    stepStartMs = now;
    setPin(currentValue(profile.steps[stepIndex].frequencyHz));
}

inline Buzzer::SoundProfile Buzzer::profileFor(Sound sound) const
{
    static constexpr SoundStep alarmSteps[] = {
        {{700, -100, 150}, {0, 0, 0}},          // Silence: starts at 700 ms, decreases by 100 ms per progression, minimum 150 ms. Silence so {0,0,0}
        {{300, 0, 300}, {1500, 100, 2500}}      // Beep: fixed 300 ms, starts at 1500 Hz, increases by 100 Hz per progression, maximum 2500 Hz
    };
    /*  Cycles	 Silence	Sound Frequency   Beep Duration 
        1 - 4	 700 ms	    1500 Hz              300 ms 
        5 - 8	 600 ms	    1600 Hz              300 ms 
        9 - 12	 500 ms	    1700 Hz              300 ms         
        13 - 16	 400 ms	    1800 Hz              300 ms
        17 - 20	 300 ms	    1900 Hz              300 ms
        21 - 24	 200 ms	    2000 Hz              300 ms
        25 - 28	 150 ms	    2100 Hz              300 ms
        29 - 32	 150 ms	    2200 Hz              300 ms
        33 - 36	 150 ms	    2300 Hz              300 ms
        37 - 40	 150 ms	    2400 Hz              300 ms
        41+	     150 ms	    2500 Hz              300 ms

    return {alarmSteps, 2, 4, true};
    2 : number of steps in the sequence
    4 : number of completed cycles between progression increments
    true : whether the sequence repeats
    */

    static constexpr SoundStep doorAlertSteps[] = { // Continuous sound at 2000 Hz
        {{0, 0, 0}, {2000, 0, 2000}}
    };
    static constexpr SoundStep updateSuccessSteps[] = { // 200 ms success tone at 1200 Hz
        {{200, 0, 200}, {1200, 0, 1200}}
    };

    switch (sound)
    {
        case Sound::ALARM:
            return {alarmSteps, 2, 4, true};
        case Sound::DOOR_ALERT:
            return {doorAlertSteps, 1, 0, false};
        case Sound::UPDATE_SUCCESS:
            return {updateSuccessSteps, 1, 0, false};
        default:
            return {alarmSteps, 2, 4, true};
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Status
// ─────────────────────────────────────────────────────────────────────────────

inline bool Buzzer::isActive() const
{
    return running;
}

inline bool Buzzer::isPlaying(Sound sound) const
{
    return running && currentSound == sound;
}