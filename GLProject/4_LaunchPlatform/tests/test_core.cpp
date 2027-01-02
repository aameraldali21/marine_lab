// ===========================================================================
// Console unit tests for the non-GL logic of Area 4 (no window required).
//
// Build:
//   g++ -std=c++17 -O2 -Wall -Wextra tests/test_core.cpp
//       Areas/LaunchPlatform.cpp Objects/Rocket.cpp
//       Systems/LaunchAnimation.cpp Systems/AudioSystem.cpp
//       -o build/test_core.exe -lopengl32 -lglu32 -lwinmm
// ===========================================================================
#include "../Areas/LaunchPlatform.h"

#include <cmath>
#include <cstdio>

using namespace launch;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        ++g_checks;                                                            \
        if (!(cond)) {                                                         \
            ++g_failures;                                                      \
            std::printf("  FAIL line %d: %s\n", __LINE__, #cond);              \
        }                                                                      \
    } while (0)

static bool nearf(float a, float b, float eps = 1e-3f)
{
    return std::fabs(a - b) <= eps;
}

static void testSinePath()
{
    std::printf("[1] Sine-wave trajectory\n");
    float x, y, z, tx, tz;
    LaunchAnimation::evaluateFlight(0.0f, x, y, z, tx, tz);
    CHECK(nearf(x, 0.0f));
    CHECK(nearf(y, 0.0f));
    CHECK(nearf(z, 0.0f));

    // At t = 1 s: y = 2.6*1 + 0.5*0.62*1 = 2.91 m.
    LaunchAnimation::evaluateFlight(1.0f, x, y, z, tx, tz);
    CHECK(nearf(y, 2.91f));
    CHECK(x > 0.2f);            // moving towards +X at this instant
    CHECK(tz < 0.0f);           // ... so the nose leans towards +X

    // The amplitude factor s(t) grows from 0.45 to 1.0, so |x| <= 2.2 m.
    float maxAbsX = 0.0f;
    float prevY = -1.0f;
    bool monotonic = true;
    for (int i = 0; i <= 900; ++i) {
        float t = LaunchAnimation::FLIGHT_SECONDS * i / 900.0f;
        LaunchAnimation::evaluateFlight(t, x, y, z, tx, tz);
        maxAbsX = std::max(maxAbsX, std::fabs(x));
        if (y <= prevY) monotonic = false;
        prevY = y;
    }
    CHECK(maxAbsX <= LaunchAnimation::SINE_AMPLITUDE + 1e-3f);
    CHECK(maxAbsX > 1.8f);      // the sine swing is actually used
    CHECK(monotonic);

    // Sine changes sign: around t = pi/omega (~2.513 s) x crosses zero.
    LaunchAnimation::evaluateFlight(2.513f, x, y, z, tx, tz);
    CHECK(std::fabs(x) < 0.12f);
    LaunchAnimation::evaluateFlight(3.77f, x, y, z, tx, tz); // sin(4.71) ~ -1
    CHECK(x < -1.2f);
    CHECK(tz > 0.0f); // now leaning back towards -X

    // At the end of the flight y equals the documented maximum altitude.
    LaunchAnimation::evaluateFlight(LaunchAnimation::FLIGHT_SECONDS, x, y, z, tx, tz);
    float expected = LaunchAnimation::LIFTOFF_SPEED * LaunchAnimation::FLIGHT_SECONDS
                   + 0.5f * LaunchAnimation::ACCELERATION
                   * LaunchAnimation::FLIGHT_SECONDS * LaunchAnimation::FLIGHT_SECONDS;
    CHECK(nearf(y, expected, 0.01f));
}

static void testTimeline()
{
    std::printf("[2] Launch timeline / state machine\n");
    Rocket rocket;
    LaunchAnimation anim;
    rocket.reset();
    anim.reset();

    CHECK(anim.getPhase() == LaunchAnimation::IDLE);
    CHECK(!anim.startCountdown() == false); // first call must succeed
    CHECK(!anim.startCountdown());          // a second call while busy fails
    CHECK(anim.isCountingDown());

    const float dt = 1.0f / 120.0f;
    int steps = 0;
    while (anim.isCountingDown() && steps < 2000) {
        anim.update(dt, rocket);
        rocket.update(dt);
        ++steps;
    }
    CHECK(anim.isFlying());
    CHECK(steps >= 590 && steps <= 610);    // 5.0 s at 120 Hz
    CHECK(nearf(anim.getArmOpen(), 1.0f, 0.01f));
    CHECK(nearf(anim.getClampOpen(), 1.0f, 0.01f));
    CHECK(nearf(anim.getLever(), 1.0f, 0.01f));
    CHECK(rocket.getState() == Rocket::FLIGHT);
    CHECK(rocket.getThrottle() > 0.75f); // engines are still spooling up to 100 %
    CHECK(nearf(rocket.getPosition().y, LaunchAnimation::PAD_ROCKET_BASE_Y, 0.01f));

    // Advance a little and check that the pose matches evaluateFlight().
    for (int i = 0; i < 60; ++i) { anim.update(dt, rocket); rocket.update(dt); }
    float x, y, z, tx, tz;
    LaunchAnimation::evaluateFlight(anim.getFlightTime(), x, y, z, tx, tz);
    CHECK(nearf(rocket.getPosition().x, x, 0.02f));
    CHECK(nearf(rocket.getPosition().y, LaunchAnimation::PAD_ROCKET_BASE_Y + y, 0.02f));
    CHECK(rocket.getPosition().y > 2.5f); // climbing (1.25 + 2.6*0.5 + 0.5*0.62*0.25 = 2.63 m)

    float maxAlt = 0.0f;
    steps = 0;
    while (!anim.isComplete() && steps < 4000) {
        anim.update(dt, rocket);
        rocket.update(dt);
        maxAlt = std::max(maxAlt, anim.getCurrentAltitude());
        ++steps;
    }
    CHECK(anim.isComplete());
    CHECK(nearf(maxAlt, anim.getMaxAltitude(), 0.3f));
    CHECK(maxAlt > 40.0f);
    CHECK(rocket.getState() == Rocket::SPENT);

    // COMPLETE waits RESET_DELAY seconds then returns to IDLE and resets the rocket.
    steps = 0;
    while (anim.getPhase() == LaunchAnimation::COMPLETE && steps < 2000) {
        anim.update(dt, rocket);
        rocket.update(dt);
        ++steps;
    }
    CHECK(anim.getPhase() == LaunchAnimation::IDLE);
    CHECK(steps >= 470 && steps <= 490); // 4.0 s at 120 Hz
    CHECK(rocket.getState() == Rocket::ON_PAD);
    CHECK(nearf(rocket.getPosition().y, LaunchAnimation::PAD_ROCKET_BASE_Y, 0.01f));
    CHECK(nearf(anim.getArmOpen(), 0.0f, 0.01f));

    // A new launch can start immediately after the reset.
    CHECK(anim.startCountdown());
}

static void testAudioZones()
{
    std::printf("[3] Audio zone geometry\n");
    CHECK(AudioSystem::zoneForPosition(Vec3(13.0f, 0.0f, 0.0f)) == ZONE_DIVE);
    CHECK(AudioSystem::zoneForPosition(Vec3(11.0f, 0.0f, -2.5f)) == ZONE_DIVE);
    CHECK(AudioSystem::zoneForPosition(Vec3(7.2f, 0.0f, 4.5f)) == ZONE_OXYGEN);
    CHECK(AudioSystem::zoneForPosition(Vec3(-5.2f, 0.0f, 5.4f)) == ZONE_CONTROL);
    CHECK(AudioSystem::zoneForPosition(Vec3(0.0f, 0.0f, 3.0f)) == ZONE_PAD);
    CHECK(AudioSystem::zoneForPosition(Vec3(0.0f, 0.0f, 5.5f)) == ZONE_GENERAL);
    // A far orbit camera to the south-east must NOT be reported as the diving wing.
    CHECK(AudioSystem::zoneForPosition(Vec3(14.0f, 11.0f, 26.0f)) == ZONE_GENERAL);
}

static void testCollisionAndFloors()
{
    std::printf("[4] Floors, walkable bounds and colliders\n");
    LaunchPlatform p; // colliders are created in the constructor, no GL needed

    float y = 123.0f;
    CHECK(p.getFloorHeight(0.0f, 0.0f, y) && nearf(y, 0.0f));
    CHECK(p.getFloorHeight(10.15f, 0.0f, y) && nearf(y, -0.2f));
    CHECK(p.getFloorHeight(10.45f, 0.0f, y) && nearf(y, -0.4f));
    CHECK(p.getFloorHeight(10.75f, 0.0f, y) && nearf(y, -0.6f));
    CHECK(p.getFloorHeight(11.20f, 0.0f, y) && nearf(y, -0.8f));
    CHECK(p.getFloorHeight(13.0f, 2.0f, y) && nearf(y, -0.8f));
    CHECK(!p.getFloorHeight(10.45f, 2.0f, y)); // beside the stairs, no floor
    CHECK(!p.getFloorHeight(16.2f, 0.0f, y));  // beyond the east edge

    // Obstacles.
    CHECK(!p.isWalkable(0.0f, 0.0f));       // under the rocket clamp ring
    CHECK(!p.isWalkable(-5.2f, 4.35f));     // console desk
    CHECK(!p.isWalkable(7.2f, 5.6f));       // oxygen rack
    CHECK(p.isWalkable(-5.2f, 6.2f));       // operator side of the console
    CHECK(p.isWalkable(3.0f, 4.6f));        // open deck
    CHECK(p.isWalkable(10.3f, 0.0f));       // stairs corridor
    CHECK(!p.isWalkable(10.3f, 2.0f));      // outside the stair railings
    CHECK(p.isWalkable(13.0f, 0.0f));       // diving wing
    CHECK(!p.isWalkable(10.2f, 2.0f));      // under the main deck edge / gap

    // Walking from the main deck to the diving wing along z = 0.
    Vec3 feet(8.5f, 0.0f, 0.0f);
    for (int i = 0; i < 80; ++i) p.tryMove(feet, 0.08f, 0.0f, 0.32f);
    CHECK(feet.x > 12.5f);
    CHECK(nearf(feet.y, -0.8f));

    // The launch mount blocks the player: moving from 3.5 towards 3.0 fails.
    Vec3 blocked(3.5f, 0.0f, 0.0f);
    bool moved = p.tryMove(blocked, -0.8f, 0.0f, 0.32f);
    CHECK(!moved);
    CHECK(nearf(blocked.x, 3.5f));

    // Sliding: diagonal movement into a wall keeps the free component.
    Vec3 slider(10.2f, 0.0f, 0.6f); // in the stairs corridor near the rail
    p.tryMove(slider, 0.1f, 0.5f, 0.32f); // +z blocked by rail, +x allowed
    CHECK(slider.x > 10.2f + 0.05f);
    CHECK(slider.z <= 0.93f + 1e-4f);
}

static void testAudioSystemSilent()
{
    std::printf("[5] AudioSystem tables / silent operation\n");
    AudioSystem audio;
    CHECK(audio.isInitialized() == false);
    CHECK(std::string(AudioSystem::zoneAmbientFile(ZONE_DIVE)) == "ambient_dive.wav");
    CHECK(std::string(AudioSystem::zoneAmbientFile(ZONE_CONTROL)) == "ambient_control.wav");
    // Calling update/playEvent before initialize must be harmless; the zone
    // is still tracked geometrically so the HUD can display it.
    audio.update(0.016f, Vec3(0.0f, 0.0f, 5.5f));
    audio.playEvent("liftoff");
    CHECK(audio.getZone() == ZONE_GENERAL);
    CHECK(audio.getCurrentEffect().empty());
    // If files are present we can initialise in disabled state without sound.
    audio.initialize("assets/audio");
    CHECK(audio.isInitialized());
    audio.setEnabled(false);
    audio.update(0.016f, Vec3(13.0f, 0.0f, 0.0f));
    CHECK(audio.getZone() == ZONE_DIVE);
    CHECK(!audio.isEnabled());
    audio.shutdown();
    CHECK(!audio.isInitialized());
}

int main()
{
    std::printf("=== LaunchPlatform core tests ===\n");
    testSinePath();
    testTimeline();
    testAudioZones();
    testCollisionAndFloors();
    testAudioSystemSilent();
    std::printf("=== %d checks, %d failure(s) ===\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
