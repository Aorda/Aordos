// The part of Aordos you see around the apps: status bar, error screen, and switching between apps.
#pragma once

namespace shell {
extern bool hurry;               // no animations when apps open and close, for tests
bool busy();                     // an app is about to open, or such an animation is running
void run();                      // never returns
void runSafely();                // after repeated crashes: no apps, only a message and the USB commands
// Switches app before the next picture; false if there is no such app. The argument goes to app.start.
bool open(const char *id, const char *argument = nullptr);
const char *lastError(const char *&id);   // what the error screen said last, and for which app ("" = none yet)
void home();
void reload();                   // closes the app, makes the list of apps again and goes home: after files have changed
const char *appId();             // the app on the screen, or about to be
bool hasFailed();                // true while the error screen shows
// Nobody touches it? Then the screen turns black, its light goes off, and the app waits. A finger or key wakes it.
void stayAwake();                // somebody is there: begin to count again
void rest();                     // do that now
void log(const char *format, ...) __attribute__((format(printf, 1, 2)));
}
