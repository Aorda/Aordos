// The part of Aordos you see around the apps: status bar, error screen, and switching between apps.
#pragma once

namespace shell {
void run();                      // never returns
void runSafely();                // after repeated crashes: no apps, only a message and the USB commands
bool open(const char *id);       // switches app before the next picture; false if there is no such app
void home();
const char *appId();             // the app on the screen, or about to be
bool hasFailed();                // true while the error screen shows
void log(const char *format, ...) __attribute__((format(printf, 1, 2)));
}
