// The serial commands: what is refused, and a full receive buffer, which stops
// the motors, the e-stop on D2, and the watchdog.
#include <vector> // before the macros of Arduino.h
#include <Arduino.h>
#include "check.h"
#include "late_byte.h"

// The Arduino builder declares a sketch's functions; these are used before
// they are defined.
void receiveEvent(int);
void requestEvent();
void config(int, int, int, int);
void DCMode(byte);
void ServoMode(byte, int, int, int, int);
void StepMode(byte, int, int, int, int);
void pollOverrun();
void pollStale();
void pollEstop();
void estopISR();
void pollSerial();
int waiting();
char readRx();
bool cut(int, bool);
bool dropCut();
bool offInMove();
void handleLine(bool);
void stopMotors();
#include "../../STEP.ino"

// The board's pins for motors 1 to 4 (README, Nano pin map).
static const int step[4] = {6, 7, 9, 11}, dir[4] = {13, 8, 10, 12};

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
// Steps taken in this many milliseconds, by all four motors, in both directions.
static long stepsIn(int ms)
{
    AccelStepper *const m[4] = {&CH1, &CH2, &CH3, &CH4};
    long n = 0;
    while (ms--)
    {
        long before[4];
        for (int i = 0; i < 4; i++)
            before[i] = m[i]->currentPosition();
        run(1);
        for (int i = 0; i < 4; i++)
            n += labs(m[i]->currentPosition() - before[i]);
    }
    return n;
}
static bool moving() { return stepsIn(300) > 0; }
// Fills the buffer after the fourth step of a StepMode move.
static void overrun(const char *line)
{
    Serial.in = line;
    Serial.in += std::string(63 - Serial.in.size(), '\n');
}

static int disables;
static void onDisable()
{
    disables++;
    CHECK(!hostWdtOn && hostMode[2] == -1); // off, and before anything else in setup()
}

int main()
{
    hostOnWdtDisable = onDisable;
    // The e-stop held at power-up: no internal pull-up, and nothing moves.
    hostMsStep = 1;
    setup();
    hostMsStep = 0;
    CHECK(disables == 1 && MCUSR == 0);
    CHECK(hostWdtOn && hostWdtTimeout == WDTO_250MS && hostWdtResets == 0);
    CHECK(printed("\r\nSTEP ready. Reset: watchdog. Motors stopped, positions 0\r\n"));
    run(3);
    CHECK(hostWdtResets == 3);
    CHECK(hostMode[2] == INPUT);
    CHECK(printed("ERR: ESTOP, motors stopped\r\n"));
    const size_t idleAt = Serial.out.find("Please select only one mode\r\n"); // once
    CHECK(idleAt != std::string::npos && Serial.out.find("Please", idleAt + 1) == std::string::npos);
    for (const char *move : {"1,15", "2,15,50,50,50,50", "3,15,5,5,5,5"})
        CHECK(send(move).substr(0, 12) == "ERR: ESTOP\r\n");
    CHECK(send("0,1,900,50,200").substr(0, 23) == "0, 1, 900, 50, 200, 0\r\n"); // moves nothing
    hostLevel[2] = HIGH;
    run(30);
    CHECK(!moving());

    // Each motor steps on its own pins and no other.
    for (int m = 0; m < 4; m++)
    {
        CHECK(hostMode[step[m]] == OUTPUT && hostMode[dir[m]] == OUTPUT);
        hostSteps[step[0]] = hostSteps[step[1]] = hostSteps[step[2]] = hostSteps[step[3]] = 0;
        for (int d : dir)
            hostLevel[d] = 7;
        send("1," + std::to_string(8 >> m)); // bit 3 of the mask is motor 1
        run(100);
        for (int k = 0; k < 4; k++)
            CHECK((hostSteps[step[k]] > 0) == (k == m) && (hostLevel[dir[k]] == HIGH) == (k == m));
    }
    send("9");
    CHECK(!moving());

    // Each command, with the reply it has always had.
    CHECK(send("0,2,800,40,-150").substr(0, 24) == "0, 2, 800, 40, -150, 0\r\n");
    CHECK(!moving()); // setting a motor up does not run it
    CHECK(send("1,4").substr(0, 3) == "1, ");
    long at = CH2.currentPosition();
    CHECK(moving() && CH2.currentPosition() < at && CH2.maxSpeed() == 800);
    send("0,2,800,40,150"); // while it runs
    run(1);
    at = CH2.currentPosition();
    CHECK(moving() && CH2.currentPosition() > at);
    send("9");

    // A move stops at its position, also for a motor that command 0 has set up,
    // before the move, during it or after it.
    for (AccelStepper *m : {&CH1, &CH2, &CH3, &CH4})
        m->setCurrentPosition(0);
    send("0,1,300,2000,300");
    CHECK(send("2, 15, 60, 40, -50, 0\r").substr(0, 24) == "2, 15, 60, 40, -50, 0\r\n");
    run(3000);
    CHECK(CH1.currentPosition() == 60 && CH2.currentPosition() == 40 && CH3.currentPosition() == -50 && CH4.currentPosition() == 0);
    send("0,1,300,2000,300");
    CHECK(!moving() && CH1.currentPosition() == 60);
    send("2,15,200,40,-50,0");
    run(100);
    send("0,1,300,2000,-300");
    run(3000);
    CHECK(CH1.currentPosition() == 200 && !moving());
    // Out of DC mode too, and back into it at the speed command 0 set.
    send("1,8");
    run(500);
    CHECK(CH1.currentPosition() < 200);
    send("2,15,200,40,-50,0");
    run(5000);
    CHECK(CH1.currentPosition() == 200 && !moving());
    send("1,8");
    CHECK(moving());
    send("2,15,1000,200,-150,50");
    CHECK(moving());

    // After DC mode a move starts from standstill: not one step the wrong way,
    // even to the target of the move before.
    send("9");
    for (AccelStepper *m : {&CH1, &CH2, &CH3, &CH4})
        m->setCurrentPosition(0);
    send("0,1,1000,30000,200");
    send("2,8,20,0,0,0");
    run(1000);
    send("1,8"); // upwards, away from 20
    run(500);
    long most = CH1.currentPosition();
    send("2,8,20,0,0,0");
    for (int i = 0; i < 50; i++)
    {
        run(1);
        CHECK(CH1.currentPosition() <= most);
    }
    run(2000);
    CHECK(CH1.currentPosition() == 20 && !moving());
    send("0,1,1000,30000,-200");
    send("1,8"); // downwards, away from 20
    run(50);
    most = CH1.currentPosition();
    CHECK(most < 20);
    Serial.in = "3,8,20,0,0,0\n";
    pollSerial();
    CHECK(CH1.speed() == 0 && CH1.distanceToGo() == 0);
    send("9");
    // A stop ends the move of each motor, by a number and by OFF.
    send("2,15,900,-900,900,-900");
    CHECK(moving());
    send("9");
    for (AccelStepper *m : {&CH1, &CH2, &CH3, &CH4})
        CHECK(m->distanceToGo() == 0 && m->speed() == 0);
    inputSteps1 = inputSteps2 = inputSteps3 = inputSteps4 = 5;
    stopMotors();
    CHECK(!inputSteps1 && !inputSteps2 && !inputSteps3 && !inputSteps4);
    send("0,1,300,2000,-300");
    send("2,15,1000,200,-150,50");

    // Anything else is refused and changes nothing.
    for (const char *bad : {"x", "2", "2,15", "2,15,1,2,3", "3,15,1,2,3", "3,15", "1", "0,1,900,50", "2,15,1,2,3,4,5", "2,15,1,2,3,4x",
                            "2,15,,2,3,4", "1,-1", "1,16", "1,256", "2,16,1,2,3,4", "3,-1,1,2,3,4", "0,1,0,2000,300",
                            "0,1,300,0,300", "0,1,-300,2000,300", "0,0,300,2000,300", "0,5,300,2000,300", "2,15,1,2,3,40000", "2,15,1.5,2,3,4", ",", "1,15,"})
        CHECK(send(bad).substr(0, 4) == "ERR:");
    CHECK(send(std::string(60, '1')).substr(0, 22) == "ERR: line too long\r\n");
    CHECK(send(std::string("9\0", 2)) == "ERR: line too long\r\n"); // a zero byte does not end a line
    CHECK(mode == 2 && pos1 == 1000 && pos4 == 50 && moving());
    // Another number is no mode, which stops the motors.
    CHECK(send("257").substr(0, 5) == "257, ");
    CHECK(!moving());

    // Two commands at once are both taken, one per pass.
    Serial.in = "2,15,3000,0,0,0\n2,15,4000,0,0,0\n";
    run(1);
    CHECK(pos1 == 3000);
    run(1);
    CHECK(pos1 == 4000 && moving());

    // 62 bytes waiting are safe. 63 fill the buffer, so bytes may be lost: the
    // motors stop, and nothing in hand or waiting is used.
    Serial.in = std::string(62, '\n');
    run(63);
    CHECK(moving());
    Serial.in = "2,15,9"; // half a line in hand
    run(1);
    Serial.out.clear();
    overrun("2,15,5000,0,0,0\n");
    CHECK(stepsIn(1) == 0);
    CHECK(printed("ERR: OVERRUN, motors stopped\r\n"));
    CHECK(CH1.distanceToGo() == 0 && CH1.speed() == 0);
    // Nothing is taken until the line has been idle for 100 ms.
    for (int i = 0; i < 6; i++)
    {
        Serial.in = "2,15,5000,0,0,0\n";
        CHECK(stepsIn(99) == 0);
    }
    CHECK(pos1 == 4000);
    run(2);
    CHECK(send("00,0,0,0").substr(0, 4) == "ERR:"); // the rest of the half line
    CHECK(pos1 == 4000);
    send("2,15,5000,0,0,0");
    CHECK(moving());

    // StepMode reads no commands until its move ends, but a full buffer stops
    // it.
    send("9");
    CH1.setCurrentPosition(0);
    send("0,1,1000,30000,200"); // fast enough for a step every 10 ms
    run(50);
    send("3,8,20,0,0,0");
    CHECK(CH1.currentPosition() == 20 && !moving());
    CH1.setCurrentPosition(0);
    Serial.out.clear();
    Serial.in = "3,8,1000,0,0,0\n";
    pollSerial();
    overrun("3,8,3000,0,0,0\n");
    const unsigned long started = hostMs;
    const int resets = hostWdtResets;
    StepMode(motorMask, inputSteps1, inputSteps2, inputSteps3, inputSteps4);
    CHECK(hostWdtResets > resets); // it runs inside the move too
    CHECK(hostMs - started < 100); // 1000 steps take 10 s
    CHECK(CH1.currentPosition() == 0 && inputSteps1 == 0);
    CHECK(printed("ERR: OVERRUN"));
    run(200);
    CHECK(CH1.currentPosition() == 0);

    // An OFF stops the motors in both modes, whatever is before it in its line, a cut
    // one or too much, and a zero byte does not hide it. With more text behind it, it does
    // nothing. "1,1" and a "5" would have been a command.
    struct { std::string off; bool off_; } ends[] = {
        {"OFF", true}, {" off \r", true}, {std::string("OFF\0", 4), true}, {"OFF 1", false}, {"OFFF", false}, {"O FF", false}, {"OF", false}, {"OFF,1", false}};
    for (const char *move : {"1,15", "2,15,30000,30000,-30000,30000"})
        for (const std::string &cut : {std::string(), std::string("1,1"), std::string("2,15,9,9,9,9"), std::string("O"), std::string("OF"), std::string("OFF "),
                                       std::string("9\0", 2), std::string(49, 'x'), std::string(60, '7')})
            for (const auto &e : ends)
            {
                if (cut == "O" && e.off == "OF")
                    continue;
                send(move);
                Serial.in = cut;
                run(1);
                const std::string reply = send(e.off);
                CHECK((reply.substr(0, 9) == "OK: off\r\n") == e.off_ && (reply.substr(0, 4) == "ERR:") == !e.off_);
                CHECK(moving() == !e.off_ && mode == (e.off_ ? 0 : move[0] - '0'));
                CHECK(send("1,15").substr(0, 5) == "1, 15" && moving()); // the next line is a new one
            }
    send("OFF");
    // It ends a 3 move at once, and drops the lines before it. Other lines wait for the
    // end of the move, as they come, and a full buffer still stops it.
    static std::string late; // what comes in the move, half of it later
    static int delays;
    const auto step3 = [&](const std::string &in) {
        run(200);
        CH1.setCurrentPosition(0);
        CH1.setSpeed(0);
        late = in;
        delays = 0;
        hostOnDelay = [] {
            delays++;
            if (delays == 5)
                Serial.in += late.substr(0, late.size() / 2);
            if (delays == 8)
                Serial.in += late.substr(late.size() / 2);
        };
        Serial.out.clear();
        const unsigned long at = hostMs;
        Serial.in = "3,8,200,0,0,0\n";
        run(1);
        hostOnDelay = nullptr;
        return hostMs - at;
    };
    for (const char *in : {"OFF\n", "off \r\n", "1,1OFF\n", "1,15\nOFF\n", "1,15\n3,8,900,0,0,0\nOFF\n1,15\n", "0,1,900,50,200\n0,1,900,50,200\n0,1,900,50,200\nOFF\n"})
    {
        CHECK(step3(in) < 100 && printed("OK: off\r\n") && mode == 0);
        run(1);
        CHECK(!printed("1, 15") || strstr(in, "OFF\n1")); // what is behind it counts
        if (!strstr(in, "OFF\n1"))
            CHECK(!moving());
        send("OFF");
    }
    CHECK(step3("9\n") > 1900 && mode == 3); // a number waits
    run(1);
    CHECK(mode == 0 && printed("9, "));
    CHECK(step3("0,2,777,50,200\n0,3,666,50,200\n") > 1900 && CH2.maxSpeed() != 777);
    run(1);
    CHECK(CH2.maxSpeed() == 777 && CH3.maxSpeed() != 666);
    run(1);
    CHECK(CH3.maxSpeed() == 666);
    // Two moves waiting: an OFF that comes in the second one.
    step3("0,2,778,50,200\n3,8,400,0,0,0\n0,2,779,50,200\n");
    run(1);
    CHECK(CH2.maxSpeed() == 778);
    delays = 0;
    late = "0,2,780,50,200\n0,2,781,50,200\nOFF\n";
    hostOnDelay = [] {
        if (++delays == 5)
            Serial.in += late;
    };
    const unsigned long second = hostMs;
    run(1);
    hostOnDelay = nullptr;
    CHECK(hostMs - second < 100 && mode == 0 && waiting() == 0);
    run(3);
    CHECK(CH2.maxSpeed() == 778 && !moving());
    // 62 bytes may wait, 63 stop the move.
    CHECK(step3(std::string(62, '\n')) > 1900 && !printed("ERR"));
    run(70);
    CHECK(step3(std::string(63, '\n')) < 200 && printed("ERR: OVERRUN"));
    run(200);
    // Half a line that stops for 5 s is dropped: neither its rest nor a line end runs it.
    // An OFF in it counts, also with its rest only.
    struct { const char *half, *rest, *reply; int mode; } cuts[] = {
        {"1,15", "\n", "ERR: line cut", 0}, {"1,1", "5\n", "ERR: line cut", 0}, {"3,8,900,0,0,", "0\n", "ERR: line cut", 0}, {"1,", "1,15\n", "ERR: line cut", 0}, {"0,", "1,15,50,200\n", "ERR: line cut", 0}, {"3,1", "1,5,5,0,0\n", "ERR: line cut", 0},
        {"7777777777777777777777777777777777777777777777777777777", "1,15\n", "ERR: line cut", 0}, {"OFF", "\n", "OK: off", 0}, {"1,1OFF ", "\n1,15\n", "OK: off", 1},
        {"1,", "\n1,15\n", "ERR: line cut", 1},
        {"OF", "F\n", "ERR: line cut", 0}};
    for (const auto &c : cuts)
    {
        send("OFF");
        Serial.in = c.half;
        run(1);
        Serial.out.clear();
        run(4900);
        CHECK(mode == 0 && !printed("ERR"));
        run(200);
        CHECK(printed(c.reply)); // with nothing behind it
        Serial.in = c.rest;
        run(3);
        CHECK(printed(c.reply) && mode == c.mode && moving() == (c.mode == 1));
        CHECK(printed("ERR") == (c.reply[0] == 'E'));
    }
    send("OFF");
    // Behind a cut nothing but an OFF counts up to the next line end, and it is said why.
    Serial.in = "0,1,9";
    run(5100);
    CHECK(send("1,15") == "ERR: line cut, send it again\r\n" && mode == 0);
    CHECK(send("1,15").substr(0, 5) == "1, 15" && mode == 1);
    Serial.in = "0,1,9";
    run(5100);
    CHECK(send("xOFF").substr(0, 7) == "OK: off" && mode == 0);
    CHECK(send("1,15").substr(0, 5) == "1, 15" && mode == 1);
    Serial.in = "0,1,9";
    run(5100);
    Serial.in = std::string(63, 'x'); // an overrun ends that too
    run(150);
    CHECK(send("1,15").substr(0, 5) == "1, 15" && mode == 1);
    send("OFF");
    const auto state = [] {
        return std::vector<long>{mode, motorMask, pos1, pos2, pos3, pos4, inputSteps1, inputSteps2, inputSteps3, inputSteps4, CH1.currentPosition(), CH2.currentPosition(), CH3.currentPosition(), CH4.currentPosition()};
    };
    lateByte::cuts(run, state, {"1,15", "2,15,100,200,300,400", "3,1,1,5,5,0", "3,11,5,5,0,0", "0,1,15,50,200", "0,1,1000,30000,200", "0,2,15,5,5", "3,3,3,3,3,3"});
    // Two lines without the line end between them are no command either.
    for (const char *two : {"1,11,15", "1,1,15", "1,15,1", "1,15,1,15", "2,15,9,9,9,9,9", "0,1,1000,30000,200,1"})
        CHECK(send(two).substr(0, 4) == "ERR:" && mode == 0);
    // What is left of an old line does not make the next one old.
    Serial.in = "1,1";
    run(1);
    hostLevel[2] = LOW;
    run(5);
    hostLevel[2] = HIGH;
    run(5000);
    Serial.in = "\n1,15\n";
    run(2);
    CHECK(mode == 1 && moving());
    send("OFF");
    // One typed slowly counts.
    for (const char *k : {"1", ",", "1", "5", "\n"})
    {
        run(4900);
        Serial.in = k;
        run(1);
    }
    CHECK(mode == 1 && moving());
    send("OFF");
    // A byte that is there when the 5 s end, but not read yet, is not late.
    Serial.in = "1,1";
    run(1);
    hostMs += 5000;
    CHECK(send("5").substr(0, 5) == "1, 15" && mode == 1);
    lateByte::test(run, [] { return mode == 1; }, "1,1", "5\n", "1,15\n", "1,1OFF");
    // The same in a 3 move of 14 s, where it counts when a byte came, not when it is read.
    static struct { const char *half, *rest; int at, restAt; } inMove; // 100 is a second
    const auto longMove = [&](const char *half, int at, const char *rest, int restAt) {
        run(200);
        CH1.setCurrentPosition(0);
        inMove = {half, rest, at, restAt};
        delays = 0;
        hostOnDelay = [] {
            delays++;
            if (delays == inMove.at)
                Serial.in += inMove.half;
            if (delays == inMove.restAt)
                Serial.in += inMove.rest;
        };
        Serial.out.clear();
        const unsigned long at0 = hostMs;
        Serial.in = "3,8,1400,0,0,0\n";
        run(1);
        hostOnDelay = nullptr;
        return hostMs - at0;
    };
    CHECK(longMove("0,2,900,50,200\n1,1", 100, "5\n", 590) > 13000); // 4.9 s
    run(3);
    CHECK(mode == 1 && moving() && CH2.maxSpeed() == 900 && !printed("line cut"));
    send("OFF");
    CHECK(longMove("0,2,901,50,200\n1,1", 100, "5\n0,3,902,50,200\n", 610) > 13000 && printed("ERR: line cut")); // 5.1 s
    run(1);
    CHECK(CH2.maxSpeed() == 901 && CH3.maxSpeed() != 902);
    run(3);
    CHECK(mode == 3 && !moving() && CH3.maxSpeed() == 902);
    // What comes right behind an OFF is not lost with the lines before it: of
    // "12,15,50,0,0,0" a move would be left.
    CHECK(longMove("1,15\nOFF\n1", 100, "", 0) < 1100 && printed("OK: off"));
    CHECK(send("2,15,50,0,0,0").substr(0, 4) == "12, " && mode == 0);
    CHECK(longMove("1,15\nOFF\n1,15\n", 100, "", 0) < 1100 && !printed("1, 15"));
    run(2);
    CHECK(printed("1, 15") && mode == 1);
    send("OFF");
    // The rest behind a cut, in the move, partly in it, and after it.
    CHECK(longMove("0,2,905,50,200\n0,1,", 100, "1,15,50\n0,3,906,50,200\n", 700) > 13000);
    run(5);
    CHECK(mode == 3 && CH2.maxSpeed() == 905 && CH3.maxSpeed() == 906);
    CHECK(longMove("0,", 100, "1,1", 1395) > 13000);
    CHECK(send("5") == "ERR: line cut, send it again\r\n" && mode == 3);
    CHECK(longMove("0,", 100, "", 0) > 13000 && Serial.out.find("line cut") == Serial.out.rfind("line cut")); // said once
    CHECK(send("1,15") == "ERR: line cut, send it again\r\n" && mode == 3);
    CHECK(send("1,15").substr(0, 5) == "1, 15" && mode == 1);
    send("OFF");
    CHECK(longMove("1,1OFF", 100, "", 0) < 6200 && printed("OK: off"));
    run(1); // "Please select only one mode"
    CHECK(send("1,15") == "ERR: line cut, send it again\r\n" && mode == 0);
    CHECK(longMove("1,15\n1,15\n1,1OFF", 100, "\n", 610) < 6200 && printed("OK: off") && !printed("ERR"));
    run(3);
    CHECK(mode == 0 && !moving() && !printed("1, 15"));
    send("");
    CHECK(longMove("0,2,907,50,200\r\n\r", 100, "0,2,908,50,200\r\n", 700) > 13000); // nor is a line end cut
    run(2);
    CHECK(!printed("ERR") && CH2.maxSpeed() == 908);
    CHECK(longMove("0,2,903,50,200\n", 100, "0,2,904,50,200\n", 700) > 13000); // whole lines are not cut
    run(2);
    CHECK(!printed("ERR") && CH2.maxSpeed() == 904);
    CHECK(longMove("OF", 100, "F\n", 610) < 6200 && printed("ERR: line cut") && printed("OK: off"));
    CHECK(longMove("1,1", 100, "", 0) > 13000); // the rest 1 s after the move, 13 s late
    run(1000);
    Serial.in = "5\n";
    run(3);
    CHECK(printed("ERR: line cut") && mode != 1);
    CHECK(longMove("1,1", 1350, "", 0) > 13000); // and here 1.5 s
    run(1000);
    Serial.in = "5\n";
    run(3);
    CHECK(mode == 1 && !printed("line cut"));
    send("OFF");
    // Lines that waited when an e-stop ended the move are old after it.
    late = std::string(45, '\n') + "1,15\n"; // one a pass: the last is unread at the release
    delays = 0;
    hostOnDelay = [] {
        if (++delays == 5)
            Serial.in += late;
        if (delays == 7)
            hostIsr();
    };
    Serial.in = "3,8,200,0,0,0\n";
    run(1);
    hostOnDelay = nullptr;
    run(200);
    CHECK(!moving() && waiting() == 0 && printed("ERR: STALE"));
    // One that waited when the buffer filled up is dropped.
    CHECK(step3("1,15\n1,15\n" + std::string(60, '\n')) < 200 && printed("ERR: OVERRUN"));
    run(200);
    CHECK(!moving() && !printed("1, 15"));
    // Half an OFF in one move, and the rest in the next.
    step3("3,8,400,0,0,0\nOF");
    delays = 0;
    hostOnDelay = [] {
        if (++delays == 5)
            Serial.in += "F\n";
    };
    const unsigned long next = hostMs;
    run(1);
    hostOnDelay = nullptr;
    CHECK(hostMs - next < 100 && mode == 0);
    for (int m = 1; m <= 4; m++)
        send("0," + std::to_string(m) + ",1000,30000,200");

    // One LOW sample of the e-stop stops the motors in each mode, and release
    // starts nothing.
    for (const char *move : {"1,15", "2,15,9000,9000,-9000,9000"})
    {
        CHECK(send(move)[0] == move[0] && moving());
        Serial.out.clear();
        hostLevel[2] = LOW;
        CHECK(stepsIn(1) == 0 && printed("ERR: ESTOP, motors stopped\r\n"));
        CHECK(send(move).substr(0, 12) == "ERR: ESTOP\r\n");
        hostLevel[2] = HIGH;
        run(10);
        CHECK(send(move).substr(0, 12) == "ERR: ESTOP\r\n"); // inside the 25 ms release debounce
        run(30);
        CHECK(!moving());
    }
    // A stop shorter than a loop pass is caught by the interrupt.
    send("1,15");
    CHECK(moving());
    Serial.out.clear();
    hostIsr();
    CHECK(!moving() && printed("ERR: ESTOP, motors stopped\r\n"));
    Serial.out.clear();
    hostIsr();
    const unsigned long shortStop = hostMs;
    StepMode(15, 1000, 1000, 1000, 1000);
    CHECK(hostMs - shortStop < 100 && printed("ERR: ESTOP, motors stopped\r\n"));
    run(100);

    Serial.out.clear();
    hostLevel[2] = LOW;
    const unsigned long pressed = hostMs;
    StepMode(15, 1000, 1000, 1000, 1000);
    CHECK(hostMs - pressed < 100 && printed("ERR: ESTOP, motors stopped\r\n"));
    hostLevel[2] = HIGH;
    run(100);

    // A line that was begun before a stop, or during one, does not run after it.
    // One begun after the release does.
    struct { const char *before, *during, *after; } split[] = {{"1,", "", "15\n"}, {"", "1,", "15\n"}, {"1,15", "", "\n"}};
    for (const auto &l : split)
    {
        send("1,15");
        CHECK(moving());
        Serial.in = l.before;
        run(1);
        hostLevel[2] = LOW;
        run(50);
        Serial.in = l.during;
        run(1);
        hostLevel[2] = HIGH;
        run(100);
        Serial.out.clear();
        Serial.in = l.after;
        CHECK(!moving() && printed("ERR: STALE, send it again\r\n"));
        CHECK(send("1,15").substr(0, 5) == "1, 15" && moving());
    }
    // Bytes that still waited in the receive buffer when the stop ended.
    hostLevel[2] = LOW;
    run(1);
    hostLevel[2] = HIGH;
    run(25);
    Serial.in = "1,15\n1,1"; // unread when the pass begins that sees the release
    run(1);
    Serial.in += "5\n";
    CHECK(!moving());

    // Of the lines begun before a stop, a stop still counts, and one that is
    // malformed does not. It starts nothing.
    struct { const char *before, *after, *reply; int mode; } stops[] = {
        {"", "9\n", "9, ", 0}, {"-", "1\n", "-1, ", 0}, {" 4", ",7\n", "4, 7", 0}, {"OF", "F\n", "OK: off", 0}, {"1,1", "OFF\n", "OK: off", 0},
        {"9", ",1,15 x\n", "ERR: STALE", 1}, {"9 ", "1,15\n", "ERR: STALE", 1},
        {"1,", "0\n", "ERR: STALE", 1}, {"0", ",1,1000,50,0\n", "ERR: STALE", 1},
        {"2", ",15,5,5,5,5\n", "ERR: STALE", 1}, {"3", ",15,5,5,5,5\n", "ERR: STALE", 1},
        {"9,                                                 ", "\n", "ERR: STALE", 1}};
    for (const auto &l : stops)
    {
        send("1,15");
        Serial.in = l.before;
        run(1);
        hostLevel[2] = LOW;
        run(50);
        hostLevel[2] = HIGH;
        run(100);
        mode = 1; // as if something newer ran, to see what the line does
        motorMask = 0;
        Serial.out.clear();
        Serial.in = l.after;
        run(1);
        CHECK(printed(l.reply) && mode == l.mode && !moving());
        CHECK(send("0,4,1000,50,200").substr(0, 4) == "0, 4"); // the next line is a new one
        CHECK(l.mode || !printed("ERR"));
    }

    // A stop that ends while bytes are still being dropped does not make the
    // first line after them an old one.
    Serial.in = std::string(63, 'x');
    hostLevel[2] = LOW;
    run(50);
    hostLevel[2] = HIGH;
    for (int i = 0; i < 60; i++)
    {
        Serial.in += "1,15\n";
        run(1);
    }
    run(150);
    CHECK(!moving());
    CHECK(send("1,15").substr(0, 5) == "1, 15" && moving());

    // Without a mode the sketch says so once, each time it gets there: after a
    // start, a stop command, an e-stop and an overrun, also from a 3 move.
    const std::string idle = "Please select only one mode\r\n";
    const auto said = [&] {
        int n = 0;
        for (size_t at = 0; (at = Serial.out.find(idle, at)) != std::string::npos; at++)
            n++;
        return n;
    };
    for (const char *move : {"1,15", "2,15,9000,9000,9000,9000"})
        for (int how = 0; how < 3; how++)
        {
            CHECK(send(move)[0] == move[0]);
            run(500);
            CHECK(said() == 0);
            if (how == 0)
                Serial.in = "9\n";
            else if (how == 1)
                hostLevel[2] = LOW;
            else
                Serial.in = std::string(63, 'x');
            run(1000);
            hostLevel[2] = HIGH;
            run(1000);
            CHECK(said() == 1 && !moving());
        }
    send("9");
    run(100);
    CHECK(said() == 0);
    Serial.out.clear();
    Serial.in = "3,8,1000,0,0,0\n";
    hostOnDelay = [] { hostLevel[2] = LOW; }; // in the move
    run(1);
    CHECK(mode == 0 && said() == 0);
    hostOnDelay = nullptr;
    run(1);
    CHECK(said() == 1);
    hostLevel[2] = HIGH;
    run(1000);
    CHECK(said() == 1);
    return checkReport("test_serial");
}
