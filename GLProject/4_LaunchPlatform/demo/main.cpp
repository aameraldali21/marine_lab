// ===========================================================================
// Standalone demo / test harness for the LaunchPlatform module (Area 4).
//
// This file is NOT part of the graded module; it exists so the module can be
// run without the rest of the group's project.  It provides:
//   * a small Legacy OpenGL + GLFW window,
//   * three camera modes: Free Walk, Orbit and Driver's Seat,
//   * a seabed placeholder, underwater fog and a GDI bitmap-font HUD,
//   * a headless screenshot mode used to generate report figures.
//
// Build (MSYS2 UCRT64 / MinGW-w64):
//   g++ -std=c++17 -O2 -Wall -Wextra
//       demo/main.cpp Areas/LaunchPlatform.cpp Objects/Rocket.cpp
//       Systems/LaunchAnimation.cpp Systems/AudioSystem.cpp
//       -o build/launch_demo.exe -lglfw3 -lopengl32 -lglu32 -lwinmm -lgdi32
// ===========================================================================
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#ifndef NOMINMAX
#  define NOMINMAX
#endif
#include <windows.h>
#include <GL/glu.h>

#ifndef GL_MULTISAMPLE
#  define GL_MULTISAMPLE 0x809D
#endif

#include "../Areas/LaunchPlatform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using launch::AudioSystem;
using launch::AudioZone;
using launch::LaunchAnimation;
using launch::LaunchPlatform;
using launch::Rocket;
using launch::Vec3;

namespace {

const float PI_F = 3.14159265358979323846f;
const float DEG2RAD = PI_F / 180.0f;
const float RAD2DEG = 180.0f / PI_F;

inline float clampf(float v, float a, float b) { return std::max(a, std::min(b, v)); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
Vec3 vadd3(const Vec3& a, const Vec3& b) { return Vec3(a.x + b.x, a.y + b.y, a.z + b.z); }
Vec3 vmul3(const Vec3& a, float s) { return Vec3(a.x * s, a.y * s, a.z * s); }

// ---------------------------------------------------------------------------
// HUD bitmap font (Windows GDI via wglUseFontBitmapsA)
// ---------------------------------------------------------------------------
struct HudFont {
    HDC dc = 0;
    HFONT font = 0;
    GLuint base = 0;
    bool ready = false;

    bool init(GLFWwindow* window)
    {
        HWND hwnd = glfwGetWin32Window(window);
        dc = GetDC(hwnd);
        if (!dc) return false;
        font = CreateFontA(-15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                           ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
        if (!font) return false;
        SelectObject(dc, font);
        base = glGenLists(96);
        if (base == 0) return false;
        if (!wglUseFontBitmapsA(dc, 32, 96, base)) return false;
        ready = true;
        return true;
    }

    void shutdown()
    {
        if (base) { glDeleteLists(base, 96); base = 0; }
        if (font) { DeleteObject(font); font = 0; }
        if (dc) { ReleaseDC(glfwGetCurrentContext() ? glfwGetWin32Window(glfwGetCurrentContext()) : 0, dc); dc = 0; }
        ready = false;
    }
};

HudFont g_font;

void hudText(float x, float y, const char* text, float r = 0.85f, float g = 0.95f, float b = 1.0f, float a = 1.0f)
{
    if (!g_font.ready || !text || !*text) return;
    glColor4f(r, g, b, a);
    glRasterPos2f(x, y);
    glListBase(g_font.base - 32);
    glCallLists(static_cast<GLsizei>(std::strlen(text)), GL_UNSIGNED_BYTE, text);
}

void hudRect(float x0, float y0, float x1, float y1, float r, float g, float b, float a)
{
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x0, y0); glVertex2f(x1, y0); glVertex2f(x1, y1); glVertex2f(x0, y1);
    glEnd();
}

// ---------------------------------------------------------------------------
// Application / camera state
// ---------------------------------------------------------------------------
enum CameraMode { MODE_WALK = 0, MODE_ORBIT = 1, MODE_DRIVER = 2 };

struct OrbitTarget {
    float x = 2.2f, y = 5.0f, z = 0.0f;
};

struct App {
    GLFWwindow* window = nullptr;
    LaunchPlatform platform;

    int mode = MODE_ORBIT;
    bool showHud = true;
    bool followRocket = false;

    // Walk mode (feet position in platform-local coordinates).
    Vec3 feet;
    float walkYawDeg = -33.0f;
    float walkPitchDeg = -2.0f;

    // Orbit mode.
    float orbitYawDeg = 24.0f;
    float orbitPitchDeg = 14.0f;
    float orbitDist = 29.0f;
    OrbitTarget orbitTarget;

    // Driver's seat mode.
    float seatPanDeg = 0.0f;
    float seatTiltDeg = 0.0f;

    // Input helpers.
    bool firstMouse = true;
    double lastMouseX = 0.5, lastMouseY = 0.5;
    bool orbitDragging = false;

    float time = 0.0f;
    int width = 1280, height = 800;
    bool headless = false;
};

struct CameraPose {
    Vec3 pos;
    Vec3 target;
    float fov;
};

App g_app;

float normYaw(float deg)
{
    while (deg > 180.0f) deg -= 360.0f;
    while (deg < -180.0f) deg += 360.0f;
    return deg;
}

void setCursorForMode(GLFWwindow* win, int mode)
{
    if (!win) return;
    if (mode == MODE_WALK) glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    else glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    g_app.firstMouse = true;
}

void resettWalkStart(App& app)
{
    app.feet = Vec3(3.0f, 0.0f, 4.6f);
    app.walkYawDeg = -33.0f;
    app.walkPitchDeg = -2.0f;
}

void switchMode(App& app, int mode)
{
    app.mode = mode;
    app.firstMouse = true;
    app.orbitDragging = false;
    if (mode == MODE_DRIVER) {
        app.seatPanDeg = 0.0f;
        app.seatTiltDeg = 0.0f;
    }
    if (!app.headless) setCursorForMode(app.window, mode);
}

float currentBaseSeatYaw()
{
    // Framing choice: slightly left of the direction to the pad so that the
    // slanted console (radar + lever) fills the lower-left foreground while
    // the rocket and gantry remain right of centre.  A/D pans around it.
    return 24.0f;
}

CameraPose computeCamera(const App& app)
{
    CameraPose cam;
    cam.fov = 55.0f;

    if (app.mode == MODE_ORBIT) {
        Vec3 targetLocal(app.orbitTarget.x, app.orbitTarget.y, app.orbitTarget.z);
        if (app.followRocket) {
            Vec3 rp = app.platform.getRocket().getPosition();
            targetLocal = Vec3(rp.x, rp.y + 4.8f, rp.z);
        }
        Vec3 target = app.platform.toWorld(targetLocal);
        float yaw = app.orbitYawDeg * DEG2RAD;
        float pitch = app.orbitPitchDeg * DEG2RAD;
        Vec3 offset(app.orbitDist * std::cos(pitch) * std::sin(yaw),
                    app.orbitDist * std::sin(pitch),
                    app.orbitDist * std::cos(pitch) * std::cos(yaw));
        cam.pos = vadd3(target, offset);
        cam.target = target;
        cam.fov = 55.0f;
    } else if (app.mode == MODE_WALK) {
        Vec3 eyeLocal(app.feet.x, app.feet.y + app.platform.getEyeHeight(), app.feet.z);
        cam.pos = app.platform.toWorld(eyeLocal);
        float yaw = app.walkYawDeg * DEG2RAD;
        float pitch = app.walkPitchDeg * DEG2RAD;
        Vec3 dir(std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch));
        cam.target = vadd3(cam.pos, dir);
        cam.fov = 68.0f;
    } else {
        // Driver's seat: eye behind the console (south of it) looking over the
        // screen towards the pad, so the console stays in the lower foreground.
        Vec3 eyeLocal(-5.20f, 1.68f, 6.35f);
        cam.pos = app.platform.toWorld(eyeLocal);
        float yaw = (currentBaseSeatYaw() + app.seatPanDeg) * DEG2RAD;
        float pitch = (5.5f + app.seatTiltDeg) * DEG2RAD;
        Vec3 dir(std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch));
        cam.target = vadd3(cam.pos, dir);
        cam.fov = 68.0f;
    }

    // Camera shake from the launch rumble.  Applied to both eye and target
    // with slightly different phases so the view trembles rather than slides.
    float sh = app.platform.getCameraShake();
    if (sh > 0.0005f) {
        float t = app.time;
        Vec3 jitter(sh * 0.65f * std::sin(t * 67.0f) * 0.7f,
                     sh * 0.55f * std::sin(t * 53.0f + 1.2f),
                     sh * 0.65f * std::cos(t * 71.0f));
        cam.pos = vadd3(cam.pos, jitter);
        cam.target = vadd3(cam.target, vmul3(jitter, 0.35f));
    }
    return cam;
}

// ---------------------------------------------------------------------------
// Demo environment: placeholder seabed + rocks + underwater fog
// ---------------------------------------------------------------------------
inline float hashDemo(float x, float y)
{
    float s = std::sin(x * 127.1f + y * 311.7f) * 43758.5453f;
    return s - std::floor(s);
}

float demoValueNoise(float x, float y)
{
    int xi = static_cast<int>(std::floor(x)), yi = static_cast<int>(std::floor(y));
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = hashDemo(static_cast<float>(xi), static_cast<float>(yi));
    float b = hashDemo(static_cast<float>(xi + 1), static_cast<float>(yi));
    float c = hashDemo(static_cast<float>(xi), static_cast<float>(yi + 1));
    float d = hashDemo(static_cast<float>(xi + 1), static_cast<float>(yi + 1));
    return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fy);
}

void drawDemoEnvironment(const LaunchPlatform& platform)
{
    Vec3 o = platform.getOrigin();
    float yb = o.y + platform.getSeabedHeight();

    glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_TEXTURE_BIT | GL_COLOR_BUFFER_BIT |
                 GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_FOG_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_FOG);

    // A gently coloured seafloor grid; distance fog hides its far edge.
    const int cells = 26;
    const float span = 4.4f;
    const float half = span * cells * 0.5f;
    glBegin(GL_QUADS);
    for (int iz = 0; iz < cells; ++iz) {
        for (int ix = 0; ix < cells; ++ix) {
            float x0 = o.x - half + ix * span;
            float x1 = x0 + span;
            float z0 = o.z - half + iz * span;
            float z1 = z0 + span;
            float n = demoValueNoise((x0 - o.x) * 0.085f + 11.3f, (z0 - o.z) * 0.085f + 4.7f);
            float ripple = 0.5f + 0.5f * std::sin((x0 + z0) * 0.22f + 2.0f * n);
            float r = 0.070f + 0.060f * n + 0.018f * ripple;
            float g = 0.110f + 0.075f * n + 0.020f * ripple;
            float b = 0.112f + 0.065f * n + 0.025f * ripple;
            float yy = yb - 0.025f + 0.035f * (n - 0.5f);
            glColor3f(r, g, b);
            glVertex3f(x0, yy, z0);
            glVertex3f(x1, yy, z0);
            glVertex3f(x1, yy, z1);
            glVertex3f(x0, yy, z1);
        }
    }
    glEnd();

    // Shaded low-poly boulders scattered around the platform.  A local
    // colour-material light is enabled only for the rocks; the seafloor grid
    // above stays unlit so its many-coloured cells remain smooth.
    glEnable(GL_LIGHTING);
    glEnable(GL_COLOR_MATERIAL);
    glEnable(GL_NORMALIZE);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
    {
        const GLfloat ambModel[4] = { 0.22f, 0.29f, 0.33f, 1.0f };
        const GLfloat zero[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        const GLfloat dif[4] = { 0.68f, 0.84f, 0.90f, 1.0f };
        const GLfloat spc[4] = { 0.05f, 0.06f, 0.07f, 1.0f };
        const GLfloat pos[4] = { -0.40f, 1.0f, 0.50f, 0.0f };
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambModel);
        glLightfv(GL_LIGHT0, GL_AMBIENT, zero);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
        glLightfv(GL_LIGHT0, GL_SPECULAR, spc);
        glLightfv(GL_LIGHT0, GL_POSITION, pos);
        glEnable(GL_LIGHT0);
    }
    struct Rock { float x, z, rx, ry, rz, shade; };
    const Rock rocks[] = {
        { -19.0f, -14.0f, 2.2f, 1.5f, 1.8f, 0.72f },
        { -22.0f,   9.0f, 1.6f, 1.0f, 1.9f, 0.85f },
        { -11.0f,  17.0f, 1.5f, 0.9f, 1.3f, 0.78f },
        {  -4.0f,  21.0f, 1.9f, 1.1f, 1.5f, 0.70f },
        {  11.0f,  18.0f, 1.7f, 1.0f, 1.5f, 0.82f },
        {  23.0f,  11.0f, 1.9f, 1.3f, 1.6f, 0.70f },
        {  27.0f,  -4.0f, 1.5f, 0.9f, 1.4f, 0.88f },
        {  20.0f, -12.0f, 2.0f, 1.4f, 1.7f, 0.75f },
        {   9.0f, -18.0f, 1.6f, 1.0f, 1.4f, 0.83f },
        {  -7.0f, -20.0f, 2.2f, 1.5f, 1.8f, 0.71f },
        {  33.0f,  18.0f, 3.2f, 2.3f, 2.8f, 0.65f },
        { -33.0f, -22.0f, 3.4f, 2.4f, 3.0f, 0.62f }
    };
    const int rockCount = static_cast<int>(sizeof(rocks) / sizeof(rocks[0]));
    GLUquadricObj* q = gluNewQuadric();
    // Flat-shaded low-poly rocks: the faceted silhouette reads as rock rather
    // than as a smooth ball.
    glShadeModel(GL_FLAT);
    gluQuadricNormals(q, GLU_NONE);
    for (int i = 0; i < rockCount; ++i) {
        const Rock& rk = rocks[i];
        // Sink each boulder a little into the seafloor.
        glPushMatrix();
        glTranslatef(o.x + rk.x, yb + rk.ry * 0.45f, o.z + rk.z);
        glScalef(rk.rx, rk.ry, rk.rz);
        glColor3f(0.22f * rk.shade, 0.29f * rk.shade, 0.30f * rk.shade);
        gluSphere(q, 1.0, 8, 5);
        glPopMatrix();
    }
    glShadeModel(GL_SMOOTH);
    gluDeleteQuadric(q);
    glDisable(GL_COLOR_MATERIAL);
    glDisable(GL_LIGHTING);

    glPopAttrib();
}

void setupDemoFogAndClear()
{
    const GLfloat clearCol[4] = { 0.010f, 0.050f, 0.078f, 1.0f };
    const GLfloat fogCol[4] = { 0.012f, 0.060f, 0.092f, 1.0f };
    glClearColor(clearCol[0], clearCol[1], clearCol[2], clearCol[3]);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_FOG);
    glFogf(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, 20.0f);
    glFogf(GL_FOG_END, 68.0f);
    glFogfv(GL_FOG_COLOR, fogCol);
}

// ---------------------------------------------------------------------------
// HUD
// ---------------------------------------------------------------------------
void drawHud(const App& app, int fbW, int fbH)
{
    if (!app.showHud) return;

    const LaunchPlatform& p = app.platform;
    const LaunchAnimation& anim = p.getAnimation();
    const Rocket& rocket = p.getRocket();
    const AudioSystem& audio = p.audio();

    glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_TEXTURE_BIT | GL_DEPTH_BUFFER_BIT |
                 GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_FOG_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, static_cast<double>(fbW), static_cast<double>(fbH), 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    const float topH = 124.0f;
    const float botH = 78.0f;
    hudRect(0, 0, static_cast<float>(fbW), topH, 0.010f, 0.030f, 0.048f, 0.78f);
    hudRect(0, topH, static_cast<float>(fbW), topH + 2.0f, 0.16f, 0.72f, 0.78f, 0.85f);
    hudRect(0, fbH - botH, static_cast<float>(fbW), static_cast<float>(fbH), 0.010f, 0.030f, 0.048f, 0.78f);
    hudRect(0, fbH - botH - 2.0f, static_cast<float>(fbW), fbH - botH, 0.16f, 0.72f, 0.78f, 0.85f);

    char line[320];
    // Header.
    hudText(18.0f, 22.0f, "UNDERWATER LAB A3   /   AREA 4: LAUNCH & DIVING PLATFORM", 0.55f, 0.93f, 0.98f);
    hudText(18.0f, 43.0f, "LEGACY OPENGL  *  PROCEDURAL GEOMETRY  *  NO IMPORTED MODELS", 0.48f, 0.68f, 0.78f);

    // Mode / camera line.
    if (app.mode == MODE_ORBIT) {
        std::snprintf(line, sizeof(line),
                      "MODE 2 ORBIT   yaw %.0f  pitch %.0f  dist %.1f   FOLLOW ROCKET %s",
                      app.orbitYawDeg, app.orbitPitchDeg, app.orbitDist, app.followRocket ? "ON" : "OFF");
    } else if (app.mode == MODE_WALK) {
        std::snprintf(line, sizeof(line),
                      "MODE 1 FREE WALK   feet (%.2f, %.2f, %.2f)   yaw %.0f  pitch %.0f",
                      app.feet.x, app.feet.y, app.feet.z, app.walkYawDeg, app.walkPitchDeg);
    } else {
        std::snprintf(line, sizeof(line),
                      "MODE 3 DRIVER'S SEAT   pan %+.0f  tilt %+.0f   (camera locked to launch console)",
                      app.seatPanDeg, app.seatTiltDeg);
    }
    hudText(18.0f, 64.0f, line, 0.86f, 0.96f, 0.90f);

    // Rocket / timeline line.
    if (anim.getPhase() == LaunchAnimation::COUNTDOWN) {
        std::snprintf(line, sizeof(line),
                      "ROCKET  %-9s  T-%.1fs   thrust %3.0f%%   alt %5.1fm   arm %3.0f%%   clamps %3.0f%%",
                      LaunchAnimation::phaseName(anim.getPhase()), anim.getCountdownRemaining(),
                      rocket.getThrottle() * 100.0f, anim.getCurrentAltitude(),
                      anim.getArmOpen() * 100.0f, anim.getClampOpen() * 100.0f);
    } else if (anim.getPhase() == LaunchAnimation::FLIGHT) {
        std::snprintf(line, sizeof(line),
                      "ROCKET  %-9s  t+%.1fs   thrust %3.0f%%   alt %5.1fm   sine x=%+.2fm",
                      LaunchAnimation::phaseName(anim.getPhase()), anim.getFlightTime(),
                      rocket.getThrottle() * 100.0f, anim.getCurrentAltitude(),
                      rocket.getPosition().x);
    } else {
        std::snprintf(line, sizeof(line),
                      "ROCKET  %-9s  thrust %3.0f%%   alt %5.1fm   arm %3.0f%%   clamps %3.0f%%",
                      LaunchAnimation::phaseName(anim.getPhase()), rocket.getThrottle() * 100.0f,
                      anim.getCurrentAltitude(), anim.getArmOpen() * 100.0f, anim.getClampOpen() * 100.0f);
    }
    hudText(18.0f, 85.0f, line, 1.0f, 0.86f, 0.58f);

    // Zone / audio / oxygen line.
    std::snprintf(line, sizeof(line),
                  "ZONE %-16s  AMBIENT %-20s  O2 %3.0f%%%s   AUDIO %s%s",
                  AudioSystem::zoneName(audio.getZone()),
                  audio.getCurrentEffect().empty() ? audio.getCurrentAmbientFile().c_str()
                                                   : ("SFX:" + audio.getCurrentEffect()).c_str(),
                  p.getOxygenLevel() * 100.0f, p.isRefillingOxygen() ? " (REFILLING)" : "            ",
                  audio.isEnabled() ? "ON" : "OFF",
                  audio.isEnabled() ? "" : " (N)");
    hudText(18.0f, 106.0f, line, 0.62f, 0.90f, 1.0f);

    // Equation footer in the bottom bar.
    hudText(18.0f, fbH - 52.0f,
            "SINE PATH  x(t)=A(t)sin(wt) [A0=2.2m, w=1.25rad/s]   y(t)=v0 t + 0.5 a t^2 [v0=2.6, a=0.62]   z(t)=0.28A(t)sin(0.64wt)",
            0.52f, 0.82f, 0.88f);

    // Context prompt + controls.
    const char* controls = "";
    if (app.mode == MODE_ORBIT) {
        controls = "LMB drag orbit | Wheel zoom | F follow | E/L launch | R reset | T path | N mute | H HUD | 1 Walk  2 Orbit  3 Seat";
    } else if (app.mode == MODE_WALK) {
        controls = "WASD move | Mouse look | Shift run | E interact | L launch | R reset | T path | N mute | H HUD | Tab mode";
    } else {
        controls = "A/D pan | W/S tilt | E launch lever | R reset | T path | N mute | H HUD | Tab mode";
    }
    hudText(18.0f, fbH - 27.0f, controls, 0.86f, 0.92f, 0.94f);

    // Walking prompt (near the console / tank rack / ladder).
    if (app.mode == MODE_WALK) {
        const char* prompt = "";
        float dx = app.feet.x, dz = app.feet.z;
        if (std::sqrt((dx + 5.20f) * (dx + 5.20f) + (dz - 5.50f) * (dz - 5.50f)) < 2.10f) {
            prompt = "E: press the launch console lever";
        } else if (std::sqrt((dx - 7.20f) * (dx - 7.20f) + (dz - 4.15f) * (dz - 4.15f)) < 2.05f) {
            prompt = p.isRefillingOxygen() ? "OXYGEN REFILL IN PROGRESS ..." : "E: refill oxygen cylinders";
        } else if (std::sqrt((dx - 15.25f) * (dx - 15.25f) + dz * dz) < 1.60f) {
            prompt = "E: test the diving ladder";
        }
        if (*prompt) {
            glColor4f(0.02f, 0.06f, 0.08f, 0.72f);
            glBegin(GL_QUADS);
            glVertex2f(static_cast<float>(fbW) * 0.5f - 250.0f, fbH - 112.0f);
            glVertex2f(static_cast<float>(fbW) * 0.5f + 250.0f, fbH - 112.0f);
            glVertex2f(static_cast<float>(fbW) * 0.5f + 250.0f, fbH - 84.0f);
            glVertex2f(static_cast<float>(fbW) * 0.5f - 250.0f, fbH - 84.0f);
            glEnd();
            hudText(static_cast<float>(fbW) * 0.5f - 170.0f, fbH - 92.0f, prompt, 1.0f, 0.88f, 0.55f);
        }
    }

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glPopAttrib();
}

// ---------------------------------------------------------------------------
// Scene rendering
// ---------------------------------------------------------------------------
void renderScene(App& app, int fbW, int fbH)
{
    app.width = fbW;
    app.height = fbH;
    CameraPose cam = computeCamera(app);

    setupDemoFogAndClear();

    glViewport(0, 0, fbW, fbH);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float aspect = static_cast<float>(fbW) / static_cast<float>(std::max(1, fbH));
    gluPerspective(cam.fov, aspect, 0.08, 150.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(cam.pos.x, cam.pos.y, cam.pos.z,
              cam.target.x, cam.target.y, cam.target.z,
              0.0f, 1.0f, 0.0f);

    // 1) Placeholder seabed and boulders.
    drawDemoEnvironment(app.platform);

    // 2) The module under test.  It sets up its own six lights, pushes/pops
    //    all state, and uses the current projection/view matrices.
    app.platform.render(cam.pos);

    // 3) HUD overlay in pixel coordinates.
    drawHud(app, fbW, fbH);
}

// ---------------------------------------------------------------------------
// Continuous input (keys held down)
// ---------------------------------------------------------------------------
void updateHeldInput(App& app, float dt)
{
    GLFWwindow* win = app.window;
    if (app.mode == MODE_WALK) {
        float fwd = 0.0f, strafe = 0.0f;
        if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS) fwd += 1.0f;
        if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS) fwd -= 1.0f;
        if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS) strafe += 1.0f;
        if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS) strafe -= 1.0f;
        if (fwd != 0.0f || strafe != 0.0f) {
            float len = std::sqrt(fwd * fwd + strafe * strafe);
            fwd /= len; strafe /= len;
            bool run = glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                       glfwGetKey(win, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
            float speed = run ? 6.0f : 3.5f;
            float yaw = app.walkYawDeg * DEG2RAD;
            float fx = std::sin(yaw), fz = -std::cos(yaw);
            float rx = std::cos(yaw), rz = std::sin(yaw);
            float dx = (fx * fwd + rx * strafe) * speed * dt;
            float dz = (fz * fwd + rz * strafe) * speed * dt;
            app.platform.tryMove(app.feet, dx, dz, 0.32f);
        }
    } else if (app.mode == MODE_DRIVER) {
        float pan = 0.0f, tilt = 0.0f;
        if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS) pan -= 1.0f;
        if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS) pan += 1.0f;
        if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS) tilt += 1.0f;
        if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS) tilt -= 1.0f;
        app.seatPanDeg = clampf(app.seatPanDeg + pan * 55.0f * dt, -68.0f, 68.0f);
        app.seatTiltDeg = clampf(app.seatTiltDeg + tilt * 38.0f * dt, -28.0f, 30.0f);
    }
}

// ---------------------------------------------------------------------------
// GLFW callbacks
// ---------------------------------------------------------------------------
void errorCallback(int code, const char* description)
{
    std::fprintf(stderr, "GLFW error %d: %s\n", code, description ? description : "?");
}

void keyCallback(GLFWwindow* win, int key, int /*scancode*/, int action, int /*mods*/)
{
    App& app = g_app;
    if (action != GLFW_PRESS) return;

    switch (key) {
    case GLFW_KEY_ESCAPE:
        glfwSetWindowShouldClose(win, GLFW_TRUE);
        break;
    case GLFW_KEY_1:
        switchMode(app, MODE_WALK);
        if (app.headless) resettWalkStart(app);
        break;
    case GLFW_KEY_2:
        switchMode(app, MODE_ORBIT);
        break;
    case GLFW_KEY_3:
        switchMode(app, MODE_DRIVER);
        break;
    case GLFW_KEY_TAB:
        switchMode(app, (app.mode + 1) % 3);
        break;
    case GLFW_KEY_E:
        if (app.mode == MODE_ORBIT) {
            app.platform.startLaunch();
        } else if (app.mode == MODE_WALK) {
            app.platform.interactAt(app.feet);
        } else {
            app.platform.interactAt(Vec3(-5.20f, 0.0f, 6.35f));
        }
        break;
    case GLFW_KEY_L:
        app.platform.startLaunch();
        break;
    case GLFW_KEY_R:
        app.platform.resetLaunch();
        break;
    case GLFW_KEY_T:
        app.platform.setTrajectoryVisible(!app.platform.isTrajectoryVisible());
        break;
    case GLFW_KEY_N:
        app.platform.audio().setEnabled(!app.platform.audio().isEnabled());
        break;
    case GLFW_KEY_F:
        app.followRocket = !app.followRocket;
        if (app.followRocket && app.mode != MODE_ORBIT) switchMode(app, MODE_ORBIT);
        break;
    case GLFW_KEY_H:
        app.showHud = !app.showHud;
        break;
    default:
        break;
    }
}

void cursorPosCallback(GLFWwindow* /*win*/, double xpos, double ypos)
{
    App& app = g_app;
    if (app.firstMouse) {
        app.lastMouseX = xpos;
        app.lastMouseY = ypos;
        app.firstMouse = false;
    }
    double dx = xpos - app.lastMouseX;
    double dy = ypos - app.lastMouseY;
    app.lastMouseX = xpos;
    app.lastMouseY = ypos;

    if (app.mode == MODE_WALK) {
        float sens = 0.115f;
        app.walkYawDeg = normYaw(app.walkYawDeg + static_cast<float>(dx) * sens);
        app.walkPitchDeg = clampf(app.walkPitchDeg - static_cast<float>(dy) * sens, -78.0f, 78.0f);
    } else if (app.mode == MODE_ORBIT && app.orbitDragging) {
        app.orbitYawDeg = normYaw(app.orbitYawDeg - static_cast<float>(dx) * 0.25f);
        app.orbitPitchDeg = clampf(app.orbitPitchDeg - static_cast<float>(dy) * 0.20f, 1.0f, 78.0f);
    }
}

void mouseButtonCallback(GLFWwindow* /*win*/, int button, int action, int /*mods*/)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        g_app.orbitDragging = (action == GLFW_PRESS);
        g_app.firstMouse = true;
    }
}

void scrollCallback(GLFWwindow* /*win*/, double /*xoffset*/, double yoffset)
{
    App& app = g_app;
    if (app.mode != MODE_ORBIT) return;
    app.orbitDist = clampf(app.orbitDist * std::pow(0.88f, static_cast<float>(yoffset)), 7.0f, 55.0f);
}

// ---------------------------------------------------------------------------
// Headless screenshot mode
// ---------------------------------------------------------------------------
struct Options {
    std::string shotPath;
    std::string assetsRoot = "assets/audio";
    std::string modeName = "orbit";
    float at = 1.0f;
    bool launch = false;
    bool refill = false;
    bool path = false;
    bool hud = true;
    bool hasYaw = false, hasPitch = false, hasDist = false;
    float yaw = 24.0f, pitch = 14.0f, dist = 29.0f;
    bool hasTarget = false;
    float tx = 2.2f, ty = 5.0f, tz = 0.0f;
    bool hasWalk = false;
    float wx = 3.0f, wz = 4.6f, wyaw = -33.0f, wpitch = -2.0f;
    bool follow = false;
    int width = 1280, height = 800;
};

bool writePPM(const std::string& path, int w, int h)
{
    std::vector<unsigned char> pixels(static_cast<std::size_t>(w) * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, &pixels[0]);

    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = h - 1; y >= 0; --y) { // OpenGL origin is bottom-left, PPM is top-down
        std::fwrite(&pixels[static_cast<std::size_t>(y) * w * 3], 1, static_cast<std::size_t>(w) * 3, f);
    }
    std::fclose(f);
    return true;
}

int runScreenshot(App& app, const Options& opt)
{
    app.headless = true;
    app.showHud = opt.hud;
    app.followRocket = opt.follow;
    app.platform.setTrajectoryVisible(opt.path);
    if (opt.modeName == "walk") {
        app.mode = MODE_WALK;
        resettWalkStart(app);
        if (opt.hasWalk) {
            app.feet = Vec3(opt.wx, 0.0f, opt.wz);
            app.walkYawDeg = opt.wyaw;
            app.walkPitchDeg = opt.wpitch;
            float fy = 0.0f;
            if (app.platform.getFloorHeight(opt.wx, opt.wz, fy)) app.feet.y = fy;
        }
    } else if (opt.modeName == "driver") {
        app.mode = MODE_DRIVER;
        app.seatPanDeg = 0.0f;
        app.seatTiltDeg = 0.0f;
    } else {
        app.mode = MODE_ORBIT;
    }
    if (opt.hasYaw) app.orbitYawDeg = opt.yaw;
    if (opt.hasPitch) app.orbitPitchDeg = opt.pitch;
    if (opt.hasDist) app.orbitDist = opt.dist;
    if (opt.hasTarget) { app.orbitTarget.x = opt.tx; app.orbitTarget.y = opt.ty; app.orbitTarget.z = opt.tz; }

    // Simulate the requested virtual time in fixed 60 Hz steps so that the
    // screenshot is deterministic.  Launch/refill requests are triggered at
    // t = 0.20 s.
    const float dt = 1.0f / 60.0f;
    int steps = static_cast<int>(std::ceil(opt.at / dt));
    bool firedLaunch = !opt.launch;
    bool firedRefill = !opt.refill;
    app.time = 0.0f;

    for (int i = 0; i < steps; ++i) {
        if (!firedLaunch && app.time >= 0.20f) {
            // Use the console interaction if we are testing the walking view;
            // this exercises the same code path as pressing E at the console.
            app.platform.startLaunch();
            firedLaunch = true;
        }
        if (!firedRefill && app.time >= 0.20f) {
            app.platform.interactAt(Vec3(7.20f, 0.0f, 4.20f));
            firedRefill = true;
        }
        CameraPose cam = computeCamera(app);
        app.platform.update(dt, cam.pos);
        app.time += dt;
    }

    int fbW = 0, fbH = 0;
    glfwGetFramebufferSize(app.window, &fbW, &fbH);
    renderScene(app, fbW, fbH);
    glFinish();
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) std::fprintf(stderr, "OpenGL error after render: 0x%04X\n", static_cast<unsigned>(err));

    if (!writePPM(opt.shotPath, fbW, fbH)) {
        std::fprintf(stderr, "Could not write %s\n", opt.shotPath.c_str());
        return 2;
    }
    std::printf("Screenshot written: %s (%dx%d) at t=%.2fs, phase=%s\n",
                opt.shotPath.c_str(), fbW, fbH, app.time, LaunchAnimation::phaseName(app.platform.getAnimation().getPhase()));
    return 0;
}

void printUsage()
{
    std::printf(
        "LaunchPlatform standalone demo\n"
        "  launch_demo.exe [--assets DIR] [--shot OUT.ppm --mode orbit|walk|driver --at SECONDS [--launch] [--refill] [--path]\n"
        "                   [--no-hud] [--follow] [--yaw DEG] [--pitch DEG] [--dist M] [--target X,Y,Z]\n"
        "                   [--walk X,Z,YAW,PITCH] [--size WxH]]\n"
        "Interactive controls:\n"
        "  1 Walk (WASD + mouse, E interact, Shift run)   2 Orbit (LMB drag, wheel)\n"
        "  3 Driver's seat (A/D pan, W/S tilt, E launch)  Tab cycle modes\n"
        "  E interact/launch   L launch   R reset   T trajectory path   F follow rocket\n"
        "  N mute audio        H toggle HUD        Esc quit\n");
}

bool parseOptions(int argc, char** argv, Options& opt)
{
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto need = [&](const char* name) -> const char* {
            if (i + 1 >= argc) { std::fprintf(stderr, "Missing value after %s\n", name); return 0; }
            return argv[++i];
        };
        if (a == "--shot") {
            const char* v = need("--shot"); if (!v) return false; opt.shotPath = v;
        } else if (a == "--assets") {
            const char* v = need("--assets"); if (!v) return false; opt.assetsRoot = v;
        } else if (a == "--mode") {
            const char* v = need("--mode"); if (!v) return false; opt.modeName = v;
        } else if (a == "--at") {
            const char* v = need("--at"); if (!v) return false; opt.at = static_cast<float>(std::atof(v));
        } else if (a == "--launch") {
            opt.launch = true;
        } else if (a == "--refill") {
            opt.refill = true;
        } else if (a == "--path") {
            opt.path = true;
        } else if (a == "--no-hud") {
            opt.hud = false;
        } else if (a == "--follow") {
            opt.follow = true;
        } else if (a == "--yaw") {
            const char* v = need("--yaw"); if (!v) return false; opt.yaw = static_cast<float>(std::atof(v)); opt.hasYaw = true;
        } else if (a == "--pitch") {
            const char* v = need("--pitch"); if (!v) return false; opt.pitch = static_cast<float>(std::atof(v)); opt.hasPitch = true;
        } else if (a == "--dist") {
            const char* v = need("--dist"); if (!v) return false; opt.dist = static_cast<float>(std::atof(v)); opt.hasDist = true;
        } else if (a == "--target") {
            const char* v = need("--target"); if (!v) return false;
            float x, y, z;
            if (std::sscanf(v, "%f,%f,%f", &x, &y, &z) == 3) {
                opt.tx = x; opt.ty = y; opt.tz = z; opt.hasTarget = true;
            }
        } else if (a == "--walk") {
            const char* v = need("--walk"); if (!v) return false;
            float x, z, yaw, pitch;
            if (std::sscanf(v, "%f,%f,%f,%f", &x, &z, &yaw, &pitch) == 4) {
                opt.wx = x; opt.wz = z; opt.wyaw = yaw; opt.wpitch = pitch; opt.hasWalk = true;
            }
        } else if (a == "--size") {
            const char* v = need("--size"); if (!v) return false;
            int w, h;
            if (std::sscanf(v, "%dx%d", &w, &h) == 2) { opt.width = w; opt.height = h; }
        } else if (a == "--help" || a == "-h") {
            printUsage();
            std::exit(0);
        } else {
            std::fprintf(stderr, "Unknown option: %s\n", a.c_str());
            return false;
        }
    }
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    Options opt;
    if (!parseOptions(argc, argv, opt)) {
        printUsage();
        return 1;
    }
    bool headless = !opt.shotPath.empty();

    glfwSetErrorCallback(errorCallback);
    if (!glfwInit()) {
        std::fprintf(stderr, "GLFW init failed\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    glfwWindowHint(GLFW_VISIBLE, headless ? GLFW_FALSE : GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, headless ? GLFW_FALSE : GLFW_TRUE);

    GLFWwindow* window = glfwCreateWindow(opt.width, opt.height, "Area 4 - Launch & Diving Platform (Group A3)", nullptr, nullptr);
    if (!window) {
        // Fall back without multisampling (some remote/RDP drivers lack it).
        glfwWindowHint(GLFW_SAMPLES, 0);
        window = glfwCreateWindow(opt.width, opt.height, "Area 4 - Launch & Diving Platform (Group A3)", nullptr, nullptr);
    }
    if (!window) {
        std::fprintf(stderr, "Could not create an OpenGL 2.1 context\n");
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    App& app = g_app;
    app.window = window;
    app.headless = headless;
    app.width = opt.width;
    app.height = opt.height;
    resettWalkStart(app);

    glEnable(GL_MULTISAMPLE);

    // Locate the audio assets.  If the default relative path does not exist
    // (for example the exe was started from inside build\), fall back to
    // ..\assets\audio.
    std::string audioRoot = opt.assetsRoot;
    {
        std::string probe = audioRoot + "/ambient_general.wav";
        if (GetFileAttributesA(probe.c_str()) == INVALID_FILE_ATTRIBUTES) {
            std::string alt = "../assets/audio";
            if (GetFileAttributesA((alt + "/ambient_general.wav").c_str()) != INVALID_FILE_ATTRIBUTES) {
                audioRoot = alt;
            }
        }
    }

    // The module must be initialised while the context is current.
    app.platform.initialize(audioRoot);
    g_font.init(window);
    std::printf("OpenGL: %s | %s\n", reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
                reinterpret_cast<const char*>(glGetString(GL_VERSION)));

    int exitCode = 0;
    if (headless) {
        exitCode = runScreenshot(app, opt);
    } else {
        printUsage();
        glfwSetKeyCallback(window, keyCallback);
        glfwSetCursorPosCallback(window, cursorPosCallback);
        glfwSetMouseButtonCallback(window, mouseButtonCallback);
        glfwSetScrollCallback(window, scrollCallback);
        setCursorForMode(window, app.mode);
        glfwSetWindowTitle(window, "Area 4 - Launch & Diving Platform | 1 Walk  2 Orbit  3 Seat | E/L Launch  R Reset  T Path  F Follow  N Mute  H HUD");

        double prev = glfwGetTime();
        while (!glfwWindowShouldClose(window)) {
            double now = glfwGetTime();
            float dt = static_cast<float>(now - prev);
            prev = now;
            if (dt > 0.1f) dt = 0.1f;

            glfwPollEvents();
            updateHeldInput(app, dt);

            CameraPose cam = computeCamera(app);
            app.platform.update(dt, cam.pos);
            app.time += dt;

            int fbW = 0, fbH = 0;
            glfwGetFramebufferSize(window, &fbW, &fbH);
            if (fbW > 0 && fbH > 0) renderScene(app, fbW, fbH);
            glfwSwapBuffers(window);
        }
    }

    // Orderly shutdown while the GL context still exists.
    g_font.shutdown();
    app.platform.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return exitCode;
}
