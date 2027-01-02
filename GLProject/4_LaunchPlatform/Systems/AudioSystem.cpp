#include "AudioSystem.h"

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <mmsystem.h>
#endif

#include <cmath>
#include <cstdio>
#include <cstring>

namespace launch {

namespace {

const float ZONE_PAD_CENTER_X = 0.0f;
const float ZONE_PAD_CENTER_Z = 0.0f;
const float ZONE_PAD_RADIUS = 4.8f;

const float ZONE_CONSOLE_X = -5.2f;
const float ZONE_CONSOLE_Z = 5.45f;
const float ZONE_CONSOLE_RADIUS = 2.35f;

const float ZONE_OXYGEN_X = 7.2f;
const float ZONE_OXYGEN_Z = 4.6f;
const float ZONE_OXYGEN_RADIUS = 2.45f;

const float ZONE_DIVE_MIN_X = 10.0f;
const float ZONE_DIVE_MAX_X = 17.5f;
const float ZONE_DIVE_MAX_Z = 4.6f;

inline float dist2D(float ax, float az, float bx, float bz)
{
    float dx = ax - bx;
    float dz = az - bz;
    return std::sqrt(dx * dx + dz * dz);
}

} // namespace

AudioSystem::AudioSystem()
    : root_("assets/audio"), initialized_(false), enabled_(true),
      lastPlayOk_(false), zone_(ZONE_GENERAL), playingAmbientZone_(ZONE_COUNT),
      effectTimer_(0.0f)
{
}

AudioSystem::~AudioSystem()
{
    shutdown();
}

void AudioSystem::initialize(const std::string& assetRoot)
{
    stopAll();
    root_ = assetRoot.empty() ? std::string("assets/audio") : assetRoot;
    // Remove trailing slashes so root + "/" + file is always well formed.
    while (root_.size() > 1 && (root_[root_.size() - 1] == '/' || root_[root_.size() - 1] == '\\')) {
        root_.erase(root_.size() - 1);
    }
    initialized_ = true;
    enabled_ = true;
    zone_ = ZONE_GENERAL;
    playingAmbientZone_ = ZONE_COUNT;
    effectTimer_ = 0.0f;
    currentEffect_.clear();
    currentAmbientFile_.clear();
    cooldown_.clear();
    lastPlayOk_ = false;
#ifdef _WIN32
    // Do not let PlaySound open the audio device until the first sound plays.
#endif
}

void AudioSystem::shutdown()
{
    stopAll();
    initialized_ = false;
}

void AudioSystem::stopAll()
{
#ifdef _WIN32
    PlaySoundW(0, 0, 0);
#endif
    effectTimer_ = 0.0f;
    currentEffect_.clear();
    currentAmbientFile_.clear();
    playingAmbientZone_ = ZONE_COUNT;
}

void AudioSystem::setEnabled(bool enabled)
{
    if (enabled_ == enabled) return;
    enabled_ = enabled;
    if (!enabled_) {
#ifdef _WIN32
        PlaySoundW(0, 0, 0);
#endif
        effectTimer_ = 0.0f;
        currentEffect_.clear();
        currentAmbientFile_.clear();
        playingAmbientZone_ = ZONE_COUNT;
    }
    // When re-enabled, update() sees playingAmbientZone_ != zone_ and starts
    // the ambience on the next frame.
}

const char* AudioSystem::zoneName(AudioZone zone)
{
    switch (zone) {
    case ZONE_GENERAL: return "General Deck";
    case ZONE_CONTROL: return "Control Console";
    case ZONE_PAD:     return "Launch Pad";
    case ZONE_OXYGEN:  return "Oxygen Station";
    case ZONE_DIVE:    return "Diving Wing";
    default:           return "Unknown";
    }
}

const char* AudioSystem::zoneAmbientFile(AudioZone zone)
{
    switch (zone) {
    case ZONE_GENERAL: return "ambient_general.wav";
    case ZONE_CONTROL: return "ambient_control.wav";
    case ZONE_PAD:     return "ambient_pad.wav";
    case ZONE_OXYGEN:  return "ambient_oxygen.wav";
    case ZONE_DIVE:    return "ambient_dive.wav";
    default:           return "ambient_general.wav";
    }
}

// Geometric zones, evaluated in priority order.  The coordinates mirror the
// prop positions in LaunchPlatform.cpp.
AudioZone AudioSystem::zoneForPosition(const Vec3& p)
{
    if (p.x > ZONE_DIVE_MIN_X && p.x < ZONE_DIVE_MAX_X && std::fabs(p.z) < ZONE_DIVE_MAX_Z) return ZONE_DIVE;
    if (dist2D(p.x, p.z, ZONE_OXYGEN_X, ZONE_OXYGEN_Z) < ZONE_OXYGEN_RADIUS) return ZONE_OXYGEN;
    if (dist2D(p.x, p.z, ZONE_CONSOLE_X, ZONE_CONSOLE_Z) < ZONE_CONSOLE_RADIUS) return ZONE_CONTROL;
    if (dist2D(p.x, p.z, ZONE_PAD_CENTER_X, ZONE_PAD_CENTER_Z) < ZONE_PAD_RADIUS) return ZONE_PAD;
    return ZONE_GENERAL;
}

void AudioSystem::setZone(AudioZone zone)
{
    if (zone < 0 || zone >= ZONE_COUNT) zone = ZONE_GENERAL;
    if (zone == zone_) return;
    zone_ = zone;
    // If a one-shot is currently playing we wait; otherwise switch at once.
    if (initialized_ && enabled_ && effectTimer_ <= 0.0f) {
        startAmbient(zone_);
    }
}

const AudioSystem::EventInfo* AudioSystem::findEvent(const std::string& name)
{
    static const EventInfo events[] = {
        { "console", "event_console.wav", 0.30f },
        { "denied",  "event_denied.wav",  0.32f },
        { "oxygen",  "event_oxygen.wav",  1.60f },
        { "claxon",  "event_claxon.wav",  1.80f },
        { "tick",    "event_tick.wav",    0.14f },
        { "liftoff", "event_liftoff.wav", 4.00f },
        { "ladder",  "event_ladder.wav",  0.45f },
        { "reset",   "event_reset.wav",   0.62f }
    };
    const int count = static_cast<int>(sizeof(events) / sizeof(events[0]));
    for (int i = 0; i < count; ++i) {
        if (name == events[i].name) return &events[i];
    }
    return 0;
}

void AudioSystem::playFile(const std::string& file, bool loop)
{
#ifdef _WIN32
    if (file.empty()) return;
    std::string full = root_;
    if (!full.empty() && full[full.size() - 1] != '/' && full[full.size() - 1] != '\\') {
        full += "/";
    }
    full += file;

    // Convert UTF-8 to UTF-16 so the call also works when the project folder
    // contains Arabic characters.
    int needed = MultiByteToWideChar(CP_UTF8, 0, full.c_str(), -1, 0, 0);
    if (needed <= 0) return;
    wchar_t* wide = new wchar_t[needed];
    MultiByteToWideChar(CP_UTF8, 0, full.c_str(), -1, wide, needed);

    DWORD flags = SND_FILENAME | SND_ASYNC | SND_NODEFAULT;
    if (loop) flags |= SND_LOOP;
    SetLastError(0);
    BOOL ok = PlaySoundW(wide, 0, flags);
    lastPlayOk_ = (ok != FALSE);
    if (!ok) {
        std::fprintf(stderr, "[audio] PlaySoundW failed for \"%s\" (error %lu)\n",
                     full.c_str(), static_cast<unsigned long>(GetLastError()));
    }
    delete[] wide;
#else
    (void)file;
    (void)loop;
#endif
}

void AudioSystem::startAmbient(AudioZone zone)
{
    if (!initialized_ || !enabled_) return;
    if (zone < 0 || zone >= ZONE_COUNT) zone = ZONE_GENERAL;
    currentAmbientFile_ = zoneAmbientFile(zone);
    playingAmbientZone_ = zone;
    playFile(currentAmbientFile_, true);
}

void AudioSystem::playEvent(const std::string& name)
{
    if (!initialized_ || !enabled_) return;
    const EventInfo* info = findEvent(name);
    if (!info) return;

    // Debounce: ignore repeated triggers of the same event within 90 ms.
    std::map<std::string, float>::iterator it = cooldown_.find(name);
    if (it != cooldown_.end() && it->second > 0.0f) return;

    cooldown_[name] = 0.09f;
    currentEffect_ = name;
    effectTimer_ = info->duration;
    playingAmbientZone_ = ZONE_COUNT; // loop is interrupted by the one-shot
    currentAmbientFile_.clear();
    playFile(info->file, false);
}

void AudioSystem::update(float dt, const Vec3& listenerLocalPos)
{
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.25f) dt = 0.25f;

    for (std::map<std::string, float>::iterator it = cooldown_.begin(); it != cooldown_.end(); ++it) {
        it->second -= dt;
    }

    // Zone tracking is independent of playback: the HUD can still show the
    // current acoustic area while the audio system is muted.
    AudioZone target = zoneForPosition(listenerLocalPos);
    bool zoneChanged = (target != zone_);
    if (zoneChanged) zone_ = target;

    if (!initialized_ || !enabled_) return;

    bool effectEnded = false;
    if (effectTimer_ > 0.0f) {
        effectTimer_ -= dt;
        if (effectTimer_ <= 0.0f) {
            effectTimer_ = 0.0f;
            currentEffect_.clear();
            effectEnded = true;
        }
    }

    if (effectTimer_ > 0.0f) {
        // A one-shot is still sounding; keep its remaining time.  If the zone
        // changed meanwhile, the new zone's ambience starts when it finishes.
        return;
    }

    if (effectEnded || zoneChanged || playingAmbientZone_ != zone_) {
        startAmbient(zone_);
    }
}

} // namespace launch
