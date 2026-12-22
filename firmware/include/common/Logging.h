#ifndef LOGGING_H
#define LOGGING_H

#include <Arduino.h>

/**
 * @file Logging.h
 * @brief Serial logging with a millis() timestamp, identical on both platforms.
 *
 * Debug lines are compiled out unless LOG_DEBUG=1 is set as a build flag: every line
 * keeps the CPU awake while the UART drains.
 */

#ifndef LOG_DEBUG
#define LOG_DEBUG 0
#endif

#define LOG_LINE(level, tag, format, ...)                                               \
    do                                                                                  \
    {                                                                                   \
        const unsigned long logMs = millis();                                           \
        Serial.printf("[%lu.%03lu] " level " [%s] " format "\r\n",                      \
                      logMs / 1000, logMs % 1000, tag, ##__VA_ARGS__);                  \
    } while (0)

#define LOG_E(tag, format, ...) LOG_LINE("E", tag, format, ##__VA_ARGS__)
#define LOG_W(tag, format, ...) LOG_LINE("W", tag, format, ##__VA_ARGS__)
#define LOG_I(tag, format, ...) LOG_LINE("I", tag, format, ##__VA_ARGS__)
#define LOG_D(tag, format, ...)                              \
    do                                                       \
    {                                                        \
        if (LOG_DEBUG)                                       \
            LOG_LINE("D", tag, format, ##__VA_ARGS__);       \
    } while (0)

#endif // LOGGING_H
