#include "LaunchAnimation.h"
#include "../Objects/Rocket.h"

#include <algorithm>
#include <cmath>

namespace launch {

const float LaunchAnimation::COUNTDOWN_SECONDS = 5.0f;
const float LaunchAnimation::FLIGHT_SECONDS = 9.0f;
const float LaunchAnimation::RESET_DELAY = 4.0f;
const float LaunchAnimation::PAD_ROCKET_BASE_Y = 1.25f;

const float LaunchAnimation::SINE_AMPLITUDE = 2.20f;
const float LaunchAnimation::SINE_OMEGA = 1.25f;
const float LaunchAnimation::LIFTOFF_SPEED = 2.60f;
const float LaunchAnimation::ACCELERATION = 0.62f;

namespace {

inline float clamp01(float v)
{
    return std::max(0.0f, std::min(1.0f, v));
}

// Classic Hermite smoothstep: zero derivative at both edges, so mechanisms
// start and stop gently instead of snapping.
float smoothstep(float edge0, float edge1, float x)
{
    if (edge1 <= edge0) return x >= edge1 ? 1.0f : 0.0f;
    float t = clamp01((x - edge0) / (edge1 - edge0));
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

LaunchAnimation::LaunchAnimation()
    : phase_(IDLE), phaseTime_(0.0f), armOpen_(0.0f), clampOpen_(0.0f),
      lever_(0.0f), cameraShake_(0.0f), currentAltitude_(0.0f)
{
}

void LaunchAnimation::reset()
{
    phase_ = IDLE;
    phaseTime_ = 0.0f;
    armOpen_ = 0.0f;
    clampOpen_ = 0.0f;
    lever_ = 0.0f;
    cameraShake_ = 0.0f;
    currentAltitude_ = 0.0f;
}

bool LaunchAnimation::startCountdown()
{
    if (phase_ == COUNTDOWN || phase_ == FLIGHT) return false;
    phase_ = COUNTDOWN;
    phaseTime_ = 0.0f;
    armOpen_ = 0.0f;
    clampOpen_ = 0.0f;
    lever_ = 0.0f;
    cameraShake_ = 0.0f;
    currentAltitude_ = 0.0f;
    return true;
}

float LaunchAnimation::getCountdownRemaining() const
{
    if (phase_ != COUNTDOWN) return 0.0f;
    return std::max(0.0f, COUNTDOWN_SECONDS - phaseTime_);
}

float LaunchAnimation::getCountdownProgress() const
{
    if (phase_ == COUNTDOWN) return clamp01(phaseTime_ / COUNTDOWN_SECONDS);
    if (phase_ == IDLE) return 0.0f;
    return 1.0f;
}

float LaunchAnimation::getFlightTime() const
{
    if (phase_ == FLIGHT) return phaseTime_;
    if (phase_ == COMPLETE) return FLIGHT_SECONDS;
    return 0.0f;
}

float LaunchAnimation::getMaxAltitude() const
{
    return LIFTOFF_SPEED * FLIGHT_SECONDS
         + 0.5f * ACCELERATION * FLIGHT_SECONDS * FLIGHT_SECONDS;
}

const char* LaunchAnimation::phaseName(Phase phase)
{
    switch (phase) {
    case IDLE:      return "IDLE";
    case COUNTDOWN: return "COUNTDOWN";
    case FLIGHT:    return "FLIGHT";
    case COMPLETE:  return "COMPLETE";
    }
    return "?";
}

// ---------------------------------------------------------------------------
// Sine-wave trajectory
// ---------------------------------------------------------------------------
// Horizontal motion:  x(t) = A * s(t) * sin(omega * t)
//                      z(t) = 0.28 * A * s(t) * sin(0.64 * omega * t)
// with a slowly growing factor s(t) = 0.45 + 0.55 * t / T.  The small z
// component makes the path a 3D spiral-ish sine instead of a flat 2D curve.
// Vertical motion:    y(t) = v0 * t + 1/2 * a * t^2
// Velocity:           vx = dx/dt,  vz = dz/dt,  vy = v0 + a*t
// Lean angles:        tiltZ = -atan2(vx, vy), tiltX = atan2(vz, vy)
// The minus sign on tiltZ is needed because a positive OpenGL rotation about
// Z moves the +Y nose toward -X.
void LaunchAnimation::evaluateFlight(float t, float& x, float& y, float& z,
                                     float& tiltX, float& tiltZ)
{
    const float T = FLIGHT_SECONDS;
    float tc = std::max(0.0f, std::min(T, t));
    float u = tc / T;
    float s = 0.45f + 0.55f * u;
    float ds = 0.55f / T; // ds/dt while inside [0, T]

    float phase1 = SINE_OMEGA * tc;
    x = SINE_AMPLITUDE * s * std::sin(phase1);
    float vx = SINE_AMPLITUDE * (ds * std::sin(phase1) + s * SINE_OMEGA * std::cos(phase1));

    float wz = 0.64f * SINE_OMEGA;
    float phase2 = wz * tc;
    z = 0.28f * SINE_AMPLITUDE * s * std::sin(phase2);
    float vz = 0.28f * SINE_AMPLITUDE * (ds * std::sin(phase2) + s * wz * std::cos(phase2));

    y = LIFTOFF_SPEED * tc + 0.5f * ACCELERATION * tc * tc;
    float vy = LIFTOFF_SPEED + ACCELERATION * tc;

    // Clamp the denominator only to avoid a divide-by-zero in the first
    // instant; vy is always >= 2.6 m/s in practice.
    float denom = std::max(0.5f, vy);
    tiltZ = -std::atan2(vx, denom);
    tiltX =  std::atan2(vz, denom);
}

// ---------------------------------------------------------------------------
// Pose helpers
// ---------------------------------------------------------------------------
void LaunchAnimation::applyIdlePose(Rocket& rocket, float padY)
{
    rocket.setPose(0.0f, padY, 0.0f, 0.0f, 0.0f);
    rocket.setThrottle(0.0f);
}

void LaunchAnimation::applyFlightPose(Rocket& rocket, float t)
{
    float x, y, z, tiltX, tiltZ;
    evaluateFlight(t, x, y, z, tiltX, tiltZ);
    rocket.setPose(x, PAD_ROCKET_BASE_Y + y, z, tiltX, tiltZ);
    currentAltitude_ = y;
}

// ---------------------------------------------------------------------------
// Main timeline update
// ---------------------------------------------------------------------------
void LaunchAnimation::update(float dt, Rocket& rocket)
{
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.1f) dt = 0.1f; // keep the simulation stable after a stall

    switch (phase_) {
    case IDLE:
        applyIdlePose(rocket, PAD_ROCKET_BASE_Y);
        rocket.setState(Rocket::ON_PAD);
        armOpen_ = 0.0f;
        clampOpen_ = 0.0f;
        lever_ = 0.0f;
        cameraShake_ = 0.0f;
        currentAltitude_ = 0.0f;
        break;

    case COUNTDOWN: {
        phaseTime_ += dt;
        float t = phaseTime_;

        // 1) Crew access arm swings away first (0.15 s -> 1.75 s).
        armOpen_ = smoothstep(0.15f, 1.75f, t);
        // 2) Hold-down clamps release just before ignition (3.55 s -> 4.9 s).
        clampOpen_ = smoothstep(3.55f, 4.90f, t);
        // 3) Control lever is pulled during the first second.
        lever_ = smoothstep(0.05f, 0.85f, t);

        applyIdlePose(rocket, PAD_ROCKET_BASE_Y);
        rocket.setState(Rocket::IGNITION);

        // Engines idle at 6 %, then spool up during the final 1.2 seconds.
        float spool = smoothstep(3.80f, 5.0f, t);
        rocket.setThrottle(0.06f + 0.94f * spool);

        // Shaking grows as thrust builds and vanishes at liftoff.
        cameraShake_ = 0.012f + 0.085f * smoothstep(3.60f, 5.0f, t);
        currentAltitude_ = 0.0f;

        if (phaseTime_ >= COUNTDOWN_SECONDS) {
            phase_ = FLIGHT;
            phaseTime_ = 0.0f;
            rocket.setState(Rocket::FLIGHT);
            rocket.setThrottle(1.0f);
            applyFlightPose(rocket, 0.0f);
            cameraShake_ = 0.13f;
        }
        break;
    }

    case FLIGHT: {
        phaseTime_ += dt;
        float t = phaseTime_;
        armOpen_ = 1.0f;
        clampOpen_ = 1.0f;
        lever_ = 1.0f;
        rocket.setState(Rocket::FLIGHT);
        rocket.setThrottle(1.0f);

        if (t >= FLIGHT_SECONDS) {
            phase_ = COMPLETE;
            phaseTime_ = 0.0f;
            rocket.setState(Rocket::SPENT);
            rocket.setThrottle(0.0f);
            applyFlightPose(rocket, FLIGHT_SECONDS);
            cameraShake_ = 0.0f;
        } else {
            applyFlightPose(rocket, t);
            // Strong rumble for ~1.3 s after liftoff, then calm.
            cameraShake_ = 0.13f * (1.0f - smoothstep(0.0f, 1.30f, t));
        }
        break;
    }

    case COMPLETE: {
        phaseTime_ += dt;
        rocket.setThrottle(0.0f);
        cameraShake_ = 0.0f;

        // Gently return the mechanisms while the burnt-out rocket is away.
        armOpen_ = 1.0f - smoothstep(RESET_DELAY - 1.6f, RESET_DELAY, phaseTime_);
        clampOpen_ = 1.0f - smoothstep(RESET_DELAY - 2.2f, RESET_DELAY - 0.6f, phaseTime_);
        lever_ = 1.0f - smoothstep(0.0f, 1.3f, phaseTime_);

        if (phaseTime_ >= RESET_DELAY) {
            reset();
            rocket.reset();
            applyIdlePose(rocket, PAD_ROCKET_BASE_Y);
        }
        break;
    }
    }
}

} // namespace launch
