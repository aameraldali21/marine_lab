#ifndef LAUNCH_ANIMATION_H
#define LAUNCH_ANIMATION_H

namespace launch {

class Rocket;

// ---------------------------------------------------------------------------
// LaunchAnimation
// ---------------------------------------------------------------------------
// Timeline + state machine of the launch sequence.  It does not draw
// anything: it only computes numbers (rocket pose, gantry arm angle, clamp
// state, lever position, camera shake) from elapsed time.  LaunchPlatform
// reads those numbers while rendering, which keeps animation logic separate
// from OpenGL code and makes the maths easy to test and explain.
//
//   IDLE --startCountdown()--> COUNTDOWN --(5 s)--> FLIGHT --(9 s)--> COMPLETE
//     ^                                                                |
//     +---------------------- after 4 s (auto reset) ------------------+
// ---------------------------------------------------------------------------
class LaunchAnimation {
public:
    enum Phase {
        IDLE = 0,
        COUNTDOWN,
        FLIGHT,
        COMPLETE
    };

    // Timeline constants (seconds).  They are public so the HUD / report can
    // quote the same numbers the simulation uses.
    static const float COUNTDOWN_SECONDS; // 5.0 s
    static const float FLIGHT_SECONDS;    // 9.0 s
    static const float RESET_DELAY;       // 4.0 s after burnout
    static const float PAD_ROCKET_BASE_Y; // engine plane height on the pad

    // Sine-wave path parameters:  x(t) = A(t) * sin(omega * t)
    static const float SINE_AMPLITUDE;    // metres
    static const float SINE_OMEGA;        // radians / second
    static const float LIFTOFF_SPEED;     // initial vertical speed, m/s
    static const float ACCELERATION;      // vertical acceleration, m/s^2

    LaunchAnimation();

    // Return to IDLE and clear all smoothly animated equipment values.
    void reset();

    // Begin the countdown.  Returns false if a launch is already running.
    bool startCountdown();

    // Advance the timeline and write the new pose/throttle into the rocket.
    void update(float dt, Rocket& rocket);

    Phase getPhase() const { return phase_; }
    bool isBusy() const { return phase_ == COUNTDOWN || phase_ == FLIGHT; }
    bool isCountingDown() const { return phase_ == COUNTDOWN; }
    bool isFlying() const { return phase_ == FLIGHT; }
    bool isComplete() const { return phase_ == COMPLETE; }

    float getPhaseTime() const { return phaseTime_; }
    float getCountdownRemaining() const;
    float getCountdownProgress() const;
    float getFlightTime() const;

    // 0 = attached / closed / up, 1 = retracted / open / pulled.
    float getArmOpen() const { return armOpen_; }
    float getClampOpen() const { return clampOpen_; }
    float getLever() const { return lever_; }

    // Suggested camera-shake amplitude in metres (0 when quiet).
    float getCameraShake() const { return cameraShake_; }

    // Current altitude above the pad base and maximum altitude of the trip.
    float getCurrentAltitude() const { return currentAltitude_; }
    float getMaxAltitude() const;

    // Evaluate the flight path at flight time t (seconds after liftoff).
    //   x, y, z : position relative to the rocket's parked position
    //   tiltX   : lean towards +Z in radians (rotation about X)
    //   tiltZ   : lean towards +X in radians (rotation about Z)
    // Horizontal displacement is a growing-amplitude sine wave while y grows
    // quadratically; the lean is computed from the path derivative so the
    // rocket always points along its velocity vector.
    static void evaluateFlight(float t, float& x, float& y, float& z,
                               float& tiltX, float& tiltZ);

    static const char* phaseName(Phase phase);

private:
    void applyIdlePose(Rocket& rocket, float padY);
    void applyFlightPose(Rocket& rocket, float t);

    Phase phase_;
    float phaseTime_;
    float armOpen_;
    float clampOpen_;
    float lever_;
    float cameraShake_;
    float currentAltitude_;
};

} // namespace launch

#endif // LAUNCH_ANIMATION_H
