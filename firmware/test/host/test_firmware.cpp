// The firmware against a model of the MCP2515 and of the faults on its bus. What
// the model does on a fault follows the CAN rules for the error counters. It is not
// a measurement.
#include <Arduino.h>
#include <SPI.h>
#include <string.h>
#include "check.h"
#include "../../src/main.cpp"

enum Bus
{
    GOOD,       // another node acknowledges
    NO_ACK,     // no other node, or the cable is open
    SHORTED,    // the node does not see its own dominant bits
    HELD,       // always dominant: no frame can start
    OTHER_RATE, // another node sends, at another bit rate
};
static Bus bus = GOOD;
static bool rulesKept = true; // what must hold at every byte, checked once at the end

struct Mcp
{
    uint8_t reg[128];
    bool fitted = true, crystal = true, loopbackWorks = true;
    unsigned resets = 0;
    unsigned long startedUs = 0, busOffUs = 0;
    uint32_t lastSentNumber = 0;

    void reset()
    {
        memset(reg, 0, sizeof reg);
        reg[0x0E] = 0x80;
        reg[0x0F] = 0x87;
    }
    // Into buffer 0, else into buffer 1 if BUKT allows it, else an overflow.
    void receive(uint32_t n, uint8_t idHigh = 0x20, uint8_t dlc = 4, uint8_t idLow = 0)
    {
        const bool full0 = reg[0x2C] & 1, full1 = reg[0x2C] & 2;
        rulesKept &= (reg[0x60] & 0x64) == 0x64 && (reg[0x70] & 0x60) == 0x60;
        if (full0 && full1)
        {
            reg[0x2D] |= 0x80;
            return;
        }
        uint8_t *b = &reg[full0 ? 0x71 : 0x61];
        const uint8_t f[9] = {idHigh, idLow, 0, 0, dlc,
                              (uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n};
        memcpy(b, f, 9);
        reg[0x2C] |= full0 ? 2 : 1;
    }
    void counters(int t, int r)
    {
        reg[0x1C] = t, reg[0x1D] = r;
        uint8_t e = reg[0x2D] & 0xE0;
        e |= (t >= 128 ? 0x10 : 0) | (r >= 128 ? 0x08 : 0) | (t >= 96 ? 0x04 : 0) | (r >= 96 ? 0x02 : 0);
        reg[0x2D] = e | (t >= 96 || r >= 96 ? 1 : 0);
    }
    // One step of 50 us.
    void tick()
    {
        const uint8_t want = reg[0x0F] & 0xE0;
        // A node joins the bus only after 11 recessive bits. The data sheet does not say
        // that the chip waits for them in configuration mode: this is what I expect.
        const bool waits = bus == HELD && reg[0x0E] == 0x80 && want == 0x00;
        if (crystal && !waits)
            reg[0x0E] = want;
        const bool loopback = reg[0x0E] == 0x40;
        if (reg[0x0E] == 0x80)
            return;
        if (reg[0x2D] & 0x20) // bus-off, 128 times 11 bits long
        {
            if (hostUs - busOffUs >= (reg[0x2A] ? 5632u : 2816u))
                reg[0x2D] &= ~0x20, counters(0, 0);
            return;
        }
        if (bus == OTHER_RATE && !loopback)
        {
            reg[0x2C] |= 0x80;
            counters(reg[0x1C], reg[0x1D] < 128 ? reg[0x1D] + 1 : 128);
            return;
        }
        if (!(reg[0x30] & 8) || (bus == HELD && !loopback) || !crystal)
            return;
        if (!startedUs)
            startedUs = hostUs;
        if (hostUs - startedUs < (reg[0x2A] ? 340u : 170u))
            return;
        startedUs = 0;
        if (loopback || bus == GOOD)
        {
            reg[0x30] &= ~8;
            reg[0x2C] |= 4;
            lastSentNumber = (uint32_t)reg[0x36] << 24 | reg[0x37] << 16 | reg[0x38] << 8 | reg[0x39];
            rulesKept &= reg[0x31] == 0x20 && reg[0x32] == 0 && reg[0x35] == 4;
            if (loopback && loopbackWorks)
                receive(lastSentNumber);
            else if (!loopback && reg[0x1C])
                counters(reg[0x1C] - 1, reg[0x1D]);
            return;
        }
        reg[0x2C] |= 0x80;
        const int t = reg[0x1C];
        if (bus == NO_ACK)
            counters(t < 128 ? t + 8 : t, reg[0x1D]);
        else if (t + 8 > 255)
            reg[0x2D] |= 0x20, busOffUs = hostUs;
        else
            counters(t + 8, reg[0x1D]);
    }
};
static Mcp mcp;

static uint8_t cmd[16];
static unsigned bytes;

static uint8_t spi(uint8_t out)
{
    rulesKept &= hostLevel[10] == LOW && hostMode[10] == OUTPUT;
    if (bytes < sizeof cmd)
        cmd[bytes] = out;
    const unsigned i = bytes++;
    if (!mcp.fitted)
        return 0xFF;
    switch (cmd[0])
    {
    case 0x02: // WRITE; the bit timing only in configuration mode
        if (i >= 2)
        {
            const uint8_t a = cmd[1] + i - 2;
            if (a < 0x28 || a > 0x2A || mcp.reg[0x0E] == 0x80)
                mcp.reg[a] = out;
        }
        return 0;
    case 0x03: // READ; CANSTAT and CANCTRL are at xEh and xFh of every row
    {
        const uint8_t a = cmd[1] + i - 2;
        return i < 2 ? 0 : mcp.reg[(a & 0x0E) == 0x0E ? a & 0x0F : a];
    }
    case 0x05:
        if (i == 3)
            mcp.reg[cmd[1]] = (mcp.reg[cmd[1]] & ~cmd[2]) | (cmd[3] & cmd[2]);
        return 0;
    case 0x40:
        if (i)
        {
            rulesKept &= !(mcp.reg[0x30] & 8); // never while the last frame waits
            mcp.reg[0x30 + i] = out;
        }
        return 0;
    case 0x90: return i ? mcp.reg[0x60 + i] : 0;
    case 0x94: return i ? mcp.reg[0x70 + i] : 0;
    case 0x81:
    case 0xC0: return 0;
    }
    rulesKept = false;
    return 0;
}
static void onWrite(uint8_t pin, uint8_t v)
{
    rulesKept &= pin == 10;
    if (v == LOW)
        bytes = 0;
    else if (bytes && mcp.fitted)
        switch (cmd[0])
        {
        case 0x81: mcp.reg[0x30] |= 8; break;
        case 0x90: mcp.reg[0x2C] &= ~1; break;
        case 0x94: mcp.reg[0x2C] &= ~2; break;
        case 0xC0: mcp.reset(), mcp.resets++, mcp.startedUs = 0; break;
        }
    if (v == HIGH)
        bytes = 0;
}
// CS is HIGH before it becomes an output.
static void onMode(uint8_t pin, uint8_t mode) { rulesKept &= pin == 10 && mode == OUTPUT && hostLevel[10] == HIGH; }

static int feedEveryMs = 0; // another node sends numbers, as Send does
static uint32_t feed = 0;
static std::string run(int ms)
{
    Serial.out.clear();
    for (int i = 0; i < ms * 20; i++)
    {
        hostUs += 50;
        if (feedEveryMs && i % (feedEveryMs * 20) == 0)
            mcp.receive(feed++);
        mcp.tick();
        loop();
    }
    return Serial.out;
}
// A key, then the line of a later second.
static std::string key(const char *k, int seconds = 2)
{
    Serial.in = k;
    run(1);
    run(1000 * (seconds - 1));
    return run(1000);
}
static bool has(const std::string &line, const char *part) { return line.find(part) != std::string::npos; }
static bool is(const std::string &line, const char *want)
{
    if (line == std::string(want) + "\r\n")
        return true;
    printf("want %s\n got %s", want, line.c_str());
    return false;
}

int main()
{
    hostSpi = spi;
    hostOnWrite = onWrite;
    hostOnMode = onMode;
    mcp.reset();
    setup();
    CHECK(Serial.baud == 115200);
    CHECK(Serial.out == "Keys: l loop, s send, r receive, 2 = 250 kbit/s, 5 = 500\r\n");
    CHECK(SPI.last.mode == SPI_MODE0 && SPI.last.clock <= 10000000);
    CHECK(hostWdtWentOff && hostWdtOffFirst && hostWdtOn && hostWdtTimeout == WDTO_1S);
    CHECK(mcp.resets == 1);
    // No other pin is touched: D2, D3 and D4 are a Slice's e-stop, INT and SYNC.
    for (int p = 0; p < 22; p++)
        CHECK(hostMode[p] == (p == 10 ? OUTPUT : -1));

    // Loop after a reset: nothing goes on the bus. 16 TQ of 250 ns are 4 us, 250 kbit/s.
    CHECK(mcp.reg[0x0F] == 0x40);
    const int tq = 1 + (1 + (mcp.reg[0x29] & 7)) + (1 + (mcp.reg[0x29] >> 3 & 7)) + (1 + (mcp.reg[0x28] & 7));
    CHECK(tq == 16 && (mcp.reg[0x29] & 0x80));
    CHECK(16000000 / 2 / (mcp.reg[0x2A] + 1) / tq == 250000);
    hostWdtResets = 0;
    std::string l = run(1000);
    CHECK(hostWdtResets == 20000); // every pass
    CHECK(has(l, "LOOP 250k sent:1 back:1 us:") && has(l, " ok\r\n"));
    CHECK(frameUs >= 340 && frameUs <= 440);
    for (int i = 2; i < 300; i++) // one line, one frame, each second
    {
        l = run(1000);
        CHECK(has(l, ("LOOP 250k sent:" + std::to_string(i) + " back:" + std::to_string(i) + " us:").c_str()));
        CHECK(has(l, " ok\r\n"));
    }

    // Send to a good bus: ten a second, the number goes up with each.
    l = key("s");
    CHECK(mcp.reg[0x0F] == 0x00);
    CHECK(is(l, "SEND 250k sent:19 TEC:0 REC:0 EFLG:00 err:0 ok"));
    CHECK(mcp.lastSentNumber == 19); // the twentieth, sent just after the line

    // No second node: the counter stops at 128, and no number is lost.
    bus = NO_ACK;
    l = run(1000);
    CHECK(has(l, "SEND 250k sent:20 TEC:128 "));
    CHECK(is(run(1000), "SEND 250k sent:20 TEC:128 REC:0 EFLG:15 err:1 no-ack"));
    // It comes back by itself, and the counter falls by one a frame.
    bus = GOOD;
    l = run(1000);
    CHECK(has(l, "TEC:128 REC:0 EFLG:15 ") && has(l, " errors\r\n"));
    CHECK(mcp.lastSentNumber >= 20 && mcp.lastSentNumber <= 31);
    run(12000);
    CHECK(has(run(1000), "EFLG:00 err:0 ok"));

    // A short: bus-off lasts milliseconds, and the line still shows it, every second.
    bus = SHORTED;
    for (int i = 0; i < 20; i++)
    {
        l = run(1000);
        CHECK(has(l, "bus-off") && has(l, "err:1"));
    }
    bus = GOOD;
    run(3000);
    CHECK(has(run(1000), "ok"));

    // Nothing can start on a bus that is held dominant.
    bus = HELD;
    run(1000);
    CHECK(has(run(1000), "TEC:0 REC:0 EFLG:00 err:0 blocked"));
    // A key on such a bus: the chip does not leave configuration mode until it is free.
    CHECK(is(key("s"), "SEND 250k sent:0 TEC:0 REC:0 EFLG:00 err:0 not-in-mode"));
    CHECK(has(key("l"), " ok\r\n")); // Loop does not need the bus
    key("s");
    bus = GOOD;
    run(1000);
    CHECK(has(run(1000), "err:0 ok"));

    // 500 kbit/s: 200 frames a second.
    l = key("5");
    CHECK(16000000 / 2 / (mcp.reg[0x2A] + 1) / tq == 500000);
    CHECK(is(l, "SEND 500k sent:399 TEC:0 REC:0 EFLG:00 err:0 ok"));
    l = key("2");
    CHECK(has(l, "SEND 250k sent:19 "));

    // Receive: silent, then a sender that has long been sending.
    CHECK(is(key("r"), "RECV 250k got:0 missed:0 TEC:0 REC:0 EFLG:00 err:0 silent"));
    CHECK(mcp.reg[0x0F] == 0x00);
    CHECK(sent == 0 && !pending); // it only listens
    feed = 70000;
    feedEveryMs = 100;
    CHECK(is(run(1000), "RECV 250k got:10 missed:0 TEC:0 REC:0 EFLG:00 err:0 ok"));
    // A frame that came twice counts once. Frames that are not ours do not count.
    mcp.receive(feed - 1);
    run(1);
    mcp.receive(5, 0x21);
    run(1);
    mcp.receive(5, 0x20, 8);
    run(1);
    mcp.receive(5, 0x20, 4, 0x08); // an extended identifier
    feedEveryMs = 0;
    l = run(997);
    CHECK(has(l, "got:13 missed:0"));
    // Three are lost.
    feed += 3;
    feedEveryMs = 100;
    l = run(1000);
    CHECK(has(l, "got:23 missed:3 ") && has(l, " missed\r\n"));
    // The sender starts again: so do the counts.
    feed = 0;
    CHECK(is(run(1000), "RECV 250k got:10 missed:0 TEC:0 REC:0 EFLG:00 err:0 ok"));
    // Two frames at once are both read, in order.
    feedEveryMs = 0;
    mcp.receive(feed++), mcp.receive(feed++);
    CHECK(has(run(1000), "got:12 missed:0 "));
    // A third is lost before the sketch reads: the overflow stays in the line.
    mcp.receive(feed++), mcp.receive(feed++), mcp.receive(feed++);
    feed++;
    CHECK(has(run(1000), "EFLG:80"));
    CHECK(has(run(1000), "EFLG:80"));
    CHECK(has(key("r"), "got:0 missed:0 TEC:0 REC:0 EFLG:00"));

    // Another bit rate: something is on the bus, but no frame.
    bus = OTHER_RATE;
    run(1000);
    CHECK(is(run(1000), "RECV 250k got:0 missed:0 TEC:0 REC:128 EFLG:0B err:1 garbled"));
    // It ends: REC keeps its value, but the bus is silent.
    bus = GOOD;
    run(1000);
    CHECK(has(run(1000), "REC:128 EFLG:0B err:0 silent"));

    // A short rise of REC still shows in the line of its second.
    key("r");
    mcp.counters(0, 9);
    run(1);
    mcp.counters(0, 0);
    CHECK(has(run(999), "REC:9 "));

    // Keys: anything else is ignored.
    const unsigned resets = mcp.resets;
    key("xQ\r\n");
    CHECK(mcp.resets == resets);

    // The crystal does not run: the chip answers, and no mode is entered.
    mcp.crystal = false;
    CHECK(has(key("l"), "LOOP 250k sent:0 back:0 us:0 not-in-mode"));
    mcp.crystal = true;
    run(2000);
    CHECK(has(run(1000), " ok\r\n"));

    // The chip loses its settings, then does not answer, then comes back.
    mcp.reset();
    CHECK(is(run(1000), "no answer from the MCP2515, or it was reset"));
    run(1000);
    CHECK(has(run(1000), "LOOP 250k sent:2 back:2 "));
    mcp.reg[0x2A] = 0; // only the bit rate
    CHECK(has(run(1000), "it was reset"));
    for (bool ones : {true, false})
    {
        mcp.fitted = false;
        hostSpi = ones ? spi : [](uint8_t) -> uint8_t { return 0; };
        run(1000);
        CHECK(is(run(1000), "no answer from the MCP2515, or it was reset"));
        CHECK(sent == 0 && got == 0);
        mcp.fitted = true;
        hostSpi = spi;
        run(2000);
        CHECK(has(run(1000), " ok\r\n"));
    }
    // Frames that do not come back, or not all of them, are no pass.
    mcp.loopbackWorks = false;
    run(1000);
    CHECK(has(run(1000), " nothing-back\r\n"));
    mcp.loopbackWorks = true;
    CHECK(has(run(1000), " nothing-back\r\n"));

    // Six digits of good frames fit the empty transmit buffer.
    feed = 0;
    key("5");
    key("r");
    got = 360000, newGot = 200;
    Serial.out.clear();
    printLine();
    CHECK(Serial.out.size() <= 63);
    CHECK(rulesKept);
    return checkReport("test_firmware");
}
