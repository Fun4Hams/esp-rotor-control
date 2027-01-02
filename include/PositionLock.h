#ifndef POSITIONLOCK_H
#define POSITIONLOCK_H

#include <Arduino.h>

// Position lock
// *************
// Blocks every rotation of both rotors, no matter where the command comes from
// (web UI, MQTT, rotctld), e.g. while the mast is lowered. Stored in PREFS, so
// it stays active after a restart until it's released in the web UI.
// Not to be confused with the user lock (LOCK message), by which a user
// reserves the rotor and which is only evaluated by the web UI.
namespace PositionLock {
    // => Load state from PREFS, call before the rotors are initialised
    void init();

    // => Is rotating blocked?
    bool isLocked();

    // => Lock / release and save, distribute to clients. Locking stops both rotors.
    void set(const bool lock);

    // => Handle a message from a web client: {"locked": true}
    void receive(const char* json);

    // => Send state to web clients
    void send();
}

#endif //POSITIONLOCK_H
