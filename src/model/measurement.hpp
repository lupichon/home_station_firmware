/**
 * @file    measurement.hpp
 * @brief   Defines the sensor measurement data structure and its associated
 *          transmission status, along with a helper to reset a measurement.
 * @author  Lucas Pichon
 * @date    2026-07-23
 */

#pragma once

#include <math.h>
#include <stdint.h>
#include "../utils/debug.hpp"

// ============================================================
// Measurement struct definition
// ============================================================

/**
 * @brief Holds a single set of sensor readings taken at a given timestamp.
 *        Fields default to NAN (float fields) or false (boolean fields) to
 *        represent "no reading yet" / "not applicable".
 */
struct Measurement
{
    uint32_t timestamp = 0;         // Epoch time at which the measurement was taken
    uint32_t acquiredMs = 0;        // millis() at acquisition, used to measure the age of the reading

    float temperature  = NAN;       // Temperature reading (°C)
    float humidity     = NAN;       // Relative humidity reading (%)
    float luminosity   = NAN;       // Luminosity reading (lux)
    float pressure     = NAN;       // Atmospheric pressure reading (hPa)
    uint16_t co2       = 0;       // CO2 concentration reading (ppm)
    uint16_t gasRaw    = 0;       // Raw gas sensor reading
    uint16_t vocIndex  = 0;       // VOC (volatile organic compounds) index
    uint16_t noxIndex  = 0;       // NOx (nitrogen oxides) index

    bool motion        = false;     // Whether motion was detected
    bool sound         = false;     // Whether sound was detected
    bool obstacle      = false;     // Whether an obstacle was detected
    bool vibration     = false;     // Whether vibration was detected
    bool doorOpen      = false;     // Whether the door was opened

    uint32_t motionCount     = 0;     // Number of motion events since the last read
    uint32_t soundDurationMs = 0;    // Longest continuous sound detection observed since the last read, in milliseconds
    uint32_t obstacleCount   = 0;     // Number of obstacle events since the last read
    uint32_t vibrationCount  = 0;     // Number of vibration events since the last read
    uint32_t doorOpenCount   = 0;     // Number of door open events since the last read
};

// ============================================================
// Measurement accumulator
// ============================================================

/**
 * @brief Generic interface for accumulators that process input values and produce an output.
 * 
 * @tparam Input Type of the input values to be accumulated.
 * @tparam Output Type of the output produced by the accumulator.
 */
template<typename Input, typename Output>
struct Accumulator
{
    virtual ~Accumulator() = default;
    virtual void add(Input value) = 0;
    virtual Output get() const = 0;
    virtual void reset() = 0;
};

/**
 * @brief Running sum and sample count for one numeric field.
 */
struct RunningAverage : public Accumulator<float, float>
{
    float    sum   = 0.0f;
    uint32_t count = 0;

    void add(float value) override
    {
        if (isnan(value)) return;
        sum += value;
        count++;
    }

    float get() const override { return count ? sum / count : NAN; }
    uint32_t getCount() const { return count; }
    float getSum() const { return sum; }
    void  reset() override { sum = 0.0f; count = 0; }
};

/**
 * @brief Accumulator that triggers when a threshold is reached.
 */
struct ThresholdAccumulator : public Accumulator<uint32_t, bool>
{
    uint32_t threshold;
    uint32_t value = 0;

    ThresholdAccumulator(uint32_t threshold=0): threshold(threshold) {}

    void add(uint32_t value) override = 0;
    void setThreshold(uint32_t threshold) { this->threshold = threshold; }
    bool get() const override { return value!=0 && value >= threshold; }
    uint32_t getValue() const { return value; }
    void reset() override { value = 0; }
};

/**
 * @brief Accumulator for counting events until a threshold is reached.
 */
struct EventCounter : public ThresholdAccumulator
{
    EventCounter(uint32_t threshold=0): ThresholdAccumulator(threshold) {}

    void add(uint32_t counterEvent) override
    {
        value += counterEvent;
    }
};

/**
 * @brief Accumulator for tracking the maximum value until a threshold is reached.
 */
struct MaxValue : public ThresholdAccumulator
{
    MaxValue(uint32_t threshold=0): ThresholdAccumulator(threshold) {}

    void add(uint32_t value) override
    {
        if (value > this->value) this->value = value;
    }
};

/**
 * @brief Accumulates Measurements between two transmissions and produces
 *        their average. Booleans are OR-ed (event seen at least once).
 *        Integer fields equal to 0 are treated as "no reading" and skipped.
 */
struct MeasurementAccumulator
{
    uint32_t lastTimestamp = 0;
    uint32_t lastAcquiredMs = 0;  

    RunningAverage temperature, humidity, luminosity, pressure;
    RunningAverage co2, gasRaw, vocIndex, noxIndex;

    EventCounter motion, obstacle, vibration, doorOpen;
    
    MaxValue sound;

    void add(const Measurement& m)
    {
        lastTimestamp = m.timestamp;
        lastAcquiredMs = m.acquiredMs;

        temperature.add(m.temperature);
        humidity.add(m.humidity);
        luminosity.add(m.luminosity);
        pressure.add(m.pressure);

        co2.add(m.co2);
        gasRaw.add(m.gasRaw);
        vocIndex.add(m.vocIndex);
        noxIndex.add(m.noxIndex);

        if(m.motion)     motion.add(m.motionCount);
        if(m.sound)      sound.add(m.soundDurationMs);
        if(m.obstacle)   obstacle.add(m.obstacleCount);
        if(m.vibration)  vibration.add(m.vibrationCount);
        if(m.doorOpen)   doorOpen.add(m.doorOpenCount);

        #if DEBUG_ENABLE
        printDebugInfo();
        #endif
    }

    bool empty() const
    {
        return temperature.count == 0 && humidity.count == 0 &&
               luminosity.count  == 0 && pressure.count == 0 &&
               co2.count == 0 && gasRaw.count == 0 &&
               vocIndex.count == 0 && noxIndex.count == 0 &&
               !motion.get() && !sound.get() && !obstacle.get() && !vibration.get() && !doorOpen.get();
    }

    Measurement average() const
    {
        Measurement m;
        m.timestamp   = lastTimestamp;  
        m.acquiredMs  = lastAcquiredMs;
        m.temperature = temperature.get();
        m.humidity    = humidity.get();
        m.luminosity  = luminosity.get();
        m.pressure    = pressure.get();
        m.co2         = co2.count      ? (uint16_t)lroundf(co2.get())      : 0;
        m.gasRaw      = gasRaw.count   ? (uint16_t)lroundf(gasRaw.get())   : 0;
        m.vocIndex    = vocIndex.count ? (uint16_t)lroundf(vocIndex.get()) : 0;
        m.noxIndex    = noxIndex.count ? (uint16_t)lroundf(noxIndex.get()) : 0;
        m.motion      = motion.get();
        m.sound       = sound.get();
        m.obstacle    = obstacle.get();
        m.vibration   = vibration.get();
        m.doorOpen    = doorOpen.get();
        return m;
    }

    void reset()
    {
        lastTimestamp = 0;
        lastAcquiredMs = 0;
        temperature.reset(); humidity.reset(); luminosity.reset(); pressure.reset();
        co2.reset(); gasRaw.reset(); vocIndex.reset(); noxIndex.reset();
        motion.reset(); sound.reset(); obstacle.reset(); vibration.reset(); doorOpen.reset();
    }

    #if DEBUG_ENABLE
    void printDebugInfo() const
    {   
        DEBUG_PRINT("Temperature: ");  DEBUG_PRINT("Count: "); DEBUG_PRINT(temperature.getCount());  DEBUG_PRINT(" Sum: "); DEBUG_PRINT(temperature.getSum()); DEBUG_PRINT(" Mean: "); DEBUG_PRINTLN(temperature.get());
        DEBUG_PRINT("Humidity: ");     DEBUG_PRINT("Count: "); DEBUG_PRINT(humidity.getCount());     DEBUG_PRINT(" Sum: "); DEBUG_PRINT(humidity.getSum());    DEBUG_PRINT(" Mean: "); DEBUG_PRINTLN(humidity.get());
        DEBUG_PRINT("Luminosity: ");   DEBUG_PRINT("Count: "); DEBUG_PRINT(luminosity.getCount());   DEBUG_PRINT(" Sum: "); DEBUG_PRINT(luminosity.getSum());  DEBUG_PRINT(" Mean: "); DEBUG_PRINTLN(luminosity.get());
        DEBUG_PRINT("Pressure: ");     DEBUG_PRINT("Count: "); DEBUG_PRINT(pressure.getCount());     DEBUG_PRINT(" Sum: "); DEBUG_PRINT(pressure.getSum());    DEBUG_PRINT(" Mean: "); DEBUG_PRINTLN(pressure.get());
        DEBUG_PRINT("CO2: ");          DEBUG_PRINT("Count: "); DEBUG_PRINT(co2.getCount());          DEBUG_PRINT(" Sum: "); DEBUG_PRINT(co2.getSum());         DEBUG_PRINT(" Mean: "); DEBUG_PRINTLN(co2.get());
        DEBUG_PRINT("Gas Raw: ");      DEBUG_PRINT("Count: "); DEBUG_PRINT(gasRaw.getCount());       DEBUG_PRINT(" Sum: "); DEBUG_PRINT(gasRaw.getSum());      DEBUG_PRINT(" Mean: "); DEBUG_PRINTLN(gasRaw.get());
        DEBUG_PRINT("VOC Index: ");    DEBUG_PRINT("Count: "); DEBUG_PRINT(vocIndex.getCount());     DEBUG_PRINT(" Sum: "); DEBUG_PRINT(vocIndex.getSum());    DEBUG_PRINT(" Mean: "); DEBUG_PRINTLN(vocIndex.get());
        DEBUG_PRINT("NOx Index: ");    DEBUG_PRINT("Count: "); DEBUG_PRINT(noxIndex.getCount());     DEBUG_PRINT(" Sum: "); DEBUG_PRINT(noxIndex.getSum());    DEBUG_PRINT(" Mean: "); DEBUG_PRINTLN(noxIndex.get());
        DEBUG_PRINT("Motion: ");       DEBUG_PRINT("Count: "); DEBUG_PRINT(motion.getValue());       DEBUG_PRINT(" value: "); DEBUG_PRINTLN(motion.get());
        DEBUG_PRINT("Sound: ");        DEBUG_PRINT("Maxi: ");  DEBUG_PRINT(sound.getValue());        DEBUG_PRINT(" value: "); DEBUG_PRINTLN(sound.get());
        DEBUG_PRINT("Obstacle: ");     DEBUG_PRINT("Count: "); DEBUG_PRINT(obstacle.getValue());     DEBUG_PRINT(" value: "); DEBUG_PRINTLN(obstacle.get());
        DEBUG_PRINT("Vibration: ");    DEBUG_PRINT("Count: "); DEBUG_PRINT(vibration.getValue());    DEBUG_PRINT(" value: "); DEBUG_PRINTLN(vibration.get());
        DEBUG_PRINT("Door Open: ");    DEBUG_PRINT("Count: "); DEBUG_PRINT(doorOpen.getValue());     DEBUG_PRINT(" value: "); DEBUG_PRINTLN(doorOpen.get());
    }
    #endif // DEBUG_ENABLE
};

// ============================================================
// MeasurementStatus struct definition
// ============================================================

/**
 * @brief Reports whether a measurement was successfully read and/or
 *        successfully transmitted over each communication channel.
 */
struct MeasurementStatus
{
    bool sensorOK;      // Whether the sensor reading itself succeeded
    bool bluetoothOK;   // Whether the measurement was sent over Bluetooth successfully
    bool lorawanOK;     // Whether the measurement was sent over LoRaWAN successfully
};

// ============================================================
// Helpers
// ============================================================

/**
 * @brief Reset a Measurement to its default "empty" state (no timestamp,
 *        NAN readings, all flags false).
 * @param measurement Measurement instance to clear, in place.
 */
inline void clearMeasurement(Measurement& measurement)
{
    measurement.timestamp   = 0;
    measurement.acquiredMs  = 0;
    measurement.temperature = NAN;
    measurement.humidity    = NAN;
    measurement.co2         = 0;
    measurement.luminosity  = NAN;
    measurement.pressure    = NAN;
    measurement.gasRaw      = 0;
    measurement.vocIndex    = 0;
    measurement.noxIndex    = 0;
    measurement.motion      = false;
    measurement.sound       = false;
    measurement.obstacle    = false;
    measurement.vibration   = false;
    measurement.doorOpen    = false;
    measurement.motionCount    = 0;
    measurement.soundDurationMs = 0;
    measurement.obstacleCount  = 0;
    measurement.vibrationCount = 0;
    measurement.doorOpenCount  = 0;
}