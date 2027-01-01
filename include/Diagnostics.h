#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

#include <Arduino.h>

// Connection and stability diagnostics, shown in the web UI
// *********************************************************
// Answers "why was the controller unreachable?": why it restarted, why the
// WiFi connection was lost and whether the main loop was blocked.
namespace Diagnostics {
    // Why the firmware restarted itself. Stored in RTC memory, order must not change.
    enum RestartCause : uint8_t {
        CAUSE_NONE = 0,
        CAUSE_USER,         // Reboot requested in the web UI
        CAUSE_UPDATE,       // Firmware update finished or aborted
        CAUSE_WIFI_LOST,    // WiFi could not be reconnected
        CAUSE_WIFI_SETUP,   // WiFi credentials set or reset
        CAUSE_ERROR         // Fatal error
    };

    // => Find out why the controller has restarted, call early in setup()
    void init();

    // => Save the cause and restart
    void restart(const RestartCause cause);

    // => Measure how long a section of the main loop took, call after each section
    void mark(const char* section);

    // => Send diagnostics to web clients
    void send();
}

#endif // DIAGNOSTICS_H
