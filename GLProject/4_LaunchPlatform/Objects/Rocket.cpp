#include "Rocket.h"

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif
#include <GL/gl.h>
#include <GL/glu.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace launch {

namespace {

const float PI_F = 3.14159265358979323846f;
const float DEG = 180.0f / PI_F;

GLUquadricObj* g_quad = 0;

GLUquadricObj* quad()
{
    if (!g_quad) {
        g_quad = gluNewQuadric();
        gluQuadricNormals(g_quad, GLU_SMOOTH);
        gluQuadricDrawStyle(g_quad, GLU_FILL);
    }
    return g_quad;
}

float randRange(float a, float b)
{
    return a + (b - a) * (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX));
}

// Diffuse/specular material helper.  Ambient is derived from the diffuse
// colour so shaded parts keep their hue instead of turning grey.
void setMat(float r, float g, float b, float shininess,
            float specR = 0.35f, float specG = 0.35f, float specB = 0.35f,
            float emit = 0.0f)
{
    GLfloat amb[4] = { r * 0.42f, g * 0.42f, b * 0.42f, 1.0f };
    GLfloat dif[4] = { r, g, b, 1.0f };
    GLfloat spc[4] = { specR, specG, specB, 1.0f };
    GLfloat emi[4] = { r * emit, g * emit, b * emit, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, amb);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, dif);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spc);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emi);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, shininess);
}

// Cylinder/cone aligned with +Y.  rBottom is radius at yBase, rTop at the top.
void cylinderY(float x, float yBase, float z, float rBottom, float rTop,
               float height, int slices = 28, bool caps = true)
{
    glPushMatrix();
    glTranslatef(x, yBase, z);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f); // GLU cylinders grow along +Z
    gluCylinder(quad(), rBottom, rTop, height, slices, 1);
    if (caps) {
        if (rBottom > 0.001f) {
            glPushMatrix();
            glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
            gluDisk(quad(), 0.0, rBottom, slices, 1);
            glPopMatrix();
        }
        if (rTop > 0.001f) {
            glTranslatef(0.0f, 0.0f, height);
            gluDisk(quad(), 0.0, rTop, slices, 1);
        }
    }
    glPopMatrix();
}

// Short horizontal strut along X between x0 and x1 at height y.
void strutX(float x0, float x1, float y, float z, float radius)
{
    float dx = x1 - x0;
    float len = std::fabs(dx);
    if (len < 0.001f) return;
    glPushMatrix();
    glTranslatef((x0 + x1) * 0.5f, y, z);
    // Rotate the Y cylinder so its axis lies along X.
    // Positive dx: +Y -> +X is a -90 degree rotation about Z; we also draw
    // the second half from the centre so the sign does not matter.
    glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
    cylinderY(0.0f, -len * 0.5f, 0.0f, radius, radius, len, 12, true);
    glPopMatrix();
}

// One swept fin.  It is modelled once in the XY plane (radial X, up Y,
// thickness Z) and rotated around the rocket axis for each copy.
void drawFin(float angleDeg)
{
    const float t = 0.055f; // half thickness
    const float ax = 0.72f, ay = 2.85f; // root top
    const float bx = 1.28f, by = 1.55f; // swept leading edge
    const float cx = 1.82f, cy = 0.10f; // outer tip
    const float dx = 0.72f, dy = 0.10f; // root bottom

    glPushMatrix();
    glRotatef(angleDeg, 0.0f, 1.0f, 0.0f);

    setMat(0.82f, 0.27f, 0.08f, 42.0f, 0.55f, 0.30f, 0.18f);

    // Two large side faces.
    for (int side = -1; side <= 1; side += 2) {
        float z = side * t;
        glBegin(GL_QUADS);
        glNormal3f(0.0f, 0.0f, static_cast<float>(side));
        glVertex3f(ax, ay, z);
        glVertex3f(bx, by, z);
        glVertex3f(cx, cy, z);
        glVertex3f(dx, dy, z);
        glEnd();
    }

    // Edge faces give the fin visible thickness from every angle.
    const float px[4] = { ax, bx, cx, dx };
    const float py[4] = { ay, by, cy, dy };
    for (int i = 0; i < 4; ++i) {
        int j = (i + 1) % 4;
        float ex = px[j] - px[i];
        float ey = py[j] - py[i];
        // Outward normal in the XY plane: (ey, -ex), normalised.
        float nl = std::sqrt(ex * ex + ey * ey);
        if (nl < 1e-6f) continue;
        float nx = ey / nl, ny = -ex / nl;
        glBegin(GL_QUAD_STRIP);
        glNormal3f(nx, ny, 0.0f);
        glVertex3f(px[i], py[i], -t);
        glVertex3f(px[i], py[i], t);
        glVertex3f(px[j], py[j], -t);
        glVertex3f(px[j], py[j], t);
        glEnd();
    }

    // A thin dark leading-edge strip for extra definition.
    setMat(0.30f, 0.12f, 0.06f, 30.0f);
    glBegin(GL_QUAD_STRIP);
    glNormal3f(0.62f, 0.78f, 0.0f);
    glVertex3f(ax + 0.02f, ay + 0.02f, -t - 0.012f);
    glVertex3f(ax + 0.02f, ay + 0.02f, t + 0.012f);
    glVertex3f(bx + 0.02f, by + 0.03f, -t - 0.012f);
    glVertex3f(bx + 0.02f, by + 0.03f, t + 0.012f);
    glVertex3f(cx - 0.02f, cy + 0.02f, -t - 0.012f);
    glVertex3f(cx - 0.02f, cy + 0.02f, t + 0.012f);
    glEnd();

    glPopMatrix();
}

// Textured/painted patch wrapped around the body, centred on +Z.
void bodyPatch(float y0, float y1, float halfAngleDeg, float radius,
               float r, float g, float b)
{
    setMat(r, g, b, 30.0f, 0.25f, 0.25f, 0.25f);
    const int steps = 8;
    const float a0 = -halfAngleDeg / DEG;
    const float a1 = halfAngleDeg / DEG;
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= steps; ++i) {
        float a = a0 + (a1 - a0) * static_cast<float>(i) / steps;
        float nx = std::sin(a), nz = std::cos(a);
        glNormal3f(nx, 0.0f, nz);
        glVertex3f(radius * nx, y0, radius * nz);
        glVertex3f(radius * nx, y1, radius * nz);
    }
    glEnd();
}

// Triangle-fan cone hanging downward with alpha fading to zero at the tip.
void flameCone(float x, float yTop, float z, float radius, float length,
               float r, float g, float b, float alphaTop)
{
    if (length <= 0.01f || radius <= 0.001f) return;
    const int slices = 18;
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < slices; ++i) {
        float a0 = 2.0f * PI_F * static_cast<float>(i) / slices;
        float a1 = 2.0f * PI_F * static_cast<float>(i + 1) / slices;
        float x0 = x + radius * std::cos(a0), z0 = z + radius * std::sin(a0);
        float x1 = x + radius * std::cos(a1), z1 = z + radius * std::sin(a1);
        glColor4f(r, g, b, alphaTop);
        glVertex3f(x0, yTop, z0);
        glColor4f(r, g, b, alphaTop);
        glVertex3f(x1, yTop, z1);
        glColor4f(r, g, b, 0.0f);
        glVertex3f(x, yTop - length, z);
    }
    glEnd();
}

} // namespace

// ---------------------------------------------------------------------------
// Construction / state
// ---------------------------------------------------------------------------
Rocket::Rocket()
    : state_(ON_PAD), pos_(0.0f, 0.0f, 0.0f), tiltX_(0.0f), tiltZ_(0.0f),
      throttle_(0.0f), targetThrottle_(0.0f), time_(0.0f),
      spawnAccumulator_(0.0f), nozzleCounter_(0)
{
}

void Rocket::reset()
{
    state_ = ON_PAD;
    pos_ = Vec3(0.0f, 0.0f, 0.0f);
    tiltX_ = 0.0f;
    tiltZ_ = 0.0f;
    throttle_ = 0.0f;
    targetThrottle_ = 0.0f;
    time_ = 0.0f;
    spawnAccumulator_ = 0.0f;
    nozzleCounter_ = 0;
    particles_.clear();
}

void Rocket::setPose(float x, float y, float z, float tiltX, float tiltZ)
{
    pos_.x = x; pos_.y = y; pos_.z = z;
    tiltX_ = tiltX;
    tiltZ_ = tiltZ;
}

void Rocket::setThrottle(float target)
{
    targetThrottle_ = std::max(0.0f, std::min(1.0f, target));
}

void Rocket::setState(State state)
{
    state_ = state;
}

Vec3 Rocket::getEngineGlowPosition() const
{
    // The main engine glow sits slightly below the engine exit plane.
    return Vec3(pos_.x, pos_.y - 0.55f, pos_.z);
}

// ---------------------------------------------------------------------------
// Per-frame update: throttle easing + exhaust bubbles
// ---------------------------------------------------------------------------
void Rocket::update(float dt)
{
    if (dt <= 0.0f) return;
    if (dt > 0.1f) dt = 0.1f; // ignore huge hitches after a breakpoint
    time_ += dt;

    // Exponential easing gives a smooth engine spool-up and spool-down.
    float k = 1.0f - std::exp(-dt * 3.6f);
    throttle_ += (targetThrottle_ - throttle_) * k;
    if (throttle_ < 0.002f && targetThrottle_ <= 0.0f) throttle_ = 0.0f;

    // Spawn bubbles while the engine produces thrust.
    if (throttle_ > 0.08f && state_ != SPENT) {
        spawnAccumulator_ += dt * (38.0f + 55.0f * throttle_);
        while (spawnAccumulator_ >= 1.0f) {
            spawnAccumulator_ -= 1.0f;
            spawnExhaust();
        }
    } else {
        spawnAccumulator_ = 0.0f;
    }

    // Integrate particles.  They start as a fast downward jet, are slowed by
    // "water drag" and then become buoyant bubbles that rise and expand.
    for (std::size_t i = 0; i < particles_.size(); ) {
        Particle& p = particles_[i];
        p.life -= dt;
        if (p.life <= 0.0f) {
            particles_[i] = particles_.back();
            particles_.pop_back();
            continue;
        }
        float drag = std::max(0.0f, 1.0f - 1.25f * dt);
        p.vel.x *= drag;
        p.vel.z *= drag;
        p.vel.y += 6.5f * dt;         // buoyancy takes over
        p.vel.y *= std::max(0.0f, 1.0f - 0.35f * dt);
        p.pos.x += (p.vel.x + 0.35f * std::sin(time_ * 3.0f + p.drift)) * dt;
        p.pos.y += p.vel.y * dt;
        p.pos.z += (p.vel.z + 0.30f * std::cos(time_ * 2.3f + p.drift)) * dt;
        ++i;
    }
}

void Rocket::spawnExhaust()
{
    // Nozzle layout: main engine (centre), two vernier/side engines and the
    // two booster engines.  Weighting toward the centre mimics the larger
    // mass flow of the main engine.
    static const int pick[7] = { 0, 0, 0, 1, 2, 3, 4 };
    static const float nx[5] = { 0.0f, 0.42f, -0.42f, 1.27f, -1.27f };
    static const float ny[5] = { -0.52f, -0.40f, -0.40f, -0.18f, -0.18f };
    static const float spread[5] = { 0.75f, 1.55f, 1.55f, 0.55f, 0.55f };

    int which = pick[nozzleCounter_ % 7];
    ++nozzleCounter_;

    Particle p;
    p.pos.x = pos_.x + nx[which] + randRange(-0.08f, 0.08f);
    p.pos.y = pos_.y + ny[which];
    p.pos.z = pos_.z + randRange(-0.08f, 0.08f);
    p.vel.x = nx[which] * 0.9f + randRange(-spread[which], spread[which]);
    p.vel.y = randRange(-8.5f, -3.8f);
    p.vel.z = randRange(-spread[which] * 0.8f, spread[which] * 0.8f);
    p.maxLife = randRange(0.75f, 1.75f);
    p.life = p.maxLife;
    p.size = randRange(5.0f, 11.0f);
    p.drift = randRange(0.0f, 6.28318f);
    particles_.push_back(p);
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------
void Rocket::draw(const Vec3& cameraPosLocal)
{
    glPushMatrix();
    glTranslatef(pos_.x, pos_.y, pos_.z);
    // Small aerodynamic tilt (order: X then Z) while climbing the sine path.
    glRotatef(tiltX_ * DEG, 1.0f, 0.0f, 0.0f);
    glRotatef(tiltZ_ * DEG, 0.0f, 0.0f, 1.0f);
    drawBody();
    drawFlame();
    glPopMatrix();

    drawParticles(cameraPosLocal);
}

void Rocket::drawBody()
{
    glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_TEXTURE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_LINE_BIT);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_LIGHTING);
    glShadeModel(GL_SMOOTH);

    const float whiteR = 0.88f, whiteG = 0.90f, whiteB = 0.87f;
    const float tealR = 0.03f, tealG = 0.40f, tealB = 0.46f;
    const float orangeR = 0.87f, orangeG = 0.31f, orangeB = 0.09f;

    // ---- 1. Engine bells (dark heat-resistant alloy) ----------------------
    setMat(0.17f, 0.18f, 0.20f, 70.0f, 0.75f, 0.72f, 0.68f);
    cylinderY(0.0f, -0.55f, 0.0f, 0.37f, 0.20f, 0.56f, 26, true);
    cylinderY(-0.42f, -0.42f, 0.0f, 0.235f, 0.14f, 0.43f, 20, true);
    cylinderY(0.42f, -0.42f, 0.0f, 0.235f, 0.14f, 0.43f, 20, true);
    cylinderY(-1.27f, -0.22f, 0.0f, 0.24f, 0.145f, 0.36f, 20, true);
    cylinderY(1.27f, -0.22f, 0.0f, 0.24f, 0.145f, 0.36f, 20, true);

    // Injector plate / heat shield under the skirt.
    setMat(0.12f, 0.13f, 0.15f, 40.0f);
    cylinderY(0.0f, -0.02f, 0.0f, 0.66f, 0.69f, 0.05f, 28, true);

    // ---- 2. Boat-tail skirt and core stage --------------------------------
    setMat(0.33f, 0.36f, 0.40f, 55.0f, 0.55f, 0.58f, 0.62f);
    cylinderY(0.0f, 0.04f, 0.0f, 0.69f, 0.80f, 0.58f, 36, false);

    setMat(whiteR, whiteG, whiteB, 48.0f, 0.55f, 0.57f, 0.55f);
    cylinderY(0.0f, 0.62f, 0.0f, 0.80f, 0.80f, 5.55f, 40, false);

    // Painted teal identification band and thin dark rings.
    setMat(tealR, tealG, tealB, 38.0f, 0.30f, 0.45f, 0.48f);
    cylinderY(0.0f, 0.98f, 0.0f, 0.806f, 0.806f, 0.40f, 40, false);
    setMat(0.16f, 0.18f, 0.20f, 30.0f);
    cylinderY(0.0f, 2.52f, 0.0f, 0.804f, 0.804f, 0.07f, 40, false);
    cylinderY(0.0f, 5.55f, 0.0f, 0.804f, 0.804f, 0.11f, 40, false);

    // Interstage: dark structural adapter between the two stages.
    setMat(0.22f, 0.24f, 0.27f, 65.0f, 0.6f, 0.62f, 0.65f);
    cylinderY(0.0f, 6.17f, 0.0f, 0.815f, 0.815f, 0.48f, 40, true);
    // A ring of small separation bolts reads as mechanical detail.
    setMat(0.62f, 0.65f, 0.68f, 80.0f, 0.8f, 0.8f, 0.8f);
    for (int i = 0; i < 16; ++i) {
        float a = 2.0f * PI_F * i / 16.0f;
        glPushMatrix();
        glTranslatef(0.83f * std::cos(a), 6.41f, 0.83f * std::sin(a));
        glRotatef(-a * DEG, 0.0f, 1.0f, 0.0f);
        cylinderY(0.0f, -0.045f, 0.0f, 0.035f, 0.035f, 0.09f, 8, true);
        glPopMatrix();
    }

    // ---- 3. Upper stage and nose cone -------------------------------------
    setMat(whiteR, whiteG, whiteB, 48.0f, 0.55f, 0.57f, 0.55f);
    cylinderY(0.0f, 6.64f, 0.0f, 0.78f, 0.78f, 1.72f, 40, false);

    // Orange nose accent ring.
    setMat(orangeR, orangeG, orangeB, 42.0f, 0.45f, 0.25f, 0.12f);
    cylinderY(0.0f, 8.34f, 0.0f, 0.787f, 0.787f, 0.16f, 40, false);

    // Ogive-shaped nose: three frusta approximate a smooth curve.
    setMat(whiteR, whiteG, whiteB, 52.0f, 0.6f, 0.62f, 0.6f);
    cylinderY(0.0f, 8.50f, 0.0f, 0.78f, 0.60f, 0.70f, 40, false);
    cylinderY(0.0f, 9.20f, 0.0f, 0.60f, 0.34f, 0.62f, 40, false);
    cylinderY(0.0f, 9.82f, 0.0f, 0.34f, 0.022f, 0.39f, 40, true);

    // Tiny red beacon at the tip.
    setMat(0.95f, 0.15f, 0.10f, 60.0f, 0.7f, 0.2f, 0.2f, 0.55f);
    cylinderY(0.0f, 10.18f, 0.0f, 0.055f, 0.035f, 0.11f, 12, true);

    // ---- 4. Side boosters --------------------------------------------------
    for (int s = -1; s <= 1; s += 2) {
        float bx = 1.27f * s;

        setMat(orangeR, orangeG, orangeB, 44.0f, 0.50f, 0.30f, 0.15f);
        cylinderY(bx, 0.14f, 0.0f, 0.36f, 0.36f, 4.42f, 28, false);

        setMat(0.14f, 0.16f, 0.18f, 35.0f);
        cylinderY(bx, 0.14f, 0.0f, 0.368f, 0.368f, 0.18f, 28, false);
        cylinderY(bx, 4.36f, 0.0f, 0.368f, 0.368f, 0.14f, 28, false);

        setMat(tealR, tealG, tealB, 38.0f, 0.30f, 0.45f, 0.48f);
        cylinderY(bx, 2.72f, 0.0f, 0.365f, 0.365f, 0.24f, 28, false);

        setMat(whiteR, whiteG, whiteB, 50.0f, 0.55f, 0.57f, 0.55f);
        cylinderY(bx, 4.56f, 0.0f, 0.36f, 0.29f, 0.52f, 28, false);
        cylinderY(bx, 5.08f, 0.0f, 0.29f, 0.022f, 0.47f, 28, true);

        // Two attachment struts to the core stage.
        setMat(0.20f, 0.22f, 0.25f, 60.0f, 0.55f, 0.55f, 0.55f);
        if (s < 0) strutX(bx + 0.28f, -0.72f, 1.05f, 0.0f, 0.065f);
        else       strutX(0.72f, bx - 0.28f, 1.05f, 0.0f, 0.065f);
        if (s < 0) strutX(bx + 0.28f, -0.72f, 3.72f, 0.0f, 0.055f);
        else       strutX(0.72f, bx - 0.28f, 3.72f, 0.0f, 0.055f);
    }

    // ---- 5. Fins (rotated 45 degrees so they clear the boosters) ----------
    for (int i = 0; i < 4; ++i) drawFin(45.0f + 90.0f * i);

    // ---- 6. Cable raceway on the back of the core stage --------------------
    setMat(0.38f, 0.41f, 0.44f, 45.0f, 0.45f, 0.47f, 0.50f);
    cylinderY(0.0f, 0.65f, -0.835f, 0.058f, 0.058f, 7.48f, 12, true);
    setMat(0.20f, 0.22f, 0.24f, 35.0f);
    for (int i = 0; i < 6; ++i) {
        cylinderY(0.0f, 1.25f + i * 1.16f, -0.835f, 0.072f, 0.072f, 0.08f, 12, true);
    }

    // ---- 7. Curved identification panels on the front (+Z) ----------------
    bodyPatch(3.28f, 4.62f, 15.0f, 0.807f, tealR, tealG, tealB);
    bodyPatch(3.85f, 3.97f, 11.5f, 0.812f, 0.92f, 0.94f, 0.92f);
    bodyPatch(4.12f, 4.23f, 11.5f, 0.812f, 0.92f, 0.94f, 0.92f);
    bodyPatch(2.96f, 3.09f, 17.0f, 0.808f, orangeR, orangeG, orangeB);

    // ---- 8. Porthole on the upper stage (extra hand-built detail) ----------
    glPushMatrix();
    glTranslatef(0.0f, 7.35f, 0.775f);
    setMat(0.16f, 0.18f, 0.20f, 85.0f, 0.75f, 0.78f, 0.80f);
    // Ring = cylinder along +Z.
    gluCylinder(quad(), 0.255f, 0.235f, 0.075f, 26, 1);
    glTranslatef(0.0f, 0.0f, 0.078f);
    setMat(0.03f, 0.12f, 0.19f, 110.0f, 0.9f, 0.95f, 1.0f);
    gluDisk(quad(), 0.0, 0.185f, 26, 1);
    glPopMatrix();

    // Default material so the caller's next object is not tinted by ours.
    setMat(0.8f, 0.8f, 0.8f, 32.0f);
    glPopAttrib();
}

void Rocket::drawFlame()
{
    if (throttle_ < 0.02f) return;

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT |
                 GL_LIGHTING_BIT | GL_FOG_BIT | GL_CURRENT_BIT | GL_POINT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); // additive light
    glDepthMask(GL_FALSE);

    float th = throttle_;
    float flicker = 0.88f + 0.12f * std::sin(time_ * 46.0f) + 0.07f * std::sin(time_ * 79.0f + 1.7f);
    float len = (2.3f + 1.9f * flicker) * (0.25f + 0.75f * th);
    float width = std::sqrt(std::max(0.05f, th));

    // Main engine: outer orange, middle yellow, hot cyan-white core.
    flameCone(0.0f, -0.34f, 0.0f, 0.50f * width, len, 1.0f, 0.38f, 0.08f, 0.55f * th);
    flameCone(0.0f, -0.36f, 0.0f, 0.34f * width, len * 0.74f, 1.0f, 0.78f, 0.26f, 0.72f * th);
    flameCone(0.0f, -0.38f, 0.0f, 0.20f * width, len * 0.48f, 0.62f, 0.90f, 1.0f, 0.85f * th);

    // Side engines.
    flameCone(-0.42f, -0.24f, 0.0f, 0.16f * width, len * 0.55f, 1.0f, 0.45f, 0.12f, 0.50f * th);
    flameCone(0.42f, -0.24f, 0.0f, 0.16f * width, len * 0.55f, 1.0f, 0.45f, 0.12f, 0.50f * th);

    // Booster engines.
    for (int s = -1; s <= 1; s += 2) {
        float bx = 1.27f * s;
        flameCone(bx, -0.06f, 0.0f, 0.22f * width, len * 0.66f, 1.0f, 0.42f, 0.10f, 0.55f * th);
        flameCone(bx, -0.08f, 0.0f, 0.13f * width, len * 0.45f, 1.0f, 0.82f, 0.38f, 0.70f * th);
    }

    // Bright "Mach diamond" glow cores right under each nozzle.
    glPointSize(18.0f + 10.0f * th);
    glColor4f(1.0f, 0.9f, 0.65f, 0.85f * th);
    glBegin(GL_POINTS);
    glVertex3f(0.0f, -0.52f, 0.0f);
    glVertex3f(-1.27f, -0.18f, 0.0f);
    glVertex3f(1.27f, -0.18f, 0.0f);
    glEnd();

    glPopAttrib();
}

void Rocket::drawParticles(const Vec3& cameraPosLocal)
{
    (void)cameraPosLocal;
    if (particles_.empty()) return;

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT |
                 GL_LIGHTING_BIT | GL_CURRENT_BIT | GL_FOG_BIT | GL_POLYGON_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glShadeModel(GL_SMOOTH);

    for (std::size_t i = 0; i < particles_.size(); ++i) {
        const Particle& p = particles_[i];
        float age = 1.0f - p.life / p.maxLife; // 0 at birth, 1 at death
        // Radius is in world metres and expands as the bubble rises.  Using
        // tiny low-poly spheres guarantees round, perspective-correct puffs.
        float radius = p.size * 0.0052f * (0.65f + 1.35f * age);
        float alpha = (1.0f - age) * (1.0f - age) * 0.62f;

        // Hot steam near the nozzle (warm) cools into pale blue bubbles.
        float warm = std::max(0.0f, 1.0f - age * 5.0f);
        glColor4f(0.70f + 0.30f * warm, 0.86f + 0.04f * warm, 1.0f - 0.55f * warm, alpha);
        glPushMatrix();
        glTranslatef(p.pos.x, p.pos.y, p.pos.z);
        gluSphere(quad(), radius, 8, 5);
        glPopMatrix();
    }

    glPopAttrib();
}

} // namespace launch
