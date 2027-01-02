// Wi-Fi, and one encrypted connection to a server at a time. Part of the hardware layer: net.cpp uses Mbed's network.
// Everything that takes long happens in a task of its own, so all functions here return at once. Call them only from the
// task that Aordos runs in. HTTP is done by core/web.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace net {

// ---- Wi-Fi ----
struct Network { char name[33]; int8_t strength; bool locked; };   // strength: -30 is very near, -90 very far
enum State : uint8_t { OFF, JOINING, ONLINE, FAILED };
void scan();                                            // looks for networks, which takes some seconds
bool scanning();
int networks(Network *to, int most);                    // what the last scan found, the strongest first, every name once
void join(const char *name, const char *password, bool known = false);   // known: it has worked before. And from then on again whenever the connection is lost
void leave();
State state();
const char *problem();                                  // for the user, or ""
const char *network();                                  // the name it uses, or ""
int strength();                                         // 0 when it is not connected
const char *address();                                  // such as 192.168.1.20
int64_t takeTime();                                     // seconds since 1970 (UTC) from the internet, once after connecting; otherwise 0

// ---- One connection ----
void useRoots(const char *pem, size_t size);            // the certificates that Aordos trusts, with a zero byte at the end. They must stay where they are
// Connects to the host, checks who it is, sends the request and then receives until the server closes, or stop() is called.
// The request must stay where it is until closed() says so. plain: without encryption, only for tests through the cable
bool open(const char *host, int port, const char *request, size_t size, bool plain = false);
int receive(char *to, int most);                        // how many bytes came, 0 = nothing at the moment
bool closed();                                          // the connection is over, and receive() has given everything
const char *failure();                                  // why, or "" if the server closed it as usual
void stop();

// ---- Internet through the USB cable ----
// The PC only passes the encrypted bytes on ("aordos.ps1 online"). Wi-Fi is not needed then
bool cable();
void cableLine(const char *line);                       // a line from the PC that begins with ~
bool cableOut(char *line, size_t size);                 // the next line for the PC, without the end of the line. false: nothing to say

// For "aordos.ps1 do net"
void describe(char *to, size_t size);
void whereIs(const char *task, char *to, size_t size);  // for finding faults: "" lists all tasks
}
