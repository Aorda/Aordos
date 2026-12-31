// The part of Aordos you see around the apps: status bar, error screen, and switching between apps.
#pragma once

namespace shell {
extern bool hurry;               // no animations when apps open and close, for tests
bool busy();                     // an app is about to open, or such an animation is running
void run();                      // never returns
void runSafely();                // after repeated crashes: no apps, only a message and the USB commands
// Switches app before the next picture; false if there is no such app. The argument goes to app.start.
bool open(const char *id, const char *argument = nullptr);
void home();
const char *appId();             // the app on the screen, or about to be
bool hasFailed();                // true while the error screen shows
void log(const char *format, ...) __attribute__((format(printf, 1, 2)));
}
