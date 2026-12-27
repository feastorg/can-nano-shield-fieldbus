// Bench test sketch of can-nano-shield and can-nano-shield-fieldbus, for the steps
// of docs/testing.md. It is not a CAN driver.
//
// Serial, 115200 baud. One key at a time, no line end:
//   l  Loop: a frame a second, inside the MCP2515 (after every reset)
//   s  Send: ten frames a second with a running number
//   r  Receive: counts the frames of a node that sends
//   2  250 kbit/s (after every reset)
//   5  500 kbit/s, and Send then sends 200 frames a second
// Each key starts the MCP2515 and the counts again. One line per second:
//   LOOP 250k sent:12 back:12 us:400 ok
//   SEND 250k sent:120 TEC:0 REC:0 EFLG:00 err:0 ok
//   RECV 250k got:120 missed:0 TEC:0 REC:0 EFLG:00 err:0 ok
// TEC and REC are the MCP2515's error counters, the highest of that second. EFLG is
// its error flag register, and err is 1 if it saw a faulty frame, both gathered over
// that second.
#include <Arduino.h>
#include <SPI.h>
#include <avr/wdt.h>

static const uint8_t CS_PIN = 10;
static const unsigned long PRINT_MS = 1000;

// MCP2515 commands and registers (DS20001801K, tables 12-1 and 11-1).
static const uint8_t CMD_WRITE = 0x02, CMD_READ = 0x03, CMD_BIT_MODIFY = 0x05;
static const uint8_t CMD_LOAD_TX0 = 0x40, CMD_SEND_TX0 = 0x81, CMD_RESET = 0xC0;
static const uint8_t CMD_READ_RX0 = 0x90, CMD_READ_RX1 = 0x94;
static const uint8_t REG_CANCTRL = 0x0F, REG_TEC = 0x1C, REG_CNF3 = 0x28, REG_CANINTF = 0x2C;
static const uint8_t REG_RXB0CTRL = 0x60, REG_RXB1CTRL = 0x70;
static const uint8_t RX0IF = 0x01, RX1IF = 0x02, TX0IF = 0x04, MERRF = 0x80; // CANINTF
static const uint8_t TXBO = 0x20;                                            // EFLG

// 16 MHz crystal. A bit is 16 TQ: 1, propagation 4, PS1 7, PS2 4, sampled at 75 %.
// A TQ is 2 / 16 MHz * (CNF1 + 1): 250 ns for 250 kbit/s, 125 ns for 500 kbit/s.
static const uint8_t CNF3 = 0x03, CNF2 = 0xB3;

static const uint8_t ID_HIGH = 0x20; // standard identifier 0x100

enum Mode : uint8_t
{
    LOOP,
    SEND,
    RECEIVE
};
static Mode mode = LOOP;
static bool fast = false;

static bool lost;           // the MCP2515 did not answer as it was set up
static uint8_t canstat;     // as last read
static bool pending;        // a frame waits in the MCP2515 or is on the bus
static uint32_t sent;       // and the number of the next frame
static uint32_t got, missed, lastNumber;
static unsigned long lastPrint, lastSend, loadedUs, frameUs;
static uint8_t tec, rec, eflg; // since the last line, as the next three
static bool err;
static uint16_t newSent, newGot;

static uint8_t cnf1() { return fast ? 0 : 1; }
static uint8_t wantedMode() { return mode == LOOP ? 0x40 : 0x00; } // CANCTRL, CANSTAT bits 7-5

static void command(const uint8_t *out, uint8_t n, uint8_t *in = nullptr, uint8_t inCount = 0)
{
    SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
    digitalWrite(CS_PIN, LOW);
    while (n--)
        SPI.transfer(*out++);
    while (inCount--)
        *in++ = SPI.transfer(0);
    digitalWrite(CS_PIN, HIGH);
    SPI.endTransaction();
}

static void writeReg(uint8_t reg, uint8_t value)
{
    const uint8_t c[] = {CMD_WRITE, reg, value};
    command(c, sizeof c);
}

static void readRegs(uint8_t reg, uint8_t *in, uint8_t n)
{
    const uint8_t c[] = {CMD_READ, reg};
    command(c, sizeof c, in, n);
}

static void clearFlag(uint8_t flag)
{
    const uint8_t c[] = {CMD_BIT_MODIFY, REG_CANINTF, flag, 0};
    command(c, sizeof c);
}

static void clearSecond()
{
    tec = rec = eflg = 0;
    err = lost = false;
    newSent = newGot = 0;
}

static void start(unsigned long now)
{
    command(&CMD_RESET, 1); // into configuration mode, error counters at 0
    delay(1);
    const uint8_t timing[] = {CMD_WRITE, REG_CNF3, CNF3, CNF2, cnf1()};
    command(timing, sizeof timing);
    writeReg(REG_RXB0CTRL, 0x64); // any frame, and into buffer 1 if buffer 0 is full
    writeReg(REG_RXB1CTRL, 0x60);
    writeReg(REG_CANCTRL, wantedMode());
    pending = false;
    sent = got = missed = 0;
    frameUs = 0;
    lastPrint = lastSend = now;
    clearSecond();
}

static void sendNumber(uint32_t n)
{
    const uint8_t load[] = {CMD_LOAD_TX0, ID_HIGH, 0, 0, 0, 4,
                            (uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n};
    command(load, sizeof load);
    command(&CMD_SEND_TX0, 1);
    loadedUs = micros();
    pending = true;
}

// Reading a buffer this way also clears its flag.
static void receive(uint8_t readCommand)
{
    uint8_t f[9];
    command(&readCommand, 1, f, sizeof f);
    if (f[0] != ID_HIGH || (f[1] & 0xE8) || (f[4] & 0x0F) != 4)
        return; // not from this sketch
    const uint32_t n = (uint32_t)f[5] << 24 | (uint32_t)f[6] << 16 | (uint16_t)(f[7] << 8) | f[8];
    if (got && n == lastNumber)
        return; // sent twice, because the acknowledge was lost
    if (got && n < lastNumber)
        got = missed = 0; // the sender started again
    if (got)
        missed += n - lastNumber - 1;
    lastNumber = n;
    got++;
    newGot++;
}

static void poll()
{
    uint8_t r[7]; // CNF3, CNF2, CNF1, CANINTE, CANINTF, EFLG, CANSTAT
    readRegs(REG_CNF3, r, sizeof r);
    if (r[0] != CNF3 || r[1] != CNF2 || r[2] != cnf1())
    {
        lost = true;
        return;
    }
    const uint8_t flags = r[4];
    eflg |= r[5];
    canstat = r[6];
    uint8_t e[2];
    readRegs(REG_TEC, e, sizeof e);
    tec = max(tec, e[0]);
    rec = max(rec, e[1]);
    if (flags & MERRF)
    {
        err = true;
        clearFlag(MERRF);
    }
    if (flags & TX0IF)
    {
        clearFlag(TX0IF);
        frameUs = micros() - loadedUs;
        pending = false;
        sent++;
        newSent++;
    }
    if (flags & RX0IF)
        receive(CMD_READ_RX0);
    if (flags & RX1IF)
        receive(CMD_READ_RX1);
}

static void sendWhenDue(unsigned long now)
{
    const unsigned long every = fast ? 5 : 100;
    // Loop sends one frame for each line.
    if (mode == RECEIVE || pending || (mode == LOOP ? newSent > 0 : now - lastSend < every))
        return;
    lastSend += every;
    if (now - lastSend >= every)
        lastSend = now; // it had to wait: do not catch up
    sendNumber(sent);
}

static const __FlashStringHelper *verdict()
{
    if ((canstat & 0xE0) != wantedMode())
        return F("not-in-mode");
    if (mode == LOOP)
        return newGot && got == sent ? F("ok") : F("nothing-back");
    if (eflg & TXBO)
        return F("bus-off");
    if (mode == SEND && !newSent)
        return tec >= 128 ? F("no-ack") : F("blocked");
    if (mode == RECEIVE && !newGot)
        return err ? F("garbled") : F("silent");
    if (missed)
        return F("missed");
    return tec || rec || eflg || err ? F("errors") : F("ok");
}

static void printLine()
{
    Serial.print(mode == LOOP ? F("LOOP ") : mode == SEND ? F("SEND ") : F("RECV "));
    Serial.print(fast ? F("500k ") : F("250k "));
    Serial.print(mode == RECEIVE ? F("got:") : F("sent:"));
    Serial.print(mode == RECEIVE ? got : sent);
    if (mode == LOOP)
    {
        Serial.print(F(" back:"));
        Serial.print(got);
        Serial.print(F(" us:"));
        Serial.print(frameUs);
    }
    else
    {
        if (mode == RECEIVE)
        {
            Serial.print(F(" missed:"));
            Serial.print(missed);
        }
        Serial.print(F(" TEC:"));
        Serial.print(tec);
        Serial.print(F(" REC:"));
        Serial.print(rec);
        Serial.print(eflg < 0x10 ? F(" EFLG:0") : F(" EFLG:"));
        Serial.print(eflg, HEX);
        Serial.print(F(" err:"));
        Serial.print(err ? 1 : 0);
    }
    Serial.print(' ');
    Serial.println(verdict());
}

static void readKey(unsigned long now)
{
    switch (Serial.read())
    {
    case 'l': mode = LOOP; break;
    case 's': mode = SEND; break;
    case 'r': mode = RECEIVE; break;
    case '2': fast = false; break;
    case '5': fast = true; break;
    default: return;
    }
    start(now);
}

void setup()
{
    // The flag of a watchdog reset keeps the watchdog on, at 16 ms, whatever
    // wdt_disable() does. Without a bootloader nothing else clears it.
    MCUSR = 0;
    wdt_disable();
    digitalWrite(CS_PIN, HIGH);
    pinMode(CS_PIN, OUTPUT);
    SPI.begin();
    Serial.begin(115200);
    Serial.println(F("Keys: l loop, s send, r receive, 2 = 250 kbit/s, 5 = 500"));
    start(millis());
    wdt_enable(WDTO_1S);
}

void loop()
{
    wdt_reset();
    const unsigned long now = millis();
    readKey(now);
    poll();

    if (now - lastPrint >= PRINT_MS)
    {
        lastPrint = now;
        if (lost)
        {
            Serial.println(F("no answer from the MCP2515, or it was reset"));
            start(now);
            return;
        }
        printLine();
        clearSecond();
    }
    if (!lost)
        sendWhenDue(now);
}
