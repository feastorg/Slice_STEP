// Host stand-in for AccelStepper: the calls the sketch makes. A step is
// counted for each run() short of the target and each runSpeed() with a speed.
#pragma once
class AccelStepper
{
public:
    long position = 0, target = 0, steps = 0;
    float speed = 0, maxSpeed = 0;
    AccelStepper(int, int, int) {}
    void setMaxSpeed(float v) { maxSpeed = v; }
    void setAcceleration(float) {}
    void setSpeed(float v) { speed = v; }
    void moveTo(long p) { target = p; }
    long currentPosition() { return position; }
    void setCurrentPosition(long p) { position = target = p; speed = 0; }
    bool run()
    {
        if (position != target)
        {
            position += position < target ? 1 : -1;
            steps++;
        }
        return position != target;
    }
    bool runSpeed()
    {
        if (speed == 0)
            return false;
        position += speed > 0 ? 1 : -1;
        steps++;
        return true;
    }
};
