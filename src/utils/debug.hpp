/**
 * @file    debug.hpp
 * @brief   Debug macros for conditional serial output.
 * @author  Lucas Pichon
 * @date    2026-11-29
 */

#pragma once

#include <Arduino.h>

// Can be overridden from platformio.ini with -DDEBUG_ENABLE=1
#ifndef DEBUG_ENABLE
#define DEBUG_ENABLE 0
#endif

#if DEBUG_ENABLE
    #define DEBUG_BEGIN(baud)    Serial.begin(baud)
    #define DEBUG_PRINT(...)     Serial.print(__VA_ARGS__)     // no newline
    #define DEBUG_PRINTLN(...)   Serial.println(__VA_ARGS__)   // with newline
    #define DEBUG_PRINTF(...)    Serial.printf(__VA_ARGS__)
    #define DEBUG_FLUSH()        Serial.flush()
#else
    #define DEBUG_BEGIN(baud)    ((void)0)
    #define DEBUG_PRINT(...)     ((void)0)
    #define DEBUG_PRINTLN(...)   ((void)0)
    #define DEBUG_PRINTF(...)    ((void)0)
    #define DEBUG_FLUSH()        ((void)0)
#endif