// The serial commands: what is refused, and a full receive buffer, which stops
// the motors.
#include <Arduino.h>
#include "check.h"

// The Arduino builder declares a sketch's functions; these are used before
// they are defined.
void receiveEvent(int);
void requestEvent();
void config(int, int, int, int);
void DCMode(byte);
void ServoMode(byte, int, int, int, int);
void StepMode(byte, int, int, int, int);
void pollOverrun();
void pollSerial();
void handleLine();
#include "../../STEP.ino"

static void run(int ms)
{
    while (ms--)
    {
        hostMs++;
        loop();
    }
}
static std::string send(const std::string &s)
{
    Serial.out.clear();
    Serial.in += s + "\n";
    run(1);
    return Serial.out;
}
static bool printed(const char *s) { return Serial.out.find(s) != std::string::npos; }
static long steps() { return CH1.steps + CH2.steps + CH3.steps + CH4.steps; }
static bool moving()
{
    const long before = steps();
    run(5);
    return steps() != before;
}
// Fills the buffer after the fourth step of a StepMode move.
static void overrun(const char *line)
{
    Serial.in = line;
    Serial.in += std::string(63 - Serial.in.size(), '\n');
}

int main()
{
    setup();
    run(5);
    CHECK(!moving());

    // Each command, with the reply it has always had.
    CHECK(send("0,2,800,40,-150").substr(0, 24) == "0, 2, 800, 40, -150, 0\r\n");
    CHECK(CH2.maxSpeed == 800 && CH2.speed == -150);
    send("1,4"); // motor 2 only
    CHECK(moving() && CH1.steps == 0 && CH2.steps > 0);
    CHECK(send("2, 15, 100, 200, -150, 50\r").substr(0, 28) == "2, 15, 100, 200, -150, 50\r\n");
    CHECK(CH1.target == 100 && CH2.target == 200 && CH3.target == -150 && CH4.target == 50);
    CHECK(moving());

    // Anything else is refused and changes nothing.
    for (const char *bad : {"x", "2", "2,15", "2,15,1,2,3", "1", "0,1,900,50", "2,15,1,2,3,4,5", "2,15,1,2,3,4x", "2,15,,2,3,4",
                            "2,15,1,2,3,40000", "2,15,1.5,2,3,4", ",", "1,15,"})
        CHECK(send(bad).substr(0, 4) == "ERR:");
    CHECK(send(std::string(60, '1')).substr(0, 22) == "ERR: line too long\r\n");
    CHECK(mode == 2 && pos1 == 100 && pos4 == 50 && moving());
    // Another number is no mode, which stops the motors.
    CHECK(send("257").substr(0, 5) == "257, ");
    CHECK(!moving());

    // Two commands at once are both taken, one per pass.
    Serial.in = "2,15,300,0,0,0\n2,15,400,0,0,0\n";
    run(1);
    CHECK(pos1 == 300);
    run(1);
    CHECK(pos1 == 400 && moving());

    // 62 bytes waiting are safe. 63 fill the buffer, so bytes may be lost: the
    // motors stop, and nothing in hand or waiting is used.
    Serial.in = std::string(62, '\n');
    run(63);
    CHECK(moving());
    Serial.in = "2,15,9"; // half a line in hand
    run(1);
    Serial.out.clear();
    const long before = steps();
    overrun("2,15,5000,0,0,0\n");
    run(1);
    CHECK(steps() == before && !moving());
    CHECK(printed("ERR: OVERRUN, motors stopped\r\n"));
    CHECK(CH1.target == CH1.position && CH1.speed == 0);
    // Nothing is taken until the line has been idle for 100 ms.
    for (int i = 0; i < 6; i++)
    {
        Serial.in = "2,15,5000,0,0,0\n";
        run(99);
    }
    CHECK(pos1 == 400 && !moving());
    run(2);
    CHECK(send("00,0,0,0").substr(0, 4) == "ERR:"); // the rest of the half line
    CHECK(pos1 == 400);
    send("2,15,500,0,0,0");
    CHECK(moving());

    // StepMode reads no commands until its move ends, but a full buffer stops
    // it.
    CH1.setCurrentPosition(0);
    send("3,8,20,0,0,0");
    CHECK(CH1.position == 20 && !moving());
    CH1.setCurrentPosition(0);
    Serial.out.clear();
    Serial.in = "3,8,1000,0,0,0\n";
    pollSerial();
    overrun("3,8,3000,0,0,0\n");
    Serial.room = 0;
    const unsigned long started = hostMs;
    StepMode(motorMask, inputSteps1, inputSteps2, inputSteps3, inputSteps4);
    CHECK(hostMs - started < 100); // 1000 steps take 10 s
    CHECK(CH1.position == 0 && inputSteps1 == 0);
    CHECK(printed("ERR: OVERRUN"));
    run(200);
    CHECK(CH1.position == 0);
    return checkReport("test_serial");
}
