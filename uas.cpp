#include <GL/glut.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <vector>

// ─── State ───────────────────────────────────────────────────────────────────
static bool  paused = false;
static float speed  = 1.0f;

// Sudut orbit
static float angleMercury = 0.0f;
static float angleVenus   = 0.0f;
static float angleEarth   = 0.0f;
static float angleMoon    = 0.0f;
static float angleMars    = 0.0f;
static float angleSaturn  = 0.0f;

// Self-rotation
static float rotSun     = 0.0f;
static float rotMercury = 0.0f;
static float rotVenus   = 0.0f;
static float rotEarth   = 0.0f;
static float rotMars    = 0.0f;
static float rotSaturn  = 0.0f;

// ─── Kamera ──────────────────────────────────────────────────────────────────
static float camYaw   =  30.0f;
static float camPitch =  25.0f;
static float camDist  =  22.0f;
static int   lastMouseX = 0, lastMouseY = 0;
static bool  mouseDown  = false;

// ─── Trail ───────────────────────────────────────────────────────────────────
#define TRAIL_LEN 120
struct Vec3 { float x, y, z; };

struct Trail {
    Vec3 pts[TRAIL_LEN];
    int  head = 0;
    int  count = 0;
    float r, g, b;
};

static Trail trailMercury, trailVenus, trailEarth, trailMars, trailSaturn;

void trailPush(Trail& t, float x, float y, float z) {
    t.pts[t.head] = {x, y, z};
    t.head = (t.head + 1) % TRAIL_LEN;
    if (t.count < TRAIL_LEN) t.count++;
}

void trailDraw(const Trail& t) {
    if (t.count < 2) return;
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i < t.count; i++) {
        int idx = (t.head - t.count + i + TRAIL_LEN) % TRAIL_LEN;
        float alpha = (float)i / t.count * 0.6f;
        glColor4f(t.r, t.g, t.b, alpha);
        glVertex3f(t.pts[idx].x, t.pts[idx].y, t.pts[idx].z);
    }
    glEnd();
}

// ─── Bintang ─────────────────────────────────────────────────────────────────
#define STAR_COUNT 600
struct Star { float x, y, z, brightness; };
static Star stars[STAR_COUNT];

void initStars() {
    srand(42);
    for (int i = 0; i < STAR_COUNT; i++) {
        // Titik acak di bola besar radius ~80
        float theta = ((float)rand() / RAND_MAX) * 2.0f * 3.14159265f;
        float phi   = acos(1.0f - 2.0f * (float)rand() / RAND_MAX);
        float r = 75.0f + ((float)rand() / RAND_MAX) * 10.0f;
        stars[i].x = r * sinf(phi) * cosf(theta);
        stars[i].y = r * sinf(phi) * sinf(theta);
        stars[i].z = r * cosf(phi);
        stars[i].brightness = 0.4f + ((float)rand() / RAND_MAX) * 0.6f;
    }
}

void drawStars() {
    glDisable(GL_LIGHTING);
    glPointSize(1.5f);
    glBegin(GL_POINTS);
    for (int i = 0; i < STAR_COUNT; i++) {
        float b = stars[i].brightness;
        glColor3f(b, b, b * 0.95f + 0.05f);   // sedikit kebiruan
        glVertex3f(stars[i].x, stars[i].y, stars[i].z);
    }
    glEnd();
    glPointSize(1.0f);
    glEnable(GL_LIGHTING);
}

// ─── Planet ───────────────────────────────────────────────────────────────────
struct Planet {
    float orbitRadius;
    float orbitSpeed;
    float selfSpeed;
    float radius;
    float r, g, b;
    const char* name;
};

static Planet mercury = { 3.5f, 4.7f, 1.2f, 0.25f, 0.72f, 0.72f, 0.72f, "Mercury" };
static Planet venus   = { 5.5f, 1.8f, 0.8f, 0.55f, 0.95f, 0.70f, 0.20f, "Venus"   };
static Planet earth   = { 8.0f, 1.1f, 2.0f, 0.60f, 0.20f, 0.50f, 0.90f, "Earth"   };
static Planet mars    = {11.0f, 0.6f, 1.8f, 0.40f, 0.85f, 0.35f, 0.15f, "Mars"    };
static Planet saturn  = {16.0f, 0.3f, 2.5f, 0.90f, 0.90f, 0.80f, 0.55f, "Saturn"  };

// ─── Util ─────────────────────────────────────────────────────────────────────
static void drawOrbitRing(float r) {
    glDisable(GL_LIGHTING);
    glColor4f(0.4f, 0.4f, 0.5f, 0.35f);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 180; i++) {
        float a = i * 2.0f * 3.14159265f / 180.0f;
        glVertex3f(r * cosf(a), 0.0f, r * sinf(a));
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

// Gambar teks 3D sebagai billboard (selalu menghadap kamera)
static void drawLabel(const char* text, float x, float y, float z) {
    glDisable(GL_LIGHTING);
    glColor3f(0.9f, 0.9f, 0.9f);
    glRasterPos3f(x, y + 0.15f, z);
    for (const char* c = text; *c; c++)
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_10, *c);
    glEnable(GL_LIGHTING);
}

// Posisi planet dalam dunia
static Vec3 planetPos(float orbitRadius, float orbitAngle) {
    float rad = orbitAngle * 3.14159265f / 180.0f;
    return { orbitRadius * cosf(rad), 0.0f, orbitRadius * sinf(rad) };
}

// Glow berlapis — beberapa sphere besar transparan
static void drawGlow(float baseRadius, float r, float g, float b) {
    glDisable(GL_LIGHTING);
    glDepthMask(GL_FALSE);   // jangan tulis ke depth buffer saat glow
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    // 3 lapisan glow
    glColor4f(r, g, b * 0.5f, 0.07f);
    glutSolidSphere(baseRadius * 2.8f, 24, 24);
    glColor4f(r, g * 0.9f, b * 0.3f, 0.12f);
    glutSolidSphere(baseRadius * 2.0f, 24, 24);
    glColor4f(r, g * 0.8f, b * 0.1f, 0.18f);
    glutSolidSphere(baseRadius * 1.5f, 24, 24);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);    // aktifkan kembali
    glEnable(GL_LIGHTING);
}

// Cincin Saturn
static void drawSaturnRings() {
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    int steps = 200;
    float innerR = 1.25f, outerR = 2.2f;

    // Gambar sebagai triangle strip melingkar
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= steps; i++) {
        float a = i * 2.0f * 3.14159265f / steps;
        float ca = cosf(a), sa = sinf(a);

        // Variasi transparansi untuk efek alami
        float t = 0.5f + 0.3f * sinf(a * 7.0f);
        glColor4f(0.82f, 0.72f, 0.50f, t * 0.55f);
        glVertex3f(outerR * ca, 0.0f, outerR * sa);
        glColor4f(0.70f, 0.62f, 0.42f, t * 0.35f);
        glVertex3f(innerR * ca, 0.0f, innerR * sa);
    }
    glEnd();

    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static void drawPlanet(const Planet& p, float orbitAngle, float selfAngle, Trail& trail) {
    Vec3 pos = planetPos(p.orbitRadius, orbitAngle);
    trailPush(trail, pos.x, pos.y, pos.z);

    glPushMatrix();
        glRotatef(orbitAngle, 0, 1, 0);
        glTranslatef(p.orbitRadius, 0, 0);
        glRotatef(selfAngle, 0, 1, 0);
        glColor3f(p.r, p.g, p.b);
        glutSolidSphere(p.radius, 32, 32);

        // Label nama
        drawLabel(p.name, 0.0f, p.radius, 0.0f);
    glPopMatrix();
}

// ─── Display ──────────────────────────────────────────────────────────────────
void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    float yawRad   = camYaw   * 3.14159265f / 180.0f;
    float pitchRad = camPitch * 3.14159265f / 180.0f;
    float eyeX = camDist * cosf(pitchRad) * sinf(yawRad);
    float eyeY = camDist * sinf(pitchRad);
    float eyeZ = camDist * cosf(pitchRad) * cosf(yawRad);
    gluLookAt(eyeX, eyeY, eyeZ,  0, 0, 0,  0, 1, 0);

    // Update light position (ikut kamera)
    GLfloat lightPos[] = {0.0f, 0.0f, 0.0f, 1.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);

    // Bintang
    drawStars();

    // Matahari + glow
    glPushMatrix();
        glRotatef(rotSun, 0, 1, 0);
        drawGlow(1.2f, 1.0f, 0.85f, 0.2f);
        glColor3f(1.0f, 0.92f, 0.25f);
        glutSolidSphere(1.2f, 48, 48);
    glPopMatrix();

    // Orbit rings
    drawOrbitRing(mercury.orbitRadius);
    drawOrbitRing(venus.orbitRadius);
    drawOrbitRing(earth.orbitRadius);
    drawOrbitRing(mars.orbitRadius);
    drawOrbitRing(saturn.orbitRadius);

    // Trail (sebelum planet supaya tertimpa)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    trailDraw(trailMercury);
    trailDraw(trailVenus);
    trailDraw(trailEarth);
    trailDraw(trailMars);
    trailDraw(trailSaturn);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glDisable(GL_BLEND);

    // Planet
    drawPlanet(mercury, angleMercury, rotMercury, trailMercury);
    drawPlanet(venus,   angleVenus,   rotVenus,   trailVenus);
    drawPlanet(earth,   angleEarth,   rotEarth,   trailEarth);
    drawPlanet(mars,    angleMars,    rotMars,    trailMars);

    // Saturn (khusus — ada cincin)
    {
        Vec3 pos = planetPos(saturn.orbitRadius, angleSaturn);
        trailPush(trailSaturn, pos.x, pos.y, pos.z);
        glPushMatrix();
            glRotatef(angleSaturn, 0, 1, 0);
            glTranslatef(saturn.orbitRadius, 0, 0);
            // Miringkan sedikit agar cincin terlihat
            glRotatef(27.0f, 1, 0, 0);
            glRotatef(rotSaturn, 0, 1, 0);
            glColor3f(saturn.r, saturn.g, saturn.b);
            glutSolidSphere(saturn.radius, 40, 40);
            drawSaturnRings();
            drawLabel(saturn.name, 0.0f, saturn.radius, 0.0f);
        glPopMatrix();
    }

    // Bulan Bumi
    glPushMatrix();
        glRotatef(angleEarth, 0, 1, 0);
        glTranslatef(earth.orbitRadius, 0, 0);
        glRotatef(angleMoon, 0, 1, 0);
        glTranslatef(1.1f, 0, 0);
        glColor3f(0.75f, 0.75f, 0.75f);
        glutSolidSphere(0.18f, 20, 20);
        drawLabel("Moon", 0.0f, 0.18f, 0.0f);
    glPopMatrix();

    // ── HUD ──────────────────────────────────────────────────────────────────
    int vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrtho(0, vp[2], 0, vp[3], -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_LIGHTING);

    // Background HUD semi-transparan
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.1f, 0.55f);
    glBegin(GL_QUADS);
        glVertex2i(0, 0);
        glVertex2i(vp[2], 0);
        glVertex2i(vp[2], 28);
        glVertex2i(0, 28);
    glEnd();
    glDisable(GL_BLEND);

    glColor3f(0.85f, 0.90f, 1.0f);
    char buf[192];
    sprintf(buf,
        "SPACE: %-5s  |  +/-: Speed %.1fx  |  Drag: Rotate  |  Scroll: Zoom  |  R: Reset kamera",
        paused ? "PLAY" : "PAUSE", speed);
    glRasterPos2i(10, 8);
    for (char* c = buf; *c; c++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, *c);

    glEnable(GL_LIGHTING);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glutSwapBuffers();
}

// ─── Timer ────────────────────────────────────────────────────────────────────
void timer(int) {
    if (!paused) {
        float s = speed;
        angleMercury = fmodf(angleMercury + mercury.orbitSpeed * s, 360.0f);
        angleVenus   = fmodf(angleVenus   + venus.orbitSpeed   * s, 360.0f);
        angleEarth   = fmodf(angleEarth   + earth.orbitSpeed   * s, 360.0f);
        angleMoon    = fmodf(angleMoon    + 8.0f * s, 360.0f);   // bulan cepat
        angleMars    = fmodf(angleMars    + mars.orbitSpeed    * s, 360.0f);
        angleSaturn  = fmodf(angleSaturn  + saturn.orbitSpeed  * s, 360.0f);

        rotSun     = fmodf(rotSun     + 0.2f * s, 360.0f);
        rotMercury = fmodf(rotMercury + mercury.selfSpeed * s, 360.0f);
        rotVenus   = fmodf(rotVenus   + venus.selfSpeed   * s, 360.0f);
        rotEarth   = fmodf(rotEarth   + earth.selfSpeed   * s, 360.0f);
        rotMars    = fmodf(rotMars    + mars.selfSpeed    * s, 360.0f);
        rotSaturn  = fmodf(rotSaturn  + saturn.selfSpeed  * s, 360.0f);
    }
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

// ─── Reshape ──────────────────────────────────────────────────────────────────
void reshape(int w, int h) {
    if (h == 0) h = 1;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)w / h, 0.1, 300.0);
}

// ─── Keyboard ─────────────────────────────────────────────────────────────────
void keyboard(unsigned char key, int, int) {
    switch (key) {
        case ' ':  paused = !paused; break;
        case '+':
        case '=':  speed = fminf(speed + 0.5f, 10.0f); break;
        case '-':  speed = fmaxf(speed - 0.5f,  0.5f); break;
        case 'r':
        case 'R':  camYaw = 30.0f; camPitch = 25.0f; camDist = 22.0f; break;
        case 27:   exit(0);
    }
    glutPostRedisplay();
}

// ─── Mouse ────────────────────────────────────────────────────────────────────
void mouseButton(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        mouseDown = (state == GLUT_DOWN);
        lastMouseX = x; lastMouseY = y;
    }
    if (button == 3) camDist = fmaxf(camDist - 1.0f,  3.0f);
    if (button == 4) camDist = fminf(camDist + 1.0f, 60.0f);
    glutPostRedisplay();
}

void mouseMotion(int x, int y) {
    if (!mouseDown) return;
    camYaw   += (x - lastMouseX) * 0.5f;
    camPitch -= (y - lastMouseY) * 0.5f;
    if (camPitch >  89.0f) camPitch =  89.0f;
    if (camPitch < -89.0f) camPitch = -89.0f;
    lastMouseX = x; lastMouseY = y;
    glutPostRedisplay();
}

// ─── Main ─────────────────────────────────────────────────────────────────────
int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(1100, 700);
    glutCreateWindow("Simulasi Tata Surya - Enhanced");

    glEnable(GL_DEPTH_TEST);
    glClearColor(0.01f, 0.01f, 0.06f, 1.0f);

    // Pencahayaan dari Matahari
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    GLfloat lightAmb[]  = {0.04f, 0.04f, 0.06f, 1.0f};
    GLfloat lightDiff[] = {1.0f,  0.95f, 0.80f, 1.0f};
    GLfloat lightSpec[] = {0.5f,  0.5f,  0.4f,  1.0f};
    glLightfv(GL_LIGHT0, GL_AMBIENT,  lightAmb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,  lightDiff);
    glLightfv(GL_LIGHT0, GL_SPECULAR, lightSpec);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT, GL_AMBIENT_AND_DIFFUSE);

    // Atur warna trail
    trailMercury.r = 0.72f; trailMercury.g = 0.72f; trailMercury.b = 0.72f;
    trailVenus.r   = 0.95f; trailVenus.g   = 0.70f; trailVenus.b   = 0.20f;
    trailEarth.r   = 0.30f; trailEarth.g   = 0.60f; trailEarth.b   = 1.00f;
    trailMars.r    = 0.85f; trailMars.g    = 0.35f; trailMars.b    = 0.15f;
    trailSaturn.r  = 0.90f; trailSaturn.g  = 0.80f; trailSaturn.b  = 0.55f;

    initStars();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutMouseFunc(mouseButton);
    glutMotionFunc(mouseMotion);
    glutTimerFunc(16, timer, 0);

    glutMainLoop();
    return 0;
}