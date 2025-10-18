#include <GL/glut.h>
#include <vector>
#include <string>
#include <fstream>
#include <iostream>
#include <ctime>
#include <cstdlib>
#include <cmath>
#include <chrono>
#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

const int CELL = 28;
int ROWS = 21, COLS = 21;
int WINDOW_W = 640, WINDOW_H = 640;
int TIMER_MS = 40;

string MAZE_FILE = "maze.txt";
string HIGHSCORE_FILE = "highscore.txt";

vector<string> maze;

int start_pr = 1, start_pc = 1;
int pac_dir = 2; // 1=Up, 2=Right, 3=Down, 4=Left
int scorev = 0;
int lives = 3;
bool paused = false;
bool game_over = false;
int level = 1;
int highscore = 0;

struct Ghost {
    float r, c;
    bool vulnerable;
    int tickDelay;
    float bobOffset;
};

vector<Ghost> ghosts;
float pac_r = 1.0f, pac_c = 1.0f;
float pac_speed = 0.18f;
float ghost_speed = 0.12f;
auto tstart = chrono::steady_clock::now();

void playDotSound() {
#ifdef _WIN32
    Beep(800, 50);
#endif
}

void playPowerSound() {
#ifdef _WIN32
    Beep(1200, 100);
#endif
}

void playDeathSound() {
#ifdef _WIN32
    Beep(400, 250);
#endif
}

bool inBounds(int r, int c) {
    return r >= 0 && c >= 0 && r < ROWS && c < COLS;
}

bool isWall(int r, int c) {
    if (!inBounds(r, c)) return true;
    return maze[r][c] == '#';
}

bool isDot(int r, int c) {
    if (!inBounds(r, c)) return false;
    return maze[r][c] == '.';
}

bool isPower(int r, int c) {
    if (!inBounds(r, c)) return false;
    return maze[r][c] == 'o';
}

void setCell(int r, int c, char ch) {
    if (inBounds(r, c)) maze[r][c] = ch;
}

void loadHighscore() {
    ifstream in(HIGHSCORE_FILE);
    if (in.is_open()) {
        in >> highscore;
        in.close();
    }
}

void saveHighscore() {
    if (scorev > highscore) {
        ofstream out(HIGHSCORE_FILE);
        if (out.is_open()) {
            out << scorev << endl;
            out.close();
            highscore = scorev;
        }
    }
}

void resetLevel() {
    maze.clear();

    ifstream in(MAZE_FILE);
    if (!in.is_open()) {
        ROWS = 21;
        COLS = 21;
        maze.resize(ROWS);
        for (int r = 0; r < ROWS; r++) {
            maze[r].resize(COLS, ' ');
            for (int c = 0; c < COLS; c++) {
                if (r == 0 || c == 0 || r == ROWS - 1 || c == COLS - 1)
                    maze[r][c] = '#';
                else
                    maze[r][c] = '.';
            }
        }
        maze[3][3] = 'o';
        maze[ROWS - 4][COLS - 4] = 'o';
        maze[5][5] = maze[5][6] = maze[6][5] = '#';
        maze[10][10] = maze[10][11] = maze[11][10] = '#';
        maze[8][3] = maze[8][4] = maze[8][5] = '#';
        maze[12][14] = maze[13][14] = '#';
    } else {
        string line;
        vector<string> lines;
        while (getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            lines.push_back(line);
        }
        in.close();

        COLS = 0;
        for (auto &ln : lines)
            if ((int)ln.size() > COLS) COLS = ln.size();

        ROWS = (int)lines.size();
        maze.resize(ROWS);
        for (int r = 0; r < ROWS; r++) {
            maze[r] = lines[r];
            while ((int)maze[r].size() < COLS) maze[r] += ' ';
        }
    }

    start_pr = start_pc = 1;
    ghosts.clear();
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            if (maze[r][c] == 'G') {
                Ghost g;
                g.r = r;
                g.c = c;
                g.vulnerable = false;
                g.tickDelay = (rand() % 3) + 1;
                g.bobOffset = (rand() % 100) / 100.0f;
                ghosts.push_back(g);
                maze[r][c] = '.';
            }
        }
    }

    if (ghosts.empty()) {
        Ghost g1{(float)ROWS - 2, (float)COLS - 2, false, 1, 0.0f};
        Ghost g2{(float)ROWS - 2, 1, false, 2, 0.5f};
        ghosts.push_back(g1);
        ghosts.push_back(g2);
    }

    WINDOW_W = COLS * CELL;
    WINDOW_H = ROWS * CELL;

    scorev = 0;
    lives = 3;
    paused = false;
    game_over = false;
    pac_r = (float)start_pr;
    pac_c = (float)start_pc;
}
void drawRect(float x, float y, float w, float h) {
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void drawCircle(float cx, float cy, float r, int seg = 28) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= seg; i++) {
        float a = (float)i / seg * 2.0f * 3.1415926f;
        glVertex2f(cx + cosf(a) * r, cy + sinf(a) * r);
    }
    glEnd();
}

void drawWallExtruded(int x, int y, int size) {
    glColor3f(0.06f, 0.2f, 0.9f);
    drawRect(x + 2, y + 2, size - 4, size - 4);
}

void renderMaze() {
    glClear(GL_COLOR_BUFFER_BIT);
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            int x = c * CELL;
            int y = (ROWS - 1 - r) * CELL;
            char ch = maze[r][c];
            if (ch == '#') drawWallExtruded(x, y, CELL);
            else if (ch == '.') {
                float cx = x + CELL / 2.0f;
                float cy = y + CELL / 2.0f;
                glColor3f(1, 1, 1);
                drawCircle(cx, cy, CELL * 0.08f, 20);
            } else if (ch == 'o') {
                float cx = x + CELL / 2.0f;
                float cy = y + CELL / 2.0f;
                glColor3f(1, 1, 0.2f);
                drawCircle(cx, cy, CELL * 0.2f, 22);
            }
        }
    }
}
void renderPacman() {
    float cx = pac_c * CELL + CELL / 2.0f;
    float cy = (ROWS - 1 - pac_r) * CELL + CELL / 2.0f;
    float rad = CELL * 0.45f;

    auto t = chrono::steady_clock::now();
    double tsec = chrono::duration_cast<chrono::milliseconds>(t - tstart).count() / 1000.0;
    float mouth = (sinf(tsec * 8.0f) * 0.45f + 0.45f) * 0.5f;

    float rot = 0;
    if (pac_dir == 1) rot = 3.1415f * 1.5f;
    else if (pac_dir == 2) rot = 0;
    else if (pac_dir == 3) rot = 3.1415f * 0.5f;
    else if (pac_dir == 4) rot = 3.1415f;

    float startAng = rot + mouth;
    float endAng = rot + 2 * 3.1415f - mouth;

    glColor3f(1, 1, 0);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (float a = startAng; a <= endAng + 0.001f; a += 0.03f)
        glVertex2f(cx + cosf(a) * rad, cy + sinf(a) * rad);
    glEnd();
}

void renderGhost(const Ghost &g, int idx = 0) {
    float cx = g.c * CELL + CELL / 2.0f;
    float cy = (ROWS - 1 - g.r) * CELL + CELL / 2.0f;
    float bob = sinf((float)glutGet(GLUT_ELAPSED_TIME) / 220.0f + g.bobOffset) * 3.0f;
    float baseR = CELL * 0.36f;

    float colors[4][3] = {{1, 0, 0}, {1, 0.45f, 0.8f}, {0, 1, 1}, {1, 0.5f, 0}};
    glColor3f(colors[idx % 4][0], colors[idx % 4][1], colors[idx % 4][2]);
    drawCircle(cx, cy + bob, baseR, 20);

    float ex = cx - CELL * 0.12f;
    float ey = cy + CELL * 0.08f + bob;
    float eRad = CELL * 0.09f;

    glColor3f(1, 1, 1);
    drawCircle(ex, ey, eRad, 20);
    drawCircle(ex + CELL * 0.24f, ey, eRad, 20);

    glColor3f(0, 0, 0);
    float dx = (pac_c - g.c) * 0.12f;
    float dy = (pac_r - g.r) * -0.12f;
    drawCircle(ex + dx, ey + dy, eRad * 0.45f, 16);
    drawCircle(ex + CELL * 0.24f + dx, ey + dy, eRad * 0.45f, 16);
}
void drawBitmapString(void *font, const string &s, float x, float y) {
    glRasterPos2f(x, y);
    for (char ch : s) glutBitmapCharacter(font, ch);
}

void renderHUD() {
    glColor3f(0, 0, 0);
    drawRect(0, WINDOW_H - 36, WINDOW_W, 36);

    string st = "SCORE: " + to_string(scorev) + "   LIVES: " + to_string(lives) + "   LEVEL: " + to_string(level);
    glColor3f(1, 0.9f, 0.07f);
    drawBitmapString(GLUT_BITMAP_HELVETICA_18, st, 10, WINDOW_H - 22);

    string hs = "HIGH: " + to_string(highscore);
    glColor3f(1, 1, 1);
    drawBitmapString(GLUT_BITMAP_HELVETICA_12, hs, WINDOW_W - 120, WINDOW_H - 22);

    if (paused) {
        string p = "PAUSED - Press P to resume";
        glColor3f(1, 1, 1);
        drawBitmapString(GLUT_BITMAP_HELVETICA_18, p, WINDOW_W / 2 - (int)p.size() * 3, WINDOW_H / 2 + 12);
    }

    if (game_over) {
        string p = "GAME OVER - Press R to restart";
        glColor3f(1, 0.3f, 0.3f);
        drawBitmapString(GLUT_BITMAP_HELVETICA_18, p, WINDOW_W / 2 - (int)p.size() * 4, WINDOW_H / 2 - 12);
    }
}

bool canMoveTo(int r, int c) {
    return inBounds(r, c) && !isWall(r, c);
}

void tryMovePacman() {
    if (pac_dir == 0) return;

    int dr = 0, dc = 0;
    if (pac_dir == 1) dr = -1;
    else if (pac_dir == 2) dc = 1;
    else if (pac_dir == 3) dr = 1;
    else if (pac_dir == 4) dc = -1;

    if (!canMoveTo((int)floor(pac_r + dr), (int)floor(pac_c + dc))) return;

    pac_r += dr * pac_speed;
    pac_c += dc * pac_speed;

    int cr = (int)floor(pac_r + 0.5f);
    int cc = (int)floor(pac_c + 0.5f);

    if (isDot(cr, cc)) {
        scorev += 10;
        setCell(cr, cc, ' ');
        playDotSound();
    } else if (isPower(cr, cc)) {
        scorev += 50;
        setCell(cr, cc, ' ');
        for (auto &g : ghosts) g.vulnerable = true;
        playPowerSound();
    }
}
int manhattan_int(int r1, int c1, int r2, int c2) {
    return abs(r1 - r2) + abs(c1 - c2);
}

void updateGhost(Ghost &g) {
    if (g.tickDelay > 1) { g.tickDelay--; return; }
    g.tickDelay = (rand() % 2) + 1;

    int gr = (int)floor(g.r + 0.5f);
    int gc = (int)floor(g.c + 0.5f);

    const int drs[4] = { -1, 0, 1, 0 };
    const int dcs[4] = { 0, 1, 0, -1 };

    vector<pair<int, int>> cand;
    for (int d = 0; d < 4; d++) {
        int nr = gr + drs[d], nc = gc + dcs[d];
        if (canMoveTo(nr, nc)) cand.push_back({ nr, nc });
    }

    if (cand.empty()) return;

    pair<int, int> best = cand[rand() % cand.size()];
    int bestD = g.vulnerable ? -100000 : 100000;

    for (auto &p : cand) {
        int sc = manhattan_int(p.first, p.second, (int)floor(pac_r + 0.5f), (int)floor(pac_c + 0.5f)) + ((rand() % 3) - 1);
        if (g.vulnerable) {
            if (sc > bestD) { bestD = sc; best = p; }
        } else {
            if (sc < bestD) { bestD = sc; best = p; }
        }
    }

    float drf = best.first - g.r;
    float dcf = best.second - g.c;
    float len = sqrtf(drf * drf + dcf * dcf);
    if (len > 0.001f) {
        g.r += drf / len * ghost_speed;
        g.c += dcf / len * ghost_speed;
    }

    int pr = (int)floor(pac_r + 0.5f);
    int pc = (int)floor(pac_c + 0.5f);
    if ((int)floor(g.r + 0.5f) == pr && (int)floor(g.c + 0.5f) == pc) {
        if (g.vulnerable) {
            scorev += 200;
            g.r = ROWS - 2;
            g.c = 1;
            g.vulnerable = false;
        } else {
            lives--;
            playDeathSound();
            if (lives <= 0) { game_over = true; saveHighscore(); }
            pac_r = (float)start_pr;
            pac_c = (float)start_pc;
            for (auto &gg : ghosts) { gg.r = ROWS - 2; gg.c = COLS - 2; gg.vulnerable = false; }
        }
    }
}

bool dotsRemaining() {
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            if (maze[r][c] == '.' || maze[r][c] == 'o') return true;
    return false;
}

void gameTick() {
    if (paused || game_over) return;

    tryMovePacman();
    for (auto &g : ghosts) updateGhost(g);

    if (!dotsRemaining()) {
        level++;
        if (TIMER_MS > 20) TIMER_MS -= 2;
        resetLevel();
    }
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT);
    renderMaze();
    renderPacman();
    for (int i = 0; i < (int)ghosts.size(); i++) renderGhost(ghosts[i], i);
    renderHUD();
    glutSwapBuffers();
}

void timerFunc(int val) {
    gameTick();
    glutPostRedisplay();
    glutTimerFunc(TIMER_MS, timerFunc, 0);
}

void specialKeys(int key, int x, int y) {
    if (key == GLUT_KEY_UP) pac_dir = 1;
    else if (key == GLUT_KEY_RIGHT) pac_dir = 2;
    else if (key == GLUT_KEY_DOWN) pac_dir = 3;
    else if (key == GLUT_KEY_LEFT) pac_dir = 4;
}

void keyboard(unsigned char key, int x, int y) {
    if (key == 'p' || key == 'P') paused = !paused;
    if (key == 'r' || key == 'R') {
        resetLevel();
        game_over = false;
    }
}

int main(int argc, char **argv) {
    srand((unsigned int)time(0));
    loadHighscore();
    resetLevel();

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WINDOW_W, WINDOW_H);
    glutCreateWindow("Pac-Man GLUT");

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_W, 0, WINDOW_H);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glutDisplayFunc(display);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutTimerFunc(TIMER_MS, timerFunc, 0);

    glutMainLoop();
    return 0;
}
