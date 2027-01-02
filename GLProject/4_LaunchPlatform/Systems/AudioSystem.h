#ifndef LAUNCH_AUDIO_SYSTEM_H
#define LAUNCH_AUDIO_SYSTEM_H

#include "../Objects/Rocket.h"

#include <map>
#include <string>

namespace launch {

// Acoustic areas of the LaunchPlatform.  The order is also used for tables.
enum AudioZone {
    ZONE_GENERAL = 0, // open main deck
    ZONE_CONTROL,     // around the launch console
    ZONE_PAD,         // around the rocket launch mount
    ZONE_OXYGEN,      // oxygen / diving equipment refill station
    ZONE_DIVE,        // lower diving wing, ladder and water edge
    ZONE_COUNT
};

// ---------------------------------------------------------------------------
// AudioSystem
// ---------------------------------------------------------------------------
// Two responsibilities:
//   1) Area ambience  - picks a zone from the listener position and loops the
//      matching underwater ambience WAV.
//   2) Interaction SFX - plays a one-shot WAV when a mechanism is used
//      (console, oxygen refill, launch claxon, countdown tick, liftoff...).
//
// Playback uses the Windows Multimedia PlaySound API (link with -lwinmm).
// Only one WAV can play at a time with PlaySound, so a one-shot temporarily
// replaces the ambience; when its length has elapsed the ambience of the
// current zone is restarted automatically in update().  On non-Windows
// platforms the class compiles to a silent state (useful for unit tests).
// ---------------------------------------------------------------------------
class AudioSystem {
public:
    AudioSystem();
    ~AudioSystem();

    // assetRoot is the folder holding the WAV files (default "assets/audio").
    void initialize(const std::string& assetRoot = "assets/audio");
    void shutdown();

    void setEnabled(bool enabled);
    bool isEnabled() const { return enabled_; }
    bool isInitialized() const { return initialized_; }

    // Called every frame with the listener/camera position in platform-local
    // coordinates.  Detects the zone and manages ambience switching.
    void update(float dt, const Vec3& listenerLocalPos);

    // Force a zone immediately (also done automatically by update()).
    void setZone(AudioZone zone);
    AudioZone getZone() const { return zone_; }

    // Play a one-shot interaction sound.  Valid names:
    //   "console", "denied", "oxygen", "claxon", "tick", "liftoff",
    //   "ladder", "reset"
    void playEvent(const std::string& name);

    void stopAll();

    const std::string& getCurrentEffect() const { return currentEffect_; }
    const std::string& getCurrentAmbientFile() const { return currentAmbientFile_; }
    const std::string& getAssetRoot() const { return root_; }

    // True when the last PlaySoundW() call succeeded (useful to diagnose a
    // missing audio device or a wrong asset folder).
    bool lastPlayOk() const { return lastPlayOk_; }

    static const char* zoneName(AudioZone zone);
    static const char* zoneAmbientFile(AudioZone zone);

    // Geometric zone test matching the visual layout of LaunchPlatform.
    static AudioZone zoneForPosition(const Vec3& localPos);

private:
    struct EventInfo {
        const char* name;
        const char* file;
        float duration;
    };

    static const EventInfo* findEvent(const std::string& name);
    void startAmbient(AudioZone zone);
    void playFile(const std::string& file, bool loop);

    std::string root_;
    bool initialized_;
    bool enabled_;
    bool lastPlayOk_;

    AudioZone zone_;
    AudioZone playingAmbientZone_; // ZONE_COUNT means "ambience is not playing"
    float effectTimer_;
    std::string currentEffect_;
    std::string currentAmbientFile_;
    std::map<std::string, float> cooldown_;
};

} // namespace launch

#endif // LAUNCH_AUDIO_SYSTEM_H
