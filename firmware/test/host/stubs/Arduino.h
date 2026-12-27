// Host stand-in for the Arduino core: the calls the firmware makes, no more.
// A test sets the clock and the keys and reads what the firmware printed.
#pragma once
#include <algorithm>
#include <stdint.h>
#include <stdio.h>
#include <string>
using std::max;

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define HEX 16

inline unsigned long hostUs = 0;
inline int hostLevel[22]; // the last digitalWrite
// The last pinMode, -1 before the first.
inline int hostMode[22] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                           -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
inline void (*hostOnWrite)(uint8_t pin, uint8_t v) = nullptr;
inline void (*hostOnMode)(uint8_t pin, uint8_t mode) = nullptr;

inline unsigned long millis() { return hostUs / 1000; }
inline unsigned long micros() { return hostUs; }
inline void delay(unsigned long ms) { hostUs += ms * 1000; }
inline void pinMode(uint8_t pin, uint8_t mode)
{
    if (hostOnMode)
        hostOnMode(pin, mode);
    hostMode[pin] = mode;
}
inline void digitalWrite(uint8_t pin, uint8_t v)
{
    if (hostOnWrite)
        hostOnWrite(pin, v);
    hostLevel[pin] = v;
}

class __FlashStringHelper;
#define F(s) reinterpret_cast<const __FlashStringHelper *>(s)

class HardwareSerial
{
public:
    std::string in, out;
    unsigned long baud = 0;
    void begin(unsigned long b) { baud = b; }
    int read()
    {
        if (in.empty())
            return -1;
        const int c = (unsigned char)in[0];
        in.erase(0, 1);
        return c;
    }
    void print(const __FlashStringHelper *s) { out += reinterpret_cast<const char *>(s); }
    void print(char c) { out += c; }
    void print(unsigned long v, int base = 10)
    {
        char b[24];
        snprintf(b, sizeof b, base == HEX ? "%lX" : "%lu", v);
        out += b;
    }
    void print(unsigned v, int base = 10) { print((unsigned long)v, base); }
    void print(int v, int base = 10) { print((unsigned long)v, base); }
    void print(unsigned char v, int base = 10) { print((unsigned long)v, base); }
    template <typename T> void println(T v) { print(v); out += "\r\n"; }
};
inline HardwareSerial Serial;
