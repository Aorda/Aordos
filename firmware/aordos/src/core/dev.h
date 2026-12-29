// Commands over USB, for development: screenshots, test taps, and sending apps without a firmware upload.
// tools/aordos.ps1 speaks this language. Aordos never waits for the PC unless the PC asked something.
#pragma once
namespace dev {
void poll();
void log(const char *line);
}
