// Fighter Jet OpenGL - CSE 402 Computer Graphics Project
// C++ / FreeGLUT / Code::Blocks (Windows)
// Controls: A/D or Left/Right = turn, W/S or Up/Down = speed, SPACE = fire missiles,
//           P = pause, R = restart, ESC = exit

#include <GL/glut.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <vector>
using namespace std;

const float PI = 3.14159265f;
int winW = 1000, winH = 700;

// ---------------- data structures ----------------
struct Bullet { float x, y, vx, vy, life; bool enemy, dead; };
struct Enemy  { float x, y, a, cd; bool dead; };
struct Dot    { float x, y, life; };
struct Storm  { float x, y, r; };

enum State { PLAYING, PAUSED, GAMEOVER };
State state = PLAYING;

float px, py, pa, throttle, fireCd, spawnT, stormT, ammoT, trailT, invT;
int hp, ammo, score, level, best = 0;
bool keys[256], sKeys[256];

vector<Bullet> bullets;
vector<Enemy>  enemies;
vector<Dot>    dots;
vector<Storm>  storms;

float starX[100], starY[100], starR[100];
float cloudX[8], cloudY[8], cloudS[8];

// ---------------- helpers ----------------
float frand() { return rand() / (float)RAND_MAX; }

float wrapf(float v, float m) {
    v = fmodf(v, m);
    if (v < 0) v += m;
    return v;
}

float normAngle(float d) {
    while (d > PI)  d -= 2 * PI;
    while (d < -PI) d += 2 * PI;
    return d;
}

// axis-aligned bounding box collision (centre + half-size)
bool aabb(float ax, float ay, float ar, float bx, float by, float br) {
    return fabsf(ax - bx) < ar + br && fabsf(ay - by) < ar + br;
}

Bullet makeBullet(float x, float y, float vx, float vy, float life, bool enemy) {
    Bullet b;
    b.x = x; b.y = y; b.vx = vx; b.vy = vy; b.life = life;
    b.enemy = enemy; b.dead = false;
    return b;
}

void resetGame() {
    px = py = pa = 0;
    throttle = 1;
    fireCd = 0; spawnT = 1; stormT = 2; ammoT = 0; trailT = 0; invT = 0;
    hp = 100; ammo = 30; score = 0; level = 1;
    bullets.clear(); enemies.clear(); dots.clear(); storms.clear();
    state = PLAYING;
}

void damage(int n) {
    if (invT > 0) return;
    hp -= n;
    invT = 0.8f;
}

void shoot() {
    if (fireCd > 0 || ammo <= 0) return;
    fireCd = 0.2f;
    ammo--;
    float sx = sinf(pa), cy = cosf(pa);
    for (int s = -1; s <= 1; s += 2) {      // two missiles, one per wing
        bullets.push_back(makeBullet(px + sx * 30 + cy * 12 * s,
                                     py + cy * 30 - sx * 12 * s,
                                     sx * 800, cy * 800, 1.1f, false));
    }
}

// ---------------- game update (called by timer) ----------------
void update(float dt) {
    if (state != PLAYING) return;

    // flight controls: jet always moves forward, player steers
    float turn = 0;
    if (keys['a'] || sKeys[GLUT_KEY_LEFT])  turn -= 1;
    if (keys['d'] || sKeys[GLUT_KEY_RIGHT]) turn += 1;
    pa += turn * 2.7f * dt;
    if (keys['w'] || sKeys[GLUT_KEY_UP])   throttle += dt;
    if (keys['s'] || sKeys[GLUT_KEY_DOWN]) throttle -= dt;
    if (throttle > 1.5f) throttle = 1.5f;
    if (throttle < 0.6f) throttle = 0.6f;
    float sp = 300 * throttle;
    px += sinf(pa) * sp * dt;
    py += cosf(pa) * sp * dt;

    fireCd -= dt; invT -= dt;
    if (keys[' ']) shoot();
    ammoT += dt;
    if (ammoT > 0.5f) { ammoT = 0; if (ammo < 30) ammo++; }

    // trail dots behind the jet
    trailT += dt;
    if (trailT > 0.045f) {
        trailT = 0;
        Dot d; d.x = px - sinf(pa) * 28; d.y = py - cosf(pa) * 28; d.life = 1.3f;
        dots.push_back(d);
    }
    size_t n = 0;
    for (size_t i = 0; i < dots.size(); i++) {
        dots[i].life -= dt;
        if (dots[i].life > 0) dots[n++] = dots[i];
    }
    dots.resize(n);

    // difficulty grows with score
    level = 1 + score / 300;

    // spawn enemy jets around the player
    spawnT -= dt;
    if (spawnT <= 0) {
        spawnT = fmaxf(1.0f, 3.0f - level * 0.25f);
        if ((int)enemies.size() < 2 + level) {
            float an = frand() * 2 * PI;
            Enemy e;
            e.x = px + sinf(an) * 800; e.y = py + cosf(an) * 800;
            e.a = atan2f(px - e.x, py - e.y);
            e.cd = 1.5f + frand(); e.dead = false;
            enemies.push_back(e);
        }
    }
    // spawn storm clouds (air obstacles)
    stormT -= dt;
    if (stormT <= 0) {
        stormT = fmaxf(2.0f, 5.0f - level * 0.3f);
        if (storms.size() < 5) {
            float an = frand() * 2 * PI, d = 600 + frand() * 400;
            Storm s; s.x = px + sinf(an) * d; s.y = py + cosf(an) * d; s.r = 45 + frand() * 30;
            storms.push_back(s);
        }
    }

    // move bullets
    for (size_t i = 0; i < bullets.size(); i++) {
        bullets[i].x += bullets[i].vx * dt;
        bullets[i].y += bullets[i].vy * dt;
        bullets[i].life -= dt;
    }

    // enemy AI: chase the player, shoot when lined up
    for (size_t i = 0; i < enemies.size(); i++) {
        Enemy &e = enemies[i];
        float dx = px - e.x, dy = py - e.y;
        float diff = normAngle(atan2f(dx, dy) - e.a);
        float tr = (1.7f + level * 0.1f) * dt;
        float turnAmt = diff;
        if (turnAmt > tr) turnAmt = tr;
        if (turnAmt < -tr) turnAmt = -tr;
        e.a += turnAmt;
        float s = 190 + level * 12;
        e.x += sinf(e.a) * s * dt;
        e.y += cosf(e.a) * s * dt;
        e.cd -= dt;
        float dist = sqrtf(dx * dx + dy * dy);
        if (e.cd <= 0 && fabsf(diff) < 0.18f && dist < 650) {
            e.cd = fmaxf(0.8f, 2.2f - level * 0.15f) + frand() * 0.5f;
            bullets.push_back(makeBullet(e.x + sinf(e.a) * 30, e.y + cosf(e.a) * 30,
                                         sinf(e.a) * 500, cosf(e.a) * 500, 1.8f, true));
        }
    }

    // collisions: player missiles vs enemies
    for (size_t i = 0; i < bullets.size(); i++) {
        if (bullets[i].enemy || bullets[i].dead) continue;
        for (size_t j = 0; j < enemies.size(); j++) {
            if (!enemies[j].dead && aabb(bullets[i].x, bullets[i].y, 4, enemies[j].x, enemies[j].y, 26)) {
                bullets[i].dead = true; enemies[j].dead = true; score += 50;
                break;
            }
        }
    }
    // storm clouds block missiles
    for (size_t i = 0; i < bullets.size(); i++)
        for (size_t j = 0; j < storms.size(); j++) {
            float dx = bullets[i].x - storms[j].x, dy = bullets[i].y - storms[j].y;
            if (sqrtf(dx * dx + dy * dy) < storms[j].r * 0.8f) bullets[i].dead = true;
        }
    // enemy missiles, enemy jets and storms vs player
    for (size_t i = 0; i < bullets.size(); i++)
        if (bullets[i].enemy && !bullets[i].dead && aabb(bullets[i].x, bullets[i].y, 5, px, py, 20)) {
            bullets[i].dead = true; damage(10);
        }
    for (size_t j = 0; j < enemies.size(); j++)
        if (!enemies[j].dead && aabb(enemies[j].x, enemies[j].y, 28, px, py, 20)) {
            enemies[j].dead = true; damage(25);
        }
    for (size_t j = 0; j < storms.size(); j++) {
        float dx = storms[j].x - px, dy = storms[j].y - py;
        if (sqrtf(dx * dx + dy * dy) < storms[j].r * 0.85f + 12) damage(15);
    }

    // remove dead / old objects
    n = 0;
    for (size_t i = 0; i < bullets.size(); i++)
        if (bullets[i].life > 0 && !bullets[i].dead) bullets[n++] = bullets[i];
    bullets.resize(n);
    n = 0;
    for (size_t i = 0; i < enemies.size(); i++)
        if (!enemies[i].dead) enemies[n++] = enemies[i];
    enemies.resize(n);
    n = 0;
    for (size_t i = 0; i < storms.size(); i++) {
        float dx = storms[i].x - px, dy = storms[i].y - py;
        if (sqrtf(dx * dx + dy * dy) < 1800) storms[n++] = storms[i];
    }
    storms.resize(n);

    if (hp <= 0) {
        hp = 0;
        state = GAMEOVER;
        if (score > best) best = score;
    }
}

// ---------------- drawing ----------------
void circle(float x, float y, float r) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x, y);
    for (int i = 0; i <= 24; i++) {
        float a = i * 2 * PI / 24;
        glVertex2f(x + cosf(a) * r, y + sinf(a) * r);
    }
    glEnd();
}

void drawText(float x, float y, const char *s, void *font) {
    glRasterPos2f(x, y);
    for (; *s; s++) glutBitmapCharacter(font, *s);
}

void drawCentered(float y, const char *s) {
    int w = glutBitmapLength(GLUT_BITMAP_HELVETICA_18, (const unsigned char *)s);
    drawText((winW - w) / 2.0f, y, s, GLUT_BITMAP_HELVETICA_18);
}

// jet built from GL_POLYGON, GL_QUADS and GL_TRIANGLES (nose points up)
void drawJet(float x, float y, float ang, float scale,
             float br, float bg, float bb, float wr, float wg, float wb) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    glRotatef(-ang * 180.0f / PI, 0, 0, 1);
    glScalef(scale, scale, 1);

    float f = 10 + frand() * 10;                       // engine flame
    glBegin(GL_TRIANGLES);
    glColor3f(1.0f, 0.55f, 0.15f);
    glVertex2f(-5, -22); glVertex2f(5, -22); glVertex2f(0, -22 - f);
    glEnd();

    glColor3f(wr, wg, wb);                             // wings and tail fins
    glBegin(GL_QUADS);
    glVertex2f(8, 6);   glVertex2f(40, -26);  glVertex2f(40, -32);  glVertex2f(10, -24);
    glVertex2f(-8, 6);  glVertex2f(-40, -26); glVertex2f(-40, -32); glVertex2f(-10, -24);
    glVertex2f(6, -16); glVertex2f(18, -32);  glVertex2f(18, -36);  glVertex2f(5, -28);
    glVertex2f(-6, -16); glVertex2f(-18, -32); glVertex2f(-18, -36); glVertex2f(-5, -28);
    glEnd();

    glColor3f(br, bg, bb);                             // fuselage
    glBegin(GL_POLYGON);
    glVertex2f(0, 42); glVertex2f(9, 10); glVertex2f(11, -26);
    glVertex2f(0, -20); glVertex2f(-11, -26); glVertex2f(-9, 10);
    glEnd();

    glColor3f(0.49f, 0.83f, 0.99f);                    // cockpit
    glBegin(GL_POLYGON);
    glVertex2f(0, 26); glVertex2f(5, 10); glVertex2f(0, 4); glVertex2f(-5, 10);
    glEnd();
    glPopMatrix();
}

void drawStorm(const Storm &s) {
    float x = s.x, y = s.y, r = s.r;
    glColor4f(0.22f, 0.18f, 0.37f, 0.9f);
    circle(x, y, r);
    circle(x - r * 0.8f, y - r * 0.2f, r * 0.65f);
    circle(x + r * 0.8f, y - r * 0.25f, r * 0.7f);
    glColor3f(1.0f, 0.88f, 0.28f);                     // lightning
    glLineWidth(2);
    glBegin(GL_LINE_STRIP);
    glVertex2f(x + 6, y + r * 0.4f); glVertex2f(x - 8, y);
    glVertex2f(x + 4, y - 2);        glVertex2f(x - 10, y - r * 0.45f);
    glEnd();
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT);
    float W = (float)winW, H = (float)winH;

    // twilight sky gradient (two quads)
    glBegin(GL_QUADS);
    glColor3f(0.69f, 0.38f, 0.48f); glVertex2f(0, 0);   glVertex2f(W, 0);
    glColor3f(0.26f, 0.22f, 0.42f); glVertex2f(W, H * 0.45f); glVertex2f(0, H * 0.45f);
    glColor3f(0.26f, 0.22f, 0.42f); glVertex2f(0, H * 0.45f); glVertex2f(W, H * 0.45f);
    glColor3f(0.11f, 0.13f, 0.27f); glVertex2f(W, H);   glVertex2f(0, H);
    glEnd();

    // stars (parallax)
    for (int i = 0; i < 100; i++) {
        glPointSize(starR[i] * 2);
        glBegin(GL_POINTS);
        glColor4f(1, 1, 1, 0.5f + starR[i] / 4);
        glVertex2f(wrapf(starX[i] * W - px * 0.2f, W), wrapf(starY[i] * H - py * 0.2f, H));
        glEnd();
    }
    // clouds (parallax)
    for (int i = 0; i < 8; i++) {
        float x = wrapf(cloudX[i] * (W + 500) - px * 0.5f, W + 500) - 250;
        float y = wrapf(cloudY[i] * (H + 500) - py * 0.5f, H + 500) - 250;
        float s = cloudS[i];
        glColor4f(1, 1, 1, 0.1f);
        circle(x, y, 60 * s); circle(x - 55 * s, y - 12 * s, 42 * s);
        circle(x + 55 * s, y - 14 * s, 46 * s); circle(x + 20 * s, y + 18 * s, 44 * s);
    }

    // world objects (camera follows the jet)
    glPushMatrix();
    glTranslatef(W / 2 - px, H / 2 - py, 0);

    glPointSize(6);
    glBegin(GL_POINTS);
    for (size_t i = 0; i < dots.size(); i++) {
        glColor4f(1.0f, 0.67f, 0.92f, dots[i].life / 1.3f);
        glVertex2f(dots[i].x, dots[i].y);
    }
    glEnd();

    for (size_t i = 0; i < storms.size(); i++) drawStorm(storms[i]);
    for (size_t i = 0; i < enemies.size(); i++)
        drawJet(enemies[i].x, enemies[i].y, enemies[i].a, 0.9f, 0.94f, 0.27f, 0.27f, 0.5f, 0.11f, 0.11f);

    for (size_t i = 0; i < bullets.size(); i++) {
        if (bullets[i].enemy) glColor3f(0.97f, 0.44f, 0.44f);
        else                  glColor3f(0.99f, 0.9f, 0.54f);
        circle(bullets[i].x, bullets[i].y, bullets[i].enemy ? 5.0f : 4.0f);
    }
    if (state != GAMEOVER && !(invT > 0 && ((int)(invT * 20)) % 2))
        drawJet(px, py, pa, 0.9f, 0.96f, 0.93f, 0.84f, 0.79f, 0.72f, 0.56f);
    glPopMatrix();

    // HUD
    glColor4f(1, 1, 1, 0.12f);
    glBegin(GL_QUADS);
    glVertex2f(10, H - 50); glVertex2f(560, H - 50); glVertex2f(560, H - 10); glVertex2f(10, H - 10);
    glEnd();
    glColor3f(1, 1, 1);
    char buf[128];
    sprintf(buf, "Score: %d   Health: %d   Missiles: %d   Level: %d   Best: %d", score, hp, ammo, level, best);
    drawText(22, H - 36, buf, GLUT_BITMAP_HELVETICA_18);
    glColor3f(0.37f, 0.92f, 0.83f);                    // health bar
    glBegin(GL_QUADS);
    glVertex2f(10, H - 58); glVertex2f(10 + hp * 5.5f, H - 58);
    glVertex2f(10 + hp * 5.5f, H - 54); glVertex2f(10, H - 54);
    glEnd();
    glColor3f(1, 1, 1);
    drawText(10, 12, "A/D turn   W/S speed   SPACE fire   P pause   R restart   ESC exit", GLUT_BITMAP_HELVETICA_12);

    if (state == PAUSED)   { glColor3f(1, 1, 1); drawCentered(H / 2, "PAUSED - press P to resume"); }
    if (state == GAMEOVER) {
        glColor3f(1, 1, 1);
        drawCentered(H / 2 + 20, "GAME OVER");
        sprintf(buf, "Score %d   Best %d - press SPACE or R to play again", score, best);
        drawCentered(H / 2 - 10, buf);
    }
    glutSwapBuffers();
}

// ---------------- input and window callbacks ----------------
void keyDown(unsigned char k, int, int) {
    if (k >= 'A' && k <= 'Z') k += 32;
    keys[k] = true;
    if (k == 'p') {
        if (state == PLAYING) state = PAUSED;
        else if (state == PAUSED) state = PLAYING;
    }
    if (k == 'r') resetGame();
    if (k == ' ' && state == GAMEOVER) resetGame();
    if (k == 27) exit(0);
}
void keyUp(unsigned char k, int, int) {
    if (k >= 'A' && k <= 'Z') k += 32;
    keys[k] = false;
}
void specialDown(int k, int, int) { if (k < 256) sKeys[k] = true; }
void specialUp(int k, int, int)   { if (k < 256) sKeys[k] = false; }

void timer(int) {
    update(0.016f);
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    winW = w; winH = h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, w, 0, h);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

int main(int argc, char **argv) {
    srand((unsigned)time(NULL));
    for (int i = 0; i < 100; i++) { starX[i] = frand(); starY[i] = frand(); starR[i] = frand() * 1.5f + 0.5f; }
    for (int i = 0; i < 8; i++)   { cloudX[i] = frand(); cloudY[i] = frand(); cloudS[i] = 0.6f + frand(); }
    resetGame();

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(winW, winH);
    glutInitWindowPosition(100, 50);
    glutCreateWindow("Fighter Jet OpenGL");
    glutIgnoreKeyRepeat(1);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_POINT_SMOOTH);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyDown);
    glutKeyboardUpFunc(keyUp);
    glutSpecialFunc(specialDown);
    glutSpecialUpFunc(specialUp);
    glutTimerFunc(16, timer, 0);
    glutMainLoop();
    return 0;
}
