// =====================================================================
//   SOLAR SYSTEM INFINITY
// =====================================================================

#define _CRT_SECURE_NO_WARNINGS
#include <cstdlib>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <ctime>
#include <GL/glut.h>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#define SPF(buf, ...) snprintf(buf, sizeof(buf), __VA_ARGS__)

static const float PI = 3.14159265f, SUN_RADIUS = 1.5f;
static const int WINDOW_W = 1280, WINDOW_H = 800, PLANET_COUNT = 8;

// ===================== MATH / HELPERS =====================

struct Vec3 { float x, y, z; };
struct Col { float r, g, b; };

static Vec3 V3(float x, float y, float z) { Vec3 v = { x, y, z }; return v; }
static Vec3 operator+(Vec3 a, Vec3 b) { return V3(a.x + b.x, a.y + b.y, a.z + b.z); }
static Vec3 operator-(Vec3 a, Vec3 b) { return V3(a.x - b.x, a.y - b.y, a.z - b.z); }
static Vec3 operator*(Vec3 a, float s) { return V3(a.x * s, a.y * s, a.z * s); }
static float dot3(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float len3(Vec3 a) { return sqrtf(dot3(a, a)); }
static Vec3 norm3(Vec3 a) { float l = len3(a); if (l < 1e-6f) return V3(0, 1, 0); return a * (1.0f / l); }
static Vec3 cross3(Vec3 a, Vec3 b) { return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static Vec3 lerp3(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

static float fmn(float a, float b) { return a < b ? a : b; }
static float fmx(float a, float b) { return a > b ? a : b; }
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static float clamp01(float v) { return clampf(v, 0.0f, 1.0f); }
static float toRadians(float d) { return d * PI / 180.0f; }
static void wrap360(float& a) { if (a >= 360.0f) a -= 360.0f; if (a < 0.0f) a += 360.0f; }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static float smoothstepf(float a, float b, float x) {
    // Protect against accidental equal edges while preserving reversed-edge fades.
    if (fabsf(b - a) < 1e-6f) return (x < a) ? 0.0f : 1.0f;
    float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
static float easeInOut(float t) { t = clamp01(t); return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }
static float frand() { return (float)rand() / (float)RAND_MAX; }
static float frange(float a, float b) { return a + (b - a) * frand(); }

static Vec3 rotY(Vec3 p, float a) { float c = cosf(a), s = sinf(a); return V3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c); }
static Vec3 rotX(Vec3 p, float a) { float c = cosf(a), s = sinf(a); return V3(p.x, p.y * c - p.z * s, p.y * s + p.z * c); }
static Vec3 rotZ(Vec3 p, float a) { float c = cosf(a), s = sinf(a); return V3(p.x * c - p.y * s, p.x * s + p.y * c, p.z); }

static Vec3 randDir() { float z = frange(-1, 1), a = frange(0, 2 * PI), r = sqrtf(1 - z * z); return V3(r * cosf(a), z, r * sinf(a)); }

static Col Cc(float r, float g, float b) { Col c = { r, g, b }; return c; }
static Col mixC(Col a, Col b, float t) { return Cc(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t); }
static Col mulC(Col a, float s) { return Cc(a.r * s, a.g * s, a.b * s); }
static void outC(float* o, Col c) { o[0] = c.r; o[1] = c.g; o[2] = c.b; }

// ---- 3D value noise (sampled on the unit sphere => seamless textures) ----
static unsigned ihash(unsigned x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
static float hash3(int x, int y, int z, int s) {
    unsigned h = ihash((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^
        (unsigned)z * 83492791u ^ (unsigned)s * 2654435761u);
    return (float)(h & 0xFFFFFFu) / 16777216.0f;
}
static float noise3(float x, float y, float z) {
    float fx = floorf(x), fy = floorf(y), fz = floorf(z);
    int ix = (int)fx, iy = (int)fy, iz = (int)fz;
    float tx = x - fx, ty = y - fy, tz = z - fz;
    tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty); tz = tz * tz * (3 - 2 * tz);
    float a = lerpf(lerpf(hash3(ix, iy, iz, 0), hash3(ix + 1, iy, iz, 0), tx), lerpf(hash3(ix, iy + 1, iz, 0), hash3(ix + 1, iy + 1, iz, 0), tx), ty);
    float b = lerpf(lerpf(hash3(ix, iy, iz + 1, 0), hash3(ix + 1, iy, iz + 1, 0), tx), lerpf(hash3(ix, iy + 1, iz + 1, 0), hash3(ix + 1, iy + 1, iz + 1, 0), tx), ty);
    return lerpf(a, b, tz) * 2.0f - 1.0f;
}
static float fbm(float x, float y, float z, int oct) {
    float sum = 0, amp = 0.5f, norm = 0;
    for (int i = 0; i < oct; i++) {
        sum += amp * noise3(x, y, z); norm += amp;
        x = x * 2.03f + 17.3f; y = y * 2.03f + 5.1f; z = z * 2.03f + 11.7f;
        amp *= 0.5f;
    }
    return sum / norm;
}

// Cellular crater field: returns height offset (negative in bowls, positive on rims)
static float craterField(float x, float y, float z, float scale, int seed) {
    x *= scale; y *= scale; z *= scale;
    int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
    float sum = 0;
    for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int cx = ix + dx, cy = iy + dy, cz = iz + dz;
                if (hash3(cx, cy, cz, seed) > 0.55f) continue;
                float ddx = x - cx - hash3(cx, cy, cz, seed + 11), ddy = y - cy - hash3(cx, cy, cz, seed + 23), ddz = z - cz - hash3(cx, cy, cz, seed + 37);
                float h = hash3(cx, cy, cz, seed + 51), r = 0.10f + 0.32f * h * h;
                float d = sqrtf(ddx * ddx + ddy * ddy + ddz * ddz) / r, q = (d - 1.0f) / 0.13f;
                if (d < 1.6f) sum += -(1.0f - smoothstepf(0.0f, 0.92f, d)) * 0.7f + expf(-q * q) * 0.55f;   // bowl + rim
            }
    return sum;
}

// ===================== DATA =====================

struct Planet { const char* name; float distance, radius, orbitSpeed, rotationSpeed, color[3]; const char* info; float axialTilt, angle, rotation; };

static Planet planets[PLANET_COUNT] = {
    { "Mercury", 3.0f, 0.25f, 4.15f, 2.0f,{ 0.65f, 0.62f, 0.55f },
     "Smallest planet and closest to the Sun. Its surface is covered with craters and swings from scorching days to freezing nights.", 0.03f, 40.0f, 0 },
    { "Venus", 4.5f, 0.38f, 1.62f, -1.5f,{ 0.95f, 0.68f, 0.28f },
     "The hottest planet. A thick carbon dioxide atmosphere traps heat, and it spins backwards compared with most planets.", 177.4f, 200.0f, 0 },
    { "Earth", 6.2f, 0.42f, 1.0f, 5.0f,{ 0.15f, 0.42f, 0.95f },
     "Our home planet and the only known world with life. About 71 percent of its surface is covered with liquid water.", 23.4f, 0.0f, 0 },
    { "Mars", 8.0f, 0.32f, 0.53f, 4.0f,{ 0.85f, 0.25f, 0.12f },
     "The Red Planet. Home to Olympus Mons, the tallest volcano in the Solar System, and a prime target for exploration.", 25.2f, 120.0f, 0 },
    { "Jupiter", 11.0f, 0.90f, 0.084f, 8.0f,{ 0.82f, 0.62f, 0.43f },
     "The largest planet. Its Great Red Spot is a storm wider than Earth that has raged for centuries.", 3.1f, 300.0f, 0 },
    { "Saturn", 14.0f, 0.78f, 0.034f, 7.0f,{ 0.90f, 0.78f, 0.52f },
     "A gas giant famous for its spectacular rings made of ice and rock. It is less dense than water.", 26.7f, 60.0f, 0 },
    { "Uranus", 17.0f, 0.58f, 0.012f, 5.0f,{ 0.40f, 0.82f, 0.85f },
     "An ice giant that rolls around the Sun on its side, tilted almost 98 degrees.", 97.8f, 240.0f, 0 },
    { "Neptune", 20.0f, 0.55f, 0.006f, 5.0f,{ 0.20f, 0.30f, 0.90f },
     "The most distant planet. A deep blue ice giant with the fastest winds in the Solar System.", 28.3f, 150.0f, 0 }
};

struct PlanetInfo { const char* type; float au; const char* diameter, * mass, * gravity, * temp, * atmos, * moons, * day, * year; float speedKms; };

static PlanetInfo pinfo[PLANET_COUNT] = {
    { "Terrestrial planet", 0.39f, "4,879 km", "3.30e23 kg", "3.7 m/s2", "167 C", "Almost none", "0", "58.6 Earth days", "88 days", 47.4f },
    { "Terrestrial planet", 0.72f, "12,104 km", "4.87e24 kg", "8.9 m/s2", "464 C", "CO2 (96%)", "0", "243 days (retro)", "225 days", 35.0f },
    { "Terrestrial planet", 1.00f, "12,756 km", "5.97e24 kg", "9.8 m/s2", "15 C", "N2 78%, O2 21%", "1", "23h 56m", "365.25 days", 29.8f },
    { "Terrestrial planet", 1.52f, "6,792 km", "6.42e23 kg", "3.7 m/s2", "-65 C", "Thin CO2", "2", "24h 37m", "687 days", 24.1f },
    { "Gas giant", 5.20f, "142,984 km", "1.90e27 kg", "23.1 m/s2", "-110 C", "H2 90%, He 10%", "95+", "9h 56m", "11.9 years", 13.1f },
    { "Gas giant", 9.58f, "120,536 km", "5.68e26 kg", "9.0 m/s2", "-140 C", "H2, He", "270+", "10h 33m", "29.4 years", 9.7f },
    { "Ice giant", 19.2f, "51,118 km", "8.68e25 kg", "8.7 m/s2", "-195 C", "H2, He, CH4", "28+", "17h 14m (retro)", "84 years", 6.8f },
    { "Ice giant", 30.1f, "49,528 km", "1.02e26 kg", "11.0 m/s2", "-200 C", "H2, He, CH4", "16", "16h 6m", "164.8 years", 5.4f }
};

enum {
    T_MERCURY, T_VENUS, T_EARTH, T_EARTH_CLOUD, T_MARS, T_JUPITER, T_SATURN, T_URANUS, T_NEPTUNE,
    T_MOON, T_IO, T_EUROPA, T_GANYMEDE, T_CALLISTO, T_TITAN, T_ENCELADUS, T_TRITON, T_TITANIA,
    T_SUN, T_RING_SATURN, T_RING_URANUS, T_GLOW, T_RAYS, T_CITY, T_NEBULA, T_COUNT
};

// Planet index -> texture slot (the Earth cloud layer sits between Earth and Mars).
static const int planetTex[PLANET_COUNT] = { T_MERCURY, T_VENUS, T_EARTH, T_MARS, T_JUPITER, T_SATURN, T_URANUS, T_NEPTUNE };

static GLuint tex[T_COUNT];
static GLUquadric* quadric = NULL;
static Vec3 planetPositions[PLANET_COUNT];

// ---- Moons ----------------------------------------------------------
// rock = irregular rock instead of a sphere; equatorial = orbits in the planet's tilted equator plane
struct Moon { const char* name; int parent; float dist, radius, speed, incl, angle; int texId; float col[3]; bool rock, equatorial; };
static Moon moons[] = {
    { "Moon",      2, 0.85f, 0.12f,  95.0f, 5.1f,   0.0f, T_MOON,{ 0.7f, 0.7f, 0.7f },    false, false },
    { "Phobos",    3, 0.55f, 0.05f, 260.0f, 1.0f,   0.0f, -1,{ 0.45f, 0.40f, 0.36f }, true,  true },
    { "Deimos",    3, 0.85f, 0.04f, 110.0f, 2.0f,  60.0f, -1,{ 0.50f, 0.45f, 0.40f }, true,  true },
    { "Io",        4, 1.45f, 0.09f, 150.0f, 0.5f,   0.0f, T_IO,{ 1, 1, 1 },             false, true },
    { "Europa",    4, 1.85f, 0.08f,  95.0f, 0.5f, 100.0f, T_EUROPA,{ 1, 1, 1 },             false, true },
    { "Ganymede",  4, 2.35f, 0.13f,  55.0f, 0.2f, 200.0f, T_GANYMEDE,{ 1, 1, 1 },             false, true },
    { "Callisto",  4, 2.95f, 0.11f,  30.0f, 0.3f, 300.0f, T_CALLISTO,{ 1, 1, 1 },             false, true },
    { "Enceladus", 5, 2.45f, 0.05f,  70.0f, 0.0f,  40.0f, T_ENCELADUS,{ 1, 1, 1 },             false, true },
    { "Titan",     5, 3.20f, 0.13f,  32.0f, 0.0f, 150.0f, T_TITAN,{ 1, 1, 1 },             false, true },
    { "Titania",   6, 1.30f, 0.07f,  45.0f, 0.0f,   0.0f, T_TITANIA,{ 1, 1, 1 },             false, true },
    { "Triton",    7, 1.20f, 0.08f, -45.0f, 20.0f, 90.0f, T_TRITON,{ 1, 1, 1 },             false, true }
};
static const int MOON_COUNT = sizeof(moons) / sizeof(moons[0]);
static Vec3 moonWorld[16];

// ---- Particles --------------------------------------------------------
struct Particle { Vec3 p, v; float life, maxLife, size; int kind; };
static const int SUN_PART_MAX = 700, COMET_PART_MAX = 900;
static Particle sunPart[SUN_PART_MAX];
static void emitParticle(Particle* pool, int n, Vec3 p, Vec3 v, float life, float size, int kind) {
    for (int i = 0; i < n; i++)
        if (pool[i].life <= 0) { Particle q = { p, v, life, life, size, kind }; pool[i] = q; return; }
}
static void updateParticles(Particle* pool, int n, float dt, float drag) {
    for (int i = 0; i < n; i++) {
        if (pool[i].life <= 0) continue;
        pool[i].life -= dt;
        pool[i].p = pool[i].p + pool[i].v * dt;
        pool[i].v = pool[i].v * fmx(0.0f, 1.0f - drag * dt);
    }
}

// ---- Solar flares ------------------------------------------------------
struct Flare { float lat1, lon1, lat2, lon2, height, age, life; bool burst; };
static const int FLARE_COUNT = 7;
static Flare flares[FLARE_COUNT];
static float sunRot = 0.0f, sunTime = 0.0f, sunTexTimer = 0.0f, sunSpawnAcc = 0.0f;

static Vec3 latLonDir(float lat, float lon) { return V3(cosf(lat) * cosf(lon), sinf(lat), cosf(lat) * sinf(lon)); }

static void respawnFlare(Flare& f, bool randomAge) {
    f.lat1 = frange(-0.8f, 0.8f); f.lon1 = frange(0, 2 * PI);
    f.lat2 = f.lat1 + frange(-0.2f, 0.2f); f.lon2 = f.lon1 + frange(0.25f, 0.7f) * (frand() < 0.5f ? -1.0f : 1.0f);
    f.height = frange(0.4f, 1.3f); f.life = frange(4.0f, 9.0f); f.age = randomAge ? frange(0, f.life) : 0.0f; f.burst = false;
}

// ---- Asteroids ----------------------------------------------------------
struct Asteroid { float r, angle, speed, y, size, rot, rotSpeed, ax, ay, az, shade; int rock; };
static const int ASTEROID_COUNT = 1300;
static Asteroid asteroids[ASTEROID_COUNT];
static GLuint rockList[3];
static const float BELT_CENTER = 9.6f;

// Outer-system dwarf planet and Kuiper-belt population (visual scale is compressed).
struct DwarfBody { const char* name; float orbit, radius, angle, speed, spin; };
static DwarfBody pluto = { "Pluto", 23.5f, 0.19f, 215.0f, 0.0022f, 0.0f };
static const int KUIPER_COUNT = 520;
struct KuiperObject { float orbit, angle, y, size, shade, speed; };
static KuiperObject kuiper[KUIPER_COUNT];
static const float KUIPER_INNER = 22.0f, KUIPER_OUTER = 27.0f;

// ---- Comets ----------------------------------------------------------------
struct Comet { const char* name; float a, e, incl, omega, node, M, n; Vec3 pos; float r, activity, acc[2]; Particle parts[COMET_PART_MAX]; };
static Comet comets[2] = {
    { "Comet Halley", 15.0f, 0.86f, 0.30f, 1.0f, 0.5f, 10.0f, 60.0f,{ 0, 0, 0 }, 0, 0,{ 0, 0 },{} },
    { "Comet Encke",   7.5f, 0.65f, 0.60f, 2.4f, 2.0f, 200.0f, 60.0f,{ 0, 0, 0 }, 0, 0,{ 0, 0 },{} }
};

static GLuint starList = 0;   // starfield display list

// ===================== GLOBAL APPLICATION STATE =====================

static int windowWidth = WINDOW_W, windowHeight = WINDOW_H;
static float simulationSpeed = 1.0f, simYears = 0.0f, uiTime = 0.0f;
static bool paused = false, showOrbits = true, showLabels = true, showStars = true, showAtmosphere = true,
showMoons = true, showAsteroids = true, showComets = true, showHelp = false;
static bool reverseTime = false, showCityLights = true, showWelcome = true, firstRun = true, showClock = true;
static bool quitConfirm = false, screenshotPending = false;
static int startY = 2026, startM = 1, startD = 1;  // calendar date when the program starts
static int selectedPlanet = -1;                    // -1 = Sun
static int followIndex = -1;                       // camera focus: -1 = Sun / overview
static int previousTime = 0, fpsFrames = 0;
static float fps = 60.0f, fpsTimer = 0.0f;

// ---- Camera -----------------------------------------------------------------
static float goalYaw = 0.0f, goalPitch = 0.55f, goalDist = 68.0f;
static float curYaw = 0.0f, curPitch = 0.55f, curDist = 68.0f;
static bool freeCam = false;
static Vec3 freePos = { 0, 10, 30 }, freeVel = { 0, 0, 0 };
static float freeYaw = 0.0f, freePitch = -0.3f;
static Vec3 renderEye = { 0, 15, 30 }, renderLook = { 0, 0, 0 };
static Vec3 fromEye = { 0, 0, 0 }, fromLook = { 0, 0, 0 };
static float transT = 1.0f, transDur = 1.2f;
static bool keyDown[256], arrowDown[4];            // arrowDown index = key - GLUT_KEY_LEFT
static bool shiftDown = false, cinematicTour = false, sunExploreView = false;
static bool cinematicHUD = true;                   // clean cinematic layout is the default
static bool infoPanelVisible = true;               // I hides the right-side profile panel
static float tourTimer = 0.0f;
static int tourTarget = 0;

// cached matrices (for picking and label projection)
static GLdouble gModel[16], gProj[16];
static GLint gView[4];
static Vec3 camR = { 1, 0, 0 }, camU = { 0, 1, 0 };

// ---- UI --------------------------------------------------------------------------
static int mouseX = 0, mouseY = 0;                 // y measured from bottom
static int pressX = 0, pressY = 0, lastX = 0, lastY = 0, dragButton = 0;
static bool dragging = false, dragMoved = false, sliderDragging = false;
static int lastClickTime = 0, lastClickX = 0, lastClickY = 0;
static float panelAnim = 1.0f, animPanelH = 486.0f, animDist = 0.0f, animSpeed = 0.0f, labelFade = 1.0f;
static char toastText[96] = ""; static float toastTimer = 0.0f;

enum {
    A_PAUSE, A_REVERSE, A_ORBITS, A_LABELS, A_STARS, A_ATMOS, A_MOONS, A_ASTEROIDS,
    A_COMETS, A_CITY, A_FREECAM, A_TOUR, A_RESET, A_PHOTO, A_HELP, A_CONTROLS,
    A_SLOWER, A_FASTER, A_COUNT
};              // the first 16 form the control-panel grid
static const int GRID_COUNT = 16, DOCK_COUNT = 4;
static const int dockActions[DOCK_COUNT] = { A_HELP, A_TOUR, A_PHOTO, A_CONTROLS };
static float btnHover[A_COUNT], dockHover[DOCK_COUNT];

// forward declarations
static void focusOn(int idx); static void selectIdx(int idx); static void resetOverview(); static void toggleFreeCam();
static void setToast(const char* msg); static void doAction(int id); static void drawClock(); static void drawHoverCard();
static void saveSettings(); static void rotateCamera(float dx, float dy); static void showLoading(const char* what, float frac);

// ===================== TEXTURE GENERATION =====================

typedef void (*TexFunc)(float x, float y, float z, float u, float v, float t, float* o);

// Sends RGB(A) pixels to texture 'id' (mipmapped or not).
static void uploadTexture(int id, int W, int H, const unsigned char* px, bool alpha, bool mip) {
    glBindTexture(GL_TEXTURE_2D, tex[id]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, alpha ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    GLenum fmt = alpha ? GL_RGBA : GL_RGB;
    if (mip) gluBuild2DMipmaps(GL_TEXTURE_2D, alpha ? 4 : 3, W, H, fmt, GL_UNSIGNED_BYTE, px);
    else glTexImage2D(GL_TEXTURE_2D, 0, alpha ? 4 : 3, W, H, 0, fmt, GL_UNSIGNED_BYTE, px);
}
// Paints a W x H equirectangular texture by calling fn for every pixel's point on the unit sphere.
static void buildTexture(int id, int W, int H, TexFunc fn, bool alpha, bool mip) {
    int ch = alpha ? 4 : 3;
    unsigned char* px = (unsigned char*)malloc((size_t)W * H * ch);
    if (px == NULL) { fprintf(stderr, "Out of memory for texture %d.\n", id); return; }
    for (int y = 0; y < H; y++) {
        float v = (y + 0.5f) / H, lat = (v - 0.5f) * PI, cl = cosf(lat), Y = sinf(lat);
        for (int x = 0; x < W; x++) {
            float u = (x + 0.5f) / W, lon = u * 2.0f * PI, o[4] = { 0, 0, 0, 1 };
            fn(cl * cosf(lon), Y, cl * sinf(lon), u, v, 0.0f, o);
            for (int c = 0; c < ch; c++) px[((size_t)y * W + x) * ch + c] = (unsigned char)(clamp01(o[c]) * 255.0f);
        }
    }
    uploadTexture(id, W, H, px, alpha, mip);
    free(px);
}

// Optional real-map override: a 24-bit uncompressed BMP in assets/textures replaces the
// procedural texture. Missing files keep the procedural version, so a clean copy still runs.
static unsigned rd32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }
static bool loadBmpTexture(int id, const char* path, bool grayscaleAsAlpha) {
    FILE* fp = fopen(path, "rb");
    if (!fp) return false;
    unsigned char hd[54];
    int w = 0, h = 0, ch = grayscaleAsAlpha ? 4 : 3;
    bool ok = fread(hd, 1, 54, fp) == 54 && hd[0] == 'B' && hd[1] == 'M';
    if (ok) { w = (int)rd32(hd + 18); h = abs((int)rd32(hd + 22)); }
    bool topDown = ok && (int)rd32(hd + 22) < 0;
    ok = ok && w > 0 && w <= 8192 && h > 0 && h <= 4096 && hd[28] == 24 && rd32(hd + 30) == 0 && fseek(fp, (long)rd32(hd + 10), SEEK_SET) == 0;
    long pad = (4 - (w * 3) % 4) % 4;                  // each BMP row is padded to a multiple of 4 bytes
    unsigned char* px = ok ? (unsigned char*)malloc((size_t)w * h * ch) : NULL;
    for (int y = 0; ok && px && y < h; y++) {
        for (int x = 0; ok && x < w; x++) {
            unsigned char bgr[3];                         // one pixel, stored as blue, green, red
            ok = fread(bgr, 1, 3, fp) == 3;
            unsigned char* d = px + ((size_t)(topDown ? h - 1 - y : y) * w + x) * ch;
            if (grayscaleAsAlpha) { d[0] = 245; d[1] = 249; d[2] = 255; d[3] = (unsigned char)((bgr[2] * 30 + bgr[1] * 59 + bgr[0] * 11) / 100); }
            else { d[0] = bgr[2]; d[1] = bgr[1]; d[2] = bgr[0]; }
        }
        ok = ok && fseek(fp, pad, SEEK_CUR) == 0;
    }
    fclose(fp);
    ok = ok && px;
    if (ok) { uploadTexture(id, w, h, px, grayscaleAsAlpha, true); printf("Loaded planetary map: %s\n", path); }
    free(px);
    return ok;
}
static void loadExternalTextureOverrides() {
    static const char* names[9] = { "mercury", "venus", "earth", "earth_clouds", "mars", "jupiter", "saturn", "uranus", "neptune" };
    char path[64];
    for (int i = 0; i < 9; i++) { SPF(path, "assets/textures/%s.bmp", names[i]); loadBmpTexture(T_MERCURY + i, path, i == T_EARTH_CLOUD); }
}

// ---------------------------- planets ----------------------------------
struct BodyParams { Col base, dark, light; float ns, cA, cB, maria; };
static BodyParams gBody;
static void setBody(Col base, Col dark, Col light, float ns, float cA, float cB, float maria) {
    gBody.base = base; gBody.dark = dark; gBody.light = light;
    gBody.ns = ns; gBody.cA = cA; gBody.cB = cB; gBody.maria = maria;
}

// Generic cratered rocky/icy body (Mercury, Moon, Callisto, ...)
static void texBody(float x, float y, float z, float u, float v, float t, float* o) {
    float h = fbm(x * gBody.ns, y * gBody.ns, z * gBody.ns, 5) * 0.5f + 0.5f;
    Col c = mixC(gBody.dark, gBody.base, smoothstepf(0.25f, 0.75f, h));
    c = mixC(c, gBody.light, smoothstepf(0.7f, 0.95f, h) * 0.5f);
    if (gBody.maria > 0.0f) {
        float m = fbm(x * 1.3f + 4.4f, y * 1.3f, z * 1.3f + 9.1f, 3) * 1.8f;
        c = mixC(c, mulC(gBody.dark, 0.6f), smoothstepf(0.05f, 0.35f, m) * gBody.maria);
    }
    float cr = 0;
    if (gBody.cA > 0) cr += craterField(x, y, z, 3.5f, 1) * gBody.cA;
    if (gBody.cB > 0) cr += craterField(x, y, z, 9.0f, 2) * gBody.cB;
    if (gBody.cB > 0) cr += craterField(x, y, z, 21.0f, 3) * gBody.cB * 0.6f;
    c = mulC(c, clampf(1.0f + cr * 0.55f, 0.35f, 1.6f));
    outC(o, c);
}

static void texVenus(float x, float y, float z, float u, float v, float t, float* o) {
    float w1 = fbm(x * 2.8f, y * 4.2f, z * 2.8f, 4);
    float warp = fbm(x * 5.0f + w1 * 1.4f, y * 7.0f + w1 * 0.6f, z * 5.0f - w1, 4);
    float stream = sinf(y * 34.0f + warp * 7.0f + sinf(atan2f(z, x) * 3.0f) * 1.3f);
    float sw = warp * 0.72f + stream * 0.28f;
    Col c = mixC(Cc(0.62f, 0.39f, 0.18f), Cc(0.98f, 0.88f, 0.63f), clamp01(sw * 0.62f + 0.48f));
    float wisps = smoothstepf(0.28f, 0.72f, fbm(x * 12.0f, y * 19.0f, z * 12.0f, 3));
    c = mixC(c, Cc(1.0f, 0.95f, 0.80f), wisps * 0.24f);
    c = mixC(c, Cc(0.98f, 0.92f, 0.75f), smoothstepf(0.7f, 1.0f, fabsf(y)) * 0.42f);
    outC(o, c);
}

static void texEarth(float x, float y, float z, float u, float v, float t, float* o) {
    float e = fbm(x * 1.7f + 3.1f, y * 1.7f + 1.3f, z * 1.7f + 7.7f, 6) * 1.6f;
    float lat = fabsf(y);
    Col c;
    if (e < 0.2f) {
        float d = 0.2f - e;
        c = mixC(Cc(0.12f, 0.45f, 0.65f), Cc(0.01f, 0.06f, 0.27f), smoothstepf(0.0f, 0.7f, d));
    }
    else {
        float h = e - 0.2f;
        float m = fbm(x * 3.0f + 11.0f, y * 3.0f + 2.0f, z * 3.0f + 5.0f, 4) * 1.5f;
        Col low = mixC(Cc(0.14f, 0.36f, 0.09f), Cc(0.40f, 0.46f, 0.20f), clamp01(0.5f - m));
        float des = smoothstepf(0.15f, 0.5f, m) * (1.0f - smoothstepf(0.45f, 0.75f, lat));
        c = mixC(low, Cc(0.76f, 0.63f, 0.40f), des);
        c = mixC(Cc(0.82f, 0.77f, 0.56f), c, smoothstepf(0.0f, 0.04f, h));
        c = mixC(c, Cc(0.42f, 0.37f, 0.33f), smoothstepf(0.35f, 0.6f, h));
        c = mixC(c, Cc(0.95f, 0.96f, 0.98f), smoothstepf(0.65f, 0.9f, h));
    }
    float iceEdge = 0.86f + fbm(x * 4, y * 4, z * 4, 3) * 0.07f;
    c = mixC(c, Cc(0.93f, 0.95f, 0.98f), smoothstepf(iceEdge, iceEdge + 0.03f, lat));
    float cl = fbm(x * 2.6f + 9.2f, y * 3.4f, z * 2.6f + 4.4f, 5) * 1.6f;
    c = mixC(c, Cc(1, 1, 1), smoothstepf(0.12f, 0.6f, cl) * 0.8f);
    outC(o, c);
}

static void texMars(float x, float y, float z, float u, float v, float t, float* o) {
    float b = fbm(x * 2.5f, y * 2.5f, z * 2.5f, 5) * 0.5f + 0.5f;
    Col c = mixC(Cc(0.45f, 0.17f, 0.08f), Cc(0.80f, 0.42f, 0.22f), smoothstepf(0.25f, 0.75f, b));
    float a = fbm(x * 1.2f + 7.0f, y * 1.2f, z * 1.2f, 4) * 1.5f;
    c = mixC(c, Cc(0.28f, 0.13f, 0.09f), smoothstepf(0.1f, 0.4f, a) * 0.8f);
    // Valles Marineris-like scar
    float lat = asinf(clampf(y, -1, 1));
    float lon = atan2f(z, x); if (lon < 0) lon += 2 * PI;
    float sc = expf(-powf((lat + 0.12f + sinf(lon * 3) * 0.02f) / 0.035f, 2.0f)) * smoothstepf(3.9f, 4.3f, lon) * smoothstepf(5.6f, 5.2f, lon);
    c = mixC(c, Cc(0.22f, 0.09f, 0.06f), sc * 0.9f);
    // Olympus Mons: broad volcanic shield with a darker caldera and bright rim.
    float dLon = lon - 3.95f; if (dLon > PI) dLon -= 2.0f * PI; if (dLon < -PI) dLon += 2.0f * PI;
    float volcano = (dLon * cosf(0.32f)) * (dLon * cosf(0.32f)) + (lat - 0.32f) * (lat - 0.32f) * 1.8f;
    float shield = 1.0f - smoothstepf(0.018f, 0.11f, volcano);
    float caldera = 1.0f - smoothstepf(0.0015f, 0.009f, volcano);
    float rim = expf(-powf((sqrtf(fmx(0.0f, volcano)) - 0.035f) / 0.009f, 2.0f));
    c = mixC(c, Cc(0.88f, 0.48f, 0.27f), shield * 0.42f);
    c = mixC(c, Cc(0.32f, 0.15f, 0.10f), caldera * 0.55f);
    c = mixC(c, Cc(0.96f, 0.68f, 0.43f), rim * 0.48f);
    float cr = craterField(x, y, z, 4.0f, 5) * 0.8f + craterField(x, y, z, 11.0f, 6) * 0.6f;
    c = mulC(c, clampf(1.0f + cr * 0.5f, 0.4f, 1.5f));
    float cap = 0.9f + fbm(x * 5, y * 5, z * 5, 3) * 0.05f;
    c = mixC(c, Cc(0.95f, 0.93f, 0.92f), smoothstepf(cap, cap + 0.02f, fabsf(y)));
    outC(o, c);
}

static void texJupiter(float x, float y, float z, float u, float v, float t, float* o) {
    float turb = fbm(x * 5.0f, y * 1.5f, z * 5.0f, 4);
    float b = sinf(y * 20.0f + turb * 3.5f) * 0.55f + sinf(y * 34.0f + 1.3f + turb * 2.5f) * 0.3f + sinf(y * 9.0f) * 0.35f;
    b = clamp01(b * 0.5f + 0.5f);
    Col c = mixC(Cc(0.55f, 0.33f, 0.20f), Cc(0.93f, 0.84f, 0.70f), b);
    float st = fbm(x * 14.0f, y * 60.0f, z * 14.0f, 3);
    c = mulC(c, 1.0f + st * 0.18f);
    c = mixC(c, Cc(0.45f, 0.30f, 0.22f), smoothstepf(0.72f, 1.0f, fabsf(y)) * 0.7f);
    // Great Red Spot
    float latA = asinf(clampf(y, -1, 1));
    float du = u - 0.30f; if (du > 0.5f) du -= 1.0f; if (du < -0.5f) du += 1.0f;
    float dx = du * 2.0f * PI * cosf(latA), dy = latA + 0.38f;
    float ex = dx / 0.34f, ey = dy / 0.17f;
    float e = ex * ex + ey * ey;
    if (e < 2.2f) {
        float ang = atan2f(ey, ex);
        float sw = sinf(ang * 2.0f + e * 5.0f + turb * 3.0f) * 0.5f + 0.5f;
        Col red = mixC(Cc(0.62f, 0.17f, 0.09f), Cc(0.88f, 0.42f, 0.25f), sw * 0.6f);
        c = mixC(c, red, smoothstepf(1.05f, 0.55f, e));
        float halo = smoothstepf(1.0f, 1.3f, e) * smoothstepf(2.2f, 1.5f, e);
        c = mixC(c, Cc(0.95f, 0.90f, 0.82f), halo * 0.45f);
    }
    // small white ovals
    float du2 = u - 0.75f; if (du2 > 0.5f) du2 -= 1.0f; if (du2 < -0.5f) du2 += 1.0f;
    float e2 = powf(du2 * 2.0f * PI * cosf(latA) / 0.10f, 2.0f) + powf((latA - 0.42f) / 0.05f, 2.0f);
    c = mixC(c, Cc(0.96f, 0.93f, 0.88f), smoothstepf(1.0f, 0.4f, e2) * 0.8f);
    outC(o, c);
}

static void texSaturn(float x, float y, float z, float u, float v, float t, float* o) {
    float turb = fbm(x * 4.0f, y * 1.2f, z * 4.0f, 4);
    float b = sinf(y * 26.0f + turb * 2.5f) * 0.5f + sinf(y * 11.0f + 0.7f) * 0.5f;
    b = clamp01(b * 0.5f + 0.5f);
    Col c = mixC(Cc(0.74f, 0.62f, 0.40f), Cc(0.95f, 0.88f, 0.68f), b);
    float fine = fbm(x * 18.0f, y * 76.0f, z * 18.0f, 4);
    c = mulC(c, 1.0f + fine * 0.15f);
    // Subtle north-polar hexagonal jet, stylized as a restrained latitude band.
    float polarJet = expf(-powf((y - 0.88f) / 0.035f, 2.0f));
    float hexWave = 0.5f + 0.5f * cosf(6.0f * atan2f(z, x));
    c = mixC(c, Cc(0.76f, 0.69f, 0.53f), polarJet * (0.20f + 0.24f * hexWave));
    c = mixC(c, Cc(0.62f, 0.62f, 0.60f), smoothstepf(0.8f, 1.0f, fabsf(y)) * 0.30f);
    outC(o, c);
}

static void texUranus(float x, float y, float z, float u, float v, float t, float* o) {
    Col c = mulC(Cc(0.55f, 0.82f, 0.88f), 1.0f + sinf(y * 14.0f) * 0.03f + fbm(x * 3, y * 8, z * 3, 3) * 0.04f);
    c = mixC(c, Cc(0.72f, 0.93f, 0.96f), smoothstepf(0.45f, 1.0f, fabsf(y)) * 0.4f);
    outC(o, c);
}

static void texNeptune(float x, float y, float z, float u, float v, float t, float* o) {
    float turb = fbm(x * 4.0f, y * 1.5f, z * 4.0f, 4);
    float b = sinf(y * 15.0f + turb * 2.0f) * 0.5f + 0.5f;
    Col c = mixC(Cc(0.10f, 0.20f, 0.72f), Cc(0.20f, 0.38f, 0.92f), b * 0.7f);
    c = mulC(c, 1.0f + fbm(x * 6, y * 20, z * 6, 3) * 0.12f);
    // Great Dark Spot
    float latA = asinf(clampf(y, -1, 1));
    float du = u - 0.55f; if (du > 0.5f) du -= 1.0f; if (du < -0.5f) du += 1.0f;
    float e = powf(du * 2.0f * PI * cosf(latA) / 0.30f, 2.0f) + powf((latA + 0.35f) / 0.15f, 2.0f);
    c = mixC(c, Cc(0.04f, 0.08f, 0.40f), smoothstepf(1.0f, 0.5f, e) * 0.9f);
    // bright cirrus streaks
    float s = fbm(x * 7.0f, y * 28.0f, z * 7.0f, 3);
    c = mixC(c, Cc(0.90f, 0.95f, 1.0f), smoothstepf(0.28f, 0.5f, s) * 0.55f);
    outC(o, c);
}

// Earth cloud layer: bright, broken cloud bands with transparent ocean gaps.
static void texEarthClouds(float x, float y, float z, float u, float v, float t, float* o) {
    float broad = fbm(x * 5.0f + 2.0f, y * 10.0f, z * 5.0f + 7.0f, 4);
    float fine = fbm(x * 17.0f, y * 25.0f + 3.0f, z * 17.0f, 3);
    float bands = sinf(y * 38.0f + broad * 5.0f + sinf(u * 18.0f) * 0.7f);
    float cloud = broad * 0.52f + fine * 0.22f + bands * 0.16f;
    float alpha = smoothstepf(0.12f, 0.42f, cloud) * 0.68f;
    // Leave broad clear regions so continents and oceans remain visible.
    alpha *= 0.72f + 0.28f * smoothstepf(-0.15f, 0.45f, fine);
    float silver = 0.90f + 0.10f * clamp01(fine * 0.5f + 0.5f);
    o[0] = silver * 0.91f; o[1] = silver * 0.96f; o[2] = silver; o[3] = clamp01(alpha);
}

// Earth night side: city lights follow the same continents as texEarth.
static void texCityLights(float x, float y, float z, float u, float v, float t, float* o) {
    float e = fbm(x * 1.7f + 3.1f, y * 1.7f + 1.3f, z * 1.7f + 7.7f, 6) * 1.6f;
    float land = smoothstepf(0.20f, 0.24f, e) * (1.0f - smoothstepf(0.62f, 0.75f, fabsf(y)));
    float mountains = 1.0f - smoothstepf(0.55f, 0.75f, e - 0.2f);
    float region = smoothstepf(0.05f, 0.45f, fbm(x * 3.5f + 1.0f, y * 3.5f, z * 3.5f - 2.0f, 3));
    float towns = smoothstepf(0.25f, 0.65f, fbm(x * 38.0f, y * 38.0f, z * 38.0f, 2));
    float coast = expf(-powf((e - 0.24f) / 0.05f, 2.0f));      // coasts are busier
    float a = land * mountains * (region * 0.8f + coast * 0.6f) * (0.25f + towns);
    o[0] = 1.0f; o[1] = 0.80f; o[2] = 0.48f; o[3] = clamp01(a * 1.25f);
}

// Soft wispy cloud sprite used for the background nebulae.
static void texNebula(float x, float y, float z, float u, float v, float t, float* o) {
    float dx = u - 0.5f, dy = v - 0.5f;
    float r = 2.0f * sqrtf(dx * dx + dy * dy);
    float n = fbm(u * 4.0f, v * 4.0f, 3.7f, 5) * 0.5f + 0.5f;
    float wisps = fbm(u * 9.0f + n * 2.0f, v * 9.0f, 8.1f, 4) * 0.5f + 0.5f;
    float a = powf(clamp01(1.0f - r), 1.6f) * smoothstepf(0.35f, 0.85f, n * 0.7f + wisps * 0.5f);
    o[0] = 1; o[1] = 1; o[2] = 1; o[3] = clamp01(a);
}

// ---------------------------- moons ------------------------------------
static void texIo(float x, float y, float z, float u, float v, float t, float* o) {
    float n = fbm(x * 3, y * 3, z * 3, 4) * 0.5f + 0.5f;
    Col c = mixC(Cc(0.90f, 0.80f, 0.30f), Cc(0.86f, 0.46f, 0.12f), n);
    float s = noise3(x * 9.0f + 3.0f, y * 9.0f, z * 9.0f);
    c = mixC(c, Cc(0.12f, 0.08f, 0.06f), smoothstepf(0.5f, 0.75f, s));
    c = mixC(c, Cc(0.65f, 0.15f, 0.08f), smoothstepf(0.35f, 0.5f, s) * 0.5f);
    outC(o, c);
}
static void texEuropa(float x, float y, float z, float u, float v, float t, float* o) {
    Col c = mixC(Cc(0.82f, 0.80f, 0.74f), Cc(0.93f, 0.92f, 0.88f), fbm(x * 4, y * 4, z * 4, 3) * 0.5f + 0.5f);
    float r1 = 1.0f - fabsf(noise3(x * 5.0f, y * 5.0f, z * 5.0f));
    float r2 = 1.0f - fabsf(noise3(x * 11.0f + 3.0f, y * 11.0f, z * 11.0f));
    float cr = powf(r1, 14.0f) + powf(r2, 18.0f) * 0.7f;
    c = mixC(c, Cc(0.55f, 0.34f, 0.22f), clamp01(cr * 1.3f));
    outC(o, c);
}
static void texTitan(float x, float y, float z, float u, float v, float t, float* o) {
    outC(o, mixC(Cc(0.78f, 0.48f, 0.16f), Cc(0.90f, 0.62f, 0.26f), fbm(x * 3, y * 6, z * 3, 3) * 0.5f + 0.5f));
}

// ---------------------------- sun --------------------------------------
static const int SUN_TEX_W = 256, SUN_TEX_H = 128;
static unsigned char sunPixels[SUN_TEX_W * SUN_TEX_H * 3];

static void sunPixel(float x, float y, float z, float t, float* o) {
    static const float spotLat[5] = { 0.25f, -0.30f, 0.12f, -0.15f, 0.40f };
    static const float spotLon[5] = { 0.8f, 2.4f, 4.0f, 5.2f, 3.2f };
    static const float spotSize[5] = { 0.09f, 0.07f, 0.05f, 0.06f, 0.04f };
    float g = fbm(x * 9.0f + t * 0.25f, y * 9.0f + t * 0.18f, z * 9.0f - t * 0.20f, 3);   // granulation
    float big = fbm(x * 2.5f + t * 0.05f, y * 2.5f, z * 2.5f - t * 0.04f, 2);
    float lane = 1.0f - fabsf(noise3(x * 14.0f + t * 0.3f, y * 14.0f, z * 14.0f + t * 0.2f));
    float val = 0.62f + g * 0.9f + big * 0.35f + lane * lane * lane * 0.18f;
    Col c = mixC(mixC(Cc(0.80f, 0.22f, 0.02f), Cc(1.0f, 0.58f, 0.08f), clamp01((val - 0.35f) / 0.35f)), Cc(1.0f, 0.90f, 0.48f), clamp01((val - 0.70f) / 0.35f));
    for (int i = 0; i < 5; i++) {                         // sunspots: dark umbra inside a penumbra
        Vec3 d = latLonDir(spotLat[i], spotLon[i]);
        float dist = sqrtf(fmx(0.0f, 2.0f - 2.0f * (x * d.x + y * d.y + z * d.z))), s = spotSize[i] * (1.0f + 0.15f * sinf(t * 0.3f + i));
        if (dist < s * 2.0f) c = mixC(mulC(c, 1.0f - smoothstepf(s * 2.0f, s * 1.0f, dist) * 0.45f), Cc(0.10f, 0.03f, 0.01f), smoothstepf(s * 0.9f, s * 0.5f, dist) * 0.9f);
    }
    outC(o, c);
}

static void updateSunTexture(float t) {
    for (int y = 0; y < SUN_TEX_H; y++) {
        float lat = ((y + 0.5f) / SUN_TEX_H - 0.5f) * PI, cl = cosf(lat), Y = sinf(lat);
        for (int x = 0; x < SUN_TEX_W; x++) {
            float lon = (x + 0.5f) / SUN_TEX_W * 2.0f * PI, o[3];
            sunPixel(cl * cosf(lon), Y, cl * sinf(lon), t, o);
            for (int c = 0; c < 3; c++) sunPixels[(y * SUN_TEX_W + x) * 3 + c] = (unsigned char)(clamp01(o[c]) * 255.0f);
        }
    }
    glBindTexture(GL_TEXTURE_2D, tex[T_SUN]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, SUN_TEX_W, SUN_TEX_H, GL_RGB, GL_UNSIGNED_BYTE, sunPixels);
}

// ---------------------------- sprites / rings --------------------------
static void texGlow(float x, float y, float z, float u, float v, float t, float* o) {
    float k = fmx(0.0f, 1.0f - 2.0f * sqrtf((u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f)));
    o[0] = 1.0f; o[1] = 0.85f + 0.15f * k; o[2] = 0.6f + 0.4f * k; o[3] = powf(k, 2.4f);
}
static void texRays(float x, float y, float z, float u, float v, float t, float* o) {
    float dx = u - 0.5f, dy = v - 0.5f, r = 2.0f * sqrtf(dx * dx + dy * dy), ang = atan2f(dy, dx);
    float ray = powf(clamp01(fbm(cosf(ang) * 5.0f, sinf(ang) * 5.0f, r * 0.8f, 4) * 1.6f + 0.5f), 2.5f);
    o[0] = 1.0f; o[1] = 0.88f; o[2] = 0.65f; o[3] = r >= 1.0f ? 0.0f : ray * powf(1.0f - r, 1.5f) * smoothstepf(0.05f, 0.2f, r);
}
static void texRingSaturn(float x, float y, float z, float u, float v, float t, float* o) {
    // ring zones from inside out: D, C, B, Cassini Division, A inner edge, A, Encke-like gap, F region, outside
    static const float edge[9] = { 0.16f, 0.29f, 0.61f, 0.625f, 0.68f, 0.91f, 0.935f, 0.975f, 2.0f };
    static const float dens[9] = { 0.08f, 0.34f, 0.96f, 0.035f, 0.52f, 0.82f, 0.10f, 0.32f, 0.015f };
    int z9 = 0; while (u >= edge[z9]) z9++;
    float n = noise3(u * 90.0f, 1.3f, 0.5f) * 0.5f + 0.5f, n2 = noise3(u * 260.0f, 3.1f, 2.2f) * 0.5f + 0.5f;
    outC(o, mixC(Cc(0.60f, 0.50f, 0.38f), Cc(0.93f, 0.85f, 0.69f), n));
    float fineGaps = 1.0f - 0.24f * expf(-powf((u - 0.43f) / 0.006f, 2.0f)) - 0.18f * expf(-powf((u - 0.73f) / 0.004f, 2.0f));
    o[3] = clamp01(dens[z9] * fineGaps * (0.62f + 0.38f * n2));
}
static void texRingUranus(float x, float y, float z, float u, float v, float t, float* o) {
    float a = 0.03f;
    static const float lines[5] = { 0.18f, 0.35f, 0.52f, 0.72f, 0.90f };
    for (int i = 0; i < 5; i++) a += expf(-powf((u - lines[i]) / 0.012f, 2.0f)) * 0.5f;
    o[0] = 0.62f; o[1] = 0.72f; o[2] = 0.75f; o[3] = clamp01(a);
}

struct TexJob { const char* name; int id, w, h; TexFunc fn; bool alpha; float body[13]; };
static void createTextures() {
    glGenTextures(T_COUNT, tex);
    // body = base rgb, dark rgb, light rgb, noise scale, big craters, small craters, maria (used by texBody)
    static const TexJob jobs[] = {
        { "Mercury", T_MERCURY, 1024, 512, texBody, false,{ 0.52f, 0.48f, 0.44f, 0.28f, 0.26f, 0.24f, 0.74f, 0.70f, 0.64f, 4.0f, 1.0f, 1.0f, 0.0f } },
        { "Venus", T_VENUS, 1024, 512, texVenus, false,{ 0 } },
        { "Earth surface", T_EARTH, 1024, 512, texEarth, false,{ 0 } },
        { "Earth cloud systems", T_EARTH_CLOUD, 1024, 512, texEarthClouds, true,{ 0 } },
        { "Earth city lights", T_CITY, 1024, 512, texCityLights, true,{ 0 } },
        { "Mars", T_MARS, 1024, 512, texMars, false,{ 0 } },
        { "Jupiter", T_JUPITER, 1024, 512, texJupiter, false,{ 0 } },
        { "Saturn", T_SATURN, 1024, 512, texSaturn, false,{ 0 } },
        { "Uranus", T_URANUS, 1024, 512, texUranus, false,{ 0 } },
        { "Neptune", T_NEPTUNE, 1024, 512, texNeptune, false,{ 0 } },
        { "Moon", T_MOON, 512, 256, texBody, false,{ 0.62f, 0.62f, 0.60f, 0.30f, 0.30f, 0.30f, 0.84f, 0.84f, 0.82f, 4.0f, 1.0f, 0.9f, 0.85f } },
        { "Io", T_IO, 256, 128, texIo, false,{ 0 } },
        { "Europa", T_EUROPA, 256, 128, texEuropa, false,{ 0 } },
        { "Ganymede", T_GANYMEDE, 256, 128, texBody, false,{ 0.46f, 0.43f, 0.39f, 0.25f, 0.23f, 0.21f, 0.70f, 0.68f, 0.64f, 5.0f, 0.8f, 0.8f, 0.7f } },
        { "Callisto", T_CALLISTO, 256, 128, texBody, false,{ 0.34f, 0.30f, 0.26f, 0.20f, 0.18f, 0.16f, 0.55f, 0.52f, 0.48f, 5.0f, 1.2f, 1.2f, 0.0f } },
        { "Titan", T_TITAN, 256, 128, texTitan, false,{ 0 } },
        { "Enceladus", T_ENCELADUS, 256, 128, texBody, false,{ 0.90f, 0.93f, 0.96f, 0.72f, 0.78f, 0.84f, 1.0f, 1.0f, 1.0f, 5.0f, 0.3f, 0.3f, 0.0f } },
        { "Triton", T_TRITON, 256, 128, texBody, false,{ 0.78f, 0.72f, 0.70f, 0.55f, 0.48f, 0.48f, 0.92f, 0.88f, 0.86f, 4.0f, 0.4f, 0.4f, 0.4f } },
        { "Titania", T_TITANIA, 256, 128, texBody, false,{ 0.50f, 0.49f, 0.47f, 0.30f, 0.29f, 0.28f, 0.70f, 0.68f, 0.66f, 5.0f, 0.9f, 0.9f, 0.0f } },
        { "Nebulae and glow", T_NEBULA, 256, 256, texNebula, true,{ 0 } },
        { NULL, T_GLOW, 256, 256, texGlow, true,{ 0 } },
        { NULL, T_RAYS, 512, 512, texRays, true,{ 0 } },
        { NULL, T_RING_SATURN, 1024, 2, texRingSaturn, true,{ 0 } },
        { NULL, T_RING_URANUS, 512, 2, texRingUranus, true,{ 0 } } };
    const int n = sizeof(jobs) / sizeof(jobs[0]);
    for (int i = 0; i < n; i++) {
        const TexJob& j = jobs[i];
        const float* b = j.body;
        if (j.name) showLoading(j.name, (float)i / n);
        if (j.fn == texBody) setBody(Cc(b[0], b[1], b[2]), Cc(b[3], b[4], b[5]), Cc(b[6], b[7], b[8]), b[9], b[10], b[11], b[12]);
        buildTexture(j.id, j.w, j.h, j.fn, j.alpha, j.id < T_SUN || j.id == T_CITY);   // mipmaps for planet maps only
    }
    showLoading("Sun", 0.98f);                              // the Sun is repainted while running
    glBindTexture(GL_TEXTURE_2D, tex[T_SUN]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, 3, SUN_TEX_W, SUN_TEX_H, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
    updateSunTexture(0.0f);
    glBindTexture(GL_TEXTURE_2D, 0);
}

// ===================== PROCEDURAL ROCKS =====================

// A lumpy, stretched sphere: point (i, j) of a slices x stacks grid.
static Vec3 rockPoint(int i, int j, int slices, int stacks, int seed) {
    float lon = 2.0f * PI * (float)(i % slices) / slices, lat = -PI * 0.5f + PI * (float)j / stacks, s = (float)seed;
    float cx = cosf(lat) * cosf(lon), cy = sinf(lat), cz = cosf(lat) * sinf(lon);
    float r = 1.0f + 0.30f * noise3(cx * 1.7f + s * 3.1f, cy * 1.7f + s * 1.3f, cz * 1.7f + s * 2.3f) + 0.10f * noise3(cx * 4.0f + s, cy * 4.0f, cz * 4.0f);
    return V3(r * cx * 1.2f, r * cy * 0.8f, r * cz);
}
static void buildRock(GLuint list, int seed) {
    const int SL = 10, ST = 6;
    glNewList(list, GL_COMPILE);
    glBegin(GL_TRIANGLES);
    for (int j = 0; j < ST; j++)
        for (int i = 0; i < SL; i++) {                    // each grid cell = two flat-shaded triangles
            Vec3 a = rockPoint(i, j, SL, ST, seed), b = rockPoint(i + 1, j, SL, ST, seed);
            Vec3 c = rockPoint(i + 1, j + 1, SL, ST, seed), d = rockPoint(i, j + 1, SL, ST, seed);
            Vec3 tri[2][3] = { { a, b, c },{ a, c, d } };
            for (int k = 0; k < 2; k++) {
                Vec3 n = cross3(tri[k][1] - tri[k][0], tri[k][2] - tri[k][0]);
                if (len3(n) < 1e-6f) continue;
                n = norm3(n);
                glNormal3f(n.x, n.y, n.z);
                for (int v = 0; v < 3; v++) glVertex3f(tri[k][v].x, tri[k][v].y, tri[k][v].z);
            }
        }
    glEnd();
    glEndList();
}

// ===================== STARFIELD =====================
struct Nebula { Vec3 dir; float size, rot, r, g, b, a; };
static const int NEBULA_COUNT = 8;
static Nebula nebulae[NEBULA_COUNT];

static void buildStars() {
    static const float tint[4][3] = { { 0.45f, 0.30f, 0.85f },{ 0.20f, 0.45f, 0.90f },{ 0.85f, 0.30f, 0.45f },{ 0.25f, 0.70f, 0.75f } };
    for (int i = 0; i < NEBULA_COUNT; i++) {
        Vec3 d = randDir(); d.y *= 0.35f;           // mostly near the galactic band
        const float* c = tint[i % 4];
        Nebula n = { norm3(rotX(norm3(d), 1.05f)), frange(70.0f, 150.0f), frange(0.0f, 2.0f * PI), c[0], c[1], c[2], frange(0.10f, 0.20f) };
        nebulae[i] = n;
    }
    starList = glGenLists(1);
    glNewList(starList, GL_COMPILE);
    for (int pass = 0; pass < 2; pass++) {          // many small stars, then a few bright ones
        glPointSize(pass == 0 ? 1.4f : 2.8f);
        glBegin(GL_POINTS);
        for (int i = 0; i < (pass == 0 ? 2600 : 260); i++) {
            Vec3 d = randDir();
            if (frand() < 0.4f) { d.y *= 0.15f; d = norm3(rotX(d, 1.05f)); }   // a "milky way" band
            float k = frand(), br = 0.35f + 0.65f * frand();
            if (k < 0.25f) glColor3f(br * 0.80f, br * 0.88f, br);          // blue-white
            else if (k < 0.75f) glColor3f(br, br, br * 0.95f);             // white
            else if (k < 0.92f) glColor3f(br, br * 0.92f, br * 0.70f);     // yellow
            else glColor3f(br, br * 0.65f, br * 0.45f);                    // orange
            glVertex3f(d.x * 450.0f, d.y * 450.0f, d.z * 450.0f);
        }
        glEnd();
    }
    glEndList();
}

// ===================== LIGHTING =====================
static void setupLighting() {   // the Sun is a point light at the origin
    GLfloat pos[] = { 0, 0, 0, 1 }, amb[] = { 0.018f, 0.020f, 0.030f, 1 }, dif[] = { 1.0f, 0.97f, 0.90f, 1 };
    GLfloat spe[] = { 0.32f, 0.32f, 0.36f, 1 }, gam[] = { 0.05f, 0.05f, 0.06f, 1 }, matSpec[] = { 0.22f, 0.24f, 0.30f, 1.0f };
    glEnable(GL_LIGHTING); glEnable(GL_LIGHT0);
    glLightfv(GL_LIGHT0, GL_POSITION, pos); glLightfv(GL_LIGHT0, GL_AMBIENT, amb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);  glLightfv(GL_LIGHT0, GL_SPECULAR, spe);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, gam);
    glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, GL_TRUE); glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
    glEnable(GL_COLOR_MATERIAL); glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, matSpec); glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 24.0f);
}

// ===================== SCENE DRAWING =====================
// Unlit, blended effects (glows, lines, shells): dst = GL_ONE adds light, GL_ONE_MINUS_SRC_ALPHA mixes.
static void beginFX(GLenum dst, bool depthWrite) { glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, dst); glDepthMask(depthWrite ? GL_TRUE : GL_FALSE); }
static void endFX() { glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_LIGHTING); }
static void bindTex(int id) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex[id]); }
static void unbindTex() { glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D); }

static void drawTexturedSphere(int texId, float radius, int sl, int st) {
    bindTex(texId);
    glColor3f(1, 1, 1);
    glPushMatrix();
    glRotatef(-90, 1, 0, 0);          // gluSphere poles lie on Z -> align with Y
    gluSphere(quadric, radius, sl, st);
    glPopMatrix();
    unbindTex();
}

// Orbit line: a circle in the XZ plane built from cos / sin.
static void drawCircleXZ(float r, int seg) {
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < seg; i++) { float a = 2.0f * PI * i / seg; glVertex3f(r * cosf(a), 0, r * sinf(a)); }
    glEnd();
}

static void drawOrbits() {
    beginFX(GL_ONE_MINUS_SRC_ALPHA, true);
    for (int i = 0; i < PLANET_COUNT; i++) {
        bool sel = (i == selectedPlanet) || (i == followIndex);
        if (sel) glColor4f(0.4f, 0.8f, 1.0f, 0.85f); else glColor4f(0.25f, 0.35f, 0.60f, 0.45f);
        glLineWidth(sel ? 2.0f : 1.0f);
        drawCircleXZ(planets[i].distance, 200);
    }
    glLineWidth(1.0f);
    glColor4f(0.35f, 0.75f, 0.85f, 0.30f);
    for (int c = 0; c < 2 && showComets; c++) {     // comet ellipses
        Comet& cm = comets[c];
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < 160; i++) {
            float E = 2.0f * PI * i / 160.0f;
            Vec3 p = V3(cm.a * (cosf(E) - cm.e), 0, -cm.a * sqrtf(1 - cm.e * cm.e) * sinf(E));
            p = rotY(rotX(rotY(p, cm.omega), cm.incl), cm.node);
            glVertex3f(p.x, p.y, p.z);
        }
        glEnd();
    }
    endFX();
}

// Fading trail behind each planet (an arc, as in Section 8). Drawn even when the
// orbit lines are hidden, and always behind the planet's direction of motion.
static void drawTrails() {
    beginFX(GL_ONE_MINUS_SRC_ALPHA, true);
    glLineWidth(3.0f);
    for (int i = 0; i < PLANET_COUNT; i++) {
        float r = planets[i].distance;
        glBegin(GL_LINE_STRIP);
        for (int k = 0; k <= 30; k++) {
            float a = toRadians(planets[i].angle - (reverseTime ? -1.0f : 1.0f) * 50.0f * k / 30.0f);
            glColor4f(planets[i].color[0], planets[i].color[1], planets[i].color[2], 0.85f * (1.0f - k / 30.0f));
            glVertex3f(r * cosf(a), 0, -r * sinf(a));
        }
        glEnd();
    }
    glLineWidth(1.0f);
    endFX();
}

static void drawSunBody() {
    glDisable(GL_LIGHTING);
    glPushMatrix(); glRotatef(sunRot, 0, 1, 0); drawTexturedSphere(T_SUN, SUN_RADIUS, 64, 48); glPopMatrix();
    glEnable(GL_LIGHTING);
}

// Unit-sphere grid shared by the per-vertex atmosphere shader below.
static const int ATM_SL = 56, ATM_ST = 36;
static Vec3 atmGrid[ATM_ST + 1][ATM_SL + 1];
static void buildAtmosphereGrid() {
    for (int j = 0; j <= ATM_ST; j++)
        for (int i = 0; i <= ATM_SL; i++) atmGrid[j][i] = latLonDir(-PI * 0.5f + PI * j / ATM_ST, 2.0f * PI * i / ATM_SL);
}
// Limb glow: brighter toward the edge of the disc (Fresnel-like) and only on the
// sunlit half. Drawn in world space around 'c' with the modelview at world origin.
static void drawAtmosphere(Vec3 c, float radius, float r, float g, float b, float strength) {
    if (!showAtmosphere) return;
    beginFX(GL_ONE, false);
    Vec3 L = norm3(V3(0, 0, 0) - c);
    for (int j = 0; j < ATM_ST; j++) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= ATM_SL; i++)
            for (int k = 0; k < 2; k++) {
                Vec3 n = atmGrid[j + k][i], p = c + n * (radius * 1.06f);
                float rim = powf(1.0f - fabsf(dot3(n, norm3(renderEye - p))), 2.6f);
                glColor4f(r, g, b, rim * smoothstepf(-0.25f, 0.45f, dot3(n, L)) * strength);
                glVertex3f(p.x, p.y, p.z);
            }
        glEnd();
    }
    endFX();
}

// lightLocal: direction toward the Sun in the ring's own (tilted) frame.
// The planet casts a soft shadow across the ring on its night side.
static void drawRing(float R, float inner, float outer, int texId, Vec3 lightLocal) {
    beginFX(GL_ONE_MINUS_SRC_ALPHA, false);
    bindTex(texId);
    Vec3 L = norm3(lightLocal);
    float faceLight = 0.55f + 0.45f * sqrtf(fabsf(L.y));   // rings glow less when lit edge-on
    for (int k = 0; k < 12; k++) {
        glBegin(GL_QUAD_STRIP);
        for (int i = 0; i <= 180; i++) {
            float a = 2.0f * PI * i / 180;
            for (int e = 0; e < 2; e++) {
                float t = (float)(k + e) / 12, rr = (inner + (outer - inner) * t) * R, shade = 1.0f;
                Vec3 p = V3(rr * cosf(a), 0, rr * sinf(a));
                float along = dot3(p, L);
                if (along < 0.0f) shade = lerpf(0.10f, 1.0f, smoothstepf(R * 0.93f, R * 1.04f, sqrtf(fmx(0.0f, dot3(p, p) - along * along))));
                glColor4f(shade * faceLight, shade * faceLight, shade * faceLight, 1.0f);
                glTexCoord2f(t, 0.0f);
                glVertex3f(p.x, p.y, p.z);
            }
        }
        glEnd();
    }
    unbindTex();
    endFX();
}

static Vec3 moonLocal(const Moon& m) {
    float a = toRadians(m.angle);
    Vec3 p = rotX(V3(m.dist * cosf(a), 0, -m.dist * sinf(a)), toRadians(m.incl));
    return m.equatorial ? rotZ(p, toRadians(planets[m.parent].axialTilt)) : p;
}

// Moons are children of their planet: the planet's transform is already on the stack.
static void drawMoonsOf(int planet, bool equatorialPhase) {
    for (int k = 0; k < MOON_COUNT; k++) {
        Moon& m = moons[k];
        if (m.parent != planet || m.equatorial != equatorialPhase) continue;
        if (showOrbits && (planet == selectedPlanet || planet == followIndex)) {
            beginFX(GL_ONE_MINUS_SRC_ALPHA, true);
            glColor4f(0.6f, 0.75f, 0.9f, 0.25f);
            glPushMatrix(); glRotatef(m.incl, 1, 0, 0); drawCircleXZ(m.dist, 64); glPopMatrix();
            endFX();
        }
        glPushMatrix();
        glRotatef(m.incl, 1, 0, 0);
        glRotatef(m.angle, 0, 1, 0);       // frame turns with the orbit -> tidally locked
        glTranslatef(m.dist, 0, 0);
        if (m.rock) { glColor3f(m.col[0], m.col[1], m.col[2]); glScalef(m.radius, m.radius, m.radius); glCallList(rockList[k % 3]); }
        else drawTexturedSphere(m.texId, m.radius, 32, 24);
        glPopMatrix();
    }
}

// Earth's translucent cloud shell turns a little slower than the ground. Lighting
// stays on so the clouds darken on the night side together with the surface.
static void drawEarthCloudLayer(float radius, float rotation) {
    beginFX(GL_ONE_MINUS_SRC_ALPHA, false);
    glEnable(GL_LIGHTING);
    bindTex(T_EARTH_CLOUD);
    glColor4f(1.0f, 1.0f, 1.0f, 0.82f);
    glPushMatrix(); glRotatef(-90.0f, 1, 0, 0); glRotatef(rotation * 0.78f, 0, 1, 0); gluSphere(quadric, radius * 1.012f, 72, 48); glPopMatrix();
    unbindTex();
    endFX();
}

// City lights: an additive shell lit by a second light that shines from the night
// side, so the lights fade in exactly where sunlight fades out.
static void drawCityLights(int i, float radius, float rotation) {
    if (!showCityLights) return;
    Vec3 away = norm3(planetPositions[i]);            // direction away from the Sun
    GLfloat dir[] = { away.x, away.y, away.z, 0.0f }, dif[] = { 1.6f, 1.6f, 1.6f, 1.0f }, zero[] = { 0, 0, 0, 1 };
    glPushMatrix(); glLoadMatrixd(gModel); glLightfv(GL_LIGHT1, GL_POSITION, dir); glPopMatrix();   // world frame
    glLightfv(GL_LIGHT1, GL_DIFFUSE, dif); glLightfv(GL_LIGHT1, GL_AMBIENT, zero); glLightfv(GL_LIGHT1, GL_SPECULAR, zero);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, zero); glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, zero);
    glDisable(GL_LIGHT0); glEnable(GL_LIGHT1);
    beginFX(GL_ONE, false);
    glEnable(GL_LIGHTING);
    bindTex(T_CITY);
    glColor4f(1.0f, 0.85f, 0.6f, 1.0f);
    glPushMatrix(); glRotatef(rotation, 0, 1, 0); glRotatef(-90.0f, 1, 0, 0); gluSphere(quadric, radius * 1.002f, 72, 48); glPopMatrix();
    unbindTex();
    endFX();
    glDisable(GL_LIGHT1);
    glPushMatrix(); glLoadMatrixd(gModel); setupLighting(); glPopMatrix();   // Sun light back at the world origin
}

static void drawPlanet(int i) {
    Planet& p = planets[i];
    glPushMatrix();
    glTranslatef(planetPositions[i].x, planetPositions[i].y, planetPositions[i].z);
    if (showMoons) drawMoonsOf(i, false);
    glRotatef(p.axialTilt, 0, 0, 1);
    if (showMoons) drawMoonsOf(i, true);
    bool closeDetail = (followIndex == i && !freeCam);
    glPushMatrix();
    glRotatef(p.rotation, 0, 1, 0);
    drawTexturedSphere(planetTex[i], p.radius, closeDetail ? 112 : 72, closeDetail ? 80 : 52);
    glPopMatrix();
    if (i == 2) { drawCityLights(i, p.radius, p.rotation); drawEarthCloudLayer(p.radius, p.rotation); }
    Vec3 sunLocal = rotZ(norm3(V3(0, 0, 0) - planetPositions[i]), -toRadians(p.axialTilt));
    if (i == 5) drawRing(p.radius, 1.25f, 2.30f, T_RING_SATURN, sunLocal);
    if (i == 6) drawRing(p.radius, 1.55f, 1.95f, T_RING_URANUS, sunLocal);
    glPopMatrix();
    // Body-specific atmospheres: dense Venus envelope, blue Earth rim, thin Mars haze, ice-giant scattering.
    static const float atm[PLANET_COUNT][4] = {
        { 0, 0, 0, 0 },{ 1.0f, 0.72f, 0.34f, 0.85f },{ 0.30f, 0.60f, 1.0f, 1.0f },{ 0.90f, 0.45f, 0.25f, 0.45f },
        { 0.88f, 0.66f, 0.42f, 0.45f },{ 0.88f, 0.76f, 0.55f, 0.45f },{ 0.45f, 0.85f, 0.95f, 0.7f },{ 0.30f, 0.50f, 1.0f, 0.8f } };
    if (atm[i][3] > 0.0f) drawAtmosphere(planetPositions[i], p.radius, atm[i][0], atm[i][1], atm[i][2], atm[i][3]);
}

static void drawAsteroids() {
    glEnable(GL_LIGHTING);
    for (int i = 0; i < ASTEROID_COUNT; i++) {
        Asteroid& a = asteroids[i];
        float ang = toRadians(a.angle);
        glPushMatrix();
        glTranslatef(a.r * cosf(ang), a.y, -a.r * sinf(ang));
        glRotatef(a.rot, a.ax, a.ay, a.az);
        glScalef(a.size, a.size, a.size);
        glColor3f(a.shade, a.shade * 0.92f, a.shade * 0.82f);
        glCallList(rockList[a.rock]);
        glPopMatrix();
    }
}

static void drawCometBodies() {
    for (int c = 0; c < 2; c++) {
        glPushMatrix();
        glTranslatef(comets[c].pos.x, comets[c].pos.y, comets[c].pos.z);
        glRotatef(uiTime * 20.0f + c * 50.0f, 0.3f, 1, 0.2f);
        glScalef(0.07f, 0.07f, 0.07f);
        glColor3f(0.40f, 0.37f, 0.34f);
        glCallList(rockList[c]);
        glPopMatrix();
    }
}

// ---- billboards: camera-facing quads, optionally spun by 'ang' ---------------
static void spriteRot(Vec3 p, float s, float ang, float r, float g, float b, float a) {
    Vec3 R = (camR * cosf(ang) + camU * sinf(ang)) * s, U = (camR * (-sinf(ang)) + camU * cosf(ang)) * s;
    Vec3 c[4] = { p - R - U, p + R - U, p + R + U, p - R + U };
    static const float tc[4][2] = { { 0, 0 },{ 1, 0 },{ 1, 1 },{ 0, 1 } };
    glColor4f(r, g, b, a);
    for (int k = 0; k < 4; k++) { glTexCoord2f(tc[k][0], tc[k][1]); glVertex3f(c[k].x, c[k].y, c[k].z); }
}
static void sprite(Vec3 p, float s, float r, float g, float b, float a) { spriteRot(p, s, 0.0f, r, g, b, a); }

static void drawSunEffects() {
    beginFX(GL_ONE, false);
    // ----- solar flares / prominences: glowing arcs that rotate with the Sun -----
    static const float widths[3] = { 6.0f, 3.0f, 1.3f };
    static const float cols[3][4] = { { 1.0f, 0.30f, 0.05f, 0.18f },{ 1.0f, 0.55f, 0.10f, 0.40f },{ 1.0f, 0.92f, 0.65f, 0.90f } };
    glEnable(GL_LINE_SMOOTH);
    glPushMatrix();
    glRotatef(sunRot, 0, 1, 0);
    for (int i = 0; i < FLARE_COUNT; i++) {
        Flare& f = flares[i];
        float env = sinf(PI * clamp01(f.age / f.life));
        if (env < 0.02f) continue;
        for (int strand = 0; strand < 2; strand++) {
            Vec3 A = latLonDir(f.lat1 + strand * 0.03f, f.lon1 + strand * 0.02f), B = latLonDir(f.lat2 + strand * 0.03f, f.lon2 + strand * 0.02f);
            float hgt = f.height * (strand == 0 ? 1.0f : 0.75f) * powf(env, 0.7f);
            for (int pass = 0; pass < 3; pass++) {       // wide dim glow -> thin bright core
                glLineWidth(widths[pass]);
                glColor4f(cols[pass][0], cols[pass][1], cols[pass][2], cols[pass][3] * env);
                glBegin(GL_LINE_STRIP);
                for (int k = 0; k <= 28; k++) {
                    float t = (float)k / 28.0f, r = SUN_RADIUS * 0.99f + hgt * sinf(PI * t);
                    Vec3 d = norm3(A * (1.0f - t) + B * t) * r;
                    glVertex3f(d.x, d.y, d.z);
                }
                glEnd();
            }
        }
    }
    glPopMatrix();
    glLineWidth(1.0f);
    glDisable(GL_LINE_SMOOTH);
    // ----- glow, corona and rays -----
    float pulse = 1.0f + 0.03f * sinf(uiTime * 2.0f) + 0.015f * sinf(uiTime * 5.3f);
    Vec3 O = V3(0, 0, 0);
    bindTex(T_GLOW);
    glBegin(GL_QUADS);
    sprite(O, 6.2f * pulse, 1.0f, 0.50f, 0.12f, 0.22f);
    sprite(O, 3.8f * pulse, 1.0f, 0.65f, 0.22f, 0.28f);
    sprite(O, 2.15f * pulse, 1.0f, 0.88f, 0.55f, 0.32f);
    glEnd();
    bindTex(T_RAYS);
    glBegin(GL_QUADS);
    spriteRot(O, 7.2f * pulse, uiTime * 0.03f, 1.0f, 0.75f, 0.40f, 0.22f);
    spriteRot(O, 5.6f * pulse, -uiTime * 0.05f + 1.0f, 1.0f, 0.60f, 0.25f, 0.18f);
    spriteRot(O, 9.4f * pulse, uiTime * 0.015f + 2.0f, 1.0f, 0.80f, 0.50f, 0.10f);
    glEnd();
    // ----- glowing particles -----
    bindTex(T_GLOW);
    glBegin(GL_QUADS);
    for (int i = 0; i < SUN_PART_MAX; i++) {
        Particle& p = sunPart[i];
        if (p.life <= 0) continue;
        float lf = p.life / p.maxLife;
        sprite(p.p, p.size * (0.6f + 0.4f * lf), 1.0f, 0.35f + 0.55f * lf, 0.08f + 0.30f * lf * lf, fmn(1.0f, lf * 2.0f) * 0.85f);
    }
    glEnd();
    unbindTex();
    endFX();
}

static void drawCometTails() {
    beginFX(GL_ONE, false);
    bindTex(T_GLOW);
    glBegin(GL_QUADS);
    for (int c = 0; c < 2; c++) {
        Comet& cm = comets[c];
        for (int i = 0; i < COMET_PART_MAX; i++) {
            Particle& p = cm.parts[i];
            if (p.life <= 0) continue;
            float lf = p.life / p.maxLife, sz = p.size * (1.6f - lf * 0.9f);
            if (p.kind == 0) sprite(p.p, sz, 1.0f, 0.92f, 0.75f, lf * 0.30f);   // dust: yellowish
            else             sprite(p.p, sz, 0.45f, 0.72f, 1.0f, lf * 0.38f);   // ion: blue
        }
        float k = 0.35f + 0.25f * cm.activity;                                  // bright head (coma)
        sprite(cm.pos, k, 0.70f, 0.88f, 1.0f, 0.75f);
        sprite(cm.pos, k * 0.45f, 1.0f, 1.0f, 1.0f, 0.9f);
    }
    glEnd();
    unbindTex();
    endFX();
}

// Pluto, its moon Charon and the Kuiper belt add scale and depth beyond Neptune.
static void drawOuterSystem() {
    beginFX(GL_ONE_MINUS_SRC_ALPHA, true);
    glColor4f(0.42f, 0.58f, 0.82f, 0.24f);
    drawCircleXZ(pluto.orbit, 240);
    glPointSize(2.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < KUIPER_COUNT; ++i) {
        const KuiperObject& k = kuiper[i];
        float a = toRadians(k.angle);
        glColor4f(0.42f + k.shade * 0.25f, 0.52f + k.shade * 0.22f, 0.72f + k.shade * 0.20f, 0.42f);
        glVertex3f(k.orbit * cosf(a), k.y, -k.orbit * sinf(a));
    }
    glEnd();
    endFX();
    float a = toRadians(pluto.angle);
    Vec3 pp = V3(pluto.orbit * cosf(a), 0.0f, -pluto.orbit * sinf(a));
    glPushMatrix(); glTranslatef(pp.x, pp.y, pp.z); glRotatef(pluto.spin, 0, 1, 0); drawTexturedSphere(T_MERCURY, pluto.radius, 48, 36); glPopMatrix();
    glPushMatrix();
    glTranslatef(pp.x + cosf(uiTime * 0.55f) * 0.34f, 0.0f, pp.z - sinf(uiTime * 0.55f) * 0.34f);
    glColor3f(0.68f, 0.64f, 0.60f);
    glutSolidSphere(0.065f, 20, 16);
    glPopMatrix();
}

// Stars (GL_POINTS) and faint coloured nebulae, centred on the camera so they never get closer.
static void drawStarfield() {
    if (!showStars) return;
    glPushMatrix();
    glTranslatef(renderEye.x, renderEye.y, renderEye.z);
    beginFX(GL_ONE, false);
    bindTex(T_NEBULA);
    glBegin(GL_QUADS);
    for (int i = 0; i < NEBULA_COUNT; i++) {
        const Nebula& n = nebulae[i];
        spriteRot(n.dir * 420.0f, n.size, n.rot, n.r, n.g, n.b, n.a);
        spriteRot(n.dir * 420.0f, n.size * 0.55f, n.rot + 1.3f, fmn(1.0f, n.r + 0.3f), fmn(1.0f, n.g + 0.3f), fmn(1.0f, n.b + 0.2f), n.a * 0.8f);
    }
    glEnd();
    unbindTex();
    glDisable(GL_BLEND);
    glCallList(starList);
    endFX();
    glPopMatrix();
}

// ===================== SIMULATION UPDATE =====================

static void computePlanetPositions() {
    for (int i = 0; i < PLANET_COUNT; i++) {
        float a = toRadians(planets[i].angle);
        planetPositions[i] = V3(planets[i].distance * cosf(a), 0, -planets[i].distance * sinf(a));
    }
    for (int k = 0; k < MOON_COUNT; k++)
        moonWorld[k] = planetPositions[moons[k].parent] + moonLocal(moons[k]);
}

static float solveKepler(float M, float e) {
    float E = M + e * sinf(M);
    for (int i = 0; i < 6; i++) E -= (E - e * sinf(E) - M) / (1.0f - e * cosf(E));
    return E;
}

static void computeCometPos(Comet& c) {
    float E = solveKepler(toRadians(c.M), c.e);
    Vec3 p = V3(c.a * (cosf(E) - c.e), 0, -c.a * sqrtf(1 - c.e * c.e) * sinf(E));
    p = rotY(p, c.omega); p = rotX(p, c.incl); p = rotY(p, c.node);
    c.pos = p;
    c.r = c.a * (1.0f - c.e * cosf(E));
}

static void updateSun(float dt) {
    sunTime += dt;
    sunRot += 6.0f * dt;
    if (sunRot > 360.0f) sunRot -= 360.0f;
    // flares
    for (int i = 0; i < FLARE_COUNT; i++) {
        Flare& f = flares[i];
        f.age += dt;
        if (!f.burst && f.age > f.life * 0.3f) {
            f.burst = true;
            float sr = toRadians(sunRot);
            Vec3 d = rotY(latLonDir(f.lat1, f.lon1), sr);
            for (int k = 0; k < 18; k++) {
                Vec3 dir = norm3(d + randDir() * 0.45f);
                emitParticle(sunPart, SUN_PART_MAX, dir * (SUN_RADIUS * 1.02f), dir * frange(0.8f, 2.4f),
                    frange(1.5f, 3.0f), frange(0.10f, 0.22f), 0);
            }
        }
        if (f.age >= f.life) respawnFlare(f, false);
    }
    // ambient glowing particles
    sunSpawnAcc += dt * 55.0f;
    while (sunSpawnAcc >= 1.0f) {
        sunSpawnAcc -= 1.0f;
        Vec3 d = randDir();
        emitParticle(sunPart, SUN_PART_MAX, d * (SUN_RADIUS * 1.01f), d * frange(0.3f, 1.2f) + randDir() * 0.15f,
            frange(1.2f, 2.8f), frange(0.07f, 0.17f), 0);
    }
    updateParticles(sunPart, SUN_PART_MAX, dt, 0.25f);
    // animated surface texture (throttled)
    sunTexTimer += dt;
    if (sunTexTimer > 0.07f) { sunTexTimer = 0.0f; updateSunTexture(sunTime); }
}

static void updateComets(float signedDt) {
    float dt = fabsf(signedDt);                    // tails always stream away from the Sun
    for (int c = 0; c < 2; c++) {
        Comet& cm = comets[c];
        wrap360(cm.M += cm.n / powf(cm.a, 1.5f) * signedDt);
        computeCometPos(cm);
        cm.activity = clampf(7.0f / (cm.r + 0.5f), 0.15f, 2.0f);
        Vec3 away = norm3(cm.pos);
        cm.acc[0] += dt * 90.0f * cm.activity;
        cm.acc[1] += dt * 60.0f * cm.activity;
        for (; cm.acc[0] >= 1.0f; cm.acc[0] -= 1.0f)   // dust tail (curved, yellowish)
            emitParticle(cm.parts, COMET_PART_MAX, cm.pos + randDir() * 0.05f, away * (0.6f + frand() * 0.8f) * cm.activity + randDir() * 0.22f, frange(3.5f, 5.5f), 0.14f, 0);
        for (; cm.acc[1] >= 1.0f; cm.acc[1] -= 1.0f)   // ion tail (straight, blue)
            emitParticle(cm.parts, COMET_PART_MAX, cm.pos + randDir() * 0.03f, away * (2.5f + frand() * 1.5f) + randDir() * 0.08f, frange(2.2f, 3.4f), 0.10f, 1);
        updateParticles(cm.parts, COMET_PART_MAX, dt, 0.05f);
    }
}

// simDt is negative when time runs backwards.
static void updateSimulation(float simDt) {
    if (simDt != 0.0f) {
        for (int i = 0; i < PLANET_COUNT; i++) {
            wrap360(planets[i].angle += planets[i].orbitSpeed * 15.0f * simDt);
            wrap360(planets[i].rotation += planets[i].rotationSpeed * 30.0f * simDt);
        }
        simYears += simDt * 15.0f / 360.0f;           // Earth: 15 deg per simulated second
        for (int k = 0; k < MOON_COUNT; k++) wrap360(moons[k].angle += moons[k].speed * simDt);
        for (int i = 0; i < ASTEROID_COUNT; i++) { wrap360(asteroids[i].angle += asteroids[i].speed * simDt); asteroids[i].rot += asteroids[i].rotSpeed * simDt; }
        for (int i = 0; i < KUIPER_COUNT; ++i) wrap360(kuiper[i].angle += kuiper[i].speed * simDt);
        wrap360(pluto.angle += pluto.speed * 15.0f * simDt);
        pluto.spin += 2.0f * simDt;
        updateSun(fabsf(simDt));                      // the Sun's surface keeps boiling either way
        updateComets(simDt);
    }
    computePlanetPositions();
}

// ===================== CAMERA =====================

static Vec3 focusPoint() { return followIndex >= 0 ? planetPositions[followIndex] : V3(0, 0, 0); }
static float minOrbitDist() { return followIndex >= 0 ? planets[followIndex].radius * 1.8f + 0.15f : SUN_RADIUS * 1.8f; }
static Vec3 freeForward() { return V3(-sinf(freeYaw) * cosf(freePitch), sinf(freePitch), -cosf(freeYaw) * cosf(freePitch)); }
static void beginTransition(float dur) { fromEye = renderEye; fromLook = renderLook; transT = 0.0f; transDur = dur; }

static void updateCamera(float dt) {
    float k = 1.0f - expf(-12.0f * dt);
    curYaw += (goalYaw - curYaw) * k;
    curPitch += (goalPitch - curPitch) * k;
    curDist += (goalDist - curDist) * k;
    Vec3 eye, look;
    if (!freeCam) {
        Vec3 f = focusPoint();
        eye = f + V3(sinf(curYaw) * cosf(curPitch), sinf(curPitch), cosf(curYaw) * cosf(curPitch)) * curDist;
        look = f;
    }
    else {
        Vec3 fwd = freeForward(), right = norm3(V3(-fwd.z, 0, fwd.x));   // W A S D move, Q / E down / up
        Vec3 want = fwd * (float)(keyDown['w'] - keyDown['s']) + right * (float)(keyDown['d'] - keyDown['a']) + V3(0, (float)(keyDown['e'] - keyDown['q']), 0);
        want = want * ((6.0f + 0.35f * len3(freePos)) * (shiftDown ? 3.0f : 1.0f));
        freeVel = freeVel + (want - freeVel) * (1.0f - expf(-8.0f * dt));   // smooth acceleration
        freePos = freePos + freeVel * dt;
        eye = freePos; look = freePos + fwd * 10.0f;
    }
    if (transT < 1.0f) {
        transT += dt / transDur;
        float t = easeInOut(transT);
        eye = lerp3(fromEye, eye, t);
        look = lerp3(fromLook, look, t);
    }
    renderEye = eye; renderLook = look;
}

static void toggleFreeCam() {
    if (!freeCam) {
        Vec3 f = norm3(renderLook - renderEye);
        freePos = renderEye;
        freeYaw = atan2f(-f.x, -f.z);
        freePitch = asinf(clampf(f.y, -1, 1));
        freeVel = V3(0, 0, 0);
        freeCam = true;
        setToast("Free camera: WASD move, Q/E down/up, drag to look, Shift = fast");
    }
    else {
        Vec3 off = freePos - focusPoint();             // continue orbiting from where we flew to
        if (len3(off) < 0.001f) off = V3(0, 3, 10);
        Vec3 n = norm3(off);
        goalYaw = curYaw = atan2f(n.x, n.z);
        goalPitch = curPitch = asinf(clampf(n.y, -1, 1));
        goalDist = curDist = clampf(len3(off), minOrbitDist(), 90.0f);
        freeCam = false;
        beginTransition(1.2f);
        setToast("Orbit camera");
    }
}

static float focusDistanceFor(int idx) {
    if (idx < 0) return 6.5f;
    float moonMax = 0.0f;
    for (int k = 0; k < MOON_COUNT; k++)
        if (moons[k].parent == idx && moons[k].dist > moonMax) moonMax = moons[k].dist;
    // Frame the body with room for its moons; Saturn's rings need a wider view.
    float d = fmx(planets[idx].radius * 3.65f, moonMax > 0.0f ? moonMax * 1.30f + planets[idx].radius : 0.0f);
    return fmx(idx == 5 ? fmx(d, 4.35f) : d, 0.95f);
}

static bool planetEnvironmentView() { return followIndex >= 0 && followIndex < PLANET_COUNT && !freeCam; }
static bool sunEnvironmentView() { return sunExploreView && !freeCam; }
static void selectIdx(int idx) { if (idx != selectedPlanet) panelAnim = 0.0f; selectedPlanet = idx; }

static void focusOn(int idx) {
    selectIdx(idx);
    sunExploreView = (idx < 0); freeCam = false; followIndex = idx;
    beginTransition(1.5f);
    goalDist = curDist = focusDistanceFor(idx);
    char buf[64];
    SPF(buf, "Following %s", idx >= 0 ? planets[idx].name : "Sun");
    setToast(buf);
}

static void resetOverview() {
    selectIdx(-1);
    sunExploreView = false; followIndex = -1; freeCam = false;
    beginTransition(1.8f);
    goalYaw = curYaw = 0.0f; goalPitch = curPitch = 0.55f; goalDist = curDist = 68.0f;
    setToast("Overview");
}

// ===================== PICKING AND PROJECTION =====================

static bool projectPt(Vec3 w, float& sx, float& sy) {
    GLdouble x, y, z;
    if (gluProject(w.x, w.y, w.z, gModel, gProj, gView, &x, &y, &z) != GL_TRUE || z < 0.0 || z > 1.0) return false;
    sx = (float)x; sy = (float)y;
    return true;
}

static float screenRadius(Vec3 w, float R) {
    float ax, ay, bx, by;
    if (!projectPt(w, ax, ay) || !projectPt(w + camR * R, bx, by)) return 6.0f;
    return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

static bool raySphere(Vec3 o, Vec3 d, Vec3 c, float r) {
    Vec3 oc = o - c;
    float b = dot3(oc, d), disc = b * b - (dot3(oc, oc) - r * r);
    return disc >= 0 && -b + sqrtf(disc) >= 0;
}

// returns -2 nothing, -1 sun, 0..7 planet
static int pickObject(int mx, int my) {
    GLdouble nx, ny, nz, fx, fy, fz;
    gluUnProject(mx, gView[3] - my, 0.0, gModel, gProj, gView, &nx, &ny, &nz);
    gluUnProject(mx, gView[3] - my, 1.0, gModel, gProj, gView, &fx, &fy, &fz);
    Vec3 o = V3((float)nx, (float)ny, (float)nz);
    Vec3 d = norm3(V3((float)(fx - nx), (float)(fy - ny), (float)(fz - nz)));
    int best = -2; float bestD = 1e9f;
    if (raySphere(o, d, V3(0, 0, 0), SUN_RADIUS * 1.15f)) { best = -1; bestD = dot3(o, o); }
    for (int i = 0; i < PLANET_COUNT; i++) {          // far planets get a bigger, easier target
        float pr = fmx(planets[i].radius * 1.4f, len3(planetPositions[i] - renderEye) * 0.022f);
        Vec3 dd = planetPositions[i] - o;
        if (raySphere(o, d, planetPositions[i], pr) && dot3(dd, dd) < bestD) { bestD = dot3(dd, dd); best = i; }
    }
    return best;
}

// ===================== HUD HELPERS =====================

static void beginHUD() {
    glDisable(GL_LIGHTING); glDisable(GL_DEPTH_TEST); glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluOrtho2D(0, windowWidth, 0, windowHeight);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
}
static void endHUD() {
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glEnable(GL_DEPTH_TEST); glDisable(GL_BLEND);
}

static void txt(void* font, float x, float y, const char* s) { glRasterPos2f(x, y); for (; *s; ++s) glutBitmapCharacter(font, *s); }
static float tw(void* font, const char* s) { return (float)glutBitmapLength(font, (const unsigned char*)s); }
static void txtC(void* font, float cx, float y, const char* s) { txt(font, cx - tw(font, s) * 0.5f, y, s); }
static void txtR(void* font, float rx, float y, const char* s) { txt(font, rx - tw(font, s), y, s); }

#define F10 GLUT_BITMAP_HELVETICA_10
#define F12 GLUT_BITMAP_HELVETICA_12
#define F18 GLUT_BITMAP_HELVETICA_18

// Rounded rectangle outline: four quarter-circle corners of 6 points each.
static void rrVerts(float x, float y, float w, float h, float r) {
    float cx[4] = { x + w - r, x + w - r, x + r, x + r }, cy[4] = { y + r, y + h - r, y + h - r, y + r };
    for (int c = 0; c < 4; c++)
        for (int i = 0; i <= 5; i++) { float a = toRadians(-90.0f + 90.0f * c + 18.0f * i); glVertex2f(cx[c] + r * cosf(a), cy[c] + r * sinf(a)); }
}
static void rrFill(float x, float y, float w, float h, float r) {
    glBegin(GL_TRIANGLE_FAN); glVertex2f(x + w * 0.5f, y + h * 0.5f); rrVerts(x, y, w, h, r); glVertex2f(x + w - r, y); glEnd();
}
static void rrLine(float x, float y, float w, float h, float r) { glBegin(GL_LINE_LOOP); rrVerts(x, y, w, h, r); glEnd(); }

static void panel(float x, float y, float w, float h, float a) {
    // Layered midnight-glass treatment: soft shadow, dark body, restrained top sheen.
    glColor4f(0.0f, 0.0f, 0.0f, 0.46f * a); rrFill(x + 4, y - 4, w, h, 13);
    glColor4f(0.018f, 0.032f, 0.070f, 0.93f * a); rrFill(x, y, w, h, 13);
    glColor4f(0.12f, 0.24f, 0.39f, 0.18f * a); rrFill(x + 2, y + h * 0.58f, w - 4, h * 0.40f - 2, 11);
    glColor4f(0.32f, 0.72f, 0.95f, 0.10f * a);
    glBegin(GL_LINES); glVertex2f(x + 16, y + h - 1.5f); glVertex2f(x + w - 16, y + h - 1.5f); glEnd();
    glLineWidth(1.15f); glColor4f(0.30f, 0.66f, 0.90f, 0.48f * a); rrLine(x, y, w, h, 13); glLineWidth(1.0f);
}

static void disc(float cx, float cy, float r, float R, float G, float B, float a) {
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(fmn(1, R + 0.35f), fmn(1, G + 0.35f), fmn(1, B + 0.35f), a);
    glVertex2f(cx - r * 0.25f, cy + r * 0.25f);
    glColor4f(R * 0.75f, G * 0.75f, B * 0.75f, a);
    for (int i = 0; i <= 28; i++) { float t = 2.0f * PI * i / 28.0f; glVertex2f(cx + cosf(t) * r, cy + sinf(t) * r); }
    glEnd();
}

static void bar(float x, float y, float w, float h, float frac, float r, float g, float b, float a) {
    glColor4f(0.10f, 0.14f, 0.24f, 0.9f * a); glRectf(x, y, x + w, y + h);
    frac = clamp01(frac);
    glBegin(GL_QUADS);
    glColor4f(r * 0.6f, g * 0.6f, b * 0.6f, a); glVertex2f(x, y); glVertex2f(x, y + h);
    glColor4f(r, g, b, a); glVertex2f(x + w * frac, y + h); glVertex2f(x + w * frac, y);
    glEnd();
    glColor4f(0.3f, 0.5f, 0.9f, 0.4f * a);
    glBegin(GL_LINE_LOOP); glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h); glEnd();
}

static void drawWrapped(void* font, float x, float y, float maxW, float lineH, const char* text) {
    char line[160] = "", word[64], test[200];
    const char* p = text;
    while (*p) {
        int n = 0;
        while (*p && *p != ' ' && n < 62) word[n++] = *p++;
        word[n] = 0;
        while (*p == ' ') p++;
        SPF(test, "%s%s%s", line, line[0] ? " " : "", word);
        if (tw(font, test) > maxW && line[0]) { txt(font, x, y, line); y -= lineH; SPF(line, "%s", word); }   // line full: print it
        else SPF(line, "%s", test);
    }
    if (line[0]) txt(font, x, y, line);
}

static bool inRect(int mx, int my, float x, float y, float w, float h) { return mx >= x && mx <= x + w && my >= y && my <= y + h; }
static void setToast(const char* msg) { SPF(toastText, "%s", msg); toastTimer = 3.0f; }

// ---- UI layout -------------------------------------------------------
// Control panel (full HUD): 4 x 4 grid of buttons above a speed slider.
static const float CP_X = 15, CP_Y = 15, CP_W = 326, CP_H = 204;
static void buttonRect(int id, float& x, float& y, float& w, float& h) {
    w = 74; h = 24; x = CP_X + 10 + (id % 4) * 77.0f; y = CP_Y + 52 + (3 - id / 4) * 30.0f;
}
static void sliderRect(float& x, float& y, float& w, float& h) { x = CP_X + 18; y = CP_Y + 16; w = CP_W - 36; h = 8; }
// Quick-action dock (cinematic HUD): round buttons in the bottom-left corner.
static const float DOCK_R = 17.0f;
static void dockCenter(int i, float& cx, float& cy) { cx = 38.0f + i * 44.0f; cy = 36.0f; }
static const float MM_W = 185, MM_H = 200;
static void minimapRect(float& x, float& y) { x = windowWidth - MM_W - 15; y = 15; }
static bool minimapFits() { return !infoPanelVisible || windowHeight - 15 - animPanelH > MM_H + 25; }
static float dashboardWidth() {
    if (windowWidth < 720) return fmx(230.0f, (float)windowWidth * 0.40f);
    return windowWidth < 1180 ? 310.0f : 352.0f;
}
// The planet icon row sits between the title and the info panel; in a narrow
// window it moves below the clock, to the left of the info panel.
static float stripRightEdge() { return windowWidth - (infoPanelVisible ? dashboardWidth() + 25.0f : 15.0f); }
static float stripStep() { return clampf((stripRightEdge() - 385.0f - 52.0f) / 8.0f, 26.0f, 46.0f); }
static float stripPanelWidth() { return stripStep() * 8.0f + 52.0f; }
static bool stripInTopBar() { return stripRightEdge() - 385.0f >= stripPanelWidth(); }
static float stripCenterX(int i) {   // i: 0 = Sun, 1..8 = planets
    return (stripRightEdge() + (stripInTopBar() ? 385.0f : 15.0f)) * 0.5f + (i - 4) * stripStep();
}
static float stripCenterY() { return windowHeight - (stripInTopBar() ? 34.0f : 235.0f); }

// ---- Actions (buttons, dock and keys share one table) -----------------
struct ActionInfo { const char* label; const char* tip; bool* state; };
static ActionInfo actions[A_COUNT] = {
    { "Pause", "Pause / resume the simulation   [Space]", &paused },
    { "Reverse", "Run time backwards / forwards   [Z]", &reverseTime },
    { "Orbits", "Show orbit lines   [O]", &showOrbits },
    { "Labels", "Show name labels   [L]", &showLabels },
    { "Stars", "Show stars and nebulae   [T]", &showStars },
    { "Atmosphere", "Show atmosphere glow   [G]", &showAtmosphere },
    { "Moons", "Show moons   [M]", &showMoons },
    { "Asteroids", "Show the asteroid belt   [B]", &showAsteroids },
    { "Comets", "Show comets   [K]", &showComets },
    { "City lights", "Earth's city lights at night   [N]", &showCityLights },
    { "Free Cam", "Fly freely with W A S D   [C]", &freeCam },
    { "Tour", "Automatic tour of every planet   [V]", &cinematicTour },
    { "Reset", "Back to the full system view   [R]", NULL },
    { "Photo", "Save a screenshot (.bmp)   [P]", NULL },
    { "Help", "All controls and shortcuts   [H]", &showHelp },
    { "Simple view", "Hide / show the full control deck   [Tab]", NULL },
    { "Slower", "Slow time down   [-]", NULL },
    { "Faster", "Speed time up   [+]", NULL } };
static bool actionState(int id) { return id == A_CONTROLS ? !cinematicHUD : (actions[id].state && *actions[id].state); }
static void toggleTour() {
    cinematicTour = !cinematicTour; tourTimer = 0.0f;
    if (cinematicTour) { tourTarget = 0; focusOn(0); setToast("Cinematic tour started - press V to stop"); }
    else setToast("Cinematic tour stopped");
}
static void doAction(int id) {
    char buf[64];
    switch (id) {
    case A_PAUSE: paused = !paused; setToast(paused ? "Paused" : "Simulation running"); return;
    case A_REVERSE: reverseTime = !reverseTime; setToast(reverseTime ? "Time is running backwards" : "Time is running forwards"); return;
    case A_SLOWER: case A_FASTER:
        simulationSpeed = clampf(simulationSpeed + (id == A_FASTER ? 0.25f : -0.25f), 0.0f, 10.0f);
        SPF(buf, "Time speed: %s%.2fx", reverseTime ? "-" : "", simulationSpeed); setToast(buf); return;
    case A_FREECAM: toggleFreeCam(); return;
    case A_TOUR: toggleTour(); return;
    case A_RESET: cinematicTour = false; resetOverview(); return;
    case A_PHOTO: screenshotPending = true; return;
    case A_HELP: showHelp = !showHelp; return;
    case A_CONTROLS: cinematicHUD = !cinematicHUD; setToast(cinematicHUD ? "Cinematic layout" : "Full control deck - Tab to hide"); return;
    default:                                       // plain on/off display toggles
        *actions[id].state = !*actions[id].state;
        SPF(buf, "%s: %s", actions[id].label, *actions[id].state ? "ON" : "OFF"); setToast(buf);
    }
}

// ---- Simulated calendar (Howard Hinnant's civil-date algorithms) --------
static long daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static void simDateString(char* out, size_t n) {
    static const char* MON[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    long z = daysFromCivil(startY, startM, startD) + (long)floor(simYears * 365.25) + 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
    long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long mp = (5 * doy + 2) / 153, d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    snprintf(out, n, "%02ld %s %ld", d, MON[m - 1], yoe + era * 400 + (m <= 2 ? 1 : 0));
}

// ---- Settings (remembered between runs in solar_settings.ini) ------------
static const char* SETTINGS_FILE = "solar_settings.ini";
struct BoolSetting { const char* key; bool* v; };
static BoolSetting boolSettings[] = {
    { "orbits", &showOrbits },{ "labels", &showLabels },{ "stars", &showStars },{ "atmosphere", &showAtmosphere },
    { "moons", &showMoons },{ "asteroids", &showAsteroids },{ "comets", &showComets },{ "citylights", &showCityLights },
    { "clock", &showClock },{ "infopanel", &infoPanelVisible },{ "cinematic", &cinematicHUD },{ "welcome", &firstRun } };
static const int BOOL_SETTINGS = sizeof(boolSettings) / sizeof(boolSettings[0]);
static void saveSettings() {
    FILE* f = fopen(SETTINGS_FILE, "w");
    if (!f) return;
    for (int i = 0; i < BOOL_SETTINGS; i++) fprintf(f, "%s=%d\n", boolSettings[i].key, *boolSettings[i].v ? 1 : 0);
    fprintf(f, "speed=%.2f\n", simulationSpeed);
    fclose(f);
}
static void loadSettings() {
    FILE* f = fopen(SETTINGS_FILE, "r");
    if (!f) return;                                   // first run: keep the defaults
    char line[128] = "", key[48] = "", val[48] = "";
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "%47[^=]=%47s", key, val) != 2) continue;
        if (!strcmp(key, "speed")) simulationSpeed = clampf((float)atof(val), 0.0f, 10.0f);
        for (int i = 0; i < BOOL_SETTINGS; i++) if (!strcmp(key, boolSettings[i].key)) *boolSettings[i].v = atoi(val) != 0;
    }
    fclose(f);
}

// ---- Screenshot (24-bit BMP, no extra libraries) ---------------------------
static void put32(unsigned char* p, unsigned int v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }
static void saveScreenshot() {
    int w = windowWidth, h = windowHeight;
    const size_t rowBytes = ((size_t)w * 3u + 3u) & ~3u;
    unsigned char* px = (unsigned char*)malloc(rowBytes * h);
    if (!px) { setToast("Screenshot failed: out of memory"); return; }
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, w, h, GL_BGR_EXT, GL_UNSIGNED_BYTE, px);   // BGR rows, bottom-up, exactly like BMP
    char name[64];
    time_t now = time(NULL);
    struct tm lt = *localtime(&now);
    strftime(name, sizeof(name), "screenshot_%Y%m%d_%H%M%S.bmp", &lt);
    FILE* f = fopen(name, "wb");
    if (!f) { free(px); setToast("Screenshot failed: folder is not writable"); return; }
    unsigned char hdr[54] = { 'B', 'M' };
    put32(hdr + 2, (unsigned int)(54 + rowBytes * h)); hdr[10] = 54; hdr[14] = 40;
    put32(hdr + 18, (unsigned int)w); put32(hdr + 22, (unsigned int)h); hdr[26] = 1; hdr[28] = 24;
    put32(hdr + 34, (unsigned int)(rowBytes * h));
    fwrite(hdr, 1, 54, f); fwrite(px, 1, rowBytes * h, f);
    fclose(f); free(px);
    char msg[96]; SPF(msg, "Saved %s", name); setToast(msg);
}

// ---- Modal windows: geometry and hit testing --------------------------------
static void centeredRect(float w, float h, float& x, float& y, float& ow, float& oh) {
    ow = fmn(w, (float)windowWidth - 30.0f); oh = fmn(h, (float)windowHeight - 30.0f);
    x = (windowWidth - ow) * 0.5f; y = (windowHeight - oh) * 0.5f;
}
static bool anyModal() { return showWelcome || showHelp || quitConfirm; }
static bool inCircle(int mx, int my, float cx, float cy, float r) { return (mx - cx) * (mx - cx) + (my - cy) * (my - cy) <= r * r; }

static bool overUI(int mx, int my) {
    float W = (float)windowWidth, H = (float)windowHeight;
    if (anyModal() || inRect(mx, my, 15, H - 75, 360.0f, 60)) return true;
    if (inRect(mx, my, stripCenterX(4) - stripPanelWidth() * 0.5f, stripCenterY() - 26.0f, stripPanelWidth(), 52.0f)) return true;
    if (infoPanelVisible && inRect(mx, my, W - dashboardWidth() - 15, H - 15 - animPanelH, dashboardWidth(), animPanelH)) return true;
    if (cinematicHUD) {
        for (int i = 0; i < DOCK_COUNT; i++) { float cx, cy; dockCenter(i, cx, cy); if (inCircle(mx, my, cx, cy, DOCK_R + 3)) return true; }
        return false;
    }
    float mmx, mmy; minimapRect(mmx, mmy);
    return inRect(mx, my, CP_X, CP_Y, CP_W, CP_H) || (minimapFits() && inRect(mx, my, mmx, mmy, MM_W, MM_H));
}
static void setSpeedFromSlider(int mx) {
    float sx, sy, sw, sh; sliderRect(sx, sy, sw, sh);
    float f = clamp01((mx - sx) / sw);
    simulationSpeed = floorf(10.0f * f * f * 20.0f + 0.5f) / 20.0f;
}

// ---- Tooltip (drawn last so it sits above everything) -----------------------
static char tipText[96] = ""; static float tipX = 0, tipY = 0; static bool tipShow = false;
static void requestTip(const char* s, float x, float y) { SPF(tipText, "%s", s); tipX = x; tipY = y; tipShow = true; }
static void drawTip() {
    if (!tipShow) return;
    float w = tw(F12, tipText) + 20, h = 24;
    float x = clampf(tipX - w * 0.5f, 6.0f, windowWidth - w - 6.0f), y = fmn(tipY, windowHeight - h - 6.0f);
    glColor4f(0.01f, 0.03f, 0.07f, 0.95f); rrFill(x, y, w, h, 7);
    glColor4f(0.40f, 0.82f, 1.0f, 0.85f); rrLine(x, y, w, h, 7);
    glColor4f(1, 1, 1, 1); txt(F12, x + 10, y + 8, tipText);
}

// ---- Labels --------------------------------------------------------------------
static void circleLine(float cx, float cy, float r, int seg) {
    glBegin(GL_LINE_LOOP);
    for (int k = 0; k < seg; k++) { float t = 2 * PI * k / seg; glVertex2f(cx + cosf(t) * r, cy + sinf(t) * r); }
    glEnd();
}
static void drawSelectionRing(Vec3 p, float worldR) {
    float sx, sy;
    if (!projectPt(p, sx, sy)) return;
    float rad = fmx(screenRadius(p, worldR) + 9.0f, 16.0f) * (1.0f + 0.06f * sinf(uiTime * 4.0f));
    glLineWidth(2.0f); glColor4f(1.0f, 0.9f, 0.3f, 0.95f);
    for (int k = 0; k < 4; k++) {                    // four rotating arc segments
        glBegin(GL_LINE_STRIP);
        for (int i = 0; i <= 12; i++) { float a = uiTime * 0.9f + k * PI * 0.5f + 0.9f * i / 12.0f; glVertex2f(sx + cosf(a) * rad, sy + sinf(a) * rad); }
        glEnd();
    }
    glLineWidth(1.0f); glColor4f(1.0f, 0.9f, 0.3f, 0.18f); circleLine(sx, sy, rad, 40);
}
static void drawLabels() {
    bool explore = planetEnvironmentView() || sunEnvironmentView();
    if (!explore) drawSelectionRing(selectedPlanet >= 0 ? planetPositions[selectedPlanet] : V3(0, 0, 0), selectedPlanet >= 0 ? planets[selectedPlanet].radius : SUN_RADIUS);
    if (labelFade < 0.02f) return;
    float A = labelFade, sx, sy;
    for (int i = -1; i < PLANET_COUNT; i++) {
        if ((planetEnvironmentView() && i != followIndex) || (sunEnvironmentView() && i != -1)) continue;
        Vec3 p = i < 0 ? V3(0, 0, 0) : planetPositions[i];
        if (!projectPt(p, sx, sy)) continue;
        float rpx = screenRadius(p, i < 0 ? SUN_RADIUS : planets[i].radius);
        if (explore && rpx > windowHeight * 0.3f) continue;   // the body fills the view: no label needed
        char buf[64];
        bool sel = (i == selectedPlanet);
        if (sel && i >= 0) SPF(buf, "%s  -  %.2f AU", planets[i].name, pinfo[i].au); else SPF(buf, "%s", i < 0 ? "Sun" : planets[i].name);
        float w = tw(F12, buf);
        float lx = clampf(sx - w * 0.5f - 8, 8.0f, fmx(8.0f, windowWidth - w - 24.0f)), ly = clampf(sy + rpx + 14, 10.0f, fmx(10.0f, windowHeight - 30.0f));
        float cr = i < 0 ? 1.0f : planets[i].color[0], cg = i < 0 ? 0.8f : planets[i].color[1], cb = i < 0 ? 0.2f : planets[i].color[2];
        glColor4f(0.02f, 0.05f, 0.10f, (sel ? 0.80f : 0.55f) * A); rrFill(lx, ly - 4, w + 16, 20, 6);
        glColor4f(cr, cg, cb, (sel ? 0.95f : 0.55f) * A); rrLine(lx, ly - 4, w + 16, 20, 6);
        glBegin(GL_LINES); glVertex2f(sx, ly - 4); glVertex2f(sx, sy + rpx + 3); glEnd();
        glColor4f(1, 1, 1, (sel ? 1.0f : 0.85f) * A); txt(F12, lx + 8, ly + 1, buf);
    }
    glColor4f(0.75f, 0.85f, 1.0f, 0.85f * A);
    for (int k = 0; k < MOON_COUNT && showMoons && !sunEnvironmentView(); k++)
        if ((moons[k].parent == followIndex || moons[k].parent == selectedPlanet) && projectPt(moonWorld[k], sx, sy)) txt(F10, sx + 6, sy + 6, moons[k].name);
    if (explore) return;
    glColor4f(0.6f, 0.85f, 1.0f, 0.9f * A);
    for (int c = 0; c < 2 && showComets; c++) if (projectPt(comets[c].pos, sx, sy)) txt(F10, sx + 10, sy + 8, comets[c].name);
    glColor4f(0.75f, 0.70f, 0.60f, 0.8f * A);
    if (showAsteroids && projectPt(V3(-BELT_CENTER * 0.7f, 0, BELT_CENTER * 0.7f), sx, sy)) txt(F10, sx, sy, "Asteroid Belt");
    float pa = toRadians(pluto.angle);
    glColor4f(0.70f, 0.78f, 0.95f, 0.75f * A);
    if (projectPt(V3(pluto.orbit * cosf(pa), 0.0f, -pluto.orbit * sinf(pa)), sx, sy)) txt(F10, sx + 8, sy + 8, "Pluto (dwarf planet)");
}

// ---- Lens flare --------------------------------------------------------------
// Ghost reflections along the line from the Sun through the screen centre.
// A one-pixel depth read tells us whether a planet is in front of the Sun.
static void glowQuad(float x, float y, float sw, float sh) {
    glTexCoord2f(0, 0); glVertex2f(x - sw, y - sh); glTexCoord2f(1, 0); glVertex2f(x + sw, y - sh);
    glTexCoord2f(1, 1); glVertex2f(x + sw, y + sh); glTexCoord2f(0, 1); glVertex2f(x - sw, y + sh);
}
static void drawLensFlare() {
    float sx, sy;
    if (planetEnvironmentView() || sunEnvironmentView() || !projectPt(V3(0, 0, 0), sx, sy)) return;
    if (sx < 0 || sy < 0 || sx >= windowWidth || sy >= windowHeight) return;
    float closeFade = 1.0f - smoothstepf(30.0f, 120.0f, screenRadius(V3(0, 0, 0), SUN_RADIUS));
    if (closeFade <= 0.01f) return;
    Vec3 nearPt = norm3(renderEye) * (SUN_RADIUS * 0.98f);   // nearest point of the solar surface
    GLdouble wx, wy, wz; GLfloat depth = 1.0f;
    if (gluProject(nearPt.x, nearPt.y, nearPt.z, gModel, gProj, gView, &wx, &wy, &wz) != GL_TRUE) return;
    glReadPixels((GLint)sx, (GLint)sy, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &depth);
    if (depth < wz - 0.0005) return;                       // something is in front of the Sun
    float dx = windowWidth * 0.5f - sx, dy = windowHeight * 0.5f - sy;
    float off = sqrtf(dx * dx + dy * dy) / (0.5f * sqrtf((float)windowWidth * windowWidth + (float)windowHeight * windowHeight));
    float k = closeFade * (1.0f - 0.6f * clamp01(off));
    static const float ghosts[6][5] = { { 0.35f, 26, 1.0f, 0.65f, 0.30f },{ 0.62f, 14, 0.5f, 0.8f, 1.0f },{ 0.90f, 40, 0.4f, 0.6f, 1.0f },
                                        { 1.20f, 20, 1.0f, 0.5f, 0.6f },{ 1.55f, 58, 0.5f, 1.0f, 0.7f },{ 1.95f, 30, 1.0f, 0.8f, 0.4f } };
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex[T_GLOW]); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBegin(GL_QUADS);
    for (int i = 0; i < 6; i++) {
        glColor4f(ghosts[i][2], ghosts[i][3], ghosts[i][4], 0.16f * k);
        glowQuad(sx + dx * ghosts[i][0] * 2.0f, sy + dy * ghosts[i][0] * 2.0f, ghosts[i][1], ghosts[i][1]);
    }
    glColor4f(1.0f, 0.85f, 0.6f, 0.35f * k); glowQuad(sx, sy, 260.0f, 7.0f);   // horizontal streak
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// ---- Panels ----------------------------------------------------------------------------
static void drawTitlePanel() {
    float H = (float)windowHeight;
    panel(15, H - 75, 360, 60, 1.0f);
    glColor4f(0.42f, 0.84f, 1.0f, 1.0f); txt(F18, 30, H - 44, "SOLAR SYSTEM INFINITY");
    glColor4f(0.68f, 0.78f, 0.92f, 1.0f); txt(F10, 30, H - 62, cinematicHUD ? "CINEMATIC PLANETARIUM" : "INTERACTIVE PLANETARIUM  /  CONTROL DECK");
    char b[32]; SPF(b, "%.0f FPS", fps);
    glColor4f(0.5f, 0.95f, 0.75f, 1.0f); txtR(F10, 363, H - 62, b);
}

static void drawStrip() {
    float pw = stripPanelWidth(), py = stripCenterY() - 26.0f, scale = stripStep() / 46.0f;
    panel(stripCenterX(4) - pw * 0.5f, py, pw, 52, 1.0f);
    static const float sizeHint[9] = { 2.5f, -2.5f, -1.0f, -1.0f, -2.0f, 2.0f, 1.5f, 0.5f, 0.5f };   // icon size follows real size order
    for (int i = 0; i < 9; i++) {
        float cx = stripCenterX(i), cy = stripCenterY();
        bool hv = !anyModal() && inCircle(mouseX, mouseY, cx, cy, fmn(16.0f, stripStep() * 0.5f)), sel = (i - 1 == selectedPlanet);
        const float* c = planets[i > 0 ? i - 1 : 0].color;
        float rad = (11.0f + sizeHint[i] + (hv ? 2.5f : 0.0f) + (sel ? 1.5f : 0.0f)) * scale;
        if (sel) { glColor4f(1.0f, 0.9f, 0.3f, 0.35f + 0.15f * sinf(uiTime * 4)); rrFill(cx - 19 * scale, cy - 19 * scale, 38 * scale, 38 * scale, 19 * scale); }
        if (i == 0) disc(cx, cy, rad, 1.0f, 0.78f, 0.2f, 1.0f); else disc(cx, cy, rad, c[0], c[1], c[2], 1.0f);
        if (i == 6) {                                 // tiny ring for Saturn
            glColor4f(0.95f, 0.85f, 0.6f, 0.9f);
            glBegin(GL_LINE_LOOP);
            for (int k = 0; k < 28; k++) { float t = 2 * PI * k / 28; glVertex2f(cx + cosf(t) * (rad + 6), cy + sinf(t) * (rad + 6) * 0.3f); }
            glEnd();
        }
        if (sel) { glColor4f(1.0f, 0.9f, 0.3f, 1.0f); glLineWidth(2.0f); circleLine(cx, cy, rad + 4, 28); glLineWidth(1.0f); }
        if (hv) { char n[48]; SPF(n, "%s   [%d]", i == 0 ? "Sun" : planets[i - 1].name, i); requestTip(n, cx, py - 30); }
    }
}

static void infoRows(float x, float& y, float w, const char* const* labels, const char* const* values, int n, float a) {
    for (int i = 0; i < n; i++, y -= 19) {
        glColor4f(0.55f, 0.68f, 0.88f, a); txt(F12, x, y, labels[i]);
        glColor4f(1, 1, 1, a); txtR(F12, x + w, y, values[i]);
    }
}
static void barRow(float x, float& y, float w, const char* label, const char* value, float frac, float r, float g, float b, float a) {
    glColor4f(0.55f, 0.68f, 0.88f, a); txt(F12, x, y, label);
    glColor4f(1, 1, 1, a); txtR(F12, x + w, y, value);
    bar(x, y - 13, w, 6, frac, r, g, b, a);
    y -= 32;
}
static void drawDashboard() {
    float e = easeInOut(panelAnim), pw = dashboardWidth(), ph = animPanelH, a = e;
    float px = windowWidth - pw - 15 + (1.0f - e) * 50.0f, top = windowHeight - 15.0f, x = px + 18, w = pw - 36, y;
    bool sun = selectedPlanet < 0;
    const float* col = sun ? NULL : planets[selectedPlanet].color;
    float R = sun ? 1.0f : col[0], G = sun ? 0.75f : col[1], B = sun ? 0.2f : col[2];
    char b1[96], b2[96];
    panel(px, top - ph, pw, ph, a);
    glColor4f(R, G, B, a); rrFill(px + 8, top - 62, 4, 48, 2);
    glColor4f(1, 1, 1, a); txt(F18, x, top - 34, sun ? "Sun" : planets[selectedPlanet].name);
    glColor4f(R, G, B, a); txt(F12, x, top - 54, sun ? "G2V yellow dwarf star" : pinfo[selectedPlanet].type);
    glColor4f(0.3f, 0.5f, 0.9f, 0.5f * a); glBegin(GL_LINES); glVertex2f(x, top - 66); glVertex2f(x + w, top - 66); glEnd();
    glColor4f(0.42f, 0.82f, 1.0f, a); txt(F10, x, top - 84, sun ? "STELLAR DATA" : "PLANETARY PROFILE");
    txt(F10, x, top - 226, sun ? "SOLAR ACTIVITY" : "ORBITAL MECHANICS");
    y = top - 104;
    if (sun) {
        static const char* L[6] = { "Diameter", "Mass", "Surface temperature", "Core temperature", "Age", "Rotation period" };
        static const char* V[6] = { "1,392,700 km", "1.989e30 kg", "5,500 C", "15 million C", "4.6 billion years", "25 - 35 days" };
        infoRows(x, y, w, L, V, 6, a);
        y = top - 250;
        int active = 0;
        for (int i = 0; i < FLARE_COUNT; i++) if (flares[i].age > 0.15f * flares[i].life && flares[i].age < 0.9f * flares[i].life) active++;
        SPF(b1, "%d active", active);
        barRow(x, y, w, "Prominences / flares", b1, (float)active / FLARE_COUNT, 1.0f, 0.5f, 0.1f, a);
        SPF(b1, "%.0f%%", 70.0f + 25.0f * sinf(sunTime * 0.5f));
        barRow(x, y, w, "Surface turbulence", b1, 0.7f + 0.25f * sinf(sunTime * 0.5f), 1.0f, 0.8f, 0.2f, a);
        glColor4f(0.78f, 0.84f, 0.95f, a);
        drawWrapped(F12, x, y - 2, w, 15, "The star at the center of our system. It holds 99.8 percent of the Solar System's mass and its gravity keeps every planet in orbit.");
        return;
    }
    Planet& p = planets[selectedPlanet];
    PlanetInfo& in = pinfo[selectedPlanet];
    const char* L1[6] = { "Diameter", "Mass", "Surface gravity", "Average temperature", "Atmosphere", "Known moons" };
    const char* V1[6] = { in.diameter, in.mass, in.gravity, in.temp, in.atmos, in.moons };
    infoRows(x, y, w, L1, V1, 6, a);
    y = top - 250;
    SPF(b1, "%.2f AU", in.au);                       barRow(x, y, w, "Distance from Sun", b1, animDist, 0.3f, 0.7f, 1.0f, a);
    SPF(b1, "%.1f km/s", in.speedKms);               barRow(x, y, w, "Orbital speed", b1, animSpeed, 0.4f, 1.0f, 0.6f, a);
    SPF(b1, "%.0f%%", p.angle / 360.0f * 100.0f);    barRow(x, y, w, "Orbit progress", b1, p.angle / 360.0f, 1.0f, 0.8f, 0.3f, a);
    SPF(b1, "%.0f deg", p.rotation);                 barRow(x, y, w, "Rotation", b1, p.rotation / 360.0f, 0.9f, 0.5f, 1.0f, a);
    y += 2;
    SPF(b1, "%.1f deg/s", fabsf(p.orbitSpeed) * 15.0f * simulationSpeed);
    SPF(b2, "%.0f deg/s", fabsf(p.rotationSpeed) * 30.0f * simulationSpeed);
    const char* L2[4] = { "Year length", "Day length", "Simulated orbit rate", "Simulated spin rate" };
    const char* V2[4] = { in.year, in.day, b1, b2 };
    infoRows(x, y, w, L2, V2, 4, a);
    y -= 5;
    glColor4f(0.78f, 0.84f, 0.95f, a);
    if (y - 30.0f > top - ph + 30.0f) drawWrapped(F12, x, y, w, 15, p.info);   // only when it fits
    glColor4f(R, G, B, 0.95f * a);
    txt(F10, x, top - ph + 18, planetEnvironmentView() && followIndex == selectedPlanet ? "ESC: BACK TO THE SYSTEM" : "CLICK THE PLANET TO ENTER EXPLORATION VIEW");
}

static void drawControls() {
    panel(CP_X, CP_Y, CP_W, CP_H, 1.0f);
    glColor4f(0.35f, 0.82f, 1.0f, 1.0f); txt(F10, CP_X + 18, CP_Y + CP_H - 17, "CONTROL PANEL");
    for (int i = 0; i < GRID_COUNT; i++) {
        float x, y, w, h, hv = btnHover[i]; buttonRect(i, x, y, w, h);
        bool on = actionState(i);
        glColor4f(0.10f + hv * 0.15f, (on ? 0.45f : 0.15f) + hv * 0.20f, (on ? 0.78f : 0.26f) + hv * 0.25f, 0.95f); rrFill(x, y, w, h, 6);
        glColor4f(on ? 0.5f : 0.3f, on ? 0.8f : 0.5f, 1.0f, 0.5f + hv * 0.5f); rrLine(x, y, w, h, 6);
        const char* label = (i == A_PAUSE && paused) ? "Play" : (i == A_REVERSE && reverseTime) ? "Forward" : actions[i].label;
        glColor4f(1, 1, 1, 1); txtC(F10, x + w * 0.5f, y + 9, label);
        if (hv > 0.5f) requestTip(actions[i].tip, x + w * 0.5f, y + h + 8);
    }
    float sx, sy, sw, sh; sliderRect(sx, sy, sw, sh);
    char b[48]; SPF(b, "Time speed: %s%.2fx", reverseTime ? "-" : "", simulationSpeed);
    glColor4f(0.5f, 0.95f, 0.8f, 1.0f); txt(F12, sx, sy + 16, b);
    bar(sx, sy, sw, sh, sqrtf(simulationSpeed / 10.0f), 0.3f, 0.8f, 1.0f, 1.0f);
    disc(sx + sw * sqrtf(simulationSpeed / 10.0f), sy + sh * 0.5f, 7.0f, 0.8f, 0.95f, 1.0f, 1.0f);
}

static void drawMinimap() {
    float mx, my; minimapRect(mx, my);
    float cx = mx + MM_W * 0.5f, cy = my + 95.0f, sc = 80.0f / 21.0f;
    panel(mx, my, MM_W, MM_H, 1.0f);
    glColor4f(0.35f, 0.82f, 1.0f, 1.0f); txt(F10, mx + 14, my + MM_H - 17, "ORBIT MAP");
    glColor4f(0.3f, 0.45f, 0.75f, 0.45f);
    for (int i = 0; i < PLANET_COUNT; i++) circleLine(cx, cy, planets[i].distance * sc, 64);
    if (showAsteroids) {                               // dotted asteroid belt
        glColor4f(0.75f, 0.68f, 0.55f, 0.6f); glPointSize(1.5f); glBegin(GL_POINTS);
        for (int k = 0; k < 90; k++) { float a = 2 * PI * k / 90; glVertex2f(cx + cosf(a) * BELT_CENTER * sc, cy + sinf(a) * BELT_CENTER * sc); }
        glEnd(); glPointSize(1.0f);
    }
    disc(cx, cy, 5.0f, 1.0f, 0.8f, 0.2f, 1.0f);
    for (int i = 0; i < PLANET_COUNT; i++) {
        float px = cx + planetPositions[i].x * sc, py = cy - planetPositions[i].z * sc;
        disc(px, py, i == selectedPlanet ? 4.5f : 3.0f, planets[i].color[0], planets[i].color[1], planets[i].color[2], 1.0f);
        if (i == selectedPlanet) { glColor4f(1, 0.9f, 0.3f, 1); circleLine(px, py, 7, 16); }
        if (inCircle(mouseX, mouseY, px, py, 9)) requestTip(planets[i].name, px, py + 10);
    }
    // camera marker + view direction
    float ex = clampf(cx + renderEye.x * sc, mx + 8, mx + MM_W - 8), ey = clampf(cy - renderEye.z * sc, my + 8, my + MM_H - 36);
    Vec3 f = norm3(V3(renderLook.x - renderEye.x, 0, renderLook.z - renderEye.z));
    float dx = f.x, dy = -f.z;
    glColor4f(0.4f, 1.0f, 0.6f, 0.9f);
    glBegin(GL_TRIANGLES);
    glVertex2f(ex + dx * 8, ey + dy * 8); glVertex2f(ex - dx * 4 - dy * 4, ey - dy * 4 + dx * 4); glVertex2f(ex - dx * 4 + dy * 4, ey - dy * 4 - dx * 4);
    glEnd();
    glColor4f(0.6f, 0.7f, 0.85f, 0.9f); txtC(F10, mx + MM_W * 0.5f, my + 9, "click a planet to follow");
}

// ---- Quick-action dock -------------------------------------------------------
static void drawDockIcon(int action, float cx, float cy) {
    glLineWidth(1.8f);
    if (action == A_HELP) txtC(F18, cx + 1, cy - 6, "?");
    else if (action == A_TOUR) {
        if (cinematicTour) { glRectf(cx - 6, cy - 6, cx - 2, cy + 6); glRectf(cx + 2, cy - 6, cx + 6, cy + 6); }
        else { glBegin(GL_TRIANGLES); glVertex2f(cx - 5, cy - 7); glVertex2f(cx - 5, cy + 7); glVertex2f(cx + 8, cy); glEnd(); }
    }
    else if (action == A_PHOTO) {
        static const float cam[8][2] = { { -9, -6 },{ 9, -6 },{ 9, 5 },{ 4, 5 },{ 2, 8 },{ -2, 8 },{ -4, 5 },{ -9, 5 } };
        glBegin(GL_LINE_LOOP); for (int k = 0; k < 8; k++) glVertex2f(cx + cam[k][0], cy + cam[k][1]); glEnd();
        circleLine(cx, cy - 0.5f, 3.5f, 14);
    }
    else for (int k = 0; k < 3; k++) {             // "controls": three sliders
        float y = cy - 6 + k * 6, kx = cx + (k == 1 ? 3.0f : -3.0f);
        glBegin(GL_LINES); glVertex2f(cx - 8, y); glVertex2f(cx + 8, y); glEnd();
        glRectf(kx - 2, y - 2, kx + 2, y + 2);
    }
    glLineWidth(1.0f);
}
static void drawDock() {
    float x0, y0, xl, yl; dockCenter(0, x0, y0); dockCenter(DOCK_COUNT - 1, xl, yl);
    float bw = xl - x0 + 2 * DOCK_R + 14, bh = 2 * DOCK_R + 14;
    glColor4f(0.01f, 0.03f, 0.07f, 0.70f); rrFill(x0 - DOCK_R - 7, y0 - DOCK_R - 7, bw, bh, DOCK_R + 7);
    glColor4f(0.30f, 0.66f, 0.90f, 0.35f); rrLine(x0 - DOCK_R - 7, y0 - DOCK_R - 7, bw, bh, DOCK_R + 7);
    for (int i = 0; i < DOCK_COUNT; i++) {
        float cx, cy, hv = dockHover[i]; dockCenter(i, cx, cy);
        int act = dockActions[i];
        bool on = actionState(act);
        float r = DOCK_R + hv * 2.0f;
        glColor4f(0.06f + hv * 0.10f, on ? 0.40f : 0.13f + hv * 0.15f, on ? 0.72f : 0.24f + hv * 0.25f, 0.95f);
        rrFill(cx - r, cy - r, 2 * r, 2 * r, r);
        glColor4f(0.40f, 0.80f, 1.0f, 0.45f + 0.5f * hv); circleLine(cx, cy, r, 32);
        glColor4f(1, 1, 1, 0.92f); drawDockIcon(act, cx, cy);
        if (hv > 0.5f) requestTip(actions[act].tip, cx, cy + DOCK_R + 12);
    }
}

static void drawStatus() {
    float W = (float)windowWidth;
    char b[160], date[32], spd[32];
    simDateString(date, sizeof(date));
    if (paused) SPF(spd, "PAUSED"); else SPF(spd, "%s %.2fx", reverseTime ? "<<" : ">>", simulationSpeed);
    if (cinematicTour) SPF(b, "CINEMATIC TOUR   |   %s   |   %s", date, spd);
    else if (freeCam) SPF(b, "FREE FLIGHT   |   %s   |   %s", date, spd);
    else SPF(b, "%s %s   |   %s   |   %s", (followIndex >= 0 || sunExploreView) ? "EXPLORING" : "ORBITING",
        followIndex >= 0 ? planets[followIndex].name : "THE SUN", date, spd);
    float w = tw(F10, b), cx = W * 0.5f;
    if (cinematicHUD) cx = fmx(cx, 210.0f + w * 0.5f);   // keep clear of the dock
    glColor4f(0.02f, 0.05f, 0.10f, 0.75f); rrFill(cx - w * 0.5f - 14, 14, w + 28, 24, 8);
    glColor4f(0.28f, 0.58f, 1.0f, 0.5f); rrLine(cx - w * 0.5f - 14, 14, w + 28, 24, 8);
    glColor4f(0.7f, 0.9f, 1.0f, 1.0f); txtC(F10, cx, 22, b);
    if (toastTimer > 0.0f) {
        float a = clamp01(toastTimer / 0.6f), tww = tw(F12, toastText);
        glColor4f(0.04f, 0.10f, 0.20f, 0.88f * a); rrFill(W * 0.5f - tww * 0.5f - 16, 50, tww + 32, 28, 10);
        glColor4f(0.35f, 0.75f, 1.0f, 0.9f * a); rrLine(W * 0.5f - tww * 0.5f - 16, 50, tww + 32, 28, 10);
        glColor4f(1, 1, 1, a); txtC(F12, W * 0.5f, 59, toastText);
    }
    if (paused) { glColor4f(1.0f, 0.3f, 0.3f, 0.65f + 0.35f * sinf(uiTime * 4.0f)); txtC(F18, W * 0.5f, windowHeight - 112.0f, "PAUSED  -  SPACE TO RESUME"); }
}

// ===================== MODAL WINDOWS =====================

static void dimScreen(float a) { glColor4f(0.0f, 0.01f, 0.03f, a); glRectf(0, 0, (float)windowWidth, (float)windowHeight); }
static void uiButton(float x, float y, float w, float h, const char* label, bool primary) {
    bool hv = inRect(mouseX, mouseY, x, y, w, h);
    if (primary) glColor4f(0.10f, hv ? 0.55f : 0.42f, hv ? 0.90f : 0.78f, 0.97f); else glColor4f(0.08f, hv ? 0.22f : 0.14f, hv ? 0.38f : 0.26f, 0.97f);
    rrFill(x, y, w, h, 8);
    glColor4f(0.45f, 0.82f, 1.0f, hv ? 1.0f : 0.6f); rrLine(x, y, w, h, 8);
    glColor4f(1, 1, 1, 1); txtC(F12, x + w * 0.5f, y + h * 0.5f - 4, label);
}

// ---- Welcome screen (first run only) ---------------------------------------
static void drawWelcome() {
    float x, y, w, h; centeredRect(660, 360, x, y, w, h);
    dimScreen(0.55f);
    panel(x, y, w, h, 1.0f);
    glColor4f(0.42f, 0.84f, 1.0f, 1); txtC(F18, x + w * 0.5f, y + h - 44, "WELCOME TO SOLAR SYSTEM INFINITY");
    glColor4f(0.75f, 0.82f, 0.95f, 1); txtC(F12, x + w * 0.5f, y + h - 66, "A cinematic, interactive journey around the Sun - three things to know:");
    static const char* titles[3] = { "CLICK A WORLD", "LOOK AROUND", "DISCOVER MORE" };
    static const char* lines[3][3] = {
        { "Click any planet, or the", "icons along the top, to", "fly there and explore it." },
        { "Left-drag to orbit the camera.", "Right-drag up / down to zoom.", "Esc always takes a step back." },
        { "Round buttons, bottom-left:", "help, tour and photos.", "Tab shows the full controls." } };
    float cw = (w - 80) / 3.0f, chh = h - 190;
    for (int i = 0; i < 3; i++) {
        float cx = x + 20 + i * (cw + 20), cy = y + 96, ix = cx + cw * 0.5f, iy = cy + chh - 34;
        glColor4f(0.06f, 0.12f, 0.22f, 0.85f); rrFill(cx, cy, cw, chh, 10);
        glColor4f(0.30f, 0.66f, 0.90f, 0.40f); rrLine(cx, cy, cw, chh, 10);
        glColor4f(0.45f, 0.85f, 1.0f, 1); glLineWidth(2.0f);
        if (i == 0) {          // planet with an arrow cursor
            disc(ix - 6, iy, 13, 0.25f, 0.5f, 0.95f, 1.0f);
            glColor4f(1, 1, 1, 1); glBegin(GL_TRIANGLES); glVertex2f(ix + 6, iy + 2); glVertex2f(ix + 6, iy - 16); glVertex2f(ix + 18, iy - 8); glEnd();
        }
        else if (i == 1) {   // mouse outline
            glBegin(GL_LINE_LOOP); for (int k = 0; k < 32; k++) { float t = 2 * PI * k / 32; glVertex2f(ix + cosf(t) * 10, iy + sinf(t) * 15); } glEnd();
            glBegin(GL_LINES); glVertex2f(ix, iy + 15); glVertex2f(ix, iy + 4); glVertex2f(ix - 10, iy + 3); glVertex2f(ix + 10, iy + 3); glEnd();
        }
        else {               // dock buttons in miniature
            for (int k = 0; k < 3; k++) circleLine(ix - 22 + k * 22, iy, 9, 20);
            txtC(F12, ix - 22, iy - 4, "?");
        }
        glLineWidth(1.0f);
        glColor4f(1.0f, 0.88f, 0.42f, 1); txtC(F12, ix, cy + chh - 72, titles[i]);
        glColor4f(0.85f, 0.90f, 1.0f, 1);
        for (int l = 0; l < 3; l++) txtC(F10, ix, cy + chh - 94 - l * 15, lines[i][l]);
    }
    uiButton(x + w * 0.5f - 100, y + 26, 200, 36, "Start exploring   (Enter)", true);
    glColor4f(0.60f, 0.70f, 0.85f, 0.9f); txtC(F10, x + w * 0.5f, y + 10, "Press H any time for every shortcut.  This screen only appears on the first run.");
}

// ---- Help window -----------------------------------------------------------
static void drawHelp() {
    float x, y, w, h; centeredRect(700, 440, x, y, w, h);
    dimScreen(0.45f);
    panel(x, y, w, h, 1.0f);
    glColor4f(0.42f, 0.84f, 1.0f, 1); txt(F18, x + 24, y + h - 38, "HOW TO EXPLORE");
    glColor4f(0.65f, 0.75f, 0.90f, 1); txt(F10, x + 24, y + h - 56, "Everything here is also clickable: the round dock buttons, the planet icons at the top, or Tab for the full control deck.");
    static const char* titles[4] = { "CAMERA", "NAVIGATE", "TIME", "SHOW" };
    static const char* items[4][7][2] = {
        { { "Left drag", "Orbit around the target" },{ "Right drag up/down", "Zoom in and out" },{ "Mouse wheel", "Zoom (if you have one)" },
          { "Arrows, PgUp/PgDn", "Orbit / zoom with the keyboard" },{ "C", "Free camera (W A S D, Q E)" },{ "Shift", "Fly faster in free camera" } },
        { { "Click / double-click", "Explore a planet / reset" },{ "1 - 8", "Jump to a planet" },{ "0", "Explore the Sun" },
          { "[  ]", "Previous / next world" },{ "R", "Back to the overview" },{ "V", "Automatic cinematic tour" },{ "Esc", "Step back (twice at the top quits)" } },
        { { "Space", "Pause / resume" },{ "+  -", "Faster / slower" },{ "Z", "Reverse time" } },
        { { "O L T G", "Orbits, labels, stars, glow" },{ "M B K N", "Moons, belt, comets, city lights" },{ "P", "Save a screenshot" },
          { "I  /  U  /  Tab", "Info panel / clock / controls" } } };
    float colW = (w - 72) * 0.5f;
    for (int g = 0; g < 4; g++) {
        float gx = x + 24 + (g % 2) * (colW + 24), gy = y + h - 92 - (g / 2) * 190;
        glColor4f(1.0f, 0.80f, 0.35f, 1); txt(F10, gx, gy, titles[g]);
        glColor4f(0.30f, 0.55f, 0.85f, 0.45f); glBegin(GL_LINES); glVertex2f(gx, gy - 6); glVertex2f(gx + colW, gy - 6); glEnd();
        for (int i = 0; i < 7 && items[g][i][0]; i++) {
            float ry = gy - 24 - i * 21, kw = tw(F10, items[g][i][0]) + 14;
            glColor4f(0.10f, 0.20f, 0.36f, 0.95f); rrFill(gx, ry - 5, kw, 17, 5);
            glColor4f(0.95f, 0.97f, 1.0f, 1); txt(F10, gx + 7, ry, items[g][i][0]);
            glColor4f(0.80f, 0.86f, 0.96f, 1); txt(F12, gx + 134, ry, items[g][i][1]);
        }
    }
    glColor4f(0.55f, 0.65f, 0.80f, 0.9f);
    txtC(F10, x + w * 0.5f, y + 14, "Sizes and distances are not to scale (the real Solar System is mostly empty space).   Press H or Esc to close.");
}

// ---- Quit confirmation -------------------------------------------------------
static void quitButtons(float& qx, float& sx, float& by) {
    float x, y, w, h; centeredRect(400, 150, x, y, w, h);
    by = y + 22; qx = x + w * 0.5f - 150; sx = x + w * 0.5f + 10;
}
static void drawQuit() {
    float x, y, w, h, qx, sx, by; centeredRect(400, 150, x, y, w, h); quitButtons(qx, sx, by);
    dimScreen(0.55f);
    panel(x, y, w, h, 1.0f);
    glColor4f(1, 1, 1, 1); txtC(F18, x + w * 0.5f, y + h - 44, "Leave Solar System Infinity?");
    glColor4f(0.65f, 0.75f, 0.90f, 1); txtC(F10, x + w * 0.5f, y + h - 64, "Your settings are saved.   Esc again also quits.");
    uiButton(qx, by, 140, 34, "Quit  (Y / Esc)", false);
    uiButton(sx, by, 140, 34, "Keep exploring  (N)", true);
}

// ===================== COURSE SECTION FEATURES =====================

// ---- Circle and arc (Section 8) --------------------------------------
static void drawCircle(double cx, double cy, double radius) {
    int steps = 30;
    double delta = 2 * PI / steps, angle = 0;
    glBegin(GL_TRIANGLE_FAN);
    glVertex2d(cx, cy);
    for (int i = 0; i <= steps; i++) { glVertex2d(cx + radius * cos(angle), cy + radius * sin(angle)); angle += delta; }
    glEnd();
}
static void drawArc(double cx, double cy, double start, double end, double radius) {
    int steps = 30;
    double delta = (end - start) / steps, angle = start;
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= steps; i++) { glVertex2d(cx + radius * cos(angle), cy + radius * sin(angle)); angle += delta; }
    glEnd();
}

// ---- Real-time analog clock (Section 7) ------------------------------
static double hAngle = 0, mAngle = 0, sAngle = 0;
static void updateClockAngles() {
    time_t t = time(NULL);
    struct tm now = *localtime(&t);
    hAngle = -(now.tm_hour / 12.0) * 360 - (now.tm_min / 60.0) * 30;
    mAngle = -(now.tm_min / 60.0) * 360;
    sAngle = -(now.tm_sec / 60.0) * 360;
}
static void clockHand(double angle, double halfWidth, double length) {
    glPushMatrix(); glRotated(angle, 0, 0, 1); glRectd(-halfWidth, 0, halfWidth, length); glPopMatrix();
}
static void drawClock() {
    if (!showClock) return;
    float cx = 70.0f, cy = windowHeight - 140.0f;
    glPushMatrix();
    glTranslatef(cx, cy, 0);
    glColor4f(0.02f, 0.05f, 0.10f, 0.85f); drawCircle(0, 0, 46);
    glColor4f(0.30f, 0.66f, 0.90f, 0.80f); drawArc(0, 0, 0, 2 * PI, 46);
    glLineWidth(2.0f); glColor4f(1.0f, 0.40f, 0.35f, 0.55f);
    drawArc(0, 0, PI * 0.5, PI * 0.5 + sAngle * PI / 180.0, 49);   // seconds progress around the rim
    glLineWidth(1.0f); glColor4f(1, 1, 1, 0.85f);
    for (int i = 0; i < 12; i++) { glPushMatrix(); glRotated(30 * i, 0, 0, 1); glRectd(42, 1, 35, -1); glPopMatrix(); }
    glColor4f(0.40f, 0.75f, 1.0f, 1); clockHand(hAngle, 2.0, 22);
    glColor4f(0.45f, 1.0f, 0.60f, 1); clockHand(mAngle, 1.5, 31);
    glColor4f(1.0f, 0.40f, 0.35f, 1); clockHand(sAngle, 0.8, 37);
    glColor4f(1, 1, 1, 1); drawCircle(0, 0, 3);
    glPopMatrix();
    glColor4f(0.55f, 0.68f, 0.88f, 0.8f); txtC(F10, cx, cy - 62, "LOCAL TIME");
}

// ---- Shooting stars (arrays + rand, Labs 4 and 5) --------------------
static const int SHOOT_COUNT = 5;
static float shootX[SHOOT_COUNT], shootY[SHOOT_COUNT], shootWait[SHOOT_COUNT];
static void newShootingStar(int i) {
    shootX[i] = frange(0.1f, 1.2f);      // fraction of the window width
    shootY[i] = frange(0.7f, 1.1f);      // fraction of the window height
    shootWait[i] = frange(1.0f, 9.0f);   // seconds before it appears
}
static void updateShootingStars(float dt) {
    for (int i = 0; i < SHOOT_COUNT; i++) {
        if (shootWait[i] > 0) { shootWait[i] -= dt; continue; }
        shootX[i] -= 0.45f * dt; shootY[i] -= 0.35f * dt;
        if (shootX[i] < -0.1f || shootY[i] < -0.1f) newShootingStar(i);
    }
}
static void drawShootingStars() {
    if (!showStars) return;
    beginHUD();
    glLineWidth(1.6f);
    glBegin(GL_LINES);
    for (int i = 0; i < SHOOT_COUNT; i++) {
        if (shootWait[i] > 0) continue;
        float x = shootX[i] * windowWidth, y = shootY[i] * windowHeight;
        glColor4f(1, 1, 1, 0.9f); glVertex2f(x, y);
        glColor4f(0.5f, 0.7f, 1.0f, 0.0f); glVertex2f(x + 70, y + 55);
    }
    glEnd();
    glLineWidth(1.0f);
    endHUD();
}

// ---- Mouse hover card (Section 8) ------------------------------------
static void drawHoverCard() {
    if (dragging || overUI(mouseX, mouseY)) return;
    int idx = pickObject(mouseX, windowHeight - mouseY);
    if (idx == -2 || (planetEnvironmentView() && idx != followIndex) || (sunEnvironmentView() && idx != -1)) return;
    char temp[64], dist[64];
    SPF(temp, "Temperature: %s", idx < 0 ? "5,500 C" : pinfo[idx].temp);
    if (idx < 0) SPF(dist, "Centre of the Solar System"); else SPF(dist, "Distance: %.2f AU from the Sun", pinfo[idx].au);
    bool here = (idx >= 0 && idx == followIndex && !freeCam) || (idx == -1 && sunEnvironmentView());
    float w = 214, h = 92, x = fmn(mouseX + 16.0f, windowWidth - w - 8.0f), y = fmn(mouseY + 12.0f, windowHeight - h - 8.0f);
    panel(x, y, w, h, 1.0f);
    glColor4f(1, 0.9f, 0.4f, 1);      txt(F12, x + 12, y + 72, idx < 0 ? "Sun" : planets[idx].name);
    glColor4f(0.6f, 0.8f, 1.0f, 1);   txt(F10, x + 12, y + 56, idx < 0 ? "G2V yellow dwarf star" : pinfo[idx].type);
    glColor4f(1, 1, 1, 1);            txt(F10, x + 12, y + 41, temp); txt(F10, x + 12, y + 27, dist);
    glColor4f(0.45f, 1.0f, 0.65f, 1); txt(F10, x + 12, y + 10, here ? "You are exploring this world" : "Click to explore");
}

// ---- Window title (Labs 4 and 5) -------------------------------------
static void updateWindowTitle() {
    static char last[128] = "";
    char title[128];
    SPF(title, "Solar System Infinity - %s - Speed %s%.2fx%s", followIndex >= 0 ? planets[followIndex].name : "Sun",
        reverseTime ? "-" : "", simulationSpeed, paused ? " - Paused" : "");
    if (strcmp(title, last) != 0) { strcpy(last, title); glutSetWindowTitle(title); }
}

// ===================== HUD =====================

static void drawContextHint() {   // one short line that always says what can be done right now
    float y = cinematicHUD ? 100.0f : CP_Y + CP_H + 8.0f;
    const float* c = NULL; const char* name = NULL; const char* hint;
    if (planetEnvironmentView()) { hint = "LEFT-DRAG TO ORBIT   -   RIGHT-DRAG TO ZOOM   -   [ ] NEXT WORLD   -   ESC BACK TO THE SYSTEM"; c = planets[followIndex].color; name = planets[followIndex].name; }
    else if (sunEnvironmentView()) { hint = "LEFT-DRAG TO ORBIT   -   RIGHT-DRAG TO ZOOM   -   ESC BACK TO THE SYSTEM"; name = "THE SUN"; }
    else if (freeCam) hint = "W A S D MOVE   -   Q / E DOWN / UP   -   LEFT-DRAG TO LOOK   -   SHIFT FAST   -   C EXIT FREE CAMERA";
    else if (cinematicHUD) hint = "CLICK A WORLD TO EXPLORE   -   LEFT-DRAG TO ROTATE   -   RIGHT-DRAG TO ZOOM   -   H FOR HELP";
    else hint = "TAB: cinematic layout     H: help     hover any button to see its key";
    glColor4f(0.62f, 0.76f, 0.92f, 0.85f);   // wraps onto a second line in narrow windows
    drawWrapped(F10, 20, y, (infoPanelVisible ? stripRightEdge() : windowWidth - 15.0f) - 40.0f, 13, hint);
    if (name) {
        if (c) glColor4f(c[0], c[1], c[2], 0.95f); else glColor4f(1.0f, 0.76f, 0.28f, 0.95f);
        txt(F10, 20, y + 18, "EXPLORING  //  ");
        glColor4f(0.90f, 0.94f, 1.0f, 0.95f); txt(F10, 112, y + 18, name);
    }
}

static void drawHUD() {
    beginHUD();
    tipShow = false;
    drawLensFlare();
    drawLabels();
    drawTitlePanel();
    drawStrip();
    if (infoPanelVisible) drawDashboard();
    else { glColor4f(0.60f, 0.78f, 0.95f, 0.78f); txtR(F10, windowWidth - 22.0f, windowHeight - 24.0f, "I  /  SHOW INFO"); }
    drawStatus();
    drawClock();
    drawContextHint();
    if (cinematicHUD) drawDock();
    else { if (minimapFits()) drawMinimap(); drawControls(); }
    if (!anyModal()) { drawHoverCard(); drawTip(); }
    if (showHelp) drawHelp();
    if (showWelcome) drawWelcome();
    if (quitConfirm) drawQuit();
    endHUD();
}

static void showLoading(const char* what, float frac) {
    glClearColor(0.002f, 0.004f, 0.02f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    beginHUD();
    float cx = windowWidth * 0.5f, cy = windowHeight * 0.5f;
    glPointSize(2.0f); glBegin(GL_POINTS);                // a few fixed "stars"
    for (int i = 0; i < 140; i++) { float b = 0.3f + 0.7f * hash3(i, 5, 5, 9); glColor4f(b, b, b, 1); glVertex2f(hash3(i, 1, 2, 9) * windowWidth, hash3(i, 7, 3, 9) * windowHeight); }
    glEnd(); glPointSize(1.0f);
    disc(cx, cy + 92, 26, 1.0f, 0.75f, 0.2f, 1.0f);
    glColor4f(0.35f, 0.82f, 1.0f, 1); txtC(F18, cx, cy + 40, "SOLAR SYSTEM INFINITY  |  CINEMATIC PLANETARIUM");
    char b[96]; SPF(b, "Painting worlds: %s ...", what);
    glColor4f(0.8f, 0.9f, 1, 1); txtC(F12, cx, cy + 5, b);
    bar(cx - 200, cy - 25, 400, 10, frac, 0.3f, 0.75f, 1.0f, 1.0f);
    SPF(b, "%d%%", (int)(frac * 100.0f + 0.5f));
    glColor4f(0.6f, 0.75f, 0.95f, 1); txtC(F10, cx, cy - 45, b);
    endHUD();
    glutSwapBuffers();
}

// ===================== UI ANIMATION / PER-FRAME UPDATE =====================

static void updateUIAnim(float dt) {
    uiTime += dt;
    panelAnim = fmn(1.0f, panelAnim + dt * 3.0f);
    float targetH = fmn(selectedPlanet >= 0 ? 548.0f : 362.0f, fmx(220.0f, (float)windowHeight - 92.0f));
    animPanelH += (targetH - animPanelH) * (1.0f - expf(-10.0f * dt));
    float k = 1.0f - expf(-7.0f * dt), kh = 1.0f - expf(-14.0f * dt);
    animDist += ((selectedPlanet >= 0 ? pinfo[selectedPlanet].au / 30.1f : 0.0f) - animDist) * k;
    animSpeed += ((selectedPlanet >= 0 ? pinfo[selectedPlanet].speedKms / 47.4f : 0.0f) - animSpeed) * k;
    labelFade += ((showLabels ? 1.0f : 0.0f) - labelFade) * (1.0f - expf(-9.0f * dt));
    if (toastTimer > 0.0f) toastTimer -= dt;
    for (int i = 0; i < GRID_COUNT; i++) {
        float x, y, w, h; buttonRect(i, x, y, w, h);
        btnHover[i] += ((!cinematicHUD && !anyModal() && inRect(mouseX, mouseY, x, y, w, h) ? 1.0f : 0.0f) - btnHover[i]) * kh;
    }
    for (int i = 0; i < DOCK_COUNT; i++) {
        float cx, cy; dockCenter(i, cx, cy);
        dockHover[i] += ((cinematicHUD && !anyModal() && inCircle(mouseX, mouseY, cx, cy, DOCK_R) ? 1.0f : 0.0f) - dockHover[i]) * kh;
    }
}

// ===================== GLUT CALLBACKS =====================

static void display() {
    glClearColor(0.002f, 0.003f, 0.015f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(50.0, (double)windowWidth / (double)windowHeight, 0.05, 700.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(renderEye.x, renderEye.y, renderEye.z, renderLook.x, renderLook.y, renderLook.z, 0, 1, 0);
    glGetDoublev(GL_MODELVIEW_MATRIX, gModel);
    glGetDoublev(GL_PROJECTION_MATRIX, gProj);
    glGetIntegerv(GL_VIEWPORT, gView);
    camR = V3((float)gModel[0], (float)gModel[4], (float)gModel[8]);
    camU = V3((float)gModel[1], (float)gModel[5], (float)gModel[9]);
    drawStarfield();
    drawShootingStars();
    setupLighting();
    if (planetEnvironmentView()) drawPlanet(followIndex);         // a focused planet becomes its own scene
    else if (sunEnvironmentView()) { drawSunBody(); drawSunEffects(); }
    else {
        if (showOrbits) drawOrbits();
        drawTrails();
        drawSunBody();
        for (int i = 0; i < PLANET_COUNT; i++) drawPlanet(i);
        drawOuterSystem();
        if (showAsteroids) drawAsteroids();
        if (showComets) drawCometBodies();
        drawSunEffects();
        if (showComets) drawCometTails();
    }
    if (screenshotPending) { screenshotPending = false; saveScreenshot(); }   // clean scene, without the interface
    drawHUD();
    glutSwapBuffers();
}

static void reshape(int w, int h) {
    if (h == 0) h = 1;
    windowWidth = w; windowHeight = h;
    glViewport(0, 0, w, h);
    if (w < 1000) cinematicHUD = true;   // the full control deck needs a wide window
    glutPostRedisplay();
}

static void onTimer(int value) {
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = clampf((now - previousTime) / 1000.0f, 0.0f, 0.05f);   // cap prevents jumps after a pause
    previousTime = now;
    fpsFrames++; fpsTimer += dt;
    if (fpsTimer >= 0.5f) { fps = fpsFrames / fpsTimer; fpsFrames = 0; fpsTimer = 0.0f; }
    updateSimulation(paused ? 0.0f : dt * simulationSpeed * (reverseTime ? -1.0f : 1.0f));
    if (cinematicTour && !paused) {
        tourTimer += dt;
        if (tourTimer >= 6.5f) { tourTimer = 0.0f; tourTarget = (tourTarget + 1) % PLANET_COUNT; focusOn(tourTarget); }
        goalYaw += 0.12f * dt;                        // slow cinematic drift around the target
    }
    if (!anyModal()) {                                // held arrow keys keep rotating
        rotateCamera(((arrowDown[2] ? 1.0f : 0.0f) - (arrowDown[0] ? 1.0f : 0.0f)) * 1.2f * dt,
            ((arrowDown[1] ? 1.0f : 0.0f) - (arrowDown[3] ? 1.0f : 0.0f)) * 1.2f * dt);
    }
    updateCamera(dt);
    updateUIAnim(dt);
    updateShootingStars(paused ? 0.0f : dt);
    updateClockAngles();
    updateWindowTitle();
    glutPostRedisplay();
    glutTimerFunc(15, onTimer, 0);   // a timer fires once, so start the next one
}

// ===================== INPUT =====================

static void quitNow() { saveSettings(); exit(0); }
static void dismissWelcome() { showWelcome = false; firstRun = false; saveSettings(); }

// Esc walks back one step at a time; at the top it asks, and a second Esc quits.
static void escapeStep() {
    if (quitConfirm) quitNow();
    else if (showWelcome) dismissWelcome();
    else if (showHelp) showHelp = false;
    else if (cinematicTour) { cinematicTour = false; setToast("Cinematic tour stopped"); }
    else if (freeCam) toggleFreeCam();
    else if (followIndex >= 0 || sunExploreView) resetOverview();
    else quitConfirm = true;
}

static void cycleFocus(int dir) {
    int next = followIndex + dir;
    if (next >= PLANET_COUNT) next = -1;
    if (next < -1) next = PLANET_COUNT - 1;
    focusOn(next);
}

static void keyboard(unsigned char key, int x, int y) {
    shiftDown = (glutGetModifiers() & GLUT_ACTIVE_SHIFT) != 0;
    unsigned char k = (unsigned char)tolower(key);
    if (key == 27) { escapeStep(); return; }          // modal windows take the keyboard first
    if (quitConfirm) { if (k == 'y' || key == 13) quitNow(); else if (k == 'n') quitConfirm = false; return; }
    if (showWelcome) { dismissWelcome(); return; }
    if (showHelp && (k == 'h' || key == '?')) { showHelp = false; return; }
    keyDown[k] = true;
    static const char keys[] = "zoltgmbkncrpvh";    // letter -> action
    static const int acts[] = { A_REVERSE, A_ORBITS, A_LABELS, A_STARS, A_ATMOS, A_MOONS, A_ASTEROIDS, A_COMETS, A_CITY, A_FREECAM, A_RESET, A_PHOTO, A_TOUR, A_HELP };
    const char* hit = (k >= 'a' && k <= 'z') ? strchr(keys, k) : NULL;
    if (hit) doAction(acts[hit - keys]);
    switch (key) {
    case ' ': doAction(A_PAUSE); break;
    case '+': case '=': doAction(A_FASTER); break;
    case '-': case '_': doAction(A_SLOWER); break;
    case 9: doAction(A_CONTROLS); break;
    case '[': cycleFocus(-1); break;
    case ']': cycleFocus(1); break;
    case '0': focusOn(-1); break;
    case '?': doAction(A_HELP); break;
    case 'i': case 'I': infoPanelVisible = !infoPanelVisible; setToast(infoPanelVisible ? "Planet information shown" : "Planet information hidden"); break;
    case 'u': case 'U': showClock = !showClock; break;
    }
    if (key >= '1' && key <= '8') { cinematicTour = false; focusOn(key - '1'); }
}

static void keyboardUp(unsigned char key, int x, int y) {
    shiftDown = (glutGetModifiers() & GLUT_ACTIVE_SHIFT) != 0;
    keyDown[(unsigned char)tolower(key)] = false;
}

static void rotateCamera(float dx, float dy) {
    if (!freeCam) { goalYaw -= dx; goalPitch = clampf(goalPitch + dy, -1.5f, 1.5f); }
    else { freeYaw -= dx; freePitch = clampf(freePitch - dy, -1.5f, 1.5f); }
}
// amount > 0 zooms in. Used by the wheel, PgUp/PgDn and right-drag.
static void zoomBy(float amount) {
    if (!freeCam) goalDist = clampf(goalDist * expf(-amount), fmx(0.65f, minOrbitDist()), 90.0f);
    else freePos = freePos + freeForward() * (amount * 8.0f * (1.0f + 0.1f * len3(freePos)));
}

static void specialKeyboard(int key, int x, int y) {
    if (key == GLUT_KEY_F1) { doAction(A_HELP); return; }
    if (anyModal()) return;
    if (key >= GLUT_KEY_LEFT && key <= GLUT_KEY_DOWN) arrowDown[key - GLUT_KEY_LEFT] = true;
    switch (key) {
    case GLUT_KEY_UP:    rotateCamera(0, 0.08f); break;
    case GLUT_KEY_DOWN:  rotateCamera(0, -0.08f); break;
    case GLUT_KEY_LEFT:  rotateCamera(-0.08f, 0); break;
    case GLUT_KEY_RIGHT: rotateCamera(0.08f, 0); break;
    case GLUT_KEY_PAGE_UP:   zoomBy(0.128f); break;
    case GLUT_KEY_PAGE_DOWN: zoomBy(-0.128f); break;
    }
}
static void specialUp(int key, int x, int y) {
    if (key >= GLUT_KEY_LEFT && key <= GLUT_KEY_DOWN) arrowDown[key - GLUT_KEY_LEFT] = false;
}

// returns true when the press was used by the interface
static bool handleUIPress(int mx, int my) {
    if (quitConfirm) {
        float qx, sx, by; quitButtons(qx, sx, by);
        if (inRect(mx, my, qx, by, 140, 34)) quitNow();
        if (inRect(mx, my, sx, by, 140, 34)) quitConfirm = false;
        return true;
    }
    if (showWelcome) { dismissWelcome(); return true; }
    if (showHelp) { showHelp = false; return true; }
    if (cinematicHUD) {
        for (int i = 0; i < DOCK_COUNT; i++) { float cx, cy; dockCenter(i, cx, cy); if (inCircle(mx, my, cx, cy, DOCK_R + 2)) { doAction(dockActions[i]); return true; } }
    }
    else {
        for (int i = 0; i < GRID_COUNT; i++) { float x, y, w, h; buttonRect(i, x, y, w, h); if (inRect(mx, my, x, y, w, h)) { doAction(i); return true; } }
        float sx, sy, sw, sh; sliderRect(sx, sy, sw, sh);
        if (inRect(mx, my, sx - 8, sy - 8, sw + 16, sh + 16)) { sliderDragging = true; setSpeedFromSlider(mx); return true; }
    }
    for (int i = 0; i < 9; i++)
        if (inCircle(mx, my, stripCenterX(i), stripCenterY(), fmn(16.0f, stripStep() * 0.5f))) { cinematicTour = false; focusOn(i - 1); return true; }
    if (!infoPanelVisible && inRect(mx, my, windowWidth - 130.0f, windowHeight - 34.0f, 120.0f, 24.0f)) { infoPanelVisible = true; return true; }
    if (cinematicHUD || !minimapFits()) return false;   // the orbit map belongs to the full control deck
    float mmx, mmy; minimapRect(mmx, mmy);
    float cx = mmx + MM_W * 0.5f, cy = mmy + 95.0f, sc = 80.0f / 21.0f;
    for (int i = 0; i < PLANET_COUNT; i++)
        if (inCircle(mx, my, cx + planetPositions[i].x * sc, cy - planetPositions[i].z * sc, 9)) { focusOn(i); return true; }
    if (inCircle(mx, my, cx, cy, 8)) { focusOn(-1); return true; }
    return false;
}

static void handleSceneClick(int x, int y) {
    int idx = pickObject(x, y);
    if ((planetEnvironmentView() && idx != followIndex) || (sunEnvironmentView() && idx != -1)) idx = -2;   // hidden bodies are not clickable
    int now = glutGet(GLUT_ELAPSED_TIME);
    bool dbl = (now - lastClickTime < 350) && abs(x - lastClickX) < 6 && abs(y - lastClickY) < 6;
    if (idx != -2) cinematicTour = false;
    if (dbl) { if (idx == -2) resetOverview(); else focusOn(idx); lastClickTime = 0; }
    else {
        if (idx != -2 && !(idx == followIndex && idx >= 0)) focusOn(idx);
        lastClickTime = now; lastClickX = x; lastClickY = y;
    }
}

static void mouse(int button, int state, int x, int y) {
    mouseX = x; mouseY = windowHeight - y;
    if (button == GLUT_LEFT_BUTTON || button == GLUT_RIGHT_BUTTON) {
        if (state == GLUT_DOWN) {
            pressX = lastX = x; pressY = lastY = y; dragMoved = false; dragButton = button;
            if (button == GLUT_LEFT_BUTTON && handleUIPress(mouseX, mouseY)) { dragging = false; return; }
            dragging = !overUI(mouseX, mouseY);
        }
        else {
            sliderDragging = false;
            if (dragging && button == GLUT_LEFT_BUTTON && !dragMoved) handleSceneClick(x, y);
            dragging = false;
        }
    }
    if (state == GLUT_DOWN && (button == 3 || button == 4) && !anyModal()) zoomBy(button == 3 ? 0.128f : -0.128f);   // wheel
}

static void mouseMotion(int x, int y) {
    mouseX = x; mouseY = windowHeight - y;
    if (sliderDragging) { setSpeedFromSlider(mouseX); return; }
    if (!dragging) return;
    if (abs(x - pressX) > 3 || abs(y - pressY) > 3) dragMoved = true;
    if (dragMoved) {
        if (dragButton == GLUT_RIGHT_BUTTON) zoomBy((lastY - y) * 0.01f);   // right-drag up = zoom in
        else rotateCamera((x - lastX) * (freeCam ? 0.004f : 0.006f), (y - lastY) * (freeCam ? 0.004f : 0.006f));
    }
    lastX = x; lastY = y;
}

static void passiveMotion(int x, int y) { mouseX = x; mouseY = windowHeight - y; }

// ===================== MAIN =====================

static void initScene() {
    srand(7);
    for (int i = 0; i < ASTEROID_COUNT; i++) {        // asteroid belt between Mars and Jupiter
        Asteroid& a = asteroids[i];
        a.r = BELT_CENTER + (frand() + frand() + frand() - 1.5f) * 0.75f;
        a.angle = frange(0, 360);
        a.speed = 231.6f / powf(a.r, 1.5f) * 0.9f;
        a.y = (frand() + frand() - 1.0f) * 0.18f;
        float s = frand();
        a.size = 0.025f + s * s * 0.075f;
        a.rot = frange(0, 360); a.rotSpeed = frange(20, 120);
        Vec3 ax = randDir(); a.ax = ax.x; a.ay = ax.y; a.az = ax.z;
        a.shade = frange(0.35f, 0.65f);
        a.rock = rand() % 3;
    }
    for (int i = 0; i < KUIPER_COUNT; ++i) {
        KuiperObject& k = kuiper[i];
        k.orbit = frange(KUIPER_INNER, KUIPER_OUTER); k.angle = frange(0.0f, 360.0f); k.y = frange(-0.42f, 0.42f);
        k.size = frange(0.008f, 0.025f); k.shade = frange(0.15f, 1.0f); k.speed = 231.6f / powf(k.orbit, 1.5f) * 0.85f;
    }
    for (int i = 0; i < FLARE_COUNT; i++) respawnFlare(flares[i], true);
    memset(sunPart, 0, sizeof(sunPart));
    for (int c = 0; c < 2; c++) { memset(comets[c].parts, 0, sizeof(comets[c].parts)); computeCometPos(comets[c]); }
    for (int i = 0; i < SHOOT_COUNT; i++) newShootingStar(i);
    computePlanetPositions();
    buildAtmosphereGrid();
    time_t t = time(NULL);                            // the simulated calendar starts today
    struct tm now = *localtime(&t);
    startY = now.tm_year + 1900; startM = now.tm_mon + 1; startD = now.tm_mday;
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(WINDOW_W, WINDOW_H);
    glutInitWindowPosition(60, 40);
    if (glutCreateWindow("Solar System Infinity - Cinematic Explorer") <= 0) {
        fprintf(stderr, "Failed to create the OpenGL window. Check your freeglut installation.\n");
        return EXIT_FAILURE;
    }
    glutIgnoreKeyRepeat(1);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_POINT_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    quadric = gluNewQuadric();
    if (quadric == NULL) { fprintf(stderr, "Failed to create the GLU sphere renderer.\n"); return EXIT_FAILURE; }
    gluQuadricTexture(quadric, GL_TRUE);
    gluQuadricNormals(quadric, GLU_SMOOTH);
    createTextures();
    loadExternalTextureOverrides();
    rockList[0] = glGenLists(3);
    if (rockList[0] == 0) { fprintf(stderr, "Failed to allocate OpenGL display lists for asteroid meshes.\n"); return EXIT_FAILURE; }
    for (int i = 0; i < 3; i++) { rockList[i] = rockList[0] + i; buildRock(rockList[i], i + 1); }
    buildStars();
    initScene();
    loadSettings();
    showWelcome = firstRun;
    srand((unsigned)time(NULL));
    atexit(saveSettings);                             // also save when the window is closed
    updateCamera(0.0f);                               // initial camera pose
    transT = 1.0f;
    previousTime = glutGet(GLUT_ELAPSED_TIME);
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutKeyboardUpFunc(keyboardUp);
    glutSpecialFunc(specialKeyboard);
    glutSpecialUpFunc(specialUp);
    glutMouseFunc(mouse);
    glutMotionFunc(mouseMotion);
    glutPassiveMotionFunc(passiveMotion);
    onTimer(0);                                       // first call starts the timer chain
    glutMainLoop();
    return 0;
}