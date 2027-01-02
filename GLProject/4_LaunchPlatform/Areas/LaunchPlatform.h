#ifndef LAUNCH_PLATFORM_H
#define LAUNCH_PLATFORM_H

#include "../Objects/Rocket.h"
#include "../Systems/LaunchAnimation.h"
#include "../Systems/AudioSystem.h"

#include <string>
#include <vector>

namespace launch {

// ---------------------------------------------------------------------------
// LaunchPlatform  (Area 4 of the Underwater Lab project)
// ---------------------------------------------------------------------------
// Self-contained Legacy OpenGL module that builds, animates and renders the
// external launch & diving platform:
//   * launch deck, lower diving wing, railings, support legs and X-braces
//   * octagonal-style launch mount with hazard ring, hold-down clamps
//   * truss gantry tower, retracting crew arm, service lift, beacon, mast
//   * hand-built rocket (see Rocket.h) launched on a sine-wave path
//   * oxygen cylinder refill station, wetsuits, fins, masks, hose reel
//   * diving ladder, tripod spotlight, sweeping searchlight, console
//   * procedural textures, five animated light sources, additive light beams,
//     bubbles, collision helpers for a first-person player controller
//   * zone ambience and interaction sounds (see AudioSystem.h)
//
// Integration contract:
//   initialize() once while the OpenGL context is current, then per frame
//   update(dt, cameraWorldPos) and render(cameraWorldPos).  render() expects
//   the caller's projection and view matrices to be set (as with any object
//   in the scene); it pushes/pops every matrix, attribute and light state it
//   touches.  All geometry is expressed in local coordinates and shifted by
//   setOrigin(), so the platform can be placed anywhere in the host scene.
// ---------------------------------------------------------------------------
class LaunchPlatform {
public:
    enum Interaction {
        INTERACT_NONE = 0,
        INTERACT_LAUNCH_STARTED,   // console accepted -> countdown begins
        INTERACT_LAUNCH_BUSY,      // rocket already counting down / flying
        INTERACT_OXYGEN_STARTED,   // refill hiss + bubbles started
        INTERACT_OXYGEN_FULL,      // nothing to refill
        INTERACT_OXYGEN_BUSY,      // refill already in progress
        INTERACT_LADDER_CLANK      // ladder rung sound near the dive ladder
    };

    LaunchPlatform();
    ~LaunchPlatform();

    // Must be called with a valid Legacy OpenGL context. audioRoot is the
    // folder containing the WAV files (default "assets/audio").
    void initialize(const std::string& audioRoot = "assets/audio");
    void shutdown();
    bool isInitialized() const { return initialized_; }

    // ---- Placement ---------------------------------------------------------
    // Local (0,0,0) is the centre of the main deck top surface.  By default
    // the seabed sits 6.2 m below the deck; setOrigin(Y) should therefore be
    // seabedWorldY - getSeabedHeight() if you want the legs to touch a host
    // scene's seafloor.
    void setOrigin(float x, float y, float z);
    void setOrigin(const Vec3& worldOrigin);
    const Vec3& getOrigin() const { return origin_; }
    void setSeabedHeight(float localY);
    float getSeabedHeight() const { return seabedY_; }
    Vec3 toWorld(const Vec3& local) const;
    Vec3 toLocal(const Vec3& world) const;

    // ---- Per-frame simulation / rendering ---------------------------------
    // dt in seconds (clamped internally to 0.1 s).  listenerWorldPos is the
    // camera position in world space; it drives audio zones and bubble LOD.
    void update(float dt, const Vec3& listenerWorldPos);
    void render(const Vec3& cameraWorldPos);

    // ---- Launch and interactions ------------------------------------------
    // Start countdown directly (keyboard shortcut "L").  Returns false and
    // plays a "denied" beep if a launch is already running.
    bool startLaunch();
    // Return rocket, arm, clamps and lever to the idle state.
    void resetLaunch();

    // Context-sensitive "E" interaction.  localFeetPos is the player's feet
    // position in platform-local space (x/z are what matter).
    Interaction interactAt(const Vec3& localFeetPos);
    // Same as interactAt(lastListenerLocal) using the position from update().
    Interaction interact();

    // ---- Player collision helpers (local coordinates) ---------------------
    // Height of the walkable floor at (x,z); returns false when off-platform.
    bool getFloorHeight(float x, float z, float& outY) const;
    // Axis-separated movement with sliding.  feetLocal.x/z are moved by
    // (dx,dz) if the destination is walkable and not inside a collider;
    // feetLocal.y is snapped to the floor height.  Returns true if any axis
    // moved.  radius is the player's body radius (default 0.32 m).
    bool tryMove(Vec3& feetLocal, float dx, float dz, float radius = 0.32f) const;
    // Convenience: may the player stand at this local (x,z)?
    bool isWalkable(float x, float z, float radius = 0.32f) const;
    float getEyeHeight() const { return 1.68f; }

    // ---- State accessors (HUD, cameras, tests) ----------------------------
    Rocket& getRocket() { return rocket_; }
    const Rocket& getRocket() const { return rocket_; }
    LaunchAnimation& getAnimation() { return animation_; }
    const LaunchAnimation& getAnimation() const { return animation_; }
    AudioSystem& audio() { return audio_; }
    const AudioSystem& audio() const { return audio_; }

    Vec3 getRocketWorldPosition() const;
    float getOxygenLevel() const { return oxygenLevel_; }
    bool isRefillingOxygen() const { return refilling_; }
    bool isTrajectoryVisible() const { return showTrajectory_; }
    void setTrajectoryVisible(bool visible) { showTrajectory_ = visible; }
    float getCameraShake() const { return animation_.getCameraShake(); }

private:
    struct Collider {
        bool circle; // true: centre + radius (hx); false: centre + half extents
        float x, z;
        float hx, hz;
    };

    struct Bubble {
        Vec3 pos;
        float vy;
        float phase;
        float life;
        float maxLife;
        float size;
        float oxygen; // 0 = ambient, 1 = oxygen refill bubbles
    };

    LaunchPlatform(const LaunchPlatform&);
    LaunchPlatform& operator=(const LaunchPlatform&);

    // GL resource setup / teardown
    void buildTextures();
    void destroyGLResources();
    void rebuildDisplayLists();
    void buildDeckList();
    void buildSupportsList();
    void buildPadList();
    void buildGantryList();
    void buildOxygenList();
    void buildDiveEquipmentList();
    void buildConsoleList();

    // Rendering passes
    void setupLighting();
    void drawDynamicMechanisms();
    void drawRetractingArm(float open);
    void drawHoldDownClamps(float open);
    void drawServiceLift(float t);
    void drawBeacon(float angle, float pulse);
    void drawSearchlight(float t);
    void drawConsoleDynamic();
    void drawOxygenGauge();
    void drawTransparentGlass(const Vec3& camLocal);
    void drawLightBeams(const Vec3& camLocal);
    void drawBubbles(const Vec3& camLocal);
    void drawTrajectoryPreview();

    // Collision helpers
    bool collidesAt(float x, float z, float radius) const;

    // Simulation helpers
    float rng01();
    void seedAmbientBubbles();
    void updateBubbles(float dt);
    void spawnBubble(bool oxygen);

    bool initialized_;
    unsigned int listBase_;
    unsigned int textures_[5];
    Vec3 origin_;
    float seabedY_;

    Rocket rocket_;
    LaunchAnimation animation_;
    AudioSystem audio_;
    std::vector<Collider> colliders_;

    // dynamic mechanism state
    float time_;
    float radarAngle_;
    float beaconAngle_;
    float oxygenLevel_;
    float refillStartLevel_;
    bool refilling_;
    float refillTimer_;
    bool showTrajectory_;

    // sound/event edge detection
    LaunchAnimation::Phase previousPhase_;
    int lastCountdownSecond_;

    // listener and particles
    Vec3 lastListenerLocal_;
    std::vector<Bubble> bubbles_;
    float ambientSpawnAccumulator_;
    float refillSpawnAccumulator_;
    unsigned int rngState_;
};

} // namespace launch

#endif // LAUNCH_PLATFORM_H
