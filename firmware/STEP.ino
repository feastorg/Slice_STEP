// Include the AccelStepper Library
#include <AccelStepper.h>
#include <Wire.h>
#include <SPI.h>
#include <avr/wdt.h>
#include <bread_slice_core.h>
#include <bsc_parse.h>

#define I2C_ADR 20 //Set this however you want

typedef union //Define a float that can be broken up and sent via I2C
{
 float number;
 uint8_t bytes[4];
} FLOATUNION_t;

// bunches of these
FLOATUNION_t RX_P1;
FLOATUNION_t RX_P2;
FLOATUNION_t RX_P3;
FLOATUNION_t RX_P4;

// Define pin connections
const int dirPin1 = 13; // D13: the boot loader flashes it, so it must not be a STEP pin
const int stepPin1 = 6;
const int dirPin2 = 8;
const int stepPin2 = 7;
const int dirPin3 = 10;
const int stepPin3 = 9;
const int dirPin4 = 12;
const int stepPin4 = 11;

// Microstep mode is set in hardware, per driver, by solder jumpers on the
// back of the board (JP1-3 = driver 1 MS1-MS3 ... JP10-12 = driver 4).
// The A4988 pulls MS1-MS3 down internally: open = L, closed = H (VDD).
//   MS1 MS2 MS3
//    L   L   L   full step (all jumpers open, the default)
//    H   L   L   1/2 step
//    L   H   L   1/4 step
//    H   H   L   1/8 step
//    H   H   H   1/16 step
// The Nano does not drive MS1-MS3 (A6 and A7 are analog inputs only on the
// ATmega328P), so step counts here are in the mode the jumpers select.

// Variables for command parameters
int inputSteps1 = 0;
int inputSteps2 = 0;
int inputSteps3 = 0;
int inputSteps4 = 0;

int runSpeeds[4];  // for DC mode, from command 0
int pos1, pos2, pos3, pos4;

int F1;
int F2;
int F3;
int F4;

int F1_R=1;
int F2_R=1;
int F3_R=1;
int F4_R=1;

int Command;
int arg1;
int arg2;
int arg3, arg4, arg5;

byte motorMask; // which motors to use. bits 4-7 unused, bits 3-0 are motors 1-4 respectively for readability.
byte mode; //only valid inputs for now are 1, 2, 3. 


// Define motor interface type
#define motorInterfaceType 1

// Creates an instance
AccelStepper CH1(motorInterfaceType, stepPin1, dirPin1);
AccelStepper CH2(motorInterfaceType, stepPin2, dirPin2);
AccelStepper CH3(motorInterfaceType, stepPin3, dirPin3);
AccelStepper CH4(motorInterfaceType, stepPin4, dirPin4);

// The buffered bus e-stop, LOW = stop. No internal pull-up: it would hold an
// open line at run. The hardware disables the drivers in a stop; the sketch
// stops stepping, so that nothing moves when they come back on release.
bsc::EStop estop(2, bsc::EStop::NoPullUp);
void onEstop(bsc::EStop::Event e); // the builder does not declare it: its type has ::

const unsigned long RX_IDLE_MS = 100;
const unsigned long RX_LINE_MS = 5000; // a line that stops for longer is dropped
char line[50];           // the serial line in hand
byte lineLen = 0;        // stops at sizeof line, which marks a line too long
bool rxOverrun = false;  // dropping input until the line is idle
byte rxOld = 0;          // unread bytes from before the last e-stop release
bool rxStale = false;    // the line in hand has a byte from before it
char held[SERIAL_RX_BUFFER_SIZE - 1]; // what came during a StepMode move
byte heldLen = 0, heldAt = 0;         // and how much of it has been read since
byte heldSeen = 0;                    // or looked at for an OFF, in this move
byte offSeen = 0;        // letters of an OFF at the end of what was read
bool behindCut = false;  // up to the next line end is the rest of a line that was dropped
const char CUT = 24;     // marks that in held

// What reset the Nano, from the flags in MCUSR. optiboot clears them before the
// sketch starts, so behind it this is usually "unknown".
const __FlashStringHelper *resetCause(uint8_t flags) {
  if (flags & _BV(WDRF)) return F("watchdog");
  if (flags & _BV(PORF)) return F("power-on");
  if (flags & _BV(BORF)) return F("brown-out");
  if (flags & _BV(EXTRF)) return F("reset pin");
  return F("unknown");
}

void setup() {

  // The flag of a watchdog reset keeps the watchdog on, at 16 ms, whatever
  // wdt_disable() does. Without a bootloader nothing else clears it.
  const uint8_t resetFlags = MCUSR;
  MCUSR = 0;
  wdt_disable();
  estop.begin();

  Wire.begin(I2C_ADR);            // join i2c bus with address #8
  Wire.onReceive(receiveEvent); // register event
  Wire.onRequest(requestEvent);   // register event

  Serial.begin(115200);

  while (!Serial) delay(1); // wait for Serial on Leonardo/Zero, etc
  bsc::bootWait(estop, 500, onEstop);
  attachInterrupt(digitalPinToInterrupt(2), estopISR, FALLING);

  motorMask = 15; //all on by default (15 is the max.)

  config(1, 1000, 50, 200); //put some default parameters here
  config(2, 1000, 50, 200); //put some default parameters here
  config(3, 1000, 50, 200); //put some default parameters here
  config(4, 1000, 50, 200); //put some default parameters here

  // on a line of its own even if a reset cut one short
  Serial.println();
  Serial.print(F("STEP ready. Reset: "));
  Serial.print(resetCause(resetFlags));
  Serial.println(F(". Motors stopped, positions 0"));
  // the longest time between two wdt_reset() is 14.7 ms in simulation
  wdt_enable(WDTO_250MS);
}

void loop() {

  wdt_reset();
  pollEstop();
  pollStale();
  pollOverrun();
  if (!rxOverrun) {
    pollSerial();
  }

  //getFeedback();

  static byte lastMode = 255;
  const bool newMode = mode != lastMode;
  lastMode = mode;

  // check to make sure no mode overlap-- stop if yes
  switch(mode){
    case 1:
      //do a mode
      DCMode(motorMask);
      break;
    case 2:
      //do another
      ServoMode(motorMask, pos1, pos2, pos3, pos4); //make configurable
      break;
    case 3:
      //final one
      StepMode(motorMask, inputSteps1, inputSteps2, inputSteps3, inputSteps4); //make configurable
      break;
    default:
      //do nothing
      if (newMode) {
        Serial.println("Please select only one mode");
      }
      break;
  }

}

// The run speed is for DC mode only: AccelStepper keeps one speed, which a
// position move sets on every step. Setting it here in the other modes would
// run a motor past the position it stopped at.
void config(int channel, int maxspeed, int acc, int setspeed){

  if(channel >= 1 && channel <= 4){
    runSpeeds[channel - 1] = setspeed;
  }
  switch(channel){
    case 1:
      CH1.setMaxSpeed(maxspeed); //1000
      CH1.setAcceleration(acc); //50
      break;

    case 2:
      CH2.setMaxSpeed(maxspeed); //1000
      CH2.setAcceleration(acc); //50
      break;

    case 3:
      CH3.setMaxSpeed(maxspeed); //1000
      CH3.setAcceleration(acc); //50
      break;

    case 4:
      CH4.setMaxSpeed(maxspeed); //1000
      CH4.setAcceleration(acc); //50
      break;
  }
}

void applyRunSpeeds(){
  CH1.setSpeed(runSpeeds[0]);
  CH2.setSpeed(runSpeeds[1]);
  CH3.setSpeed(runSpeeds[2]);
  CH4.setSpeed(runSpeeds[3]);
}

void DCMode(byte mask){
  
  if(bitRead(mask, 3)){
    CH1.runSpeed();
  }
  if(bitRead(mask, 2)){
    CH2.runSpeed();
  }
  if(bitRead(mask, 1)){
    CH3.runSpeed();
  }
  if(bitRead(mask, 0)){
    CH4.runSpeed();
  }
  
}

void ServoMode(byte mask, int loc1, int loc2, int loc3, int loc4){

  //might need additional control stuff
  
  CH1.moveTo(loc1);
  CH2.moveTo(loc2);
  CH3.moveTo(loc3);
  CH4.moveTo(loc4);
  
  // Move the motor one step
  if(bitRead(mask, 3)){
    CH1.run();
  }
  if(bitRead(mask, 2)){
    CH2.run();
  }
  if(bitRead(mask, 1)){
    CH3.run();
  }
  if(bitRead(mask, 0)){
    CH4.run();
  }
  
}

void StepMode(byte useMask, int steps1, int steps2, int steps3, int steps4){

  int maxSteps = steps1;
  int steps[4] = {steps1, steps2, steps3, steps4};

  //determine the max amount of steps for loop length
  for(int j=0; j<4; j++){
    if(maxSteps<steps[j]){
      maxSteps = steps[j];
    }
  }

  CH1.moveTo(steps1);
  CH2.moveTo(steps2);
  CH3.moveTo(steps3);
  CH4.moveTo(steps4);

  
  heldLen -= heldAt; //left from the move before
  memmove(held, held + heldAt, heldLen);
  heldAt = heldSeen = 0;

  //loop through max steps, only step when activated or below required steps
  for(int i=0; i<maxSteps; i++){
    //this loop can take minutes, and only an OFF is obeyed in it
    wdt_reset();
    pollEstop();
    pollOverrun();
    if(estop.asserted() || rxOverrun || offInMove()){
      return;
    }
    if(bitRead(useMask, 3) && (i<steps1)){
      CH1.run();
    }
    if(bitRead(useMask, 2) && (i<steps2)){
      CH2.run();
    }
    if(bitRead(useMask, 1) && (i<steps3)){
      CH3.run();
    }
    if(bitRead(useMask, 0) && (i<steps4)){
      CH4.run();
    }
    Serial.print("l o o p ");
    Serial.println(i);
    delay(10);
  }

  //set steps to zero so it needs to be manually reset?
  inputSteps1 = 0;
  inputSteps2 = 0;
  inputSteps3 = 0;
  inputSteps4 = 0;
}

//Function to go grab feedback paths
void getFeedback(){
  
  F1 = analogRead(A0);
  F2 = analogRead(A1);
  F3 = analogRead(A2);
  F4 = analogRead(A3);

  Serial.print(F1); 
  Serial.print(", ");
  Serial.print(F2); 
  Serial.print(", ");
  Serial.print(F3);
  Serial.print(", ");
  Serial.println(F4);
  
}

void home(int axis, int path){
  
}

void receiveEvent(int howMany) {
  RX_P1.number = 0; RX_P2.number = 0; RX_P3.number = 0; RX_P4.number = 0;
  int ByteCount = 0;
  while (1 <= Wire.available()) { // loop through all but the last
    if (ByteCount == 0)
    {
      RX_P1.bytes[0] = Wire.read(); // receive a byte as character
    }
    else if (ByteCount == 1)
    {
      RX_P2.bytes[0] = Wire.read(); // receive a byte as character
    }
    else if (ByteCount == 2)
    {
      RX_P3.bytes[0] = Wire.read(); // receive a byte as character
    }
    else if (ByteCount == 3)
    {
      RX_P4.bytes[ByteCount] = Wire.read(); // receive a byte as character
    }
    ByteCount++;
  }

}

void requestEvent() {

  //Send parameters if set to be requested
  if(F1_R){
    for (int i = 0; i <=3; i++)
    {
      Wire.write(RX_P1.bytes[i]);
    }
  }
  if(F2_R){
    for (int i = 0; i <=3; i++)
    {
      Wire.write(RX_P2.bytes[i]);
    }
  }
  if(F3_R){
    for (int i = 0; i <=3; i++)
    {
      Wire.write(RX_P3.bytes[i]);
    }
  }
  if(F4_R){
    for (int i = 0; i <=3; i++)
    {
      Wire.write(RX_P4.bytes[i]);
    }
  }
}

// Stops all four motors at once and drops their targets. The drivers stay
// enabled and hold position: only the e-stop line switches ~ENABLE.
void stopMotors() {
  mode = 0;
  CH1.setCurrentPosition(CH1.currentPosition()); //also sets the speed to 0
  CH2.setCurrentPosition(CH2.currentPosition());
  CH3.setCurrentPosition(CH3.currentPosition());
  CH4.setCurrentPosition(CH4.currentPosition());
  inputSteps1 = 0;
  inputSteps2 = 0;
  inputSteps3 = 0;
  inputSteps4 = 0;
}

// Nothing moves again on release until a new mode command.
void onEstop(bsc::EStop::Event e) {
  if (e == bsc::EStop::Pressed) {
    stopMotors();
    Serial.println(F("ERR: ESTOP, motors stopped"));
  }
}

// A stop can be shorter than a loop pass. The hardware disables the drivers for
// as long as it lasts, so the motors lose steps: it counts as any other stop.
volatile bool stopEdge = false;
void estopISR() {
  stopEdge = true;
}

void pollEstop() {
  noInterrupts();
  bool edge = stopEdge;
  stopEdge = false;
  interrupts();
  onEstop(estop.update(edge || digitalRead(2) == LOW, millis()));
}

// A line begun before an e-stop, or while it lasted, must not run after it:
// only a new command may move a motor.
void pollStale() {
  static uint8_t stops = 0;
  if (estop.asserted() || estop.count() == stops) {
    return;
  }
  stops = estop.count();
  rxOld = waiting();
  rxStale = lineLen > 0;
}

int waiting() {
  return heldLen - heldAt + Serial.available();
}

char readRx() {
  if (heldAt == heldLen) {
    return Serial.read();
  }
  const char c = held[heldAt++];
  if (heldAt == heldLen) {
    heldAt = heldLen = 0;
  }
  return c;
}

// Follows every byte of the lines. At the end of one that ends in OFF it stops the
// motors, whatever is before it, and returns true: refused behind a cut line, it
// would leave them running, and a number there can join up into a command.
bool takeOff(char c) {
  if (c == '\r' || c == '\0' || (c == ' ' && offSeen == 3)) {
    return false;
  }
  c = toupper(c);
  if (c == '\n' && offSeen == 3) {
    offSeen = 0;
    stopMotors();
    Serial.println(F("OK: off"));
    return true;
  }
  offSeen = c == 'O' ? 1 : c == 'F' && (offSeen == 1 || offSeen == 2) ? offSeen + 1 : 0;
  return false;
}

// Half a line would wait for ever: its rest, or just a line end, would run it hours
// later. So it is dropped once it has waited for RX_LINE_MS, also if nothing more comes.
// n is how many bytes wait: asked again, a byte that came in between would be read
// without this check.
bool cut(int n, bool half) {
  static unsigned long lastByte = 0;
  const bool late = !n && half && millis() - lastByte >= RX_LINE_MS;
  if (n || late) {
    lastByte = millis();
  }
  return late;
}

// What such a line leaves: only an OFF at its end counts, and half an OFF with its rest.
// Its rest can look like a command: of "0,1,15" the "1,15" runs the motors.
bool dropCut() {
  if (offSeen == 3) {
    return takeOff('\n');
  }
  Serial.println(F("ERR: line cut, send it again"));
  return false;
}

// In a StepMode move, which can take minutes: keeps the lines that come for later,
// but an OFF ends the move, and drops those before it.
bool offInMove() {
  while (heldSeen < heldLen) {
    if (takeOff(held[heldSeen++])) {
      heldAt = heldSeen; //what is behind it counts
      if (heldAt == heldLen) {
        heldAt = heldLen = 0;
      }
      return true;
    }
  }
  int n = Serial.available();
  if (cut(n, heldLen && held[heldLen - 1] != '\n' && held[heldLen - 1] != CUT)) {
    if (dropCut()) {
      heldLen = 0;
      behindCut = true;
      return true;
    }
    held[heldLen++] = CUT; //there is room: 63 bytes are an overrun
    heldSeen = heldLen;
  }
  while (n-- && heldLen < sizeof held) {
    const char c = Serial.read();
    if (c != '\r') { //alone it would look like half a line
      held[heldLen++] = c;
    }
  }
  return false;
}

// A full receive buffer may have lost bytes, and what is left can join up into
// a command that was never sent, such as a longer move. So nothing from before
// the line has been idle for RX_IDLE_MS is used. The lost bytes may have been
// a stop, so the motors stop until a new mode command. The core gives no sign
// of a loss, but the buffer stays full until it is read, so this runs every
// pass, and in StepMode's loop.
void pollOverrun() {
  static unsigned long lastRx = 0;
  if (!rxOverrun) {
    if (waiting() < SERIAL_RX_BUFFER_SIZE - 1) {
      return;
    }
    rxOverrun = true;
    lineLen = 0;
    behindCut = false;
    rxStale = false;
    stopMotors();
    Serial.println(F("ERR: OVERRUN, motors stopped"));
    lastRx = millis();
  }
  while (waiting()) {
    readRx();
    lastRx = millis();
  }
  if (millis() - lastRx >= RX_IDLE_MS) {
    rxOverrun = false;
    rxOld = 0; // those were dropped with the rest
  }
}

// At most one line per loop pass.
void pollSerial() {
  int n = Serial.available();
  if (cut(n, lineLen && heldAt == heldLen)) {
    lineLen = 0;
    rxStale = false;
    behindCut = true;
    dropCut();
    return;
  }
  n += heldLen - heldAt;
  while (n--) {
    char inChar = readRx();
    if (rxOld) {
      rxOld--;
      rxStale = true;
    }
    if (inChar == CUT) {
      behindCut = true;
      continue;
    }
    if (takeOff(inChar)) {
      behindCut = false;
      lineLen = 0;
      rxStale = false;
      return;
    }
    if (inChar == '\r') {
      continue;
    }
    if (inChar == '\0') {
      lineLen = sizeof line; //it would end the line early
    }
    if (inChar != '\n') {
      if (lineLen < sizeof line) {
        line[lineLen++] = inChar;
      }
      continue;
    }
    bool fits = lineLen < sizeof line;
    if (fits) {
      line[lineLen] = '\0';
    }
    bool stale = rxStale && lineLen;
    lineLen = 0;
    rxStale = false;
    if (behindCut) {
      behindCut = false;
      if (line[0] || !fits) {
        Serial.println(F("ERR: line cut, send it again"));
      }
    }
    else if (!fits) {
      Serial.println(stale ? F("ERR: STALE, send it again") : F("ERR: line too long"));
    }
    else if (line[0]) {
      handleLine(stale);
    }
    return;
  }
}

// "<command>,<arg1>,...", up to five arguments, whole numbers. Commands 0 to 3 need as
// many as they use, no more: "1,1" and "1,15" without the line end between them are no
// command. Anything else is refused and changes nothing. Of the stale lines only a stop
// counts.
void handleLine(bool stale) {
  long v[6];
  byte n = 0;
  bool ok = true;
  char *rest = line;
  while (rest && ok) {
    char *field = rest;
    rest = strchr(field, ',');
    if (rest) {
      *rest++ = '\0';
    }
    while (*field == ' ') {
      field++;
    }
    ok = n < 6 && bsc::parseLong(field, -32768, 32767, &v[n]);
    n++;
  }
  const byte needs[4] = {5, 2, 6, 6}; //fields of commands 0 to 3
  ok = ok && (v[0] < 0 || v[0] > 3 || n == needs[v[0]]);
  if (ok && v[0] == 0) {
    //a max speed of 0 would stall a move until the next command 0
    ok = v[1] >= 1 && v[1] <= 4 && v[2] >= 1 && v[3] >= 1;
  }
  else if (ok && v[0] >= 1 && v[0] <= 3) {
    ok = v[1] >= 0 && v[1] <= 15;
  }
  if (stale && (!ok || (v[0] >= 0 && v[0] <= 3))) {
    Serial.println(F("ERR: STALE, send it again"));
    return;
  }
  if (!ok) {
    Serial.println(F("ERR: want whole numbers: 0,motor 1-4,max speed,accel,speed | 1,mask 0-15 | 2 or 3,mask,m1,m2,m3,m4 | OFF"));
    return;
  }

  if (estop.asserted() && v[0] >= 1 && v[0] <= 3) {
    Serial.println(F("ERR: ESTOP"));
    return;
  }

  int *const args[6] = {&Command, &arg1, &arg2, &arg3, &arg4, &arg5};
  for (byte i = 0; i < n; i++) {
    *args[i] = v[i];
  }

  Serial.print(Command);
  Serial.print(", ");
  Serial.print(arg1);
  Serial.print(", ");
  Serial.print(arg2);
  Serial.print(", ");
  Serial.print(arg3);
  Serial.print(", ");
  Serial.print(arg4);
  Serial.print(", ");
  Serial.println(arg5);

  switch(Command){

    //disperse gathered variables according to command issued
    case 0: //set-up command
      config(arg1, arg2, arg3, arg4);
      if(mode == 1){
        applyRunSpeeds();
      }
      break;

    case 1: //DC Mode command
      mode = Command;
      motorMask = arg1;
      applyRunSpeeds();
      break;

    case 2: //Servo Mode command
      if(mode == 1){
        stopMotors(); //so that the move starts from standstill
      }
      mode = Command;
      motorMask = arg1;
      pos1 = arg2;
      pos2 = arg3;
      pos3 = arg4;
      pos4 = arg5;
      break;

    case 3: //Single step command
      if(mode == 1){
        stopMotors();
      }
      mode = Command;
      motorMask = arg1;
      inputSteps1 = arg2;
      inputSteps2 = arg3;
      inputSteps3 = arg4;
      inputSteps4 = arg5;
      break;

    default:
      stopMotors();
      Serial.println("oopsie poopsie, that's not a command, silly");

  }
}
