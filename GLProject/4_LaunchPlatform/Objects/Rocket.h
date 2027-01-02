#ifndef LAUNCH_ROCKET_H
#define LAUNCH_ROCKET_H

#include <vector>

namespace launch {

// Small, dependency-free 3D vector used by the whole LaunchPlatform module.
struct Vec3 {
    float x, y, z;
    Vec3() : x(0.0f), y(0.0f), z(0.0f) {}
    Vec3(float px, float py, float pz) : x(px), y(py), z(pz) {}
};

// ---------------------------------------------------------------------------
// Rocket
// ---------------------------------------------------------------------------
// Procedural, hand-built rocket (no imported 3D model).  Geometry is created
// from GLU primitives and hand-written fin prisms.  The class owns:
//   * its pose (position + small pitch/tilt angles while flying),
//   * engine throttle animation (flickering flame),
//   * a small particle system (bubbles / steam under water).
// LaunchAnimation decides *where* the rocket is; Rocket only knows how to
// look and update its own effects.
// ---------------------------------------------------------------------------
class Rocket {
public:
    enum State {
        ON_PAD = 0,   // resting on the launch mount
        IGNITION,     // engines spooling up during the countdown
        FLIGHT,       // ascending on the sine-wave path
        SPENT         // flight finished, wait for reset
    };

    Rocket();

    // Put the rocket back on the pad and clear all effects/particles.
    void reset();

    // Pose is expressed in LaunchPlatform local coordinates.  (x, y, z) is
    // the engine exit plane (bottom of the rocket).  tiltX rotates around X
    // (lean toward +Z) and tiltZ rotates around Z (lean toward +X), radians.
    void setPose(float x, float y, float z, float tiltX = 0.0f, float tiltZ = 0.0f);

    // Desired throttle 0..1; the actual throttle eases toward it each update.
    void setThrottle(float target);
    float getThrottle() const { return throttle_; }
    float getTargetThrottle() const { return targetThrottle_; }

    void setState(State state);
    State getState() const { return state_; }

    Vec3 getPosition() const { return pos_; }

    // Position of the main engine glow in platform-local coordinates.
    Vec3 getEngineGlowPosition() const;

    // Distance from the engine exit plane to the tip of the nose cone.
    static float getHeight() { return 10.2f; }

    // Advance flame flicker and exhaust bubbles.  Call once per frame.
    void update(float dt);

    // Draw the whole rocket (opaque body + additive flame + bubbles).
    // cameraPosLocal is only used to scale particle sizes with distance.
    void draw(const Vec3& cameraPosLocal);

private:
    struct Particle {
        Vec3 pos;
        Vec3 vel;
        float life;
        float maxLife;
        float size;
        float drift;
    };

    void spawnExhaust();
    void drawBody();
    void drawFlame();
    void drawParticles(const Vec3& cameraPosLocal);

    State state_;
    Vec3 pos_;
    float tiltX_;
    float tiltZ_;
    float throttle_;
    float targetThrottle_;
    float time_;
    float spawnAccumulator_;
    int nozzleCounter_;
    std::vector<Particle> particles_;
};

} // namespace launch

#endif // LAUNCH_ROCKET_H
