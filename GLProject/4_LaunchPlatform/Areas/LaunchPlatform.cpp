#include "LaunchPlatform.h"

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
#include <cstring>
#include <vector>

namespace launch {

namespace {

// ---------------------------------------------------------------------------
// Constants shared by the geometry, the lighting and the collision helpers
// ---------------------------------------------------------------------------
const float PI_F = 3.14159265358979323846f;
const float DEG = 180.0f / PI_F;

enum TextureId {
    TEX_DECK = 0,
    TEX_HAZARD,
    TEX_RUST,
    TEX_METAL,
    TEX_PANEL,
    TEX_COUNT
};

enum DisplayListId {
    LIST_DECK = 0,
    LIST_SUPPORTS,
    LIST_PAD,
    LIST_GANTRY,
    LIST_OXYGEN,
    LIST_DIVE,
    LIST_CONSOLE,
    LIST_COUNT
};

const float DIVE_FLOOR = -0.80f; // top of the lower diving wing
const float MAIN_THICK = 0.45f;
const float DIVE_THICK = 0.40f;
const float SEABED_DEFAULT = -6.20f;

const float PAD_HAZARD_Y = 0.272f;
const float PAD_PEDESTAL_TOP = 0.60f;

// Console
const float CONSOLE_X = -5.20f;
const float CONSOLE_Z = 4.35f; // operator stands on the south side (+Z), facing the pad
const float CONSOLE_PANEL_Y = 0.90f;
const float CONSOLE_PANEL_TILT = 24.0f;
const float CONSOLE_SCREEN_X0 = -0.86f;
const float CONSOLE_SCREEN_X1 = 0.14f;
const float CONSOLE_SCREEN_Z0 = -0.25f;
const float CONSOLE_SCREEN_Z1 = 0.25f;
const float CONSOLE_SCREEN_Y = 0.034f;
const float RADAR_CENTER_X = -0.61f;
const float RADAR_CENTER_Z = 0.0f;
const float RADAR_RADIUS = 0.20f;
const float LEVER_X = -6.38f;
const float LEVER_Z = 4.15f;
const float LEVER_PIVOT_Y = 0.74f;

// Oxygen station
const float O2_GAUGE_X = 8.775f;
const float O2_GAUGE_Y = 1.72f;
const float O2_GAUGE_Z = 5.372f;
const float O2_REFILL_X = 5.88f;
const float O2_REFILL_Y = 1.52f;
const float O2_REFILL_Z = 5.28f;

// Gantry / lights
const float TOWER_X = 0.95f;
const float TOWER_Z0 = -4.65f;
const float TOWER_Z1 = -3.15f;
const float TOWER_TOP = 13.40f;
const float TOWER_TOP_Y = 13.56f;
const float BEACON_X = 0.95f;
const float BEACON_Y = 16.25f;
const float BEACON_Z = -4.80f;

const float HELMET_X = 13.98f;
const float HELMET_Y = -0.07f;
const float HELMET_Z = 2.40f;

struct MaskSpec {
    float x, z, yaw;
};
const MaskSpec MASKS[2] = {
    { 13.32f, 2.27f, -12.0f },
    { 13.56f, 2.60f,  14.0f }
};

// ---------------------------------------------------------------------------
// Small vector helpers
// ---------------------------------------------------------------------------
inline Vec3 vadd(const Vec3& a, const Vec3& b) { return Vec3(a.x + b.x, a.y + b.y, a.z + b.z); }
inline Vec3 vsub(const Vec3& a, const Vec3& b) { return Vec3(a.x - b.x, a.y - b.y, a.z - b.z); }
inline Vec3 vmul(const Vec3& a, float s) { return Vec3(a.x * s, a.y * s, a.z * s); }
inline float vdot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 vcross(const Vec3& a, const Vec3& b)
{
    return Vec3(a.y * b.z - a.z * b.y,
                a.z * b.x - a.x * b.z,
                a.x * b.y - a.y * b.x);
}
inline float vlen(const Vec3& a) { return std::sqrt(vdot(a, a)); }
inline Vec3 vnorm(const Vec3& a)
{
    float l = vlen(a);
    return l > 1e-6f ? vmul(a, 1.0f / l) : Vec3(0.0f, 1.0f, 0.0f);
}
inline float clampf(float v, float a, float b) { return std::max(a, std::min(b, v)); }
inline float smooth01(float t)
{
    t = clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float distXZ(float ax, float az, float bx, float bz)
{
    float dx = ax - bx, dz = az - bz;
    return std::sqrt(dx * dx + dz * dz);
}

// Positions / directions of the three visible spotlights.
Vec3 padFloodPos() { return Vec3(0.0f, 13.95f, -3.12f); }
Vec3 padFloodDir() { return vnorm(vsub(Vec3(0.0f, 0.85f, 0.20f), padFloodPos())); }
Vec3 diveFloodPos() { return Vec3(14.50f, 1.78f, 2.55f); }
Vec3 diveFloodDir() { return vnorm(vsub(Vec3(15.45f, -4.90f, 0.15f), diveFloodPos())); }
Vec3 searchlightPos() { return Vec3(-8.80f, 6.35f, -5.65f); }
Vec3 searchlightTarget(float t)
{
    return Vec3(2.5f + 5.0f * std::sin(t * 0.33f),
                1.2f + 0.6f * std::sin(t * 0.51f + 0.7f),
                1.2f + 2.6f * std::cos(t * 0.27f));
}
Vec3 searchlightDir(float t) { return vnorm(vsub(searchlightTarget(t), searchlightPos())); }
float beaconPulse(float angle)
{
    float s = 0.5f + 0.5f * std::sin(angle * 2.0f * PI_F / 180.0f);
    return 0.28f + 0.72f * s * s * s;
}

// ---------------------------------------------------------------------------
// Material helpers
// ---------------------------------------------------------------------------
void setMat(float r, float g, float b, float shininess = 36.0f,
            float sr = 0.30f, float sg = 0.30f, float sb = 0.30f, float emit = 0.0f)
{
    GLfloat amb[4] = { r * 0.42f, g * 0.42f, b * 0.42f, 1.0f };
    GLfloat dif[4] = { r, g, b, 1.0f };
    GLfloat spc[4] = { sr, sg, sb, 1.0f };
    GLfloat emi[4] = { r * emit, g * emit, b * emit, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, amb);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, dif);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spc);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emi);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, shininess);
}

void setEmissive(float r, float g, float b, float intensity = 1.0f)
{
    GLfloat zero[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    GLfloat emi[4] = { r * intensity, g * intensity, b * intensity, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, zero);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, zero);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, zero);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emi);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 1.0f);
}

void setGlassMat(float r, float g, float b, float alpha)
{
    GLfloat amb[4] = { r * 0.5f, g * 0.5f, b * 0.5f, alpha };
    GLfloat dif[4] = { r, g, b, alpha };
    GLfloat spc[4] = { 0.85f, 0.95f, 1.0f, 1.0f };
    GLfloat emi[4] = { r * 0.06f, g * 0.08f, b * 0.10f, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, amb);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, dif);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spc);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emi);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 96.0f);
}

// ---------------------------------------------------------------------------
// GLU quadric + primitive helpers
// ---------------------------------------------------------------------------
GLUquadricObj* quadric()
{
    static GLUquadricObj* q = 0;
    if (!q) {
        q = gluNewQuadric();
        gluQuadricNormals(q, GLU_SMOOTH);
        gluQuadricTexture(q, GL_TRUE);
        gluQuadricDrawStyle(q, GLU_FILL);
    }
    return q;
}

void enableTexture(unsigned int tex)
{
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex);
}

void disableTexture()
{
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
}

// Axis-aligned box with per-face normals and world-scaled texture coordinates.
void drawBox(float x0, float y0, float z0, float x1, float y1, float z1, float tile = 1.0f)
{
    float it = 1.0f / std::max(0.001f, tile);
    glBegin(GL_QUADS);
    // +Z
    glNormal3f(0, 0, 1);
    glTexCoord2f(x0 * it, y0 * it); glVertex3f(x0, y0, z1);
    glTexCoord2f(x1 * it, y0 * it); glVertex3f(x1, y0, z1);
    glTexCoord2f(x1 * it, y1 * it); glVertex3f(x1, y1, z1);
    glTexCoord2f(x0 * it, y1 * it); glVertex3f(x0, y1, z1);
    // -Z
    glNormal3f(0, 0, -1);
    glTexCoord2f(x1 * it, y0 * it); glVertex3f(x1, y0, z0);
    glTexCoord2f(x0 * it, y0 * it); glVertex3f(x0, y0, z0);
    glTexCoord2f(x0 * it, y1 * it); glVertex3f(x0, y1, z0);
    glTexCoord2f(x1 * it, y1 * it); glVertex3f(x1, y1, z0);
    // +X
    glNormal3f(1, 0, 0);
    glTexCoord2f(z1 * it, y0 * it); glVertex3f(x1, y0, z1);
    glTexCoord2f(z0 * it, y0 * it); glVertex3f(x1, y0, z0);
    glTexCoord2f(z0 * it, y1 * it); glVertex3f(x1, y1, z0);
    glTexCoord2f(z1 * it, y1 * it); glVertex3f(x1, y1, z1);
    // -X
    glNormal3f(-1, 0, 0);
    glTexCoord2f(z0 * it, y0 * it); glVertex3f(x0, y0, z0);
    glTexCoord2f(z1 * it, y0 * it); glVertex3f(x0, y0, z1);
    glTexCoord2f(z1 * it, y1 * it); glVertex3f(x0, y1, z1);
    glTexCoord2f(z0 * it, y1 * it); glVertex3f(x0, y1, z0);
    // +Y
    glNormal3f(0, 1, 0);
    glTexCoord2f(x0 * it, z1 * it); glVertex3f(x0, y1, z1);
    glTexCoord2f(x1 * it, z1 * it); glVertex3f(x1, y1, z1);
    glTexCoord2f(x1 * it, z0 * it); glVertex3f(x1, y1, z0);
    glTexCoord2f(x0 * it, z0 * it); glVertex3f(x0, y1, z0);
    // -Y
    glNormal3f(0, -1, 0);
    glTexCoord2f(x0 * it, z0 * it); glVertex3f(x0, y0, z0);
    glTexCoord2f(x1 * it, z0 * it); glVertex3f(x1, y0, z0);
    glTexCoord2f(x1 * it, z1 * it); glVertex3f(x1, y0, z1);
    glTexCoord2f(x0 * it, z1 * it); glVertex3f(x0, y0, z1);
    glEnd();
}

// Horizontal textured quad facing +Y, used for the radar screen.
void drawScreenQuad(float x0, float x1, float zFront, float zBack, float y)
{
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y, zBack);
    glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y, zBack);
    glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y, zFront);
    glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y, zFront);
    glEnd();
}

void drawDiscY(float cx, float y, float cz, float radius, int slices, float tile)
{
    float it = 1.0f / std::max(0.001f, tile);
    glBegin(GL_TRIANGLE_FAN);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glTexCoord2f(cx * it, cz * it);
    glVertex3f(cx, y, cz);
    for (int i = 0; i <= slices; ++i) {
        float a = 2.0f * PI_F * static_cast<float>(i) / static_cast<float>(slices);
        float px = cx + radius * std::cos(a);
        float pz = cz + radius * std::sin(a);
        glTexCoord2f(px * it, pz * it);
        glVertex3f(px, y, pz);
    }
    glEnd();
}

// Flat horizontal ring (used for the hazard stripe border around the pad).
void drawRingY(float cx, float y, float cz, float rIn, float rOut,
               int slices, float repeats)
{
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= slices; ++i) {
        float u = static_cast<float>(i) / static_cast<float>(slices);
        float a = 2.0f * PI_F * u;
        float c = std::cos(a), s = std::sin(a);
        glNormal3f(0.0f, 1.0f, 0.0f);
        glTexCoord2f(u * repeats, 0.0f); glVertex3f(cx + rIn * c, y, cz + rIn * s);
        glTexCoord2f(u * repeats, 1.0f); glVertex3f(cx + rOut * c, y, cz + rOut * s);
    }
    glEnd();
}

// Cylinder / frustum along +Y with optional caps.
void drawCylinderY(float cx, float yBase, float cz, float rBottom, float rTop,
                   float height, int slices = 24, int stacks = 1, bool caps = true)
{
    glPushMatrix();
    glTranslatef(cx, yBase, cz);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    gluCylinder(quadric(), rBottom, rTop, height, slices, stacks);
    if (caps) {
        if (rBottom > 0.001f) {
            glPushMatrix();
            glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
            gluDisk(quadric(), 0.0, rBottom, slices, 1);
            glPopMatrix();
        }
        if (rTop > 0.001f) {
            glTranslatef(0.0f, 0.0f, height);
            gluDisk(quadric(), 0.0, rTop, slices, 1);
        }
    }
    glPopMatrix();
}

void drawSphere(float cx, float cy, float cz, float radius, int slices = 16, int stacks = 12)
{
    glPushMatrix();
    glTranslatef(cx, cy, cz);
    gluSphere(quadric(), radius, slices, stacks);
    glPopMatrix();
}

// Cylinder between two arbitrary points.
void drawCylinderBetween(const Vec3& a, const Vec3& b, float radius,
                         int slices = 10, bool caps = true)
{
    Vec3 d = vsub(b, a);
    float len = vlen(d);
    if (len < 1e-5f) return;
    Vec3 dn = vmul(d, 1.0f / len);
    Vec3 zAxis(0.0f, 0.0f, 1.0f);
    Vec3 axis = vcross(zAxis, dn);
    float s = vlen(axis);
    float c = vdot(zAxis, dn);

    glPushMatrix();
    glTranslatef(a.x, a.y, a.z);
    if (s < 1e-6f) {
        if (c < 0.0f) glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
    } else {
        glRotatef(std::atan2(s, c) * DEG, axis.x / s, axis.y / s, axis.z / s);
    }
    gluCylinder(quadric(), radius, radius, len, slices, 1);
    if (caps) {
        glPushMatrix();
        glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
        gluDisk(quadric(), 0.0, radius, slices, 1);
        glPopMatrix();
        glTranslatef(0.0f, 0.0f, len);
        gluDisk(quadric(), 0.0, radius, slices, 1);
    }
    glPopMatrix();
}

// Flat disc with arbitrary orientation (lamp lenses, gauge dials).
void drawDiscFacing(const Vec3& center, const Vec3& normal, float radius, int slices = 24)
{
    Vec3 n = vnorm(normal);
    Vec3 helper = (std::fabs(n.y) > 0.9f) ? Vec3(1.0f, 0.0f, 0.0f) : Vec3(0.0f, 1.0f, 0.0f);
    Vec3 r = vnorm(vcross(helper, n));
    Vec3 u = vnorm(vcross(n, r));
    glBegin(GL_TRIANGLE_FAN);
    glNormal3f(n.x, n.y, n.z);
    glVertex3f(center.x, center.y, center.z);
    for (int i = 0; i <= slices; ++i) {
        float a = 2.0f * PI_F * static_cast<float>(i) / static_cast<float>(slices);
        Vec3 p = vadd(center, vadd(vmul(r, radius * std::cos(a)), vmul(u, radius * std::sin(a))));
        glVertex3f(p.x, p.y, p.z);
    }
    glEnd();
}

// ---- Railings --------------------------------------------------------------
void drawRailingSegment(float x1, float z1, float x2, float z2, float floorY)
{
    float len = distXZ(x1, z1, x2, z2);
    if (len < 0.05f) return;
    int posts = std::max(1, static_cast<int>(std::ceil(len / 2.2f)));

    // Posts + ball caps
    for (int i = 0; i <= posts; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(posts);
        float x = x1 + (x2 - x1) * t;
        float z = z1 + (z2 - z1) * t;
        setMat(0.34f, 0.39f, 0.44f, 48.0f, 0.45f, 0.50f, 0.55f);
        drawCylinderY(x, floorY, z, 0.050f, 0.045f, 1.05f, 10, 1, true);
        setMat(0.92f, 0.71f, 0.15f, 55.0f, 0.60f, 0.48f, 0.25f);
        drawSphere(x, floorY + 1.07f, z, 0.062f, 10, 8);
    }

    // Top rail (safety yellow) and middle rail (steel).
    setMat(0.92f, 0.71f, 0.15f, 55.0f, 0.60f, 0.48f, 0.25f);
    drawCylinderBetween(Vec3(x1, floorY + 1.05f, z1), Vec3(x2, floorY + 1.05f, z2), 0.045f, 12, true);
    setMat(0.38f, 0.43f, 0.48f, 42.0f, 0.40f, 0.44f, 0.48f);
    drawCylinderBetween(Vec3(x1, floorY + 0.55f, z1), Vec3(x2, floorY + 0.55f, z2), 0.028f, 10, true);
}

void drawStairRailing(float z)
{
    static const float postX[3] = { 10.00f, 10.45f, 10.90f };
    static const float postBase[3] = { 0.00f, -0.40f, DIVE_FLOOR };
    for (int i = 0; i < 3; ++i) {
        setMat(0.34f, 0.39f, 0.44f, 48.0f, 0.45f, 0.50f, 0.55f);
        drawCylinderY(postX[i], postBase[i], z, 0.050f, 0.045f, 1.05f, 10, 1, true);
        setMat(0.92f, 0.71f, 0.15f, 55.0f, 0.60f, 0.48f, 0.25f);
        drawSphere(postX[i], postBase[i] + 1.07f, z, 0.060f, 10, 8);
    }
    setMat(0.92f, 0.71f, 0.15f, 55.0f, 0.60f, 0.48f, 0.25f);
    drawCylinderBetween(Vec3(10.00f, 1.05f, z), Vec3(10.90f, DIVE_FLOOR + 1.05f, z), 0.045f, 12, true);
    setMat(0.38f, 0.43f, 0.48f, 42.0f, 0.40f, 0.44f, 0.48f);
    drawCylinderBetween(Vec3(10.00f, 0.55f, z), Vec3(10.90f, DIVE_FLOOR + 0.55f, z), 0.028f, 10, true);
}

// ---- Hanging wetsuit -------------------------------------------------------
void drawHangingSuit(float cx, float floorY, float z, float topY,
                     float r, float g, float b, float ar, float ag, float ab)
{
    setMat(0.30f, 0.33f, 0.36f, 55.0f, 0.55f, 0.58f, 0.60f);
    drawCylinderY(cx, topY - 0.03f, z, 0.022f, 0.022f, 0.10f, 8, 1, true);
    drawCylinderBetween(Vec3(cx - 0.24f, topY - 0.14f, z), Vec3(cx + 0.24f, topY - 0.14f, z), 0.022f, 8, true);

    // Torso (flattened cylinder) + chest accent band.
    setMat(r, g, b, 28.0f, 0.28f, 0.32f, 0.38f);
    glPushMatrix();
    glTranslatef(cx, topY - 0.64f, z);
    glScalef(1.0f, 1.0f, 0.58f);
    drawCylinderY(0.0f, 0.0f, 0.0f, 0.205f, 0.245f, 0.52f, 22, 1, true);
    glPopMatrix();

    setMat(ar, ag, ab, 35.0f, 0.35f, 0.40f, 0.42f);
    glPushMatrix();
    glTranslatef(cx, topY - 0.46f, z);
    glScalef(1.0f, 1.0f, 0.61f);
    drawCylinderY(0.0f, 0.0f, 0.0f, 0.238f, 0.250f, 0.095f, 22, 1, false);
    glPopMatrix();

    // Shoulders, arms and legs.
    setMat(r, g, b, 28.0f, 0.28f, 0.32f, 0.38f);
    glPushMatrix();
    glTranslatef(cx, topY - 0.13f, z);
    glScalef(1.0f, 0.55f, 0.58f);
    drawSphere(0.0f, 0.0f, 0.0f, 0.25f, 18, 10);
    glPopMatrix();

    drawCylinderBetween(Vec3(cx - 0.22f, topY - 0.18f, z), Vec3(cx - 0.37f, topY - 0.74f, z + 0.01f), 0.065f, 12, true);
    drawCylinderBetween(Vec3(cx + 0.22f, topY - 0.18f, z), Vec3(cx + 0.37f, topY - 0.74f, z + 0.01f), 0.065f, 12, true);
    drawCylinderBetween(Vec3(cx - 0.11f, topY - 0.62f, z), Vec3(cx - 0.13f, floorY + 0.10f, z), 0.082f, 12, true);
    drawCylinderBetween(Vec3(cx + 0.11f, topY - 0.62f, z), Vec3(cx + 0.13f, floorY + 0.10f, z), 0.082f, 12, true);

    // Wrist cuffs in the accent colour.
    setMat(ar, ag, ab, 30.0f);
    drawCylinderBetween(Vec3(cx - 0.355f, topY - 0.68f, z + 0.01f), Vec3(cx - 0.375f, topY - 0.76f, z + 0.01f), 0.072f, 12, true);
    drawCylinderBetween(Vec3(cx + 0.355f, topY - 0.68f, z + 0.01f), Vec3(cx + 0.375f, topY - 0.76f, z + 0.01f), 0.072f, 12, true);

    // Boots.
    setMat(0.04f, 0.05f, 0.06f, 30.0f, 0.25f, 0.28f, 0.30f);
    drawBox(cx - 0.21f, floorY + 0.01f, z - 0.08f, cx - 0.03f, floorY + 0.16f, z + 0.19f, 1.0f);
    drawBox(cx + 0.03f, floorY + 0.01f, z - 0.08f, cx + 0.21f, floorY + 0.16f, z + 0.19f, 1.0f);
}

void pushConsolePanel()
{
    glTranslatef(CONSOLE_X, CONSOLE_PANEL_Y, CONSOLE_Z);
    glRotatef(CONSOLE_PANEL_TILT, 1.0f, 0.0f, 0.0f);
}

// ---------------------------------------------------------------------------
// Procedural texture helpers
// ---------------------------------------------------------------------------
inline unsigned char toByte(float v)
{
    return static_cast<unsigned char>(clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

inline float hash2(int x, int y, int seed)
{
    unsigned int n = static_cast<unsigned int>(x) * 374761393u
                   + static_cast<unsigned int>(y) * 668265263u
                   + static_cast<unsigned int>(seed) * 1442695041u;
    n = (n ^ (n >> 13)) * 1274126177u;
    n = n ^ (n >> 16);
    return static_cast<float>(n & 0xFFFFu) / 65535.0f;
}

float valueNoise(float x, float y, int seed)
{
    int xi = static_cast<int>(std::floor(x));
    int yi = static_cast<int>(std::floor(y));
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    float a = hash2(xi, yi, seed);
    float b = hash2(xi + 1, yi, seed);
    float c = hash2(xi, yi + 1, seed);
    float d = hash2(xi + 1, yi + 1, seed);
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}

float fbm(float x, float y, int seed, int octaves = 4)
{
    float total = 0.0f, amp = 0.5f, norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        total += amp * valueNoise(x, y, seed + i * 17);
        norm += amp;
        x = x * 2.03f + 7.1f;
        y = y * 2.03f + 3.7f;
        amp *= 0.5f;
    }
    return total / norm;
}

} // namespace

// ===========================================================================
// Construction / lifecycle
// ===========================================================================
LaunchPlatform::LaunchPlatform()
    : initialized_(false), listBase_(0), origin_(0.0f, 0.0f, 0.0f),
      seabedY_(SEABED_DEFAULT), oxygenLevel_(0.22f), refillStartLevel_(0.22f),
      refilling_(false), refillTimer_(0.0f), showTrajectory_(false),
      previousPhase_(LaunchAnimation::IDLE), lastCountdownSecond_(5),
      ambientSpawnAccumulator_(0.0f), refillSpawnAccumulator_(0.0f),
      rngState_(0x5EED2027u)
{
    for (int i = 0; i < TEX_COUNT; ++i) textures_[i] = 0;
    time_ = 0.0f;
    radarAngle_ = 35.0f;
    beaconAngle_ = 0.0f;
    lastListenerLocal_ = Vec3(0.0f, 1.68f, 4.5f);

    // 2D colliders in local XZ.  Circles store radius in hx; boxes store
    // half-extents in hx / hz.
    Collider c;
    c.circle = true;  c.x = 0.0f;   c.z = 0.0f;   c.hx = 3.25f; c.hz = 0.0f; colliders_.push_back(c); // launch mount
    c.circle = false; c.x = 0.0f;   c.z = -3.9f;  c.hx = 1.35f; c.hz = 1.08f; colliders_.push_back(c); // gantry base
    c.circle = false; c.x = -5.2f;  c.z = 4.35f;  c.hx = 1.32f; c.hz = 0.64f; colliders_.push_back(c); // console + lever
    c.circle = false; c.x = 7.2f;   c.z = 5.70f;  c.hx = 1.82f; c.hz = 0.82f; colliders_.push_back(c); // oxygen rack
    c.circle = false; c.x = -8.35f; c.z = 2.65f;  c.hx = 1.02f; c.hz = 0.90f; colliders_.push_back(c); // crates
    c.circle = true;  c.x = -8.45f; c.z = -1.70f; c.hx = 0.42f; c.hz = 0.0f;  colliders_.push_back(c); // barrel
    c.circle = true;  c.x = -8.80f; c.z = -5.65f; c.hx = 0.40f; c.hz = 0.0f;  colliders_.push_back(c); // searchlight mast
    c.circle = false; c.x = 12.50f; c.z = -2.95f; c.hx = 1.65f; c.hz = 0.55f; colliders_.push_back(c); // wetsuit rack
    c.circle = false; c.x = 12.83f; c.z = 2.45f;  c.hx = 1.62f; c.hz = 0.52f; colliders_.push_back(c); // bench
    c.circle = true;  c.x = 14.50f; c.z = 2.55f;  c.hx = 0.48f; c.hz = 0.0f;  colliders_.push_back(c); // tripod
    c.circle = true;  c.x = 14.95f; c.z = -2.75f; c.hx = 0.40f; c.hz = 0.0f;  colliders_.push_back(c); // hose reel
}

LaunchPlatform::~LaunchPlatform()
{
    audio_.shutdown();
}

void LaunchPlatform::initialize(const std::string& audioRoot)
{
    if (initialized_) shutdown();

    for (int i = 0; i < TEX_COUNT; ++i) textures_[i] = 0;
    listBase_ = 0;

    buildTextures();
    rebuildDisplayLists();

    rocket_.reset();
    animation_.reset();
    previousPhase_ = LaunchAnimation::IDLE;
    lastCountdownSecond_ = 5;
    time_ = 0.0f;
    radarAngle_ = 35.0f;
    beaconAngle_ = 0.0f;
    oxygenLevel_ = 0.22f;
    refillStartLevel_ = oxygenLevel_;
    refilling_ = false;
    refillTimer_ = 0.0f;
    showTrajectory_ = false;
    bubbles_.clear();
    ambientSpawnAccumulator_ = 0.0f;
    refillSpawnAccumulator_ = 0.0f;
    seedAmbientBubbles();

    initialized_ = true;
    audio_.initialize(audioRoot);
}

void LaunchPlatform::shutdown()
{
    if (initialized_) {
        destroyGLResources();
        initialized_ = false;
    }
    audio_.shutdown();
}

void LaunchPlatform::destroyGLResources()
{
    if (listBase_ != 0) {
        glDeleteLists(listBase_, LIST_COUNT);
        listBase_ = 0;
    }
    if (textures_[0] != 0) {
        glDeleteTextures(TEX_COUNT, textures_);
        for (int i = 0; i < TEX_COUNT; ++i) textures_[i] = 0;
    }
}

void LaunchPlatform::setOrigin(float x, float y, float z) { origin_ = Vec3(x, y, z); }
void LaunchPlatform::setOrigin(const Vec3& worldOrigin) { origin_ = worldOrigin; }

void LaunchPlatform::setSeabedHeight(float localY)
{
    float ny = clampf(localY, -12.0f, -2.0f);
    if (std::fabs(ny - seabedY_) < 1e-4f) return;
    seabedY_ = ny;
    if (initialized_) {
        rebuildDisplayLists();
        bubbles_.clear(); // ambient bubbles start from the new seafloor
        seedAmbientBubbles();
    }
}

Vec3 LaunchPlatform::toWorld(const Vec3& local) const
{
    return Vec3(local.x + origin_.x, local.y + origin_.y, local.z + origin_.z);
}

Vec3 LaunchPlatform::toLocal(const Vec3& world) const
{
    return Vec3(world.x - origin_.x, world.y - origin_.y, world.z - origin_.z);
}

Vec3 LaunchPlatform::getRocketWorldPosition() const
{
    return toWorld(rocket_.getPosition());
}

// ===========================================================================
// Procedural textures (no external image files are needed)
// ===========================================================================
void LaunchPlatform::buildTextures()
{
    glGenTextures(TEX_COUNT, textures_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    // ---- DECK: 256x256 steel deck tiles (4 x 4 plates per tile) -----------
    {
        const int w = 256, h = 256;
        std::vector<unsigned char> px(w * h * 4);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                int lx = x % 64, ly = y % 64;
                int plateX = x / 64, plateY = y / 64;
                float n = 0.55f * fbm(x * 0.030f, y * 0.030f, 11, 4)
                        + 0.45f * valueNoise(x * 0.14f, y * 0.14f, 12);
                float v = 0.585f + 0.11f * (n - 0.5f) + 0.035f * (hash2(plateX, plateY, 13) - 0.5f);

                // Raised diamond tread pattern, a small diamond every 8 px.
                float dd = std::fabs(static_cast<float>(lx % 8) - 3.5f) + std::fabs(static_cast<float>(ly % 8) - 3.5f);
                if (dd < 1.7f) v += 0.065f;

                float r = v * 0.93f, g = v * 0.99f, b = v * 1.045f;

                // Plate seams.
                if (lx < 2 || ly < 2) { r *= 0.30f; g *= 0.33f; b *= 0.37f; }

                // Four rivets per plate.
                const int rvx[4] = { 6, 57, 6, 57 };
                const int rvy[4] = { 6, 6, 57, 57 };
                for (int k = 0; k < 4; ++k) {
                    float dx = static_cast<float>(lx - rvx[k]);
                    float dy = static_cast<float>(ly - rvy[k]);
                    float d = std::sqrt(dx * dx + dy * dy);
                    if (d < 1.4f) { r = 0.93f; g = 0.96f; b = 0.98f; }
                    else if (d < 2.5f) { r *= 0.53f; g *= 0.56f; b *= 0.60f; }
                }

                int i = (y * w + x) * 4;
                px[i + 0] = toByte(r); px[i + 1] = toByte(g); px[i + 2] = toByte(b); px[i + 3] = 255;
            }
        }
        glBindTexture(GL_TEXTURE_2D, textures_[TEX_DECK]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, w, h, GL_RGBA, GL_UNSIGNED_BYTE, &px[0]);
    }

    // ---- HAZARD: 128x128 yellow/black diagonal warning stripes -------------
    {
        const int w = 128, h = 128;
        std::vector<unsigned char> px(w * h * 4);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                int band = ((x + y) / 14) & 1;
                float wear = fbm(x * 0.065f, y * 0.065f, 31, 3);
                float scratch = valueNoise(x * 0.42f, y * 0.06f, 33);
                float wearFactor = 0.78f + 0.22f * smooth01(wear * 1.3f - 0.1f);
                if (scratch > 0.86f) wearFactor *= 0.82f;
                float r, g, b;
                if (band) { r = 0.95f * wearFactor; g = 0.73f * wearFactor; b = 0.09f * wearFactor; }
                else      { r = 0.095f * wearFactor; g = 0.10f * wearFactor; b = 0.11f * wearFactor; }
                int i = (y * w + x) * 4;
                px[i + 0] = toByte(r); px[i + 1] = toByte(g); px[i + 2] = toByte(b); px[i + 3] = 255;
            }
        }
        glBindTexture(GL_TEXTURE_2D, textures_[TEX_HAZARD]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, w, h, GL_RGBA, GL_UNSIGNED_BYTE, &px[0]);
    }

    // ---- RUST: 256x256 weathered metal / rust + algae streaks ---------------
    {
        const int w = 256, h = 256;
        std::vector<unsigned char> px(w * h * 4);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                float t = fbm(x * 0.024f, y * 0.024f, 71, 4);
                float streak = fbm(x * 0.090f, y * 0.014f, 72, 3);
                float mix = smooth01((t * 0.65f + streak * 0.35f) * 1.7f - 0.25f);
                float r = 0.21f + (0.60f - 0.21f) * mix;
                float g = 0.19f + (0.33f - 0.19f) * mix;
                float b = 0.17f + (0.17f - 0.17f) * mix;
                // Occasional greenish algae patches.
                float algae = fbm(x * 0.018f + 3.1f, y * 0.018f + 5.7f, 75, 3);
                if (algae > 0.58f) {
                    float k = (algae - 0.58f) * 1.6f;
                    r = r * (1.0f - k) + 0.19f * k;
                    g = g * (1.0f - k) + 0.34f * k;
                    b = b * (1.0f - k) + 0.28f * k;
                }
                float pit = valueNoise(x * 0.55f, y * 0.55f, 76);
                if (pit > 0.86f) { r *= 0.62f; g *= 0.62f; b *= 0.62f; }
                float grain = 0.90f + 0.20f * hash2(x, y, 77);
                int i = (y * w + x) * 4;
                px[i + 0] = toByte(r * grain); px[i + 1] = toByte(g * grain);
                px[i + 2] = toByte(b * grain); px[i + 3] = 255;
            }
        }
        glBindTexture(GL_TEXTURE_2D, textures_[TEX_RUST]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, w, h, GL_RGBA, GL_UNSIGNED_BYTE, &px[0]);
    }

    // ---- METAL: 256x256 bright brushed metal for tanks / gantry ------------
    {
        const int w = 256, h = 256;
        std::vector<unsigned char> px(w * h * 4);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                float broad = fbm(x * 0.012f, y * 0.006f, 91, 3) - 0.5f;
                float streak = 0.065f * std::sin(x * 0.62f + 3.0f * valueNoise(x * 0.05f, y * 0.012f, 92));
                float fine = 0.035f * (hash2(x, y / 3, 93) - 0.5f);
                float v = clampf(0.84f + 0.22f * broad + streak + fine, 0.58f, 0.99f);
                int i = (y * w + x) * 4;
                px[i + 0] = toByte(v * 0.94f); px[i + 1] = toByte(v * 0.98f);
                px[i + 2] = toByte(v * 1.03f); px[i + 3] = 255;
            }
        }
        glBindTexture(GL_TEXTURE_2D, textures_[TEX_METAL]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, w, h, GL_RGBA, GL_UNSIGNED_BYTE, &px[0]);
    }

    // ---- PANEL: 256x128 console screen (2:1 aspect, circular radar) --------
    {
        const int w = 256, h = 128;
        std::vector<unsigned char> px(w * h * 4);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                float r = 0.020f + 0.015f * valueNoise(x * 0.11f, y * 0.11f, 101);
                float g = 0.075f + 0.030f * valueNoise(x * 0.11f, y * 0.11f, 101);
                float b = 0.105f + 0.035f * valueNoise(x * 0.11f, y * 0.11f, 101);

                // Outer frame of the display.
                if (x < 3 || x > w - 4 || y < 3 || y > h - 4) { r = 0.06f; g = 0.42f; b = 0.48f; }

                // Radar area occupies a square region around pixel (64,64).
                float dx = static_cast<float>(x - 64);
                float dy = static_cast<float>(y - 64);
                float d = std::sqrt(dx * dx + dy * dy);
                if (x < 126) {
                    // Fine grid.
                    if (x % 16 == 0 || y % 16 == 0) { r += 0.01f; g += 0.10f; b += 0.12f; }
                    // Range rings and crosshair.
                    if (d < 54.0f) {
                        if (std::fabs(d - 54.0f) < 1.3f || std::fabs(d - 36.0f) < 1.0f || std::fabs(d - 18.0f) < 0.9f) {
                            r = 0.10f; g = 0.68f; b = 0.72f;
                        }
                        if (std::fabs(dx) < 0.8f || std::fabs(dy) < 0.8f) { r += 0.03f; g += 0.18f; b += 0.20f; }
                        // Static faint sweep sector so the screen is never empty.
                        float ang = std::atan2(dy, dx);
                        if (ang > -0.50f && ang < 0.0f) { r += 0.03f; g += 0.22f; b += 0.24f; }
                    }
                    // Radar contacts.
                    const int bx[4] = { 82, 43, 57, 71 };
                    const int by[4] = { 49, 83, 39, 79 };
                    for (int k = 0; k < 4; ++k) {
                        float bd = std::sqrt(static_cast<float>((x - bx[k]) * (x - bx[k]) + (y - by[k]) * (y - by[k])));
                        if (bd < 2.2f) { r = 1.0f; g = 0.62f; b = 0.15f; }
                        else if (bd < 4.2f) { r += 0.25f; g += 0.16f; b += 0.02f; }
                    }
                } else {
                    // Right-hand readout: separator, three bar graphs, data rows.
                    if (x == 127 || x == 128 || x == 129) { r = 0.05f; g = 0.35f; b = 0.40f; }
                    for (int row = 0; row < 3; ++row) {
                        int yb = 26 + row * 30;
                        if (y >= yb && y < yb + 8 && x >= 136 && x < 246) {
                            float len = 0.35f + 0.55f * valueNoise(static_cast<float>(row) * 3.7f, 2.0f, 111);
                            if (x < 136 + static_cast<int>(len * 110.0f)) {
                                float k = static_cast<float>(x - 136) / 110.0f;
                                if (row == 1) { r = 0.95f - 0.2f * k; g = 0.62f; b = 0.12f; }
                                else          { r = 0.05f; g = 0.62f - 0.20f * k; b = 0.68f; }
                            } else {
                                r = 0.035f; g = 0.11f; b = 0.14f;
                            }
                        }
                    }
                    // Fake data rows (short bright dashes).
                    const int rows = 9;
                    for (int row = 0; row < rows; ++row) {
                        int yy = 14 + row * 11;
                        if (std::abs(y - yy) <= 1) {
                            int len = 12 + static_cast<int>(hash2(row, 3, 121) * 34.0f);
                            int start = 138 + static_cast<int>(hash2(row, 7, 122) * 20.0f);
                            if (x >= start && x < start + len) {
                                r = 0.10f + 0.35f * static_cast<float>(row & 1);
                                g = 0.55f; b = 0.60f;
                            }
                        }
                    }
                }
                int i = (y * w + x) * 4;
                px[i + 0] = toByte(r); px[i + 1] = toByte(g); px[i + 2] = toByte(b); px[i + 3] = 255;
            }
        }
        glBindTexture(GL_TEXTURE_2D, textures_[TEX_PANEL]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP); // Windows GL 1.1 header
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, w, h, GL_RGBA, GL_UNSIGNED_BYTE, &px[0]);
    }

    glBindTexture(GL_TEXTURE_2D, 0);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
}

// ===========================================================================
// Display lists: static geometry is compiled once and replayed per frame
// ===========================================================================
void LaunchPlatform::rebuildDisplayLists()
{
    if (listBase_ != 0) {
        glDeleteLists(listBase_, LIST_COUNT);
        listBase_ = 0;
    }
    listBase_ = glGenLists(LIST_COUNT);
    if (listBase_ == 0) return;

    glNewList(listBase_ + LIST_DECK, GL_COMPILE);         buildDeckList();         glEndList();
    glNewList(listBase_ + LIST_SUPPORTS, GL_COMPILE);     buildSupportsList();     glEndList();
    glNewList(listBase_ + LIST_PAD, GL_COMPILE);          buildPadList();          glEndList();
    glNewList(listBase_ + LIST_GANTRY, GL_COMPILE);       buildGantryList();       glEndList();
    glNewList(listBase_ + LIST_OXYGEN, GL_COMPILE);       buildOxygenList();       glEndList();
    glNewList(listBase_ + LIST_DIVE, GL_COMPILE);         buildDiveEquipmentList();glEndList();
    glNewList(listBase_ + LIST_CONSOLE, GL_COMPILE);      buildConsoleList();      glEndList();

    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
}

// ---- Deck, steps, railings, crates -----------------------------------------
void LaunchPlatform::buildDeckList()
{
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_LIGHTING);

    // Main deck slab.
    enableTexture(textures_[TEX_DECK]);
    setMat(1.0f, 1.0f, 1.0f, 32.0f, 0.28f, 0.30f, 0.32f);
    drawBox(-10.0f, -MAIN_THICK, -7.0f, 10.0f, 0.0f, 7.0f, 4.0f);

    // Lower diving wing.
    setMat(0.82f, 0.92f, 0.98f, 32.0f, 0.28f, 0.30f, 0.32f);
    drawBox(10.0f, DIVE_FLOOR - DIVE_THICK, -3.6f, 15.8f, DIVE_FLOOR, 3.6f, 3.0f);

    // Three steps between the decks.
    for (int i = 0; i < 3; ++i) {
        float x0 = 10.0f + 0.30f * i;
        float x1 = x0 + 0.30f;
        float top = -0.20f * (i + 1);
        setMat(0.80f + 0.04f * i, 0.86f + 0.03f * i, 0.90f + 0.03f * i, 28.0f, 0.30f, 0.32f, 0.34f);
        drawBox(x0, DIVE_FLOOR - DIVE_THICK, -1.25f, x1, top, 1.25f, 1.2f);
    }
    disableTexture();

    // Yellow anti-slip nosing on each step.
    setMat(0.95f, 0.72f, 0.10f, 30.0f, 0.35f, 0.30f, 0.12f);
    for (int i = 0; i < 3; ++i) {
        float x0 = 10.0f + 0.30f * i;
        float top = -0.20f * (i + 1);
        drawBox(x0, top - 0.016f, -1.25f, x0 + 0.055f, top + 0.010f, 1.25f, 1.0f);
    }

    // ---- Crate stack (south-west corner) -----------------------------------
    enableTexture(textures_[TEX_METAL]);
    setMat(0.24f, 0.48f, 0.40f, 38.0f, 0.30f, 0.36f, 0.34f);
    drawBox(-9.25f, 0.0f, 2.05f, -7.65f, 0.85f, 3.35f, 0.95f);
    setMat(0.38f, 0.46f, 0.44f, 38.0f, 0.32f, 0.36f, 0.36f);
    glPushMatrix();
    glTranslatef(-8.55f, 0.85f, 2.68f);
    glRotatef(8.0f, 0.0f, 1.0f, 0.0f);
    drawBox(-0.48f, 0.0f, -0.42f, 0.48f, 0.56f, 0.42f, 0.8f);
    glPopMatrix();
    setMat(0.36f, 0.40f, 0.46f, 35.0f, 0.30f, 0.32f, 0.36f);
    drawBox(-7.42f, 0.0f, 2.30f, -6.76f, 0.62f, 3.02f, 0.7f);

    // Yellow hazard label on the big crate front.
    enableTexture(textures_[TEX_HAZARD]);
    setMat(1.0f, 1.0f, 1.0f, 25.0f, 0.2f, 0.2f, 0.2f);
    drawBox(-8.86f, 0.34f, 3.352f, -8.12f, 0.64f, 3.365f, 0.35f);
    disableTexture();

    // Steel straps around crates.
    setMat(0.16f, 0.18f, 0.20f, 40.0f);
    drawBox(-8.50f, 0.0f, 3.35f, -8.42f, 0.85f, 3.37f, 1.0f);
    drawBox(-8.50f, 0.0f, 2.03f, -8.42f, 0.85f, 2.05f, 1.0f);

    // ---- Rusty barrel -------------------------------------------------------
    enableTexture(textures_[TEX_METAL]);
    setMat(0.86f, 0.30f, 0.14f, 46.0f, 0.45f, 0.28f, 0.20f);
    drawCylinderY(-8.45f, 0.0f, -1.70f, 0.36f, 0.36f, 0.95f, 24, 1, true);
    disableTexture();
    setMat(0.18f, 0.20f, 0.22f, 45.0f, 0.4f, 0.4f, 0.4f);
    drawCylinderY(-8.45f, 0.16f, -1.70f, 0.375f, 0.375f, 0.055f, 24, 1, false);
    drawCylinderY(-8.45f, 0.72f, -1.70f, 0.375f, 0.375f, 0.055f, 24, 1, false);
    drawCylinderY(-8.45f, 0.94f, -1.70f, 0.30f, 0.30f, 0.025f, 24, 1, true);

    // ---- Guard railings -----------------------------------------------------
    // Main deck perimeter (gap on the east edge for the steps).
    drawRailingSegment(-10.0f, -7.0f, 10.0f, -7.0f, 0.0f);
    drawRailingSegment(-10.0f, -7.0f, -10.0f, 7.0f, 0.0f);
    drawRailingSegment(-10.0f, 7.0f, 10.0f, 7.0f, 0.0f);
    drawRailingSegment(10.0f, -7.0f, 10.0f, -1.25f, 0.0f);
    drawRailingSegment(10.0f, 1.25f, 10.0f, 7.0f, 0.0f);

    // Diving wing perimeter (gap on the east edge for the ladder).
    drawRailingSegment(10.0f, -3.6f, 15.8f, -3.6f, DIVE_FLOOR);
    drawRailingSegment(10.0f, 3.6f, 15.8f, 3.6f, DIVE_FLOOR);
    drawRailingSegment(15.8f, -3.6f, 15.8f, -0.65f, DIVE_FLOOR);
    drawRailingSegment(15.8f, 0.65f, 15.8f, 3.6f, DIVE_FLOOR);

    // Steps rails.
    drawStairRailing(-1.25f);
    drawStairRailing(1.25f);

    setMat(0.8f, 0.8f, 0.8f, 32.0f);
}

// ---- Support legs, footings, X-braces below the decks ----------------------
void LaunchPlatform::buildSupportsList()
{
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_LIGHTING);

    struct Leg { float x, z, topY; };
    const Leg legs[] = {
        { -9.2f, -6.2f, -MAIN_THICK }, { 9.2f, -6.2f, -MAIN_THICK },
        { -9.2f,  6.2f, -MAIN_THICK }, { 9.2f,  6.2f, -MAIN_THICK },
        {  0.0f, -6.2f, -MAIN_THICK }, { 0.0f,  6.2f, -MAIN_THICK },
        { 15.05f, -2.95f, DIVE_FLOOR - DIVE_THICK }, { 15.05f, 2.95f, DIVE_FLOOR - DIVE_THICK },
        { 10.55f, -2.95f, DIVE_FLOOR - DIVE_THICK }, { 10.55f, 2.95f, DIVE_FLOOR - DIVE_THICK }
    };
    const int legCount = static_cast<int>(sizeof(legs) / sizeof(legs[0]));

    // Footings (solid concrete).
    disableTexture();
    setMat(0.30f, 0.32f, 0.32f, 16.0f, 0.15f, 0.15f, 0.15f);
    for (int i = 0; i < legCount; ++i) {
        drawCylinderY(legs[i].x, seabedY_ - 0.05f, legs[i].z, 0.50f, 0.44f, 0.30f, 16, 1, true);
    }

    // Rusty tubular legs.
    enableTexture(textures_[TEX_RUST]);
    setMat(0.80f, 0.78f, 0.74f, 22.0f, 0.25f, 0.24f, 0.22f);
    for (int i = 0; i < legCount; ++i) {
        float h = legs[i].topY - (seabedY_ + 0.20f);
        drawCylinderY(legs[i].x, seabedY_ + 0.20f, legs[i].z, 0.27f, 0.23f, h, 18, 2, true);
        // Collar under the slab.
        drawCylinderY(legs[i].x, legs[i].topY - 0.18f, legs[i].z, 0.32f, 0.32f, 0.14f, 18, 1, true);
    }
    disableTexture();

    // Diagonal cross-bracing on the visible faces.
    setMat(0.27f, 0.31f, 0.35f, 46.0f, 0.40f, 0.44f, 0.48f);
    float yLow = seabedY_ + 0.35f;
    float yHigh = -0.65f;
    const float mainX[3] = { -9.2f, 0.0f, 9.2f };
    const float mainZ[3] = { -6.2f, 0.0f, 6.2f };
    for (int face = 0; face < 2; ++face) {
        float z = (face == 0) ? -6.2f : 6.2f;
        for (int bay = 0; bay < 2; ++bay) {
            float xa = mainX[bay], xb = mainX[bay + 1];
            drawCylinderBetween(Vec3(xa, yLow, z), Vec3(xb, yHigh, z), 0.080f, 10, true);
            drawCylinderBetween(Vec3(xa, yHigh, z), Vec3(xb, yLow, z), 0.080f, 10, true);
        }
    }
    for (int face = 0; face < 2; ++face) {
        float x = (face == 0) ? -9.2f : 9.2f;
        for (int bay = 0; bay < 2; ++bay) {
            float za = mainZ[bay], zb = mainZ[bay + 1];
            drawCylinderBetween(Vec3(x, yLow, za), Vec3(x, yHigh, zb), 0.080f, 10, true);
            drawCylinderBetween(Vec3(x, yHigh, za), Vec3(x, yLow, zb), 0.080f, 10, true);
        }
    }

    // Bracing for the lower diving wing.
    float wingLow = seabedY_ + 0.35f;
    float wingHigh = DIVE_FLOOR - DIVE_THICK - 0.30f;
    drawCylinderBetween(Vec3(15.05f, wingLow, -2.95f), Vec3(15.05f, wingHigh, 2.95f), 0.075f, 10, true);
    drawCylinderBetween(Vec3(15.05f, wingHigh, -2.95f), Vec3(15.05f, wingLow, 2.95f), 0.075f, 10, true);
    for (int s = -1; s <= 1; s += 2) {
        float z = 2.95f * s;
        drawCylinderBetween(Vec3(10.55f, wingLow, z), Vec3(15.05f, wingHigh, z), 0.070f, 10, true);
        drawCylinderBetween(Vec3(10.55f, wingHigh, z), Vec3(15.05f, wingLow, z), 0.070f, 10, true);
    }

    setMat(0.8f, 0.8f, 0.8f, 32.0f);
}

// ---- Launch mount: base, hazard ring, pedestal, flame trench ---------------
void LaunchPlatform::buildPadList()
{
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_LIGHTING);

    // Concrete / steel base drum.
    enableTexture(textures_[TEX_RUST]);
    setMat(0.76f, 0.78f, 0.78f, 22.0f, 0.25f, 0.25f, 0.25f);
    drawCylinderY(0.0f, 0.0f, 0.0f, 3.38f, 3.32f, 0.26f, 72, 1, true);

    // Hazard border ring.
    enableTexture(textures_[TEX_HAZARD]);
    setMat(1.0f, 1.0f, 1.0f, 32.0f, 0.20f, 0.20f, 0.20f);
    drawRingY(0.0f, PAD_HAZARD_Y, 0.0f, 2.58f, 3.34f, 72, 14.0f);

    // Inner steel deck plate.
    enableTexture(textures_[TEX_DECK]);
    setMat(0.90f, 0.94f, 0.98f, 36.0f, 0.28f, 0.30f, 0.32f);
    drawDiscY(0.0f, PAD_HAZARD_Y + 0.006f, 0.0f, 2.58f, 72, 3.2f);

    // Pedestal drum.
    enableTexture(textures_[TEX_METAL]);
    setMat(0.52f, 0.58f, 0.64f, 50.0f, 0.50f, 0.54f, 0.58f);
    drawCylinderY(0.0f, 0.27f, 0.0f, 1.24f, 1.10f, 0.29f, 48, 1, false);
    disableTexture();

    // Steel top cap.
    setMat(0.25f, 0.28f, 0.32f, 62.0f, 0.60f, 0.64f, 0.68f);
    drawCylinderY(0.0f, 0.555f, 0.0f, 1.13f, 1.13f, 0.045f, 48, 1, true);

    // Dark flame trench opening.
    setMat(0.015f, 0.017f, 0.022f, 8.0f, 0.02f, 0.02f, 0.02f);
    drawDiscY(0.0f, 0.607f, 0.0f, 0.92f, 48, 1.0f);

    // Ten radial stiffening ribs around the pedestal top.
    setMat(0.38f, 0.42f, 0.47f, 48.0f, 0.45f, 0.48f, 0.52f);
    for (int i = 0; i < 10; ++i) {
        glPushMatrix();
        glRotatef(36.0f * i + 18.0f, 0.0f, 1.0f, 0.0f);
        drawBox(0.72f, 0.60f, -0.05f, 1.06f, 0.66f, 0.05f, 1.0f);
        glPopMatrix();
    }

    // Four amber perimeter marker lamps.
    for (int i = 0; i < 4; ++i) {
        float a = PI_F * 0.25f + PI_F * 0.5f * i;
        setEmissive(1.0f, 0.56f, 0.12f, 0.85f);
        drawSphere(3.05f * std::cos(a), 0.36f, 3.05f * std::sin(a), 0.062f, 10, 8);
        setMat(0.16f, 0.18f, 0.20f, 40.0f);
        drawCylinderY(3.05f * std::cos(a), PAD_HAZARD_Y, 3.05f * std::sin(a), 0.09f, 0.07f, 0.035f, 12, 1, true);
    }

    setMat(0.8f, 0.8f, 0.8f, 32.0f);
}

// ---- Gantry tower, top platform, mast, fixed floodlight --------------------
void LaunchPlatform::buildGantryList()
{
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_LIGHTING);

    // Four corner columns (textured steel).
    enableTexture(textures_[TEX_METAL]);
    setMat(0.66f, 0.76f, 0.84f, 52.0f, 0.55f, 0.60f, 0.66f);
    for (int ix = -1; ix <= 1; ix += 2) {
        for (int iz = 0; iz < 2; ++iz) {
            float cx = TOWER_X * ix;
            float cz = iz == 0 ? TOWER_Z0 : TOWER_Z1;
            drawBox(cx - 0.09f, 0.0f, cz - 0.09f, cx + 0.09f, TOWER_TOP, cz + 0.09f, 1.15f);
        }
    }
    disableTexture();

    // Column foot plates.
    setMat(0.22f, 0.25f, 0.28f, 42.0f, 0.40f, 0.42f, 0.45f);
    for (int ix = -1; ix <= 1; ix += 2) {
        for (int iz = 0; iz < 2; ++iz) {
            float cx = TOWER_X * ix;
            float cz = iz == 0 ? TOWER_Z0 : TOWER_Z1;
            drawBox(cx - 0.21f, 0.0f, cz - 0.21f, cx + 0.21f, 0.28f, cz + 0.21f, 1.0f);
        }
    }

    // Eight bays of horizontal beams and diagonal bracing.
    const int bays = 8;
    const float bayH = TOWER_TOP / bays;
    for (int i = 0; i < bays; ++i) {
        float y0 = bayH * i;
        float y1 = bayH * (i + 1);

        // Diagonals on the four faces.
        setMat(0.34f, 0.39f, 0.43f, 46.0f, 0.42f, 0.46f, 0.50f);
        for (int face = 0; face < 2; ++face) {
            float z = face == 0 ? TOWER_Z0 : TOWER_Z1;
            bool flip = ((i + face) & 1) != 0;
            Vec3 a(-TOWER_X, flip ? y1 : y0, z);
            Vec3 b(TOWER_X, flip ? y0 : y1, z);
            drawCylinderBetween(a, b, 0.042f, 8, true);
        }
        for (int face = 0; face < 2; ++face) {
            float x = face == 0 ? -TOWER_X : TOWER_X;
            bool flip = ((i + face + 1) & 1) != 0;
            Vec3 a(x, flip ? y1 : y0, TOWER_Z0);
            Vec3 b(x, flip ? y0 : y1, TOWER_Z1);
            drawCylinderBetween(a, b, 0.042f, 8, true);
        }

        // Horizontal frame ring at the top of the bay (orange safety paint).
        float shade = (i & 1) ? 0.80f : 1.0f;
        setMat(0.80f * shade, 0.34f * shade, 0.11f * shade, 42.0f, 0.45f, 0.30f, 0.20f);
        drawBox(-TOWER_X - 0.10f, y1 - 0.07f, TOWER_Z0 - 0.07f, TOWER_X + 0.10f, y1 + 0.07f, TOWER_Z0 + 0.07f, 1.0f);
        drawBox(-TOWER_X - 0.10f, y1 - 0.07f, TOWER_Z1 - 0.07f, TOWER_X + 0.10f, y1 + 0.07f, TOWER_Z1 + 0.07f, 1.0f);
        drawBox(-TOWER_X - 0.07f, y1 - 0.07f, TOWER_Z0, -TOWER_X + 0.07f, y1 + 0.07f, TOWER_Z1, 1.0f);
        drawBox(TOWER_X - 0.07f, y1 - 0.07f, TOWER_Z0, TOWER_X + 0.07f, y1 + 0.07f, TOWER_Z1, 1.0f);
    }

    // Top service platform.
    enableTexture(textures_[TEX_DECK]);
    setMat(0.72f, 0.82f, 0.90f, 36.0f, 0.35f, 0.38f, 0.42f);
    drawBox(-1.45f, TOWER_TOP, -5.10f, 1.45f, TOWER_TOP_Y, -2.85f, 1.6f);
    disableTexture();

    // Top guard rail.
    drawRailingSegment(-1.45f, -5.10f, 1.45f, -5.10f, TOWER_TOP_Y);
    drawRailingSegment(-1.45f, -5.10f, -1.45f, -2.85f, TOWER_TOP_Y);
    drawRailingSegment(1.45f, -5.10f, 1.45f, -2.85f, TOWER_TOP_Y);
    drawRailingSegment(-1.45f, -2.85f, -0.35f, -2.85f, TOWER_TOP_Y);
    drawRailingSegment(0.35f, -2.85f, 1.45f, -2.85f, TOWER_TOP_Y);

    // Antenna mast, crossbar and small top antenna.
    setMat(0.36f, 0.41f, 0.46f, 55.0f, 0.55f, 0.58f, 0.62f);
    drawCylinderBetween(Vec3(BEACON_X, TOWER_TOP_Y, -4.80f), Vec3(BEACON_X, 16.14f, -4.80f), 0.065f, 12, true);
    drawCylinderBetween(Vec3(0.55f, 15.55f, -4.80f), Vec3(1.38f, 15.55f, -4.80f), 0.035f, 10, true);
    drawCylinderBetween(Vec3(1.38f, 15.55f, -4.80f), Vec3(1.38f, 16.42f, -4.80f), 0.020f, 8, true);
    drawCylinderBetween(Vec3(0.55f, 15.55f, -4.80f), Vec3(0.55f, 15.95f, -4.80f), 0.022f, 8, true);
    // Beacon mounting plate.
    drawCylinderY(BEACON_X, 16.14f, BEACON_Z, 0.17f, 0.15f, 0.055f, 16, 1, true);

    // Fixed pad floodlight housing on the top platform front edge.
    Vec3 p = padFloodPos();
    Vec3 d = padFloodDir();
    disableTexture();
    setMat(0.52f, 0.57f, 0.62f, 50.0f, 0.55f, 0.60f, 0.64f);
    drawCylinderBetween(Vec3(0.0f, TOWER_TOP_Y, -3.30f), vsub(p, vmul(d, 0.18f)), 0.060f, 10, true);
    drawBox(-0.24f, TOWER_TOP_Y, -3.44f, 0.24f, TOWER_TOP_Y + 0.16f, -3.18f, 1.0f);
    setMat(0.18f, 0.20f, 0.23f, 70.0f, 0.60f, 0.65f, 0.70f);
    drawCylinderBetween(vsub(p, vmul(d, 0.30f)), vadd(p, vmul(d, 0.10f)), 0.27f, 20, true);
    setEmissive(1.0f, 0.82f, 0.55f, 1.0f);
    drawDiscFacing(vadd(p, vmul(d, 0.105f)), d, 0.22f, 24);

    // Maintenance ladder on the right face of the tower.
    setMat(0.68f, 0.72f, 0.75f, 50.0f, 0.55f, 0.58f, 0.62f);
    drawCylinderBetween(Vec3(1.075f, 0.35f, -4.15f), Vec3(1.075f, 13.30f, -4.15f), 0.028f, 8, true);
    drawCylinderBetween(Vec3(1.075f, 0.35f, -3.62f), Vec3(1.075f, 13.30f, -3.62f), 0.028f, 8, true);
    for (int i = 0; i < 25; ++i) {
        float y = 0.50f + 0.52f * i;
        drawCylinderBetween(Vec3(1.075f, y, -4.15f), Vec3(1.075f, y, -3.62f), 0.019f, 6, true);
    }
    // Safety hoops behind the ladder (visual detail).
    setMat(0.82f, 0.62f, 0.12f, 45.0f, 0.45f, 0.36f, 0.20f);
    for (int i = 0; i < 4; ++i) {
        float y = 2.6f + 3.0f * i;
        drawCylinderBetween(Vec3(1.10f, y, -4.62f), Vec3(1.10f, y, -3.12f), 0.025f, 8, true);
    }
    drawCylinderBetween(Vec3(1.10f, 2.6f, -4.62f), Vec3(1.10f, 11.6f, -4.62f), 0.025f, 8, true);
    drawCylinderBetween(Vec3(1.10f, 2.6f, -3.12f), Vec3(1.10f, 11.6f, -3.12f), 0.025f, 8, true);

    // Hazard plate on the lower front face.
    enableTexture(textures_[TEX_HAZARD]);
    setMat(1.0f, 1.0f, 1.0f, 28.0f, 0.2f, 0.2f, 0.2f);
    drawBox(-0.64f, 1.02f, -3.065f, 0.64f, 1.58f, -3.025f, 0.75f);
    disableTexture();

    setMat(0.8f, 0.8f, 0.8f, 32.0f);
}

// ---- Oxygen cylinder rack and refill station -------------------------------
void LaunchPlatform::buildOxygenList()
{
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_LIGHTING);

    // Skid + frame (solid painted steel).
    setMat(0.24f, 0.32f, 0.37f, 46.0f, 0.42f, 0.46f, 0.50f);
    drawBox(5.42f, 0.0f, 5.22f, 8.98f, 0.14f, 6.38f, 1.0f);
    drawBox(5.50f, 0.14f, 6.14f, 5.64f, 2.18f, 6.28f, 1.0f);
    drawBox(8.78f, 0.14f, 6.14f, 8.92f, 2.18f, 6.28f, 1.0f);
    drawBox(5.48f, 1.98f, 6.12f, 8.94f, 2.12f, 6.30f, 1.0f);
    drawBox(5.50f, 0.96f, 6.12f, 8.92f, 1.08f, 6.30f, 1.0f);
    // Front retaining rails.
    drawBox(5.48f, 1.36f, 5.33f, 8.94f, 1.45f, 5.39f, 1.0f);
    drawBox(5.48f, 0.72f, 5.33f, 8.94f, 0.81f, 5.39f, 1.0f);
    drawCylinderBetween(Vec3(5.57f, 0.14f, 5.36f), Vec3(5.57f, 1.45f, 5.36f), 0.035f, 10, true);
    drawCylinderBetween(Vec3(8.85f, 0.14f, 5.36f), Vec3(8.85f, 1.45f, 5.36f), 0.035f, 10, true);

    // Three cylinders: teal oxygen, yellow mixed gas, blue oxygen.
    const float tankX[3] = { 6.05f, 7.20f, 8.35f };
    const float tr[3] = { 0.12f, 0.95f, 0.10f };
    const float tg[3] = { 0.72f, 0.78f, 0.58f };
    const float tb[3] = { 0.78f, 0.16f, 0.68f };
    for (int i = 0; i < 3; ++i) {
        float x = tankX[i];

        // Brushed metal body (tinted by material colour).
        enableTexture(textures_[TEX_METAL]);
        setMat(tr[i], tg[i], tb[i], 62.0f, 0.65f, 0.68f, 0.70f);
        drawCylinderY(x, 0.15f, 5.66f, 0.25f, 0.25f, 1.48f, 28, 1, true);
        // Shoulder dome and tapered neck.
        drawCylinderY(x, 1.63f, 5.66f, 0.25f, 0.115f, 0.20f, 28, 1, false);
        drawCylinderY(x, 1.83f, 5.66f, 0.115f, 0.085f, 0.06f, 20, 1, false);
        disableTexture();

        // White label band (slightly larger radius to avoid z-fighting).
        setMat(0.88f, 0.91f, 0.88f, 28.0f, 0.25f, 0.25f, 0.25f);
        drawCylinderY(x, 0.86f, 5.66f, 0.254f, 0.254f, 0.30f, 28, 1, false);
        // Small printed markers on the label (front faces the walkway, -Z).
        setMat(0.08f, 0.42f, 0.47f, 30.0f);
        drawBox(x - 0.10f, 0.99f, 5.405f, x + 0.10f, 1.03f, 5.414f, 1.0f);
        setMat(0.85f, 0.36f, 0.12f, 30.0f);
        drawBox(x - 0.06f, 1.06f, 5.405f, x + 0.06f, 1.09f, 5.414f, 1.0f);

        // Brass neck + valve body + dark hand-wheel.
        setMat(0.73f, 0.58f, 0.28f, 85.0f, 0.80f, 0.70f, 0.42f);
        drawCylinderY(x, 1.86f, 5.66f, 0.068f, 0.068f, 0.11f, 16, 1, true);
        setMat(0.55f, 0.44f, 0.22f, 75.0f, 0.75f, 0.66f, 0.40f);
        drawBox(x - 0.085f, 1.96f, 5.60f, x + 0.085f, 2.065f, 5.72f, 1.0f);
        setMat(0.12f, 0.16f, 0.19f, 60.0f, 0.55f, 0.58f, 0.60f);
        drawCylinderBetween(Vec3(x, 2.015f, 5.60f), Vec3(x, 2.015f, 5.46f), 0.055f, 14, true);
        setMat(0.78f, 0.22f, 0.12f, 50.0f, 0.45f, 0.3f, 0.25f);
        drawSphere(x, 2.015f, 5.455f, 0.065f, 12, 8);
    }

    // Refill hose hanging from the left front post.
    setMat(0.055f, 0.065f, 0.075f, 35.0f, 0.25f, 0.27f, 0.30f);
    drawCylinderBetween(Vec3(5.57f, 1.28f, 5.36f), Vec3(5.72f, 0.78f, 5.30f), 0.036f, 10, true);
    drawCylinderBetween(Vec3(5.72f, 0.78f, 5.30f), Vec3(5.88f, 1.15f, 5.28f), 0.036f, 10, true);
    drawCylinderBetween(Vec3(5.88f, 1.15f, 5.28f), Vec3(O2_REFILL_X, O2_REFILL_Y, O2_REFILL_Z), 0.040f, 10, true);
    setMat(0.72f, 0.60f, 0.28f, 80.0f, 0.75f, 0.66f, 0.40f);
    drawCylinderBetween(Vec3(5.88f, 1.34f, 5.28f), Vec3(5.88f, 1.60f, 5.28f), 0.052f, 12, true);

    // O2 sign above the rack.
    setMat(0.05f, 0.46f, 0.52f, 42.0f, 0.35f, 0.45f, 0.48f);
    drawBox(6.52f, 2.22f, 6.19f, 7.88f, 2.58f, 6.27f, 1.0f);
    setMat(0.90f, 0.94f, 0.92f, 35.0f);
    drawBox(7.155f, 2.27f, 6.180f, 7.245f, 2.53f, 6.198f, 1.0f);
    drawBox(7.04f, 2.355f, 6.180f, 7.36f, 2.445f, 6.198f, 1.0f);

    // Gauge control box at the right end of the rack.
    setMat(0.10f, 0.14f, 0.17f, 48.0f, 0.40f, 0.44f, 0.48f);
    drawBox(8.58f, 1.50f, 5.40f, 8.97f, 1.94f, 6.14f, 1.0f);
    // Gauge casing, dial and bezel (needle, ticks and glass are dynamic).
    setMat(0.16f, 0.19f, 0.22f, 68.0f, 0.55f, 0.58f, 0.62f);
    drawCylinderBetween(Vec3(O2_GAUGE_X, O2_GAUGE_Y, 5.405f), Vec3(O2_GAUGE_X, O2_GAUGE_Y, 5.350f), 0.205f, 32, true);
    setMat(0.86f, 0.86f, 0.77f, 28.0f, 0.25f, 0.25f, 0.22f);
    drawDiscFacing(Vec3(O2_GAUGE_X, O2_GAUGE_Y, 5.348f), Vec3(0.0f, 0.0f, -1.0f), 0.172f, 36);

    setMat(0.8f, 0.8f, 0.8f, 32.0f);
}

// ---- Diving wing equipment: wetsuits, bench, fins, masks, hose reel, tripod,
//      dive ladder -----------------------------------------------------------
void LaunchPlatform::buildDiveEquipmentList()
{
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_LIGHTING);

    // ---- Wetsuit rack ------------------------------------------------------
    setMat(0.48f, 0.55f, 0.60f, 52.0f, 0.55f, 0.60f, 0.64f);
    drawCylinderY(11.0f, DIVE_FLOOR, -2.95f, 0.050f, 0.045f, 2.25f, 12, 1, true);
    drawCylinderY(14.0f, DIVE_FLOOR, -2.95f, 0.050f, 0.045f, 2.25f, 12, 1, true);
    drawCylinderBetween(Vec3(10.93f, 1.45f, -2.95f), Vec3(14.07f, 1.45f, -2.95f), 0.050f, 12, true);
    drawCylinderY(11.0f, DIVE_FLOOR, -2.95f, 0.13f, 0.11f, 0.055f, 14, 1, true);
    drawCylinderY(14.0f, DIVE_FLOOR, -2.95f, 0.13f, 0.11f, 0.055f, 14, 1, true);

    drawHangingSuit(11.75f, DIVE_FLOOR, -2.95f, 1.37f,
                    0.045f, 0.060f, 0.085f, 0.06f, 0.58f, 0.64f);
    drawHangingSuit(13.20f, DIVE_FLOOR, -2.95f, 1.37f,
                    0.060f, 0.060f, 0.070f, 0.90f, 0.42f, 0.12f);

    // ---- Bench -------------------------------------------------------------
    enableTexture(textures_[TEX_DECK]);
    setMat(0.72f, 0.86f, 0.94f, 36.0f, 0.32f, 0.35f, 0.38f);
    drawBox(11.35f, -0.42f, 2.05f, 14.30f, -0.32f, 2.85f, 1.2f);
    disableTexture();
    setMat(0.20f, 0.25f, 0.29f, 48.0f, 0.42f, 0.46f, 0.50f);
    drawBox(11.48f, -0.53f, 2.14f, 14.17f, -0.42f, 2.76f, 1.0f);
    const float legX[2] = { 11.58f, 14.02f };
    const float legZ[2] = { 2.18f, 2.62f };
    for (int ix = 0; ix < 2; ++ix) {
        for (int iz = 0; iz < 2; ++iz) {
            drawBox(legX[ix], DIVE_FLOOR, legZ[iz], legX[ix] + 0.12f, -0.53f, legZ[iz] + 0.11f, 1.0f);
        }
    }

    // ---- Two pairs of fins lying on the bench ------------------------------
    struct FinPair { float x, z, yaw, r, g, b; };
    const FinPair fins[2] = {
        { 11.95f, 2.40f,  24.0f, 0.05f, 0.52f, 0.60f },
        { 12.92f, 2.52f, -19.0f, 0.92f, 0.72f, 0.12f }
    };
    for (int p = 0; p < 2; ++p) {
        for (int side = -1; side <= 1; side += 2) {
            glPushMatrix();
            glTranslatef(fins[p].x, -0.318f, fins[p].z);
            glRotatef(fins[p].yaw, 0.0f, 1.0f, 0.0f);
            glTranslatef(side * 0.095f, 0.0f, 0.0f);
            // Blade
            setMat(fins[p].r, fins[p].g, fins[p].b, 38.0f, 0.35f, 0.38f, 0.40f);
            glBegin(GL_QUADS);
            glNormal3f(0, 1, 0);
            glVertex3f(-0.075f, 0.030f, -0.10f); glVertex3f(0.075f, 0.030f, -0.10f);
            glVertex3f(0.060f, 0.026f, 0.72f);  glVertex3f(-0.060f, 0.026f, 0.72f);
            glNormal3f(0, -1, 0);
            glVertex3f(-0.075f, 0.0f, 0.68f); glVertex3f(0.060f, 0.0f, 0.72f);
            glVertex3f(0.075f, 0.0f, -0.10f); glVertex3f(-0.075f, 0.0f, -0.10f);
            glEnd();
            // Foot pocket + heel strap
            setMat(0.055f, 0.065f, 0.075f, 32.0f, 0.25f, 0.28f, 0.30f);
            drawBox(-0.085f, 0.0f, -0.24f, 0.085f, 0.085f, 0.03f, 1.0f);
            setMat(0.85f, 0.84f, 0.72f, 30.0f);
            drawBox(-0.085f, 0.028f, 0.03f, 0.085f, 0.036f, 0.065f, 1.0f);
            glPopMatrix();
        }
    }

    // ---- Masks (opaque frame + lens backing; glass is in the blend pass) ---
    for (int m = 0; m < 2; ++m) {
        glPushMatrix();
        glTranslatef(MASKS[m].x, -0.32f, MASKS[m].z);
        glRotatef(MASKS[m].yaw, 0.0f, 1.0f, 0.0f);
        setMat(0.045f, 0.055f, 0.065f, 45.0f, 0.38f, 0.42f, 0.45f);
        drawBox(-0.115f, 0.0f, -0.070f, 0.115f, 0.052f, 0.070f, 1.0f);
        setMat(0.035f, 0.11f, 0.15f, 95.0f, 0.80f, 0.90f, 0.95f);
        drawBox(-0.088f, 0.052f, -0.052f, 0.088f, 0.068f, 0.052f, 1.0f);
        // Strap trailing behind the mask.
        setMat(0.10f, 0.13f, 0.16f, 35.0f);
        drawBox(-0.030f, 0.018f, -0.27f, 0.030f, 0.036f, -0.070f, 1.0f);
        glPopMatrix();
    }

    // ---- Diving helmet shell (glass visor is in the blend pass) ------------
    setMat(0.20f, 0.24f, 0.28f, 45.0f, 0.35f, 0.38f, 0.42f);
    drawBox(HELMET_X - 0.19f, -0.32f, HELMET_Z - 0.19f, HELMET_X + 0.19f, -0.225f, HELMET_Z + 0.19f, 1.0f);
    setMat(0.095f, 0.145f, 0.185f, 82.0f, 0.65f, 0.70f, 0.75f);
    drawSphere(HELMET_X, HELMET_Y, HELMET_Z, 0.165f, 20, 14);
    setMat(0.62f, 0.50f, 0.22f, 75.0f, 0.75f, 0.64f, 0.36f);
    drawCylinderY(HELMET_X, HELMET_Y + 0.15f, HELMET_Z, 0.055f, 0.040f, 0.075f, 12, 1, true);

    // ---- Hose reel in the north-east corner of the wing --------------------
    {
        float rx = 14.95f, ry = DIVE_FLOOR + 0.64f, rz = -2.75f;
        setMat(0.18f, 0.23f, 0.27f, 46.0f, 0.42f, 0.46f, 0.50f);
        drawBox(rx - 0.24f, DIVE_FLOOR, rz - 0.24f, rx + 0.24f, DIVE_FLOOR + 0.42f, rz + 0.24f, 1.0f);
        drawCylinderBetween(Vec3(rx, ry - 0.34f, rz), Vec3(rx, ry - 0.06f, rz), 0.045f, 10, true);
        // Flanges + wound hose + orange hub (axis along Z).
        setMat(0.09f, 0.36f, 0.45f, 48.0f, 0.42f, 0.48f, 0.52f);
        drawCylinderBetween(Vec3(rx, ry, rz - 0.085f), Vec3(rx, ry, rz - 0.060f), 0.33f, 24, true);
        drawCylinderBetween(Vec3(rx, ry, rz + 0.060f), Vec3(rx, ry, rz + 0.085f), 0.33f, 24, true);
        setMat(0.035f, 0.045f, 0.055f, 35.0f, 0.30f, 0.33f, 0.36f);
        drawCylinderBetween(Vec3(rx, ry, rz - 0.060f), Vec3(rx, ry, rz + 0.060f), 0.255f, 24, true);
        setMat(0.88f, 0.42f, 0.12f, 48.0f, 0.45f, 0.32f, 0.25f);
        drawCylinderBetween(Vec3(rx, ry, rz - 0.11f), Vec3(rx, ry, rz + 0.11f), 0.075f, 16, true);
    }

    // ---- Tripod and dive wing spotlight housing ----------------------------
    {
        Vec3 hub(14.50f, DIVE_FLOOR + 1.15f, 2.55f);
        Vec3 feet[3] = {
            Vec3(14.50f, DIVE_FLOOR + 0.02f, 3.00f),
            Vec3(14.10f, DIVE_FLOOR + 0.02f, 2.30f),
            Vec3(14.90f, DIVE_FLOOR + 0.02f, 2.30f)
        };
        setMat(0.24f, 0.28f, 0.32f, 48.0f, 0.45f, 0.48f, 0.52f);
        for (int i = 0; i < 3; ++i) {
            drawCylinderBetween(feet[i], hub, 0.034f, 10, true);
        }
        drawCylinderBetween(hub, Vec3(14.50f, DIVE_FLOOR + 2.48f, 2.55f), 0.038f, 10, true);

        Vec3 p = diveFloodPos();
        Vec3 d = diveFloodDir();
        drawCylinderBetween(Vec3(14.50f, DIVE_FLOOR + 2.48f, 2.55f), vsub(p, vmul(d, 0.10f)), 0.048f, 10, true);
        // Yoke bar across the lamp.
        Vec3 side = vnorm(vcross(d, Vec3(0.0f, 1.0f, 0.0f)));
        drawCylinderBetween(vadd(p, vmul(side, -0.26f)), vadd(p, vmul(side, 0.26f)), 0.032f, 10, true);
        setMat(0.16f, 0.19f, 0.22f, 68.0f, 0.58f, 0.62f, 0.66f);
        drawCylinderBetween(vsub(p, vmul(d, 0.28f)), vadd(p, vmul(d, 0.10f)), 0.215f, 20, true);
        // A few cooling ribs on the back of the housing.
        setMat(0.28f, 0.32f, 0.36f, 55.0f, 0.45f, 0.48f, 0.52f);
        for (int i = 0; i < 3; ++i) {
            Vec3 c = vadd(p, vmul(d, -0.14f - 0.05f * i));
            drawCylinderBetween(vsub(c, vmul(d, 0.015f)), vadd(c, vmul(d, 0.015f)), 0.235f, 18, true);
        }
        setEmissive(0.45f, 0.86f, 1.0f, 0.95f);
        drawDiscFacing(vadd(p, vmul(d, 0.105f)), d, 0.175f, 24);
    }

    // ---- Diving ladder on the east edge of the wing ------------------------
    // The vertical rails sit just OUTSIDE the slab edge (x = 15.90 > 15.80)
    // so the rungs are visible from the deck when looking down over the edge.
    for (int s = -1; s <= 1; s += 2) {
        float z = 0.42f * s;
        // Main rail (yellow) + curved grab handle back over the wing.
        setMat(0.94f, 0.72f, 0.12f, 52.0f, 0.55f, 0.45f, 0.22f);
        drawCylinderBetween(Vec3(15.90f, -5.80f, z), Vec3(15.90f, 0.28f, z), 0.048f, 12, true);
        drawCylinderBetween(Vec3(15.90f, 0.28f, z), Vec3(15.38f, 0.52f, z), 0.048f, 12, true);
        drawCylinderBetween(Vec3(15.38f, 0.52f, z), Vec3(15.12f, 0.52f, z), 0.048f, 12, true);
        // Handle support post + flange.
        setMat(0.36f, 0.41f, 0.46f, 48.0f, 0.45f, 0.48f, 0.52f);
        drawCylinderBetween(Vec3(15.15f, DIVE_FLOOR, z), Vec3(15.15f, 0.52f, z), 0.042f, 10, true);
        drawCylinderY(15.15f, DIVE_FLOOR, z, 0.095f, 0.075f, 0.045f, 14, 1, true);
        // Stand-off brackets tying the hanging ladder to the wing slab.
        drawCylinderBetween(Vec3(15.89f, -0.62f, z), Vec3(15.79f, -0.95f, z), 0.035f, 8, true);
        drawCylinderBetween(Vec3(15.89f, -2.10f, z), Vec3(15.79f, -1.18f, z), 0.030f, 8, true);
        // Rubber end caps.
        setMat(0.06f, 0.07f, 0.08f);
        drawSphere(15.90f, -5.82f, z, 0.060f, 10, 8);
    }
    // Rungs (the top two rise above the wing floor as boarding steps).
    setMat(0.62f, 0.68f, 0.72f, 60.0f, 0.65f, 0.70f, 0.74f);
    for (int i = 0; i < 15; ++i) {
        float y = -5.48f + 0.375f * i;
        drawCylinderBetween(Vec3(15.88f, y, -0.42f), Vec3(15.88f, y, 0.42f), 0.035f, 10, true);
    }

    setMat(0.8f, 0.8f, 0.8f, 32.0f);
}

// ---- Launch console (static cabinet, slanted panel, screen, pedestal) ------
void LaunchPlatform::buildConsoleList()
{
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_LIGHTING);

    // Plinth + cabinet.
    setMat(0.13f, 0.16f, 0.19f, 42.0f, 0.35f, 0.38f, 0.42f);
    drawBox(CONSOLE_X - 1.08f, 0.0f, CONSOLE_Z - 0.45f, CONSOLE_X + 1.08f, 0.12f, CONSOLE_Z + 0.45f, 1.0f);
    enableTexture(textures_[TEX_METAL]);
    setMat(0.46f, 0.56f, 0.64f, 48.0f, 0.50f, 0.55f, 0.60f);
    drawBox(CONSOLE_X - 1.02f, 0.12f, CONSOLE_Z - 0.40f, CONSOLE_X + 1.02f, 0.84f, CONSOLE_Z + 0.40f, 1.1f);
    disableTexture();

    // Side trim strips + vent slots on the cabinet front.
    setMat(0.92f, 0.50f, 0.10f, 40.0f, 0.45f, 0.32f, 0.22f);
    drawBox(CONSOLE_X - 1.02f, 0.74f, CONSOLE_Z + 0.402f, CONSOLE_X + 1.02f, 0.82f, CONSOLE_Z + 0.420f, 1.0f);
    setMat(0.06f, 0.08f, 0.10f, 30.0f);
    for (int i = 0; i < 4; ++i) {
        float y = 0.22f + 0.10f * i;
        drawBox(CONSOLE_X + 0.30f, y, CONSOLE_Z + 0.402f, CONSOLE_X + 0.84f, y + 0.038f, CONSOLE_Z + 0.416f, 1.0f);
    }
    // Yellow hazard kick strip.
    enableTexture(textures_[TEX_HAZARD]);
    setMat(1.0f, 1.0f, 1.0f, 26.0f, 0.2f, 0.2f, 0.2f);
    drawBox(CONSOLE_X - 1.0f, 0.12f, CONSOLE_Z + 0.402f, CONSOLE_X - 0.34f, 0.19f, CONSOLE_Z + 0.414f, 0.30f);
    disableTexture();

    // Slanted control panel.
    glPushMatrix();
    pushConsolePanel();
    // Panel slab + bezel.
    setMat(0.10f, 0.13f, 0.16f, 55.0f, 0.50f, 0.54f, 0.58f);
    drawBox(-1.04f, -0.060f, -0.38f, 1.04f, 0.015f, 0.38f, 1.0f);
    // Screen bezel.
    setMat(0.045f, 0.060f, 0.075f, 58.0f, 0.45f, 0.48f, 0.52f);
    drawBox(-0.915f, 0.012f, -0.285f, 0.195f, 0.032f, 0.285f, 1.0f);
    // Screen texture (2:1 aspect, radar on the left, readouts on the right).
    enableTexture(textures_[TEX_PANEL]);
    setMat(1.0f, 1.0f, 1.0f, 28.0f, 0.15f, 0.15f, 0.15f);
    drawScreenQuad(CONSOLE_SCREEN_X0, CONSOLE_SCREEN_X1,
                   CONSOLE_SCREEN_Z1, CONSOLE_SCREEN_Z0, CONSOLE_SCREEN_Y);
    disableTexture();
    // Hazard trim near the operator edge of the panel.
    enableTexture(textures_[TEX_HAZARD]);
    setMat(1.0f, 1.0f, 1.0f, 25.0f, 0.2f, 0.2f, 0.2f);
    drawBox(-1.00f, 0.014f, 0.315f, 1.00f, 0.024f, 0.365f, 0.28f);
    disableTexture();
    glPopMatrix();

    // Lever pedestal on the left of the cabinet.
    setMat(0.14f, 0.17f, 0.20f, 45.0f, 0.40f, 0.44f, 0.48f);
    drawBox(LEVER_X - 0.15f, 0.0f, LEVER_Z - 0.15f, LEVER_X + 0.15f, 0.15f, LEVER_Z + 0.15f, 1.0f);
    drawBox(LEVER_X - 0.10f, 0.15f, LEVER_Z - 0.10f, LEVER_X + 0.10f, 0.70f, LEVER_Z + 0.10f, 1.0f);
    setMat(0.34f, 0.39f, 0.44f, 52.0f, 0.50f, 0.54f, 0.58f);
    drawBox(LEVER_X - 0.14f, 0.70f, LEVER_Z - 0.14f, LEVER_X + 0.14f, 0.76f, LEVER_Z + 0.14f, 1.0f);

    // Small auxiliary status box on the right side of the cabinet.
    setMat(0.16f, 0.20f, 0.24f, 46.0f, 0.40f, 0.44f, 0.48f);
    drawBox(CONSOLE_X + 0.62f, 0.84f, CONSOLE_Z - 0.28f, CONSOLE_X + 0.95f, 0.98f, CONSOLE_Z + 0.05f, 1.0f);
    setEmissive(0.20f, 0.85f, 0.65f, 0.8f);
    drawBox(CONSOLE_X + 0.68f, 0.982f, CONSOLE_Z - 0.20f, CONSOLE_X + 0.78f, 0.99f, CONSOLE_Z - 0.10f, 1.0f);
    setEmissive(1.0f, 0.55f, 0.12f, 0.8f);
    drawBox(CONSOLE_X + 0.81f, 0.982f, CONSOLE_Z - 0.20f, CONSOLE_X + 0.90f, 0.99f, CONSOLE_Z - 0.10f, 1.0f);

    setMat(0.8f, 0.8f, 0.8f, 32.0f);
}

// ===========================================================================
// Simulation update
// ===========================================================================
float LaunchPlatform::rng01()
{
    rngState_ = rngState_ * 1664525u + 1013904223u;
    return static_cast<float>((rngState_ >> 8) & 0xFFFFFFu) / 16777216.0f;
}

void LaunchPlatform::seedAmbientBubbles()
{
    bubbles_.clear();
    for (int i = 0; i < 14; ++i) {
        spawnBubble(false);
        Bubble& b = bubbles_.back();
        float u = rng01();
        b.pos.y = seabedY_ + 0.7f + u * 6.8f;
        b.life = b.maxLife * (0.35f + 0.65f * rng01());
    }
}

void LaunchPlatform::spawnBubble(bool oxygen)
{
    Bubble b;
    if (oxygen) {
        b.pos = Vec3(O2_REFILL_X + (rng01() - 0.5f) * 0.24f,
                     O2_REFILL_Y + 0.04f + (rng01() - 0.5f) * 0.08f,
                     O2_REFILL_Z + (rng01() - 0.5f) * 0.24f);
        b.vy = 0.45f + 0.55f * rng01();
        b.maxLife = 1.2f + 1.3f * rng01();
        b.size = 4.0f + 6.0f * rng01();
        b.oxygen = 1.0f;
    } else {
        b.pos = Vec3(15.84f + (rng01() - 0.35f) * 0.75f,
                     seabedY_ + 0.45f + rng01() * 0.5f,
                     0.40f + (rng01() - 0.5f) * 1.6f);
        b.vy = 0.35f + 0.45f * rng01();
        b.maxLife = 5.0f + 4.0f * rng01();
        b.size = 3.0f + 5.0f * rng01();
        b.oxygen = 0.0f;
    }
    b.phase = rng01() * 2.0f * PI_F;
    b.life = b.maxLife;
    bubbles_.push_back(b);
}

void LaunchPlatform::updateBubbles(float dt)
{
    for (std::size_t i = 0; i < bubbles_.size(); ) {
        Bubble& b = bubbles_[i];
        b.life -= dt;
        bool out = b.life <= 0.0f;
        if (!out) {
            b.pos.y += b.vy * dt;
            b.pos.x += 0.10f * std::sin(time_ * 2.2f + b.phase) * dt;
            b.pos.z += 0.08f * std::cos(time_ * 1.7f + b.phase) * dt;
            if (b.pos.y > 11.5f) out = true;
        }
        if (out) {
            bubbles_[i] = bubbles_.back();
            bubbles_.pop_back();
        } else {
            ++i;
        }
    }

    // Gentle ambient stream from the dive ladder / seafloor.
    ambientSpawnAccumulator_ += dt * 2.4f;
    while (ambientSpawnAccumulator_ >= 1.0f && bubbles_.size() < 90) {
        ambientSpawnAccumulator_ -= 1.0f;
        spawnBubble(false);
    }

    // Dense bubble cloud while oxygen is flowing through the hose.
    if (refilling_) {
        refillSpawnAccumulator_ += dt * 24.0f;
        while (refillSpawnAccumulator_ >= 1.0f && bubbles_.size() < 140) {
            refillSpawnAccumulator_ -= 1.0f;
            spawnBubble(true);
        }
    } else {
        refillSpawnAccumulator_ = 0.0f;
    }
}

void LaunchPlatform::update(float dt, const Vec3& listenerWorldPos)
{
    if (!initialized_) return;
    dt = clampf(dt, 0.0f, 0.1f);
    time_ += dt;

    // 1) Timeline drives the rocket pose, then the rocket updates its flame
    //    and exhaust particles.
    animation_.update(dt, rocket_);
    rocket_.update(dt);

    LaunchAnimation::Phase ph = animation_.getPhase();

    // 2) Edge-detected sound events.
    if (ph == LaunchAnimation::COUNTDOWN) {
        if (previousPhase_ != LaunchAnimation::COUNTDOWN) {
            // Entering COUNTDOWN (from IDLE or COMPLETE): warning claxon.
            audio_.playEvent("claxon");
            lastCountdownSecond_ = 5;
        }
        float remaining = animation_.getCountdownRemaining();
        int sec = static_cast<int>(std::ceil(remaining - 0.001f));
        if (sec != lastCountdownSecond_ && sec >= 1 && sec <= 3) {
            audio_.playEvent("tick");
            lastCountdownSecond_ = sec;
        }
    } else if (previousPhase_ == LaunchAnimation::COUNTDOWN && ph == LaunchAnimation::FLIGHT) {
        audio_.playEvent("liftoff");
    } else if (previousPhase_ == LaunchAnimation::COMPLETE && ph == LaunchAnimation::IDLE) {
        audio_.playEvent("reset");
    }
    if (ph == LaunchAnimation::IDLE) lastCountdownSecond_ = 5;
    previousPhase_ = ph;

    // 3) Mechanism animation clocks.
    radarAngle_ += dt * 150.0f;
    if (radarAngle_ >= 360.0f) radarAngle_ -= 360.0f;

    float beaconSpeed = 75.0f;
    if (ph == LaunchAnimation::COUNTDOWN) beaconSpeed += 260.0f * animation_.getCountdownProgress();
    else if (ph == LaunchAnimation::FLIGHT) beaconSpeed += 150.0f;
    beaconAngle_ += dt * beaconSpeed;
    if (beaconAngle_ >= 360.0f) beaconAngle_ = std::fmod(beaconAngle_, 360.0f);

    // 4) Oxygen refill progress.
    if (refilling_) {
        refillTimer_ += dt;
        float u = clampf(refillTimer_ / 2.5f, 0.0f, 1.0f);
        float s = u * u * (3.0f - 2.0f * u);
        oxygenLevel_ = refillStartLevel_ + (1.0f - refillStartLevel_) * s;
        if (u >= 1.0f) {
            oxygenLevel_ = 1.0f;
            refilling_ = false;
            audio_.playEvent("console"); // positive completion chirp
        }
    }

    // 5) Bubbles and audio.
    updateBubbles(dt);
    lastListenerLocal_ = toLocal(listenerWorldPos);
    audio_.update(dt, lastListenerLocal_);
}

// ===========================================================================
// Interactions
// ===========================================================================
bool LaunchPlatform::startLaunch()
{
    if (!initialized_) return false;
    if (!animation_.startCountdown()) {
        audio_.playEvent("denied");
        return false;
    }
    // Keep previousPhase_ unchanged: the next update() observes the
    // IDLE/COMPLETE -> COUNTDOWN edge and fires the claxon exactly once.
    lastCountdownSecond_ = 5;
    return true;
}

void LaunchPlatform::resetLaunch()
{
    if (!initialized_) return;
    bool wasActive = (animation_.getPhase() != LaunchAnimation::IDLE);
    animation_.reset();
    rocket_.reset();
    previousPhase_ = LaunchAnimation::IDLE;
    lastCountdownSecond_ = 5;
    refilling_ = false;
    refillTimer_ = 0.0f;
    if (wasActive) audio_.playEvent("reset");
}

LaunchPlatform::Interaction LaunchPlatform::interactAt(const Vec3& localFeetPos)
{
    if (!initialized_) return INTERACT_NONE;

    // Console: operator side is the south side (+Z) so the pad and the rocket
    // are visible beyond the screen while launching.
    if (distXZ(localFeetPos.x, localFeetPos.z, CONSOLE_X, 5.50f) < 2.10f) {
        if (startLaunch()) return INTERACT_LAUNCH_STARTED;
        return INTERACT_LAUNCH_BUSY;
    }

    // Oxygen refill station.
    if (distXZ(localFeetPos.x, localFeetPos.z, 7.20f, 4.15f) < 2.05f) {
        if (refilling_) {
            audio_.playEvent("denied");
            return INTERACT_OXYGEN_BUSY;
        }
        if (oxygenLevel_ >= 0.999f) {
            audio_.playEvent("denied");
            return INTERACT_OXYGEN_FULL;
        }
        refilling_ = true;
        refillTimer_ = 0.0f;
        refillStartLevel_ = oxygenLevel_;
        refillSpawnAccumulator_ = 0.0f;
        audio_.playEvent("oxygen");
        return INTERACT_OXYGEN_STARTED;
    }

    // Diving ladder at the east edge of the lower wing.
    if (distXZ(localFeetPos.x, localFeetPos.z, 15.25f, 0.0f) < 1.60f) {
        audio_.playEvent("ladder");
        return INTERACT_LADDER_CLANK;
    }

    audio_.playEvent("denied");
    return INTERACT_NONE;
}

LaunchPlatform::Interaction LaunchPlatform::interact()
{
    return interactAt(lastListenerLocal_);
}

// ===========================================================================
// Collision helpers
// ===========================================================================
bool LaunchPlatform::getFloorHeight(float x, float z, float& outY) const
{
    // Main deck top.
    if (x >= -10.0f && x <= 10.0f && z >= -7.0f && z <= 7.0f) {
        outY = 0.0f;
        return true;
    }
    // Three steps between the decks.
    if (x >= 10.0f && x < 10.9f && std::fabs(z) <= 1.25f) {
        int idx = static_cast<int>((x - 10.0f) / 0.30f);
        idx = std::max(0, std::min(2, idx));
        outY = -0.20f * static_cast<float>(idx + 1);
        return true;
    }
    // Lower diving wing.
    if (x >= 10.9f && x <= 15.8f && std::fabs(z) <= 3.6f) {
        outY = DIVE_FLOOR;
        return true;
    }
    return false;
}

bool LaunchPlatform::collidesAt(float x, float z, float radius) const
{
    for (std::size_t i = 0; i < colliders_.size(); ++i) {
        const Collider& c = colliders_[i];
        if (c.circle) {
            if (distXZ(x, z, c.x, c.z) < c.hx + radius) return true;
        } else {
            float dx = std::max(std::fabs(x - c.x) - c.hx, 0.0f);
            float dz = std::max(std::fabs(z - c.z) - c.hz, 0.0f);
            if (dx * dx + dz * dz < radius * radius) return true;
        }
    }
    return false;
}

bool LaunchPlatform::isWalkable(float x, float z, float radius) const
{
    bool inside = false;

    // Main deck rectangle.
    if (x >= -10.0f + radius && x <= 10.0f - radius &&
        z >= -7.0f + radius && z <= 7.0f - radius) {
        inside = true;
    }

    // Opening toward the stairs: the player's centre must fit between the two
    // stair railings (z = +/-1.25).
    if (!inside && std::fabs(z) <= 1.25f - radius &&
        x >= 10.0f - radius && x <= 10.9f) {
        inside = true;
    }

    // Diving wing: between the stair railings it overlaps the last step so
    // walking from stairs to wing is continuous; elsewhere it starts at the
    // edge of the last step (x >= 10.9).
    if (!inside && x >= 10.9f - radius && x <= 15.8f - radius &&
        std::fabs(z) <= 3.6f - radius) {
        if (x >= 10.9f || std::fabs(z) <= 1.25f - radius) inside = true;
    }

    if (!inside) return false;
    return !collidesAt(x, z, radius);
}

bool LaunchPlatform::tryMove(Vec3& feetLocal, float dx, float dz, float radius) const
{
    bool moved = false;

    // Axis-separated collision response: try X, then Z, so blocked movement
    // along one axis still slides along the other (walls, railings, props).
    float nx = feetLocal.x + dx;
    if (isWalkable(nx, feetLocal.z, radius)) {
        feetLocal.x = nx;
        moved = true;
    }
    float nz = feetLocal.z + dz;
    if (isWalkable(feetLocal.x, nz, radius)) {
        feetLocal.z = nz;
        moved = true;
    }

    float fy = 0.0f;
    if (getFloorHeight(feetLocal.x, feetLocal.z, fy)) feetLocal.y = fy;
    return moved;
}

// ===========================================================================
// Lighting
// ===========================================================================
void LaunchPlatform::setupLighting()
{
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);
    glDisable(GL_COLOR_MATERIAL);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
    glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, GL_TRUE);

    const GLfloat modelAmbient[4] = { 0.19f, 0.26f, 0.32f, 1.0f };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, modelAmbient);

    // LIGHT0: cool underwater key light coming from above (directional).
    {
        const GLfloat amb[4] = { 0.25f, 0.33f, 0.39f, 1.0f };
        const GLfloat dif[4] = { 0.70f, 0.86f, 0.98f, 1.0f };
        const GLfloat spc[4] = { 0.45f, 0.55f, 0.62f, 1.0f };
        const GLfloat pos[4] = { -0.45f, 1.0f, 0.55f, 0.0f };
        glLightfv(GL_LIGHT0, GL_AMBIENT, amb);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
        glLightfv(GL_LIGHT0, GL_SPECULAR, spc);
        glLightfv(GL_LIGHT0, GL_POSITION, pos);
        glEnable(GL_LIGHT0);
    }

    // LIGHT1: warm floodlight on the gantry pointing at the rocket pad.
    {
        const GLfloat amb[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        const GLfloat dif[4] = { 1.00f, 0.86f, 0.64f, 1.0f };
        const GLfloat spc[4] = { 1.00f, 0.90f, 0.74f, 1.0f };
        const GLfloat att[3] = { 0.14f, 0.022f, 0.0018f };
        Vec3 p = padFloodPos();
        Vec3 d = padFloodDir();
        const GLfloat pos[4] = { p.x, p.y, p.z, 1.0f };
        const GLfloat dir[3] = { d.x, d.y, d.z };
        glLightfv(GL_LIGHT1, GL_AMBIENT, amb);
        glLightfv(GL_LIGHT1, GL_DIFFUSE, dif);
        glLightfv(GL_LIGHT1, GL_SPECULAR, spc);
        glLightfv(GL_LIGHT1, GL_POSITION, pos);
        glLightfv(GL_LIGHT1, GL_SPOT_DIRECTION, dir);
        glLightf(GL_LIGHT1, GL_SPOT_CUTOFF, 30.0f);
        glLightf(GL_LIGHT1, GL_SPOT_EXPONENT, 12.0f);
        glLightfv(GL_LIGHT1, GL_CONSTANT_ATTENUATION, &att[0]);
        glLightfv(GL_LIGHT1, GL_LINEAR_ATTENUATION, &att[1]);
        glLightfv(GL_LIGHT1, GL_QUADRATIC_ATTENUATION, &att[2]);
        glEnable(GL_LIGHT1);
    }

    // LIGHT2: cyan floodlight on the diving wing aimed down at the ladder.
    {
        const GLfloat amb[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        const GLfloat dif[4] = { 0.50f, 0.86f, 1.00f, 1.0f };
        const GLfloat spc[4] = { 0.60f, 0.90f, 1.00f, 1.0f };
        const GLfloat att[3] = { 0.22f, 0.040f, 0.0030f };
        Vec3 p = diveFloodPos();
        Vec3 d = diveFloodDir();
        const GLfloat pos[4] = { p.x, p.y, p.z, 1.0f };
        const GLfloat dir[3] = { d.x, d.y, d.z };
        glLightfv(GL_LIGHT2, GL_AMBIENT, amb);
        glLightfv(GL_LIGHT2, GL_DIFFUSE, dif);
        glLightfv(GL_LIGHT2, GL_SPECULAR, spc);
        glLightfv(GL_LIGHT2, GL_POSITION, pos);
        glLightfv(GL_LIGHT2, GL_SPOT_DIRECTION, dir);
        glLightf(GL_LIGHT2, GL_SPOT_CUTOFF, 38.0f);
        glLightf(GL_LIGHT2, GL_SPOT_EXPONENT, 8.0f);
        glLightfv(GL_LIGHT2, GL_CONSTANT_ATTENUATION, &att[0]);
        glLightfv(GL_LIGHT2, GL_LINEAR_ATTENUATION, &att[1]);
        glLightfv(GL_LIGHT2, GL_QUADRATIC_ATTENUATION, &att[2]);
        glEnable(GL_LIGHT2);
    }

    // LIGHT3: rotating amber warning beacon (intensity pulses).
    {
        const GLfloat zero[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        GLfloat p = beaconPulse(beaconAngle_);
        const GLfloat dif[4] = { 1.0f * p, 0.42f * p, 0.08f * p, 1.0f };
        const GLfloat pos[4] = { BEACON_X, BEACON_Y, BEACON_Z, 1.0f };
        const GLfloat att[3] = { 1.0f, 0.08f, 0.006f };
        glLightfv(GL_LIGHT3, GL_AMBIENT, zero);
        glLightfv(GL_LIGHT3, GL_DIFFUSE, dif);
        glLightfv(GL_LIGHT3, GL_SPECULAR, zero);
        glLightfv(GL_LIGHT3, GL_POSITION, pos);
        glLightfv(GL_LIGHT3, GL_CONSTANT_ATTENUATION, &att[0]);
        glLightfv(GL_LIGHT3, GL_LINEAR_ATTENUATION, &att[1]);
        glLightfv(GL_LIGHT3, GL_QUADRATIC_ATTENUATION, &att[2]);
        glEnable(GL_LIGHT3);
    }

    // LIGHT4: engine glow (position and colour follow rocket throttle).
    {
        const GLfloat zero[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        float th = rocket_.getThrottle();
        Vec3 g = rocket_.getEngineGlowPosition();
        const GLfloat dif[4] = { 1.00f * th, 0.52f * th, 0.14f * th, 1.0f };
        const GLfloat pos[4] = { g.x, g.y, g.z, 1.0f };
        const GLfloat att[3] = { 0.20f, 0.045f, 0.012f };
        glLightfv(GL_LIGHT4, GL_AMBIENT, zero);
        glLightfv(GL_LIGHT4, GL_DIFFUSE, dif);
        glLightfv(GL_LIGHT4, GL_SPECULAR, dif);
        glLightfv(GL_LIGHT4, GL_POSITION, pos);
        glLightfv(GL_LIGHT4, GL_CONSTANT_ATTENUATION, &att[0]);
        glLightfv(GL_LIGHT4, GL_LINEAR_ATTENUATION, &att[1]);
        glLightfv(GL_LIGHT4, GL_QUADRATIC_ATTENUATION, &att[2]);
        glEnable(GL_LIGHT4);
    }

    // LIGHT5: sweeping searchlight mounted on the north-west mast.
    {
        const GLfloat amb[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        const GLfloat dif[4] = { 0.55f, 0.92f, 1.00f, 1.0f };
        const GLfloat spc[4] = { 0.60f, 0.95f, 1.00f, 1.0f };
        const GLfloat att[3] = { 0.12f, 0.018f, 0.0025f };
        Vec3 p = searchlightPos();
        Vec3 d = searchlightDir(time_);
        const GLfloat pos[4] = { p.x, p.y, p.z, 1.0f };
        const GLfloat dir[3] = { d.x, d.y, d.z };
        glLightfv(GL_LIGHT5, GL_AMBIENT, amb);
        glLightfv(GL_LIGHT5, GL_DIFFUSE, dif);
        glLightfv(GL_LIGHT5, GL_SPECULAR, spc);
        glLightfv(GL_LIGHT5, GL_POSITION, pos);
        glLightfv(GL_LIGHT5, GL_SPOT_DIRECTION, dir);
        glLightf(GL_LIGHT5, GL_SPOT_CUTOFF, 24.0f);
        glLightf(GL_LIGHT5, GL_SPOT_EXPONENT, 8.0f);
        glLightfv(GL_LIGHT5, GL_CONSTANT_ATTENUATION, &att[0]);
        glLightfv(GL_LIGHT5, GL_LINEAR_ATTENUATION, &att[1]);
        glLightfv(GL_LIGHT5, GL_QUADRATIC_ATTENUATION, &att[2]);
        glEnable(GL_LIGHT5);
    }
}

// ===========================================================================
// Dynamic mechanisms
// ===========================================================================
void LaunchPlatform::drawRetractingArm(float open)
{
    glPushMatrix();
    glTranslatef(-0.45f, 6.20f, -3.05f);
    glRotatef(open * 112.0f, 0.0f, 1.0f, 0.0f);

    // Pivot drum on the tower column.
    setMat(0.18f, 0.21f, 0.24f, 65.0f, 0.55f, 0.58f, 0.62f);
    drawCylinderBetween(Vec3(-0.30f, 0.0f, 0.0f), Vec3(0.30f, 0.0f, 0.0f), 0.21f, 18, true);

    // Walkway beam (textured metal) + side truss chords.
    enableTexture(textures_[TEX_METAL]);
    setMat(0.62f, 0.70f, 0.78f, 48.0f, 0.48f, 0.52f, 0.56f);
    drawBox(-0.26f, -0.095f, 0.16f, 0.26f, -0.015f, 2.42f, 1.0f);
    disableTexture();

    setMat(0.48f, 0.54f, 0.60f, 50.0f, 0.50f, 0.54f, 0.58f);
    drawCylinderBetween(Vec3(-0.24f, 0.0f, 0.16f), Vec3(-0.24f, 0.0f, 2.42f), 0.050f, 10, true);
    drawCylinderBetween(Vec3(0.24f, 0.0f, 0.16f), Vec3(0.24f, 0.0f, 2.42f), 0.050f, 10, true);
    drawCylinderBetween(Vec3(-0.24f, -0.46f, 0.16f), Vec3(-0.24f, -0.46f, 2.42f), 0.045f, 10, true);
    drawCylinderBetween(Vec3(0.24f, -0.46f, 0.16f), Vec3(0.24f, -0.46f, 2.42f), 0.045f, 10, true);

    // Truss verticals and diagonals on both sides.
    for (int s = -1; s <= 1; s += 2) {
        float x = 0.24f * s;
        for (int k = 0; k < 5; ++k) {
            float z = 0.28f + 0.52f * k;
            drawCylinderBetween(Vec3(x, -0.46f, z), Vec3(x, 0.0f, z), 0.028f, 8, true);
            if (k < 4) {
                float z2 = z + 0.52f;
                if ((k & 1) == 0) drawCylinderBetween(Vec3(x, -0.46f, z), Vec3(x, 0.0f, z2), 0.025f, 8, true);
                else             drawCylinderBetween(Vec3(x, 0.0f, z), Vec3(x, -0.46f, z2), 0.025f, 8, true);
            }
        }
    }

    // Low handrails along the walkway.
    setMat(0.92f, 0.71f, 0.15f, 52.0f, 0.55f, 0.45f, 0.22f);
    for (int s = -1; s <= 1; s += 2) {
        float x = 0.26f * s;
        drawCylinderBetween(Vec3(x, 0.55f, 0.34f), Vec3(x, 0.55f, 2.40f), 0.028f, 8, true);
        for (int k = 0; k < 4; ++k) {
            float z = 0.34f + 0.66f * k;
            drawCylinderBetween(Vec3(x, -0.015f, z), Vec3(x, 0.55f, z), 0.025f, 8, true);
        }
    }

    // Docking collar at the rocket end + teal identification band.
    setMat(0.18f, 0.21f, 0.25f, 66.0f, 0.55f, 0.58f, 0.62f);
    drawCylinderBetween(Vec3(0.0f, -0.10f, 2.30f), Vec3(0.0f, -0.10f, 2.50f), 0.30f, 22, true);
    setMat(0.05f, 0.46f, 0.52f, 40.0f, 0.40f, 0.48f, 0.50f);
    drawCylinderBetween(Vec3(0.0f, -0.10f, 2.50f), Vec3(0.0f, -0.10f, 2.535f), 0.315f, 22, true);
    // Docking latches.
    setMat(0.86f, 0.42f, 0.12f, 40.0f, 0.45f, 0.30f, 0.22f);
    for (int i = 0; i < 4; ++i) {
        glPushMatrix();
        glTranslatef(0.0f, -0.10f, 2.42f);
        glRotatef(45.0f + 90.0f * i, 0.0f, 0.0f, 1.0f);
        drawBox(-0.045f, 0.29f, -0.09f, 0.045f, 0.345f, 0.09f, 1.0f);
        glPopMatrix();
    }

    // Flexible fuel umbilical running under the walkway.
    setMat(0.045f, 0.055f, 0.065f, 35.0f, 0.28f, 0.30f, 0.33f);
    drawCylinderBetween(Vec3(0.0f, -0.36f, 0.24f), Vec3(0.0f, -0.36f, 2.22f), 0.045f, 10, true);

    glPopMatrix();
}

void LaunchPlatform::drawHoldDownClamps(float open)
{
    disableTexture();
    for (int k = 0; k < 4; ++k) {
        glPushMatrix();
        glRotatef(45.0f + 90.0f * k, 0.0f, 1.0f, 0.0f);

        // Fixed base block on the pedestal.
        setMat(0.23f, 0.26f, 0.30f, 52.0f, 0.50f, 0.54f, 0.58f);
        drawBox(0.86f, 0.26f, -0.14f, 1.24f, 0.62f, 0.14f, 1.0f);
        // Pivot axle.
        setMat(0.55f, 0.58f, 0.62f, 62.0f, 0.60f, 0.62f, 0.66f);
        drawCylinderBetween(Vec3(0.98f, 0.63f, -0.17f), Vec3(0.98f, 0.63f, 0.17f), 0.075f, 14, true);

        // Rotating jaw.
        glPushMatrix();
        glTranslatef(0.98f, 0.63f, 0.0f);
        glRotatef(open * 65.0f, 0.0f, 1.0f, 0.0f);
        setMat(0.80f, 0.36f, 0.11f, 42.0f, 0.45f, 0.32f, 0.22f);
        drawBox(-0.40f, 0.0f, -0.075f, 0.05f, 0.10f, 0.075f, 1.0f);
        setMat(0.52f, 0.56f, 0.60f, 55.0f, 0.55f, 0.58f, 0.62f);
        drawBox(-0.41f, 0.08f, -0.070f, -0.29f, 0.86f, 0.070f, 1.0f);
        // Rubber pressure pads touching the rocket skirt.
        setMat(0.06f, 0.07f, 0.08f, 30.0f, 0.25f, 0.28f, 0.30f);
        drawBox(-0.305f, 0.42f, -0.085f, -0.275f, 0.80f, 0.085f, 1.0f);
        glPopMatrix();
        glPopMatrix();
    }
}

void LaunchPlatform::drawServiceLift(float t)
{
    // A slow service elevator cycling on the front-right face of the tower.
    float y = 8.80f + 2.80f * std::sin(t * 0.38f);
    float x0 = 0.36f, x1 = 1.08f, z0 = -3.02f, z1 = -2.46f;

    // Guide rails (static-looking, cheap to redraw) + hoist cable.
    setMat(0.22f, 0.26f, 0.30f, 48.0f, 0.45f, 0.48f, 0.52f);
    drawCylinderBetween(Vec3(0.32f, 0.30f, -2.82f), Vec3(0.32f, 13.30f, -2.82f), 0.028f, 8, true);
    drawCylinderBetween(Vec3(1.12f, 0.30f, -2.82f), Vec3(1.12f, 13.30f, -2.82f), 0.028f, 8, true);
    setMat(0.10f, 0.12f, 0.14f, 35.0f, 0.30f, 0.32f, 0.35f);
    drawCylinderBetween(Vec3(0.72f, y + 0.92f, -2.74f), Vec3(0.72f, 13.42f, -2.74f), 0.016f, 6, true);

    // Platform floor.
    enableTexture(textures_[TEX_METAL]);
    setMat(0.58f, 0.66f, 0.74f, 46.0f, 0.45f, 0.50f, 0.54f);
    drawBox(x0, y - 0.08f, z0, x1, y, z1, 0.8f);
    disableTexture();

    // Railing posts + top/mid rails on three sides.
    setMat(0.92f, 0.71f, 0.15f, 52.0f, 0.55f, 0.45f, 0.22f);
    const float px[4] = { x0 + 0.03f, x1 - 0.03f, x0 + 0.03f, x1 - 0.03f };
    const float pz[4] = { z0 + 0.03f, z0 + 0.03f, z1 - 0.03f, z1 - 0.03f };
    for (int i = 0; i < 4; ++i) {
        drawCylinderBetween(Vec3(px[i], y, pz[i]), Vec3(px[i], y + 0.92f, pz[i]), 0.026f, 8, true);
    }
    drawCylinderBetween(Vec3(px[2], y + 0.92f, pz[2]), Vec3(px[3], y + 0.92f, pz[3]), 0.030f, 8, true);
    drawCylinderBetween(Vec3(px[0], y + 0.92f, pz[0]), Vec3(px[2], y + 0.92f, pz[2]), 0.030f, 8, true);
    drawCylinderBetween(Vec3(px[1], y + 0.92f, pz[1]), Vec3(px[3], y + 0.92f, pz[3]), 0.030f, 8, true);
    setMat(0.48f, 0.53f, 0.58f, 46.0f, 0.45f, 0.48f, 0.52f);
    drawCylinderBetween(Vec3(px[2], y + 0.48f, pz[2]), Vec3(px[3], y + 0.48f, pz[3]), 0.022f, 8, true);
    drawCylinderBetween(Vec3(px[0], y + 0.48f, pz[0]), Vec3(px[2], y + 0.48f, pz[2]), 0.022f, 8, true);

    // Small tool crate riding on the lift.
    setMat(0.82f, 0.38f, 0.12f, 40.0f, 0.40f, 0.28f, 0.20f);
    drawBox(0.50f, y, -2.90f, 0.92f, y + 0.30f, -2.60f, 1.0f);
    setMat(0.16f, 0.18f, 0.20f, 35.0f);
    drawBox(0.50f, y + 0.15f, -2.905f, 0.92f, y + 0.18f, -2.595f, 1.0f);
}

void LaunchPlatform::drawBeacon(float angle, float pulse)
{
    glPushMatrix();
    glTranslatef(BEACON_X, BEACON_Y, BEACON_Z);

    // Central hub.
    setMat(0.22f, 0.25f, 0.28f, 58.0f, 0.50f, 0.54f, 0.58f);
    drawCylinderY(0.0f, -0.02f, 0.0f, 0.105f, 0.090f, 0.09f, 16, 1, true);

    // Rotating pair of amber lenses (a horizontal glowing bar).
    glPushMatrix();
    glRotatef(angle, 0.0f, 1.0f, 0.0f);
    setEmissive(1.0f, 0.48f, 0.08f, 0.35f + 0.65f * pulse);
    drawCylinderBetween(Vec3(-0.25f, 0.11f, 0.0f), Vec3(0.25f, 0.11f, 0.0f), 0.082f, 18, true);
    setMat(0.12f, 0.13f, 0.15f, 55.0f, 0.45f, 0.48f, 0.50f);
    drawCylinderBetween(Vec3(-0.30f, 0.11f, 0.0f), Vec3(-0.25f, 0.11f, 0.0f), 0.096f, 18, true);
    drawCylinderBetween(Vec3(0.25f, 0.11f, 0.0f), Vec3(0.30f, 0.11f, 0.0f), 0.096f, 18, true);
    glPopMatrix();

    glPopMatrix();
}

void LaunchPlatform::drawSearchlight(float t)
{
    Vec3 p = searchlightPos();
    Vec3 d = searchlightDir(t);
    disableTexture();

    // Mast + base plate (drawn here because the pole is not part of the tower).
    setMat(0.16f, 0.19f, 0.22f, 44.0f, 0.42f, 0.45f, 0.48f);
    drawBox(-9.08f, 0.0f, -5.93f, -8.52f, 0.24f, -5.37f, 1.0f);
    setMat(0.40f, 0.45f, 0.50f, 52.0f, 0.50f, 0.54f, 0.58f);
    drawCylinderBetween(Vec3(-8.80f, 0.24f, -5.65f), Vec3(-8.80f, 6.10f, -5.65f), 0.085f, 12, true);
    // Guy braces from base to mast.
    drawCylinderBetween(Vec3(-9.02f, 0.24f, -5.88f), Vec3(-8.82f, 2.2f, -5.68f), 0.035f, 8, true);
    drawCylinderBetween(Vec3(-8.58f, 0.24f, -5.42f), Vec3(-8.78f, 2.2f, -5.62f), 0.035f, 8, true);
    drawBox(-8.95f, 6.08f, -5.80f, -8.65f, 6.20f, -5.50f, 1.0f);

    // Lamp housing aligned with the beam direction.
    setMat(0.17f, 0.20f, 0.23f, 68.0f, 0.58f, 0.62f, 0.66f);
    drawCylinderBetween(vsub(p, vmul(d, 0.32f)), vadd(p, vmul(d, 0.14f)), 0.235f, 20, true);
    // Back cooling ribs.
    setMat(0.30f, 0.34f, 0.38f, 55.0f, 0.45f, 0.48f, 0.52f);
    for (int i = 0; i < 3; ++i) {
        Vec3 c = vadd(p, vmul(d, -0.16f - 0.05f * i));
        drawCylinderBetween(vsub(c, vmul(d, 0.016f)), vadd(c, vmul(d, 0.016f)), 0.255f, 18, true);
    }
    // Glowing lens.
    setEmissive(0.55f, 0.92f, 1.0f, 0.95f);
    drawDiscFacing(vadd(p, vmul(d, 0.145f)), d, 0.195f, 24);
}

void LaunchPlatform::drawConsoleDynamic()
{
    // ---- Radar sweep + illuminated buttons on the slanted panel -----------
    glPushMatrix();
    pushConsolePanel();

    // Radar sweep lines (additive, unlit).
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glLineWidth(2.0f);
    float a = radarAngle_ * PI_F / 180.0f;
    float y = CONSOLE_SCREEN_Y + 0.006f;
    glBegin(GL_LINES);
    glColor4f(0.35f, 1.0f, 0.92f, 0.92f);
    glVertex3f(RADAR_CENTER_X, y, RADAR_CENTER_Z);
    glVertex3f(RADAR_CENTER_X + std::cos(a) * RADAR_RADIUS, y, RADAR_CENTER_Z - std::sin(a) * RADAR_RADIUS);
    glColor4f(0.25f, 0.90f, 0.85f, 0.30f);
    float a2 = a - 0.42f;
    glVertex3f(RADAR_CENTER_X, y, RADAR_CENTER_Z);
    glVertex3f(RADAR_CENTER_X + std::cos(a2) * RADAR_RADIUS, y, RADAR_CENTER_Z - std::sin(a2) * RADAR_RADIUS);
    glColor4f(0.25f, 0.90f, 0.85f, 0.15f);
    float a3 = a - 0.84f;
    glVertex3f(RADAR_CENTER_X, y, RADAR_CENTER_Z);
    glVertex3f(RADAR_CENTER_X + std::cos(a3) * RADAR_RADIUS, y, RADAR_CENTER_Z - std::sin(a3) * RADAR_RADIUS);
    glEnd();
    glLineWidth(1.0f);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);

    // Button grid: 3 x 3 rounded keypad; colours and blinking hint at state.
    // The centre key blinks faster while a countdown/flight is in progress.
    bool busy = animation_.isBusy();
    float slowBlink = 0.55f + 0.45f * std::sin(time_ * 4.0f);
    float fastBlink = 0.30f + 0.70f * (0.5f + 0.5f * std::sin(time_ * 14.0f));
    const float bx[3] = { 0.40f, 0.63f, 0.86f };
    const float bz[3] = { -0.15f, 0.02f, 0.19f };
    for (int ix = 0; ix < 3; ++ix) {
        for (int iz = 0; iz < 3; ++iz) {
            float r = 0.07f, g = 0.40f, b = 0.46f, k = 0.55f;
            if (ix == 0 && iz == 0) { r = 0.10f; g = 0.95f; b = 0.55f; k = 0.35f + 0.65f * slowBlink; }
            else if (ix == 1 && iz == 1) { r = 1.0f; g = 0.64f; b = 0.12f; k = busy ? fastBlink : 0.25f + 0.25f * slowBlink; }
            else if (ix == 2 && iz == 0) { r = 0.95f; g = 0.22f; b = 0.12f; k = busy ? 0.95f : 0.25f; }
            else if (ix == 2 && iz == 2) { r = 0.35f; g = 0.72f; b = 0.95f; k = 0.70f; }
            setEmissive(r, g, b, k);
            float x0 = bx[ix] - 0.070f, x1 = bx[ix] + 0.070f;
            float z0 = bz[iz] - 0.045f, z1 = bz[iz] + 0.045f;
            drawBox(x0, 0.020f, z0, x1, 0.060f, z1, 1.0f);
        }
    }
    setMat(0.10f, 0.12f, 0.14f, 40.0f);
    glPopMatrix();

    // ---- Launch lever ------------------------------------------------------
    glPushMatrix();
    glTranslatef(LEVER_X, LEVER_PIVOT_Y, LEVER_Z);
    float angle = -35.0f + 65.0f * animation_.getLever(); // -35 idle, +30 pulled
    glRotatef(angle, 1.0f, 0.0f, 0.0f);
    setMat(0.55f, 0.60f, 0.65f, 64.0f, 0.65f, 0.68f, 0.72f);
    drawCylinderBetween(Vec3(0.0f, -0.08f, 0.0f), Vec3(0.0f, 0.44f, 0.0f), 0.036f, 12, true);
    setMat(0.88f, 0.16f, 0.10f, 70.0f, 0.70f, 0.30f, 0.25f);
    drawSphere(0.0f, 0.47f, 0.0f, 0.095f, 16, 12);
    // Pivot hub across the pedestal top.
    setMat(0.28f, 0.32f, 0.36f, 55.0f, 0.50f, 0.54f, 0.58f);
    drawCylinderBetween(Vec3(-0.11f, 0.0f, 0.0f), Vec3(0.11f, 0.0f, 0.0f), 0.060f, 12, true);
    glPopMatrix();

    setMat(0.8f, 0.8f, 0.8f, 32.0f);
}

void LaunchPlatform::drawOxygenGauge()
{
    // Local +Z points toward the walkway (-Z in platform space) after the
    // 180-degree rotation about Y.
    glPushMatrix();
    glTranslatef(O2_GAUGE_X, O2_GAUGE_Y, 5.346f);
    glRotatef(180.0f, 0.0f, 1.0f, 0.0f);

    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glLineWidth(1.8f);

    // Dial ticks along a 240-degree arc (from 210 deg to -30 deg).
    glColor3f(0.10f, 0.12f, 0.13f);
    glBegin(GL_LINES);
    for (int i = 0; i <= 10; ++i) {
        float ang = (210.0f - 24.0f * i) * PI_F / 180.0f;
        float ca = std::cos(ang), sa = std::sin(ang);
        float r0 = (i % 5 == 0) ? 0.118f : 0.132f;
        glVertex3f(ca * r0, sa * r0, 0.002f);
        glVertex3f(ca * 0.154f, sa * 0.154f, 0.002f);
    }
    glEnd();

    // Needle: 0 -> 210 deg (low), 0.5 -> 90 deg (half), 1 -> -30 deg (full).
    float level = clampf(oxygenLevel_, 0.0f, 1.0f);
    float nAng = (210.0f - 240.0f * level) * PI_F / 180.0f;
    float nc = std::cos(nAng), ns = std::sin(nAng);
    if (refilling_) {
        float pulse = 0.5f + 0.5f * std::sin(time_ * 10.0f);
        glColor3f(0.05f, 0.55f + 0.25f * pulse, 0.62f);
    } else {
        glColor3f(0.78f, 0.15f, 0.08f);
    }
    glLineWidth(2.6f);
    glBegin(GL_LINES);
    glVertex3f(-nc * 0.025f, -ns * 0.025f, 0.004f);
    glVertex3f(nc * 0.132f, ns * 0.132f, 0.004f);
    glEnd();
    glLineWidth(1.0f);

    // Hub pin.
    glPointSize(6.0f);
    glColor3f(0.12f, 0.14f, 0.16f);
    glBegin(GL_POINTS);
    glVertex3f(0.0f, 0.0f, 0.006f);
    glEnd();
    glPointSize(1.0f);

    glEnable(GL_LIGHTING);
    glPopMatrix();
}

void LaunchPlatform::drawDynamicMechanisms()
{
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);

    float armOpen = animation_.getArmOpen();
    float clampOpen = animation_.getClampOpen();

    drawRetractingArm(armOpen);
    drawHoldDownClamps(clampOpen);
    drawServiceLift(time_);
    drawBeacon(beaconAngle_, beaconPulse(beaconAngle_));
    drawSearchlight(time_);
    drawConsoleDynamic();
    drawOxygenGauge();

    setMat(0.8f, 0.8f, 0.8f, 32.0f);
}

// ===========================================================================
// Transparent pass, light beams, bubbles, trajectory preview
// ===========================================================================
void LaunchPlatform::drawTransparentGlass(const Vec3& camLocal)
{
    (void)camLocal;
    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_LIGHTING_BIT |
                 GL_COLOR_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT | GL_LINE_BIT);
    glEnable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glShadeModel(GL_SMOOTH);

    // ---- Oxygen gauge glass (in front of the needle) -----------------------
    glPushMatrix();
    glTranslatef(O2_GAUGE_X, O2_GAUGE_Y, 5.340f);
    glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
    setGlassMat(0.55f, 0.80f, 0.88f, 0.16f);
    glBegin(GL_TRIANGLE_FAN);
    glNormal3f(0.0f, 0.0f, 1.0f);
    glVertex3f(0.0f, 0.0f, 0.010f);
    for (int i = 0; i <= 36; ++i) {
        float a = 2.0f * PI_F * static_cast<float>(i) / 36.0f;
        glVertex3f(0.166f * std::cos(a), 0.166f * std::sin(a), 0.010f);
    }
    glEnd();
    // Small highlight arc made of a thin bright line.
    glDisable(GL_LIGHTING);
    glLineWidth(2.0f);
    glColor4f(0.85f, 0.95f, 1.0f, 0.38f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 10; ++i) {
        float a = (40.0f + 55.0f * i / 10.0f) * PI_F / 180.0f;
        glVertex3f(0.135f * std::cos(a), 0.135f * std::sin(a), 0.012f);
    }
    glEnd();
    glLineWidth(1.0f);
    glEnable(GL_LIGHTING);
    glPopMatrix();

    // ---- Mask lenses on the bench ------------------------------------------
    for (int m = 0; m < 2; ++m) {
        glPushMatrix();
        glTranslatef(MASKS[m].x, -0.248f, MASKS[m].z);
        glRotatef(MASKS[m].yaw, 0.0f, 1.0f, 0.0f);
        setGlassMat(0.35f, 0.66f, 0.82f, 0.34f);
        glBegin(GL_QUADS);
        glNormal3f(0.0f, 1.0f, 0.0f);
        glVertex3f(-0.092f, 0.0f, -0.056f);
        glVertex3f(0.092f, 0.0f, -0.056f);
        glVertex3f(0.092f, 0.0f, 0.056f);
        glVertex3f(-0.092f, 0.0f, 0.056f);
        glEnd();
        glPopMatrix();
    }

    // ---- Diving helmet glass visor ------------------------------------------
    glPushMatrix();
    glTranslatef(HELMET_X, HELMET_Y, HELMET_Z + 0.022f);
    glScalef(0.94f, 0.94f, 0.64f);
    setGlassMat(0.42f, 0.72f, 0.88f, 0.24f);
    drawSphere(0.0f, 0.0f, 0.0f, 0.172f, 22, 14);
    glPopMatrix();

    // ---- Decorative glass sight-tube on the oxygen control box --------------
    glPushMatrix();
    glTranslatef(8.62f, 1.66f, 5.36f);
    glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
    setGlassMat(0.40f, 0.76f, 0.82f, 0.20f);
    drawCylinderBetween(Vec3(0.0f, -0.10f, -0.03f), Vec3(0.0f, 0.10f, -0.03f), 0.038f, 14, true);
    glPopMatrix();

    glPopAttrib();
}

// Additive translucent cone from apex along dir.  Alpha is strongest at the
// apex and fades to zero at the far end.
void drawBeamCone(const Vec3& apex, const Vec3& dir, float length, float endRadius,
                  float r, float g, float b, float alpha, int slices = 36)
{
    Vec3 n = vnorm(dir);
    Vec3 helper = (std::fabs(n.y) > 0.9f) ? Vec3(1.0f, 0.0f, 0.0f) : Vec3(0.0f, 1.0f, 0.0f);
    Vec3 right = vnorm(vcross(helper, n));
    Vec3 up = vnorm(vcross(n, right));
    Vec3 endC = vadd(apex, vmul(n, length));

    glBegin(GL_TRIANGLES);
    for (int i = 0; i < slices; ++i) {
        float a0 = 2.0f * PI_F * i / slices;
        float a1 = 2.0f * PI_F * (i + 1) / slices;
        Vec3 o0 = vadd(endC, vadd(vmul(right, endRadius * std::cos(a0)), vmul(up, endRadius * std::sin(a0))));
        Vec3 o1 = vadd(endC, vadd(vmul(right, endRadius * std::cos(a1)), vmul(up, endRadius * std::sin(a1))));
        glColor4f(r, g, b, alpha);
        glVertex3f(apex.x, apex.y, apex.z);
        glColor4f(r, g, b, alpha * 0.25f);
        glVertex3f(o0.x, o0.y, o0.z);
        glColor4f(r, g, b, alpha * 0.25f);
        glVertex3f(o1.x, o1.y, o1.z);
    }
    glEnd();

    // Small bright spherical halo right at the lamp (round from every angle).
    glColor4f(r, g, b, alpha * 2.2f);
    drawSphere(apex.x, apex.y, apex.z, 0.085f, 12, 8);
}

void LaunchPlatform::drawLightBeams(const Vec3& camLocal)
{
    (void)camLocal;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT |
                 GL_LIGHTING_BIT | GL_FOG_BIT | GL_POINT_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glDisable(GL_POINT_SMOOTH);

    // Pad floodlight: warm cone reaching down to the pad.
    Vec3 p1 = padFloodPos();
    Vec3 d1 = padFloodDir();
    drawBeamCone(vadd(p1, vmul(d1, 0.15f)), d1, 12.5f, 3.15f, 1.0f, 0.80f, 0.52f, 0.050f);

    // Dive wing floodlight: cyan cone toward the ladder and water.
    Vec3 p2 = diveFloodPos();
    Vec3 d2 = diveFloodDir();
    drawBeamCone(vadd(p2, vmul(d2, 0.15f)), d2, 9.5f, 2.55f, 0.45f, 0.84f, 1.0f, 0.055f);

    // Sweeping searchlight: longer, narrower cone.
    Vec3 p3 = searchlightPos();
    Vec3 d3 = searchlightDir(time_);
    drawBeamCone(vadd(p3, vmul(d3, 0.18f)), d3, 15.0f, 3.05f, 0.52f, 0.90f, 1.0f, 0.048f);

    // Engine glow halo while throttled up: a translucent additive sphere that
    // naturally grows on screen as the camera gets closer.
    float th = rocket_.getThrottle();
    if (th > 0.04f) {
        Vec3 g = rocket_.getEngineGlowPosition();
        float flick = 0.85f + 0.15f * std::sin(time_ * 43.0f);
        glColor4f(1.0f, 0.55f, 0.20f, 0.16f * th * flick);
        drawSphere(g.x, g.y - 0.15f, g.z, 0.62f + 0.30f * th, 16, 10);
        glColor4f(1.0f, 0.82f, 0.45f, 0.14f * th * flick);
        drawSphere(g.x, g.y - 0.05f, g.z, 0.36f + 0.18f * th, 14, 9);
    }

    glPopAttrib();
}

void LaunchPlatform::drawBubbles(const Vec3& camLocal)
{
    (void)camLocal;
    if (bubbles_.empty()) return;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT |
                 GL_LIGHTING_BIT | GL_FOG_BIT | GL_POINT_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); // additive: overlapping bubble halos glow
    glDepthMask(GL_FALSE);
    glShadeModel(GL_SMOOTH);

    for (std::size_t i = 0; i < bubbles_.size(); ++i) {
        const Bubble& b = bubbles_[i];
        float age = 1.0f - b.life / b.maxLife;
        // World-space radius (metres).  Oxygen bubbles are finer than the
        // ambient column that rises beside the diving ladder.
        float factor = (b.oxygen > 0.5f) ? 0.0066f : 0.0085f;
        float radius = b.size * factor * (0.65f + 0.85f * age);
        float alpha = (1.0f - age) * 0.52f;
        if (b.oxygen > 0.5f) glColor4f(0.72f, 0.93f, 1.0f, alpha);
        else                 glColor4f(0.42f, 0.78f, 0.95f, alpha * 0.80f);

        // Tiny low-poly spheres are always perfectly round and scale with
        // perspective, unlike pixel-sized point sprites.
        glPushMatrix();
        glTranslatef(b.pos.x, b.pos.y, b.pos.z);
        gluSphere(quadric(), radius, 10, 6);
        glPopMatrix();
    }
    glPopAttrib();
}

void LaunchPlatform::drawTrajectoryPreview()
{
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT |
                 GL_LIGHTING_BIT | GL_FOG_BIT | GL_POINT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glDisable(GL_POINT_SMOOTH);

    float pulse = 0.78f + 0.20f * std::sin(time_ * 5.0f);
    glPointSize(5.5f);
    glBegin(GL_POINTS);
    const int samples = 130;
    for (int i = 0; i <= samples; ++i) {
        float t = LaunchAnimation::FLIGHT_SECONDS * static_cast<float>(i) / samples;
        float x, y, z, tx, tz;
        LaunchAnimation::evaluateFlight(t, x, y, z, tx, tz);
        float fade = 1.0f - 0.50f * static_cast<float>(i) / samples;
        glColor4f(0.40f, 1.0f, 0.94f, pulse * fade);
        glVertex3f(x, LaunchAnimation::PAD_ROCKET_BASE_Y + y, z);
    }
    glEnd();
    glPointSize(1.0f);
    glPopAttrib();
}

// ===========================================================================
// Main render
// ===========================================================================
void LaunchPlatform::render(const Vec3& cameraWorldPos)
{
    if (!initialized_) return;

    glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_COLOR_BUFFER_BIT |
                 GL_DEPTH_BUFFER_BIT | GL_TEXTURE_BIT | GL_LINE_BIT | GL_POINT_BIT |
                 GL_POLYGON_BIT | GL_CURRENT_BIT | GL_FOG_BIT);
    glPushMatrix();
    glTranslatef(origin_.x, origin_.y, origin_.z);

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glShadeModel(GL_SMOOTH);

    setupLighting();

    Vec3 camLocal = toLocal(cameraWorldPos);

    // ---- 1. Static opaque geometry (display lists) ------------------------
    for (int i = 0; i < LIST_COUNT; ++i) {
        glCallList(listBase_ + i);
    }
    disableTexture();
    glEnable(GL_LIGHTING);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);

    // ---- 2. Dynamic opaque mechanisms --------------------------------------
    drawDynamicMechanisms();

    // ---- 3. Rocket (body + additive flame + exhaust bubbles) ---------------
    glPushMatrix();
    rocket_.draw(camLocal);
    glPopMatrix();

    // ---- 4. Transparent glass ----------------------------------------------
    drawTransparentGlass(camLocal);

    // ---- 5. Volumetric beams, trajectory hint, oxygen/ambient bubbles ------
    drawLightBeams(camLocal);
    if (showTrajectory_) drawTrajectoryPreview();
    drawBubbles(camLocal);

    // ---- 6. Restore caller state -------------------------------------------
    disableTexture();
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    setMat(0.8f, 0.8f, 0.8f, 32.0f);

    glPopMatrix();
    glPopAttrib();
}

} // namespace launch
