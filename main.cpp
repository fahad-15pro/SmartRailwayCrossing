#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION
#include <GLUT/glut.h>
#else
#include <GL/freeglut.h>
#endif

#include <math.h>
#include <stdlib.h>
#ifndef RAILWAY_AUDIO_H
#define RAILWAY_AUDIO_H

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
typedef HANDLE SoundVoice;
#else
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
typedef pid_t SoundVoice;
#endif

// Platform playback stays here. The animation calls the cue functions below.
const int SOUND_PATH_SIZE = 4096;
char soundProgram[SOUND_PATH_SIZE];
char soundFolder[SOUND_PATH_SIZE] = "audio/";
SoundVoice musicVoice = 0;
SoundVoice trainVoice = 0;
SoundVoice bellVoice = 0;
SoundVoice impactVoice = 0;
bool audioReady = false;
bool audioMuted = false;
int musicDelay = 0;
int bellDelay = 0;

bool soundFileExists(const char* path)  // Md. Abdur Rahman | Checks whether a WAV file can be opened.
{
    FILE* file = fopen(path, "rb");
    if (file == NULL)
        return false;
    fclose(file);
    return true;
}

bool soundIsPlaying(SoundVoice& voice)  // Azraf Bin Faruque Mahi | Checks whether a sound is still playing.
{
    if (voice == 0)
        return false;

#ifdef _WIN32
    if (WaitForSingleObject(voice, 0) == WAIT_TIMEOUT)
        return true;
    CloseHandle(voice);
#else
    pid_t result = waitpid(voice, NULL, WNOHANG);
    if (result == 0 || (result < 0 && errno == EINTR))
        return true;
#endif
    voice = 0;
    return false;
}

void stopSound(SoundVoice& voice)  // Azraf Bin Faruque Mahi | Stops one sound.
{
    if (!soundIsPlaying(voice))
        return;

#ifdef _WIN32
    TerminateProcess(voice, 0);
    CloseHandle(voice);
#else
    kill(voice, SIGKILL);
    while (waitpid(voice, NULL, 0) < 0 && errno == EINTR)
    {
    }
#endif
    voice = 0;
}

bool playSoundFile(SoundVoice& voice, const char* filename)  // Jannatul Fardus Natasha | Starts a WAV file using the platform audio player.
{
    if (!audioReady || audioMuted)
        return false;

    char path[SOUND_PATH_SIZE];
    int length = snprintf(path, sizeof(path), "%s%s", soundFolder, filename);
    if (length < 0 || length >= SOUND_PATH_SIZE || !soundFileExists(path))
        return false;

    stopSound(voice);

#ifdef _WIN32
    // Each helper plays one WAV with the faculty sample's PlaySound API.
    // Separate helpers let the bell, background music and cues overlap.
    char command[SOUND_PATH_SIZE * 2 + 32];
    snprintf(command, sizeof(command), "\"%s\" --railway-audio \"%s\"", soundProgram, path);
    STARTUPINFOA startup = {};
    PROCESS_INFORMATION process = {};
    startup.cb = sizeof(startup);

    if (!CreateProcessA(soundProgram, command, NULL, NULL, FALSE, CREATE_NO_WINDOW,
                        NULL, NULL, &startup, &process))
        return false;

    CloseHandle(process.hThread);
    voice = process.hProcess;
#else
#ifdef __APPLE__
    const char* player = "/usr/bin/afplay";
    char* args[] = {(char*)player, path, NULL};
#else
    const char* player = "ffplay";
    char* args[] = {(char*)player, (char*)"-nodisp", (char*)"-autoexit",
                    (char*)"-loglevel", (char*)"quiet", (char*)"-nostats", path, NULL};
#endif

    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0)
        return false;
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    pid_t child;
    int result = posix_spawnp(&child, player, &actions, NULL, args, environ);
    posix_spawn_file_actions_destroy(&actions);
    if (result != 0)
        return false;
    voice = child;
#endif
    return true;
}

void stopSceneSounds()  // Md. Abdur Rahman | Stops the horn, bell and collision sound.
{
    stopSound(trainVoice);
    stopSound(bellVoice);
    stopSound(impactVoice);
    bellDelay = 0;
}

void stopAllSounds()  // Md. Abdur Rahman | Stops the scene sounds and the background music.
{
    stopSceneSounds();
    stopSound(musicVoice);
    musicDelay = 0;
}

bool setupSound(int argc, char** argv)  // Md. Abdur Rahman | Finds the audio folder and sets up playback.
{
    if (argc == 3 && strcmp(argv[1], "--railway-audio") == 0)
    {
#ifdef _WIN32
        PlaySoundA(argv[2], NULL, SND_FILENAME | SND_SYNC | SND_NODEFAULT);
#endif
        return false;
    }

    snprintf(soundProgram, sizeof(soundProgram), "%s", argv[0]);
#ifdef _WIN32
    DWORD length = GetModuleFileNameA(NULL, soundProgram, sizeof(soundProgram));
    if (length == 0 || length >= sizeof(soundProgram))
        snprintf(soundProgram, sizeof(soundProgram), "%s", argv[0]);
#endif

    int folderEnd = 0;
    for (int i = 0; soundProgram[i] != '\0'; i++)
    {
        if (soundProgram[i] == '/' || soundProgram[i] == '\\')
            folderEnd = i + 1;
    }

    char musicPath[SOUND_PATH_SIZE];
    if (folderEnd < SOUND_PATH_SIZE - 16)
    {
        snprintf(musicPath, sizeof(musicPath), "%.*saudio/music.wav", folderEnd, soundProgram);
        if (soundFileExists(musicPath))
            snprintf(soundFolder, sizeof(soundFolder), "%.*saudio/", folderEnd, soundProgram);
    }

    audioReady = true;
    atexit(stopAllSounds);
    return true;
}

void playTrainHorn()  // Minhajul Islam | Plays the train horn.
{
    playSoundFile(trainVoice, "train.wav");
}

void playCollisionSound()  // Md. Abdur Rahman | Stops the horn and plays the collision sound.
{
    stopSound(trainVoice);
    playSoundFile(impactVoice, "collision.wav");
}

void updateSound(bool redLight)  // Azraf Bin Faruque Mahi | Restarts the music and controls the warning bell.
{
    if (!audioReady || audioMuted)
        return;

    if (musicDelay > 0)
        musicDelay--;
    if (bellDelay > 0)
        bellDelay--;

    if (!soundIsPlaying(musicVoice) && musicDelay == 0)
    {
        musicDelay = 600;
        if (playSoundFile(musicVoice, "music.wav"))
            musicDelay = 200;
    }

    if (redLight)
    {
        if (!soundIsPlaying(bellVoice) && bellDelay == 0)
        {
            bellDelay = 600;
            if (playSoundFile(bellVoice, "warning.wav"))
                bellDelay = 65;
        }
    }
    else
    {
        stopSound(bellVoice);
        bellDelay = 0;
    }

    soundIsPlaying(trainVoice);
    soundIsPlaying(impactVoice);
}

void toggleMute()  // Jannatul Fardus Natasha | Turns the sound on or off.
{
    audioMuted = !audioMuted;
    if (audioMuted)
        stopAllSounds();
}

#endif

const int WIDTH = 1280;
const int HEIGHT = 720;
const float PI = 3.14159265f;

const float TRACK_BOTTOM = 315.0f;
const float TRACK_TOP = 355.0f;
const float TRAIN_LENGTH = 506.0f;
const float HORN_X = 205.0f;
const float DETECT_X = 300.0f;
const float CLEAR_X = 795.0f;

const float OPEN_ANGLE = 83.0f;
const float STOP_LINE_Y = 252.0f;
const float FAR_STOP_LINE_Y = 391.0f;
const float CAR_GAP = 61.0f;
const float CAR_HALF_LENGTH = 21.0f;
const float CAR_HALF_WIDTH = 12.0f;
const float CAR_SCALE_START = 1.23f;
const float CAR_PERSPECTIVE = 0.0010f;
const float STOP_CAR_Y = (STOP_LINE_Y - CAR_HALF_LENGTH * CAR_SCALE_START)
                         / (1.0f - CAR_HALF_LENGTH * CAR_PERSPECTIVE);
const float FAR_STOP_CAR_Y = (FAR_STOP_LINE_Y + CAR_HALF_LENGTH * CAR_SCALE_START)
                             / (1.0f + CAR_HALF_LENGTH * CAR_PERSPECTIVE);

int scene = 1;
int windowWidth = WIDTH;
int windowHeight = HEIGHT;
bool fullScreen = true;
bool paused = false;
bool night = false;
bool winter = false;
bool spring = false;
bool rain = false;
float viewLeft = 0.0f;
float viewRight = WIDTH;
float viewBottom = 0.0f;
float viewTop = HEIGHT;

float seconds = 0.0f;
float carY = 112.0f;
float followingY = 42.0f;
float opposingY = 498.0f;
float trainX = -104.0f;
float gateAngle = OPEN_ANGLE;
float impactTime = 0.0f;
float impactX = 0.0f;
float impactY = 0.0f;
int manualDriveTicks = 0;
bool trainMoving = false;
bool hit = false;
bool braking = false;
bool followingBraking = false;
bool opposingBraking = false;
bool hornPlayed = false;
bool warning = false;
bool manualGate = false;

// Shared shapes and the color palette for each time of day.
void paint(int r, int g, int b)  // Jannatul Fardus Natasha | Sets the drawing color for the current light and weather.
{
    if (night)
        glColor3f(r * 0.00104f + 0.031f, g * 0.00166f + 0.043f,
                  b * 0.00243f + 0.082f);
    else if (rain)
        glColor3f(r * 0.00250f + 0.035f, g * 0.00308f + 0.053f,
                  b * 0.00348f + 0.103f);
    else
        glColor3ub(r, g, b);
}

// Only the colors and small details change with the season.
void seasonalColor(int r, int g, int b, int wr, int wg, int wb, int sr, int sg, int sb)  // Jannatul Fardus Natasha | Picks a color for normal, winter or spring scenery.
{
    if (winter)
        paint(wr, wg, wb);
    else if (spring)
        paint(sr, sg, sb);
    else
        paint(r, g, b);
}

void rectangle(float x1, float y1, float x2, float y2)  // Minhajul Islam | Draws a filled rectangle.
{
    glBegin(GL_QUADS);
    glVertex2f(x1, y1);
    glVertex2f(x2, y1);
    glVertex2f(x2, y2);
    glVertex2f(x1, y2);
    glEnd();
}

void fourPoints(float x1, float y1, float x2, float y2,
                float x3, float y3, float x4, float y4)  // Minhajul Islam | Draws a filled shape using four points.
{
    glBegin(GL_QUADS);
    glVertex2f(x1, y1);
    glVertex2f(x2, y2);
    glVertex2f(x3, y3);
    glVertex2f(x4, y4);
    glEnd();
}

void triangle(float x1, float y1, float x2, float y2, float x3, float y3)  // Minhajul Islam | Draws a filled triangle.
{
    glBegin(GL_TRIANGLES);
    glVertex2f(x1, y1);
    glVertex2f(x2, y2);
    glVertex2f(x3, y3);
    glEnd();
}

void oval(float x, float y, float rx, float ry)  // Minhajul Islam | Draws a filled oval.
{
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x, y);

    for (int i = 0; i <= 36; i++)
    {
        float a = i * (2.0f * PI / 36.0f);
        glVertex2f(x + rx * cosf(a), y + ry * sinf(a));
    }

    glEnd();
}

void line(float x1, float y1, float x2, float y2, float width = 1.0f)  // Minhajul Islam | Draws a line with the given width.
{
    glLineWidth(width);
    glBegin(GL_LINES);
    glVertex2f(x1, y1);
    glVertex2f(x2, y2);
    glEnd();
    glLineWidth(1.0f);
}

void glow(float x, float y, float radius, float r, float g, float b, float a)  // Azraf Bin Faruque Mahi | Draws a soft glow around a light.
{
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(r, g, b, a);
    glVertex2f(x, y);
    glColor4f(r, g, b, 0.0f);

    for (int i = 0; i <= 32; i++)
    {
        float angle = i * (2.0f * PI / 32.0f);
        glVertex2f(x + radius * cosf(angle), y + radius * sinf(angle));
    }

    glEnd();
}

void drawCloud(float x, float y, float size)  // Jannatul Fardus Natasha | Draws one cloud.
{
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(size, size, 1);

    paint(160, 218, 231);
    oval(0, 0, 67, 11);
    paint(246, 251, 246);
    oval(-31, 5, 27, 10);
    oval(-9, 11, 31, 15);
    oval(16, 7, 25, 13);
    oval(41, 3, 23, 9);

    glPopMatrix();
}

void drawSky()  // Jannatul Fardus Natasha | Draws the sky for the current time and weather.
{
    glBegin(GL_QUADS);

    if (night)
        glColor3ub(39, 88, 143);
    else if (rain)
        glColor3ub(108, 162, 189);
    else if (winter)
        glColor3ub(212, 237, 248);
    else if (spring)
        glColor3ub(173, 239, 222);
    else
        glColor3ub(148, 232, 233);

    glVertex2f(viewLeft, 450);
    glVertex2f(viewRight, 450);

    if (night)
        glColor3ub(9, 18, 59);
    else if (rain)
        glColor3ub(48, 79, 128);
    else if (winter)
        glColor3ub(83, 152, 218);
    else if (spring)
        glColor3ub(41, 159, 228);
    else
        glColor3ub(26, 134, 225);

    glVertex2f(viewRight, viewTop);
    glVertex2f(viewLeft, viewTop);
    glEnd();

    if (night)
    {
        if (!rain)
        {
            for (int i = 0; i < 35; i++)
            {
                float x = (i * 163 + 133) % 1280;
                float y = 568 + (i * 47 % 142);
                float radius = 0.7f + (i % 5 == 0) * 0.8f;
                glColor4f(0.76f, 0.88f, 0.99f, 0.42f + 0.10f * (i % 4));
                oval(x, y, radius, radius);
            }
        }

        glow(1016, 642, 72, 0.67f, 0.82f, 1.0f, 0.21f);
        if (rain)
            glColor3ub(164, 191, 204);
        else
            glColor3ub(233, 241, 228);
        oval(1016, 642, 25, 25);
        glColor4f(0.44f, 0.62f, 0.68f, 0.23f);
        oval(1009, 650, 7, 6);
        oval(1025, 634, 5, 4);
    }
    else if (!rain)
    {
        glow(1016, 638, 114, 1.0f, 0.88f, 0.60f, 0.64f);
        glColor4f(1.0f, 0.96f, 0.76f, 0.24f);
        oval(1016, 638, 43, 43);
        if (winter)
            glColor3ub(255, 233, 169);
        else
            glColor3ub(255, 218, 86);
        oval(1016, 638, 30, 30);
    }

    float drift = fmodf(seconds * 5.5f, 1550.0f);

    if (rain)
    {
        drawCloud(245 + drift, 643, 2.5f);
        drawCloud(630 + drift, 678, 2.0f);
        drawCloud(1010 + drift, 593, 2.7f);
        drawCloud(1290 + drift, 675, 2.1f);
    }
    else
    {
        drawCloud(167 + drift, 647, 1.17f);
        drawCloud(419 + drift, 610, 0.73f);
        drawCloud(827 + drift, 677, 0.82f);
        drawCloud(1203 + drift, 588, 0.90f);
    }

    if (!rain && !night)
    {
        float bird = fmodf(seconds * 24.0f, 1500.0f);
        float wing = 2.0f + 2.5f * sinf(seconds * 8.0f);
        paint(63, 91, 90);
        line(514 + bird, 617 + wing, 520 + bird, 617, 1.4f);
        line(520 + bird, 617, 526 + bird, 617 + wing, 1.4f);
        line(533 + bird, 628 - wing, 538 + bird, 628, 1.2f);
        line(538 + bird, 628, 543 + bird, 628 - wing, 1.2f);
    }
}

void drawHill(float height, float wave, float phase, int r, int g, int b)  // Jannatul Fardus Natasha | Draws a hill in the background.
{
    paint(r, g, b);
    glBegin(GL_QUAD_STRIP);
    int start = (int)(viewLeft / 16.0f) * 16 - 16;
    for (int i = start; i <= viewRight + 16; i += 16)
    {
        float y = height + sinf(i * 0.006f + phase) * wave
                         + sinf(i * 0.013f + phase) * wave * 0.33f;
        glVertex2f(i, 400);
        glVertex2f(i, y);
    }
    glEnd();
}

void drawTree(float x, float y, float size, bool tall)  // Jannatul Fardus Natasha | Draws a tree for the current season.
{
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(size, size, 1);

    glColor4f(0.09f, 0.19f, 0.16f, 0.22f);
    oval(8, 0, 34, 7);
    paint(108, 89, 64);
    fourPoints(-4, 1, 5, 1, 3, 46, -3, 46);

    if (tall)
    {
        paint(17, 76, 60);
        triangle(-26, 12, 29, 12, 0, 93);
        triangle(-23, 35, 24, 35, 0, 105);
        paint(24, 132, 68);
        triangle(-26, 12, 1, 17, 0, 73);
        triangle(-20, 36, 1, 41, 0, 103);
        paint(78, 166, 68);
        triangle(-14, 46, 0, 48, 0, 88);

        if (winter)
        {
            paint(223, 243, 251);
            fourPoints(-11, 72, 0, 105, 12, 71, 0, 75);
            fourPoints(-20, 43, -11, 58, 0, 51, 15, 43);
            fourPoints(-24, 20, -16, 30, 4, 26, 17, 20);
            paint(183, 217, 231);
            triangle(0, 102, 12, 71, 0, 75);
        }
    }
    else
    {
        paint(15, 105, 57);
        oval(4, 37, 37, 24);
        oval(-13, 50, 24, 24);
        paint(34, 148, 66);
        oval(-10, 52, 26, 22);
        oval(9, 64, 25, 21);
        paint(102, 186, 66);
        oval(-3, 65, 22, 14);
        paint(159, 207, 66);
        oval(-7, 70, 12, 5);
        paint(27, 120, 66);
        oval(19, 40, 19, 10);

        if (winter)
        {
            paint(194, 222, 234);
            oval(-18, 57, 19, 7);
            oval(19, 48, 19, 7);
            paint(231, 247, 252);
            oval(-10, 63, 19, 8);
            oval(9, 73, 20, 9);
            oval(23, 50, 14, 5);
        }
        else if (spring)
        {
            paint(220, 61, 121);
            oval(-20, 56, 10, 8);
            oval(20, 56, 10, 8);
            oval(10, 71, 13, 8);
            paint(250, 149, 184);
            oval(-23, 62, 7, 6);
            oval(21, 62, 7, 5);
            oval(8, 75, 9, 6);
            paint(255, 211, 211);
            oval(-4, 61, 5, 4);
            oval(15, 72, 4, 3);
        }
    }

    glPopMatrix();
}

void drawWindow(float x, float y, float w, float h)  // Azraf Bin Faruque Mahi | Draws a house window.
{
    paint(242, 222, 174);
    rectangle(x - 2, y - 2, x + w + 2, y + h + 2);
    if (night)
        glColor3ub(235, 168, 88);
    else
        paint(56, 94, 102);
    rectangle(x, y, x + w, y + h);
    glColor4f(0.89f, 0.94f, 0.83f, 0.24f);
    triangle(x + 1, y + h - 1, x + w - 2, y + h - 1, x + 1, y + 3);
    paint(229, 208, 168);
    rectangle(x + w / 2 - 0.6f, y, x + w / 2 + 0.6f, y + h);
    rectangle(x - 3, y - 3, x + w + 3, y - 1);
}

void drawHouse(float x, float y, float size, bool terracotta)  // Azraf Bin Faruque Mahi | Draws a house in the background.
{
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(size, size, 1);
    glColor4f(0.15f, 0.24f, 0.18f, 0.23f);
    oval(56, -2, 86, 12);

    paint(178, 170, 126);
    fourPoints(103, 0, 131, 15, 131, 55, 103, 49);
    paint(255, 227, 157);
    rectangle(0, 0, 103, 52);
    paint(228, 174, 102);
    rectangle(0, 0, 103, 7);

    if (terracotta)
        paint(170, 56, 44);
    else
        paint(13, 105, 125);
    fourPoints(49, 80, 74, 92, 136, 55, 108, 49);

    if (terracotta)
        paint(226, 82, 52);
    else
        paint(29, 154, 162);
    triangle(-8, 49, 108, 49, 49, 81);

    if (terracotta)
        paint(250, 138, 65);
    else
        paint(93, 202, 183);
    line(-7, 49, 49, 81, 2.3f);
    line(49, 81, 74, 92, 2.3f);
    for (int j = 0; j < 4; j++)
        line(5 + j * 10, 56 + j * 5.4f, 95 - j * 10, 56 + j * 5.4f, 0.9f);

    if (winter)
    {
        paint(182, 216, 232);
        fourPoints(49, 81, 74, 93, 134, 58, 109, 54);
        paint(239, 248, 249);
        fourPoints(-4, 53, 43, 79, 49, 82, 100, 53);
        paint(207, 232, 241);
        line(-4, 53, 100, 53, 2.0f);
    }

    paint(131, 100, 72);
    rectangle(72, 4, 91, 33);
    paint(91, 76, 63);
    rectangle(75, 4, 89, 31);
    paint(210, 170, 107);
    oval(86, 16, 1.3f, 1.3f);
    drawWindow(13, 19, 19, 17);
    drawWindow(42, 19, 18, 17);

    if (night)
        glow(30, 23, 30, 1.0f, 0.66f, 0.29f, 0.16f);

    glPopMatrix();
}

void drawFence(float x, float y, int posts, float step)  // Azraf Bin Faruque Mahi | Draws a fence with repeated posts.
{
    paint(121, 104, 73);
    rectangle(x, y + 10, x + (posts - 1) * step, y + 13);
    rectangle(x, y + 19, x + (posts - 1) * step, y + 22);

    for (int i = 0; i < posts; i++)
    {
        float p = x + i * step;
        paint(151, 129, 88);
        rectangle(p - 2.4f, y + 1, p + 2.4f, y + 24);
        paint(202, 173, 111);
        triangle(p - 2.4f, y + 24, p + 2.4f, y + 24, p, y + 28);
    }
}

void drawField(float x, float y, float width, float height)  // Azraf Bin Faruque Mahi | Draws a field.
{
    seasonalColor(184, 155, 63, 172, 202, 219, 87, 151, 66);
    fourPoints(x - 8, y - 5, x + width + 7, y - 5,
               x + width - 32, y + height + 5, x + 47, y + height + 5);
    seasonalColor(224, 174, 69, 218, 235, 244, 160, 196, 69);
    fourPoints(x, y, x + width, y, x + width - 38, y + height, x + 49, y + height);

    for (int i = 1; i <= 11; i++)
    {
        float lower = x + width * i / 12.0f;
        float upper = x + 49 + (width - 87) * i / 12.0f;
        seasonalColor(119, 143, 55, 158, 190, 210, 74, 145, 68);
        fourPoints(lower - 6, y, lower + 3, y,
                   upper + 2, y + height, upper - 4, y + height);
        seasonalColor(242, 199, 80, 240, 249, 252, 211, 216, 99);
        line(lower + 4, y, upper + 3, y + height, 1.0f);
    }
}

void drawPond()  // Jannatul Fardus Natasha | Draws the pond and its details.
{
    if (winter)
    {
        paint(224, 242, 248);
        oval(1090, 109, 148, 63);
        paint(95, 166, 204);
        oval(1090, 110, 137, 55);
        paint(158, 213, 233);
        oval(1095, 110, 130, 49);
        paint(199, 234, 246);
        oval(1112, 124, 101, 24);
        paint(96, 162, 197);
        line(1030, 91, 1057, 103);
        line(1057, 103, 1087, 96);
        line(1087, 96, 1113, 112);
        line(1113, 112, 1137, 110);
        line(1090, 96, 1097, 81);
        paint(230, 249, 252);
        line(1018, 128, 1066, 131);
        line(1124, 97, 1192, 102);
        return;
    }

    paint(100, 169, 83);
    oval(1090, 109, 148, 63);
    paint(19, 106, 117);
    oval(1090, 110, 138, 56);
    paint(26, 179, 172);
    oval(1095, 112, 129, 50);
    paint(62, 213, 191);
    oval(1118, 127, 94, 30);
    paint(20, 146, 159);
    oval(1077, 94, 79, 28);

    for (int i = 0; i < 14; i++)
    {
        float x = 1002 + (i * 37) % 187;
        float y = 83 + (i * 17) % 50;
        float ripple = 5.0f * sinf(seconds * 2 + i);
        paint(143, 234, 206);
        line(x + ripple, y, x + ripple + 9 + (i % 4) * 4, y);
    }

    for (int i = 0; i < 11; i++)
    {
        float x = 977 + i * 8;
        float y = 73 - i * 2.0f;
        paint(56, 99, 72);
        line(x, y, x - 3, y + 11 + i % 5, 1.7f);
        line(x + 1, y, x + 5, y + 14 - i % 6, 1.4f);
        paint(161, 155, 85);
        oval(x + 5, y + 13 - i % 6, 1.9f, 3.6f);
    }

    if (spring)
    {
        for (int i = 0; i < 5; i++)
        {
            float x = 1028 + i * 36;
            float y = 90 + i * 9 + 7 * sinf(seconds * 0.7f + i);
            paint(34, 140, 89);
            oval(x, y, 11, 4);
            paint(247, 125, 169);
            oval(x + 2, y + 2, 4.5f, 2.4f);
            paint(255, 224, 136);
            oval(x + 2, y + 3.5f, 1.6f, 1.6f);
        }
    }
}

void drawSpringFlowers(float startX, float startY, int count)  // Jannatul Fardus Natasha | Draws groups of flowers in the spring scene.
{
    for (int i = 0; i < count; i++)
    {
        float x = startX + (i * 29) % 126;
        float y = startY + (i * 17) % 43;
        float sway = 1.5f * sinf(seconds * 1.8f + i);
        paint(41, 115, 56);
        line(x, y, x + sway, y + 9, 1.3f);
        line(x, y + 2, x - 4, y + 6, 1.2f);

        if (i % 3 == 0)
            paint(237, 59, 128);
        else if (i % 3 == 1)
            paint(250, 231, 200);
        else
            paint(255, 169, 51);
        oval(x + sway - 2, y + 11, 2.5f, 2.6f);
        oval(x + sway + 2, y + 11, 2.5f, 2.6f);
        oval(x + sway, y + 8, 2.7f, 2.5f);

        paint(255, 208, 86);
        oval(x + sway, y + 10, 1.6f, 1.5f);
    }
}

void drawButterfly(float x, float y)  // Jannatul Fardus Natasha | Draws a butterfly with moving wings.
{
    float wing = 3.5f + 2 * sinf(seconds * 14);
    paint(239, 133, 52);
    oval(x - wing * 0.7f, y + 1, wing, 3.3f);
    oval(x + wing * 0.7f, y + 1, wing, 3.3f);
    paint(124, 77, 68);
    line(x, y - 3, x, y + 3, 1.4f);
}

void drawLandscape()  // Md. Abdur Rahman | Draws the background and adds the seasonal details.
{
    if (winter)
    {
        drawHill(535, 26, 0.7f, 164, 204, 228);
        drawHill(520, 23, 2.5f, 109, 169, 208);
        drawHill(503, 21, 4.1f, 178, 216, 236);
    }
    else
    {
        drawHill(535, 26, 0.7f, 65, 169, 172);
        drawHill(520, 23, 2.5f, 34, 150, 142);
        drawHill(503, 21, 4.1f, 20, 123, 95);
    }

    glBegin(GL_QUADS);
    seasonalColor(45, 137, 76, 171, 202, 222, 40, 147, 82);
    glVertex2f(viewLeft, viewBottom);
    glVertex2f(viewRight, viewBottom);
    seasonalColor(107, 191, 80, 231, 244, 249, 131, 202, 83);
    glVertex2f(viewRight, 496);
    glVertex2f(viewLeft, 496);
    glEnd();

    seasonalColor(103, 174, 66, 207, 231, 240, 119, 190, 72);
    fourPoints(-1000, 402, 428, 433, 579, 496, -1000, 493);
    fourPoints(716, 442, 2400, 392, 2400, 498, 921, 498);
    seasonalColor(52, 157, 81, 192, 220, 237, 60, 174, 89);
    fourPoints(-1000, 8, 391, 16, 496, 239, -1000, 145);
    seasonalColor(49, 147, 88, 186, 214, 232, 69, 165, 102);
    fourPoints(833, 0, 2400, -40, 2400, 213, 981, 254);
    seasonalColor(183, 138, 74, 155, 177, 192, 179, 130, 81);
    fourPoints(0, 372, 532, 406, 742, 483, 0, 415);
    seasonalColor(226, 177, 108, 193, 209, 214, 219, 165, 102);
    fourPoints(0, 392, 529, 418, 715, 486, 0, 408);

    drawField(25, 134, 376, 127);
    drawField(852, 409, 361, 81);
    drawField(74, 456, 180, 39);
    drawPond();

    for (int i = 0; i < 23; i++)
    {
        float x = i * 64.0f - 42;
        if (x < 628 || x > 747)
            drawTree(x, 490 + (i * 13 % 18), 0.26f + (i % 3) * 0.04f, i % 3 != 1);
    }

    drawTree(46, 430, 0.97f, true);
    drawHouse(72, 428, 0.93f, true);
    drawTree(221, 432, 0.63f, false);
    drawHouse(249, 441, 0.70f, false);
    drawTree(367, 441, 0.68f, true);
    drawHouse(410, 390, 1.02f, true);
    drawFence(63, 417, 6, 27);
    drawFence(295, 402, 4, 23);
    drawFence(875, 395, 9, 22);
    drawHouse(1089, 462, 0.74f, false);
    drawTree(1205, 427, 0.87f, true);
    drawTree(1252, 433, 0.79f, true);

    drawFence(57, 117, 8, 40);
    drawFence(56, 254, 6, 37);
    drawTree(40, 81, 1.43f, true);
    drawTree(134, 57, 0.99f, false);
    drawTree(295, 96, 0.73f, true);
    drawTree(411, 143, 1.03f, false);
    drawTree(877, 101, 1.14f, false);
    drawTree(1181, 169, 0.85f, true);
    drawTree(1251, 93, 1.34f, true);
    drawTree(1199, 49, 1.00f, false);

    for (int i = 0; i < 26; i++)
    {
        float x = (i * 57 + 19) % 1280;
        float y = 26 + (i * 63 % 243);
        if (!winter && (x < 450 || x > 848))
        {
            paint(71, 112, 73);
            line(x, y, x - 3, y + 4);
            line(x, y, x + 2, y + 6);
            paint(240, 201, 64);
            oval(x + 3, y + 5, 1.5f, 1.5f);
        }
    }
    if (spring)
    {
        drawSpringFlowers(115, 78, 14);
        drawSpringFlowers(362, 53, 16);
        drawSpringFlowers(859, 171, 18);
        drawSpringFlowers(1105, 181, 13);

        if (!night && !rain)
        {
            drawButterfly(369 + 38 * sinf(seconds * 0.9f), 117 + 12 * sinf(seconds * 1.2f));
            drawButterfly(950 + 47 * sinf(seconds * 0.8f + 1), 198 + 12 * sinf(seconds * 1.5f));
        }
    }
}

// Road, track and moving objects are reused in every chapter.
float roadCenter(float y)  // Minhajul Islam | Finds the middle of the road at a given height.
{
    return 625.0f + y * 0.168f;
}

float roadHalfWidth(float y)  // Minhajul Islam | Finds how wide one half of the road is.
{
    float half = 145.0f - y * 0.192f;
    if (y > 423)
        half -= (y - 423) * 0.44f;
    return half;
}

float carScale(float y)  // Minhajul Islam | Makes cars appear smaller farther away.
{
    return CAR_SCALE_START - CAR_PERSPECTIVE * y;
}

float carCenter(float y, bool facingDown = false)  // Minhajul Islam | Finds the center of a car in its lane.
{
    float lane = roadHalfWidth(y) * 0.50f;
    if (facingDown)
        return roadCenter(y) + lane;
    return roadCenter(y) - lane;
}

void roadStrip(float y1, float y2, float a, float b, float extra)  // Minhajul Islam | Draws a strip that follows the road.
{
    float w1 = roadHalfWidth(y1) + extra;
    float w2 = roadHalfWidth(y2) + extra;
    fourPoints(roadCenter(y1) + w1 * a, y1, roadCenter(y1) + w1 * b, y1,
               roadCenter(y2) + w2 * b, y2, roadCenter(y2) + w2 * a, y2);
}

void drawRoadArrow(float y, bool facingDown)  // Minhajul Islam | Draws an arrow for the lane direction.
{
    glPushMatrix();
    glTranslatef(carCenter(y, facingDown), y, 0);
    float size = carScale(y);
    glScalef(size, size, 1);
    if (facingDown)
        glRotatef(180, 0, 0, 1);

    paint(209, 224, 222);
    rectangle(-2.3f, -11, 2.3f, 6);
    triangle(-6.5f, 3, 6.5f, 3, 0, 14);
    glPopMatrix();
}

void drawRoadPost(float y, float side)  // Minhajul Islam | Draws a roadside marker.
{
    float x = roadCenter(y) + side * (roadHalfWidth(y) + 12);
    float size = carScale(y);

    glColor4f(0.04f, 0.13f, 0.15f, 0.24f);
    oval(x + 2, y, 5 * size, 2 * size);
    paint(222, 225, 207);
    rectangle(x - 2.7f * size, y, x + 2.7f * size, y + 13 * size);
    paint(234, 123, 41);
    rectangle(x - 2.7f * size, y + 8 * size, x + 2.7f * size, y + 11 * size);
}

void drawRoad()  // Minhajul Islam | Draws the road and lane markings.
{
    // Narrower strips in the distance preserve the perspective of the markings.
    if (winter)
        paint(211, 231, 242);
    else
        paint(130, 141, 116);
    roadStrip(viewBottom, 423, -1, 1, 12);
    roadStrip(423, 522, -1, 1, 5);
    paint(174, 167, 131);
    roadStrip(viewBottom, 423, -1, 1, 6);
    roadStrip(423, 522, -1, 1, 2);

    paint(30, 44, 61);
    roadStrip(viewBottom, 423, -1, 1, 0);
    roadStrip(423, 522, -1, 1, 0);
    paint(40, 54, 71);
    roadStrip(viewBottom, 423, -0.95f, 0.95f, 0);
    roadStrip(423, 522, -0.95f, 0.95f, 0);
    paint(47, 61, 77);
    roadStrip(viewBottom, 423, -0.90f, -0.12f, 0);
    roadStrip(423, 522, -0.90f, -0.12f, 0);

    paint(228, 234, 220);
    roadStrip(viewBottom, 423, -0.895f, -0.874f, 0);
    roadStrip(viewBottom, 423, 0.874f, 0.895f, 0);
    roadStrip(423, 517, -0.895f, -0.874f, 0);
    roadStrip(423, 517, 0.874f, 0.895f, 0);

    // Dashed center line away from the tracks, solid on each approach.
    paint(253, 188, 51);
    for (float y = -200; y < 502; y += 38 - (y + 65) * 0.043f)
    {
        float end = y + 16.0f - (y + 70) * 0.018f;
        if ((end < 202 || y > 422) && end <= 518)
            roadStrip(y, end, -0.016f, 0.016f, 0);
    }

    roadStrip(204, 301, -0.032f, -0.010f, 0);
    roadStrip(204, 301, 0.010f, 0.032f, 0);
    roadStrip(370, 423, -0.032f, -0.010f, 0);
    roadStrip(370, 423, 0.010f, 0.032f, 0);

    paint(242, 245, 228);
    roadStrip(STOP_LINE_Y, STOP_LINE_Y + 4.5f, -0.86f, -0.071f, 0);
    roadStrip(FAR_STOP_LINE_Y - 4, FAR_STOP_LINE_Y, 0.070f, 0.86f, 0);
    drawRoadArrow(187, false);
    drawRoadArrow(432, true);
    drawRoadPost(135, -1);
    drawRoadPost(135, 1);
    drawRoadPost(227, -1);
    drawRoadPost(227, 1);
    drawRoadPost(419, -1);
    drawRoadPost(420, 1);

    if (rain)
    {
        glColor4f(0.42f, 0.76f, 0.92f, 0.30f);
        oval(676, 72, 43, 5);
        oval(731, 194, 27, 3);
        oval(660, 255, 22, 3);
        oval(716, 422, 16, 2);
    }
}

void drawTrack()  // Minhajul Islam | Draws the rails and sleepers.
{
    paint(116, 122, 92);
    rectangle(viewLeft, 298, viewRight, 373);
    paint(139, 130, 102);
    rectangle(viewLeft, 305, viewRight, 368);
    paint(115, 110, 93);
    rectangle(viewLeft, 310, viewRight, 363);

    int firstTie = (int)(viewLeft / 21.0f) * 21 - 21;
    for (int i = firstTie; i < viewRight + 21; i += 21)
    {
        paint(83, 80, 67);
        fourPoints(i - 4, 312, i + 7, 312, i + 12, 360, i + 1, 360);
        paint(157, 137, 101);
        fourPoints(i - 4, 315, i - 1, 315, i + 4, 360, i + 1, 360);
        paint(161, 150, 119);
        oval(i + 12, 307 + i % 4, 2.2f, 1.1f);
        oval(i + 7, 363 + i % 3, 1.9f, 1.1f);
    }

    paint(76, 90, 89);
    roadStrip(303, 369, -0.98f, 0.98f, 0);
    for (int i = -9; i <= 9; i++)
    {
        paint(105, 115, 107);
        roadStrip(308, 365, i * 0.10f, i * 0.10f + 0.021f, 0);
    }

    paint(61, 66, 67);
    rectangle(viewLeft, 317, viewRight, 324);
    rectangle(viewLeft, 348, viewRight, 354);
    paint(197, 198, 172);
    rectangle(viewLeft, 321, viewRight, 324);
    rectangle(viewLeft, 351, viewRight, 354);
    paint(230, 225, 189);
    rectangle(viewLeft, 323, viewRight, 324);
    rectangle(viewLeft, 353, viewRight, 354);
}

void drawRailSign(float x, float y, float size)  // Md. Abdur Rahman | Draws the railway warning sign.
{
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(size, size, 1);
    paint(69, 82, 74);
    rectangle(-2, 0, 2, 39);

    paint(74, 82, 69);
    fourPoints(-17, 43, 0, 26, 17, 43, 0, 60);
    paint(240, 201, 99);
    fourPoints(-15, 43, 0, 28, 15, 43, 0, 58);
    paint(80, 82, 66);
    line(-4, 36, -3, 50, 1.7f);
    line(4, 36, 3, 50, 1.7f);
    line(-5, 38, 5, 38, 1.4f);
    line(-5, 43, 5, 43, 1.4f);
    line(-4, 48, 4, 48, 1.4f);

    glPopMatrix();
}

// Text_Rendering.cpp from the faculty sample.
void renderBitmapString(float x, float y, float z, void* font, const char* text)  // Md. Abdur Rahman | Draws text one character at a time.
{
    const char* c;
    glRasterPos3f(x, y, z);
    for (c = text; *c != '\0'; c++)
        glutBitmapCharacter(font, *c);
}

int bitmapWidth(void* font, const char* text)  // Md. Abdur Rahman | Measures the width of the text.
{
    int width = 0;
    for (int i = 0; text[i] != '\0'; i++)
        width += glutBitmapWidth(font, text[i]);
    return width;
}

void drawSignText(float x, float y, const char* text, void* font)  // Md. Abdur Rahman | Centers text on the sign and adjusts the font size.
{
    float worldPerPixel = (viewRight - viewLeft) / windowWidth;
    int width = bitmapWidth(font, text);
    if (width * worldPerPixel > 150)
    {
        font = GLUT_BITMAP_HELVETICA_12;
        width = bitmapWidth(font, text);
    }
    if (width * worldPerPixel > 150)
    {
        font = GLUT_BITMAP_HELVETICA_10;
        width = bitmapWidth(font, text);
    }

    renderBitmapString(x - width * worldPerPixel / 2.0f, y, 0, font, text);
}

const char* crossingStatus()  // Md. Abdur Rahman | Chooses the words shown on the crossing sign.
{
    if (hit)
        return "COLLISION";

    if (trainMoving && trainX >= HORN_X && trainX - TRAIN_LENGTH <= CLEAR_X)
    {
        if (trainX < roadCenter(TRACK_BOTTOM))
            return "TRAIN APPROACHING";
        return "TRAIN PASSING";
    }

    if (warning)
        return "CROSSING CLOSED";
    if (scene >= 4)
        return "CROSSING OPEN";
    return "UNPROTECTED";
}

void drawCrossingSign()  // Md. Abdur Rahman | Draws the crossing status sign and its color.
{
    const float x = 467.0f;
    bool trainNear = trainMoving && trainX >= HORN_X && trainX - TRAIN_LENGTH <= CLEAR_X;

    paint(72, 88, 91);
    rectangle(x - 60, 209, x - 55, 264);
    rectangle(x + 55, 209, x + 60, 264);
    paint(39, 54, 63);
    rectangle(x - 84, 233, x + 84, 281);
    glColor3ub(242, 225, 169);
    rectangle(x - 80, 256, x + 80, 277);
    glColor3ub(38, 58, 59);
    drawSignText(x, 261, "RAILWAY CROSSING", GLUT_BITMAP_HELVETICA_18);

    if (hit || warning || trainNear)
        glColor3ub(145, 33, 43);
    else if (scene >= 4)
        glColor3ub(16, 95, 63);
    else
        glColor3ub(44, 64, 78);

    rectangle(x - 80, 237, x + 80, 254);
    glColor3ub(250, 241, 219);
    drawSignText(x, 240, crossingStatus(), GLUT_BITMAP_HELVETICA_12);

    if (winter)
    {
        paint(227, 245, 252);
        rectangle(x - 85, 280, x + 85, 284);
    }
}

void drawStreetLamp(float x, float y, float direction, float size)  // Azraf Bin Faruque Mahi | Draws a streetlamp and lights it at night.
{
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(size * direction, size, 1);

    if (night)
    {
        glBegin(GL_TRIANGLES);
        glColor4f(1.0f, 0.83f, 0.49f, 0.30f);
        glVertex2f(17, 67);
        glColor4f(1.0f, 0.83f, 0.49f, 0.0f);
        glVertex2f(91, -20);
        glVertex2f(-38, -14);
        glEnd();
        glow(17, 67, 30, 1.0f, 0.75f, 0.32f, 0.48f);
    }

    paint(49, 69, 64);
    rectangle(-2, 1, 2, 71);
    rectangle(-1, 69, 19, 73);
    oval(17, 69, 8, 4);
    if (night)
        glColor3ub(255, 224, 151);
    else
        paint(216, 208, 164);
    oval(17, 67, 6, 1.8f);
    glPopMatrix();
}

void drawCar(float x, float y, float size, bool stopped, int color, bool facingDown = false)  // Minhajul Islam | Draws a car and its lights.
{
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(size, size, 1);
    if (facingDown)
        glRotatef(180, 0, 0, 1);

    if (night || rain)
    {
        glBegin(GL_TRIANGLES);
        glColor4f(1.0f, 0.88f, 0.62f, 0.27f);
        glVertex2f(0, 19);
        glColor4f(1.0f, 0.88f, 0.62f, 0.0f);
        glVertex2f(-30, 114);
        glVertex2f(30, 114);
        glEnd();
    }

    glColor4f(0.07f, 0.15f, 0.18f, 0.36f);
    oval(3, -2, 16, 24);
    paint(35, 47, 52);
    rectangle(-12, -16, -8, -7);
    rectangle(8, -16, 12, -7);
    rectangle(-12, 6, -8, 15);
    rectangle(8, 6, 12, 15);

    if (color == 2)
        paint(36, 99, 224);
    else if (color == 3)
        paint(15, 172, 153);
    else
        paint(232, 65, 53);
    rectangle(-11, -17, 11, 16);
    fourPoints(-11, 16, 11, 16, 8, 21, -8, 21);
    fourPoints(-8, -21, 8, -21, 11, -16, -11, -16);

    if (color == 2)
        paint(89, 157, 255);
    else if (color == 3)
        paint(87, 237, 191);
    else
        paint(255, 120, 78);
    rectangle(-8, 7, 8, 16);
    rectangle(-7, -5, 7, 5);

    paint(49, 79, 89);
    fourPoints(-8, 5, 8, 5, 9, 10, -9, 10);
    fourPoints(-9, -13, 9, -13, 7, -6, -7, -6);
    paint(109, 153, 152);
    triangle(-8, 6, 5, 6, -8, 9);
    line(-7, -12, 5, -12);
    paint(217, 211, 177);
    rectangle(-7, 17, 7, 18);

    if (night)
        glColor3ub(255, 236, 170);
    else
        paint(245, 235, 189);
    rectangle(-9.5f, 16, -6, 19);
    rectangle(6, 16, 9.5f, 19);

    if (stopped)
    {
        glow(-7, -17, 12, 1.0f, 0.21f, 0.06f, 0.77f);
        glow(7, -17, 12, 1.0f, 0.21f, 0.06f, 0.77f);
        glColor3ub(255, 80, 55);
    }
    else
        paint(159, 54, 41);
    rectangle(-9.4f, -19, -6, -16);
    rectangle(6, -19, 9.4f, -16);
    glPopMatrix();
}

void drawWheel(float x)  // Minhajul Islam | Draws a train wheel.
{
    paint(39, 50, 51);
    oval(x, 8, 10, 10);
    paint(103, 111, 101);
    oval(x, 8, 5, 5);
    paint(61, 75, 77);
    oval(x, 8, 2.4f, 2.4f);
}

void drawTrainWindow(float x, float y, float width, float height)  // Minhajul Islam | Draws a window on the train.
{
    paint(226, 213, 167);
    rectangle(x - 2, y - 2, x + width + 2, y + height + 2);
    if (night)
        glColor3ub(220, 169, 104);
    else
        paint(60, 103, 116);
    rectangle(x, y, x + width, y + height);
    glColor4f(0.85f, 0.96f, 1.0f, 0.23f);
    triangle(x + 2, y + 2, x + 2, y + height - 2, x + width - 4, y + height - 2);
}

void drawCoach(float x)  // Minhajul Islam | Draws one train coach.
{
    glPushMatrix();
    glTranslatef(x, 0, 0);
    paint(43, 57, 56);
    rectangle(6, 9, 139, 18);
    drawWheel(26);
    drawWheel(40);
    drawWheel(106);
    drawWheel(120);
    paint(38, 58, 55);
    rectangle(141, 16, 155, 27);
    paint(20, 124, 133);
    rectangle(0, 17, 146, 69);
    paint(248, 223, 155);
    rectangle(1, 36, 145, 65);
    paint(224, 117, 44);
    rectangle(1, 29, 145, 33);
    paint(72, 90, 88);
    fourPoints(0, 68, 146, 68, 139, 77, 8, 77);
    paint(141, 157, 142);
    rectangle(8, 76, 139, 78);

    for (int i = 0; i < 5; i++)
        drawTrainWindow(13 + i * 24, 45, 15, 12);
    paint(157, 165, 139);
    rectangle(132, 37, 141, 65);
    paint(58, 99, 109);
    rectangle(134, 49, 139, 62);
    glPopMatrix();
}

void drawTrain()  // Minhajul Islam | Draws the locomotive and coaches at the current position.
{
    glPushMatrix();
    glTranslatef(trainX, 321, 0);
    glColor4f(0.08f, 0.14f, 0.13f, 0.26f);
    rectangle(-506, -4, 2, 7);
    drawCoach(-506);
    drawCoach(-349);

    paint(37, 52, 52);
    rectangle(-191, 9, -5, 18);
    drawWheel(-159);
    drawWheel(-139);
    drawWheel(-47);
    drawWheel(-28);

    paint(19, 125, 111);
    rectangle(-193, 17, -25, 68);
    fourPoints(-27, 17, 0, 23, 0, 53, -27, 68);
    paint(132, 157, 131);
    fourPoints(-193, 68, -25, 68, -36, 80, -181, 80);
    paint(86, 112, 101);
    rectangle(-181, 79, -36, 82);

    paint(255, 206, 111);
    rectangle(-192, 29, -21, 36);
    fourPoints(-21, 29, 0, 34, 0, 41, -21, 36);
    paint(249, 132, 43);
    fourPoints(-22, 18, 0, 23, 0, 53, -22, 68);
    paint(48, 83, 91);
    fourPoints(-21, 44, -3, 42, -3, 50, -21, 61);
    drawTrainWindow(-69, 47, 37, 17);
    drawTrainWindow(-180, 46, 15, 12);
    paint(75, 124, 107);
    rectangle(-151, 42, -87, 65);
    for (int i = 0; i < 6; i++)
    {
        paint(48, 94, 84);
        rectangle(-146, 44 + i * 3, -93, 45.3f + i * 3);
    }

    if (night || rain)
    {
        glBegin(GL_TRIANGLES);
        glColor4f(1.0f, 0.86f, 0.48f, 0.46f);
        glVertex2f(-2, 39);
        glColor4f(1.0f, 0.86f, 0.48f, 0.0f);
        glVertex2f(175, 4);
        glVertex2f(175, 62);
        glEnd();
        glow(-2, 39, 23, 1.0f, 0.82f, 0.38f, 0.58f);
    }
    else if (scene == 2 && trainX < CLEAR_X)
    {
        float pulse = 0.40f + 0.32f * sinf(seconds * 10.0f);
        glow(-2, 39, 22, 1.0f, 0.78f, 0.31f, pulse);
    }
    glColor3ub(255, 227, 149);
    oval(-3, 39, 4, 4);
    paint(37, 50, 54);
    rectangle(-14, 13, 3, 19);
    glPopMatrix();
}

void drawGate(float y, float direction, float size)  // Azraf Bin Faruque Mahi | Draws the rotating gate arm and signal lights.
{
    float x = roadCenter(y) - direction * (roadHalfWidth(y) + 8.0f);

    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(size * direction, size, 1);

    glColor4f(0.12f, 0.19f, 0.16f, 0.27f);
    oval(2, 1, 16, 4);

    paint(189, 166, 110);
    rectangle(-9, 0, 9, 5);
    paint(87, 90, 75);
    rectangle(-7, 5, 7, 25);
    paint(213, 171, 78);
    rectangle(-6, 10, 6, 22);

    glPushMatrix();
    glTranslatef(0, 24, 0);
    glRotatef(gateAngle, 0, 0, 1);
    paint(58, 66, 63);
    rectangle(-2, -4, 110, 4);
    paint(244, 230, 190);
    rectangle(-1, -3, 109, 3);
    paint(190, 63, 50);
    for (int i = 12; i < 105; i += 16)
        fourPoints(i - 3, -3, i + 5, -3, i + 10, 3, i + 2, 3);

    glPopMatrix();

    paint(100, 94, 69);
    oval(0, 24, 7, 7);
    paint(238, 193, 95);
    oval(0, 24, 4, 4);

    paint(50, 67, 74);
    rectangle(-18, 3, -12, 65);
    paint(27, 43, 53);
    rectangle(-29, 42, -1, 72);
    oval(-15, 72, 14, 4);
    oval(-15, 42, 14, 4);
    paint(60, 73, 77);
    rectangle(-28, 52, -2, 54);
    paint(119, 40, 49);
    oval(-23, 62, 5.6f, 5.6f);
    oval(-7, 62, 5.6f, 5.6f);
    paint(21, 91, 74);
    oval(-15, 45, 5.9f, 5.9f);

    if (warning)
    {
        float lightX = -23;
        if ((int)(seconds * 3.5f) % 2 == 0)
            lightX = -7;
        glow(lightX, 62, 22, 1.0f, 0.14f, 0.07f, night ? 0.87f : 0.60f);
        glColor3ub(255, 49, 54);
        oval(lightX, 62, 6, 6);
        glColor3ub(255, 187, 136);
        oval(lightX - 1, 64, 2.6f, 1.7f);
    }
    else
    {
        glow(-15, 45, 23, 0.12f, 1.0f, 0.55f, night ? 0.84f : 0.55f);
        glColor3ub(47, 255, 144);
        oval(-15, 45, 6.2f, 6.2f);
        glColor3ub(180, 255, 211);
        oval(-16, 47, 2.4f, 1.8f);
    }

    glPopMatrix();
}

bool trainInDetectionZone()  // Azraf Bin Faruque Mahi | Checks whether the train is inside the detection zone.
{
    return trainMoving && trainX >= DETECT_X && trainX - TRAIN_LENGTH <= CLEAR_X;
}

void drawDetector()  // Azraf Bin Faruque Mahi | Draws the detector and shows when it sees the train.
{
    paint(43, 65, 65);
    rectangle(DETECT_X - 12, 302, DETECT_X + 12, 310);
    paint(140, 158, 132);
    rectangle(DETECT_X - 9, 306, DETECT_X + 9, 311);

    if (trainInDetectionZone())
    {
        float pulse = 8.0f + 17.0f * (0.5f + 0.5f * sinf(seconds * 6));
        glow(DETECT_X, 307, pulse, 0.45f, 0.97f, 0.81f, 0.59f);
        glColor3ub(133, 248, 197);
    }
    else
        paint(71, 98, 83);
    oval(DETECT_X, 307, 2.4f, 2.4f);
}

void drawCabinet(float x, float y)  // Azraf Bin Faruque Mahi | Draws the control box and its status light.
{
    paint(109, 111, 91);
    rectangle(x - 4, y, x + 19, y + 4);
    paint(129, 155, 140);
    rectangle(x, y + 3, x + 15, y + 25);
    paint(83, 115, 107);
    rectangle(x + 12, y + 4, x + 18, y + 24);
    paint(227, 205, 143);
    rectangle(x + 3, y + 14, x + 8, y + 17);
    if (warning)
        glColor3ub(245, 66, 65);
    else
        glColor3ub(47, 255, 144);
    oval(x + 9, y + 21, 1.8f, 1.8f);
}

void drawRain()  // Jannatul Fardus Natasha | Draws moving rain drops in the rainy scene.
{
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    for (int i = 0; i < 150; i++)
    {
        float x = viewLeft + fmodf((i * 131 % 1543) + seconds * 54,
                                       viewRight - viewLeft + 34) - 17;
        float y = viewTop - fmodf((i * 79 % 887) + seconds * 382,
                                      viewTop - viewBottom + 39);
        glColor4f(0.88f, 0.95f, 0.91f, 0.04f + (i % 4) * 0.027f);
        glVertex2f(x, y);
        glColor4f(0.88f, 0.95f, 0.91f, 0.31f);
        glVertex2f(x + 6, y - 17);
    }
    glEnd();

    for (int i = 0; i < 11; i++)
    {
        float phase = fmodf(seconds + i * 0.371f, 0.87f) / 0.87f;
        float x = 991 + (i * 31) % 200;
        float y = 83 + (i * 17) % 47;
        glColor4f(0.78f, 0.89f, 0.88f, (1.0f - phase) * 0.51f);
        glBegin(GL_LINE_LOOP);
        for (int k = 0; k < 22; k++)
        {
            float angle = k * 2.0f * PI / 22.0f;
            glVertex2f(x + cosf(angle) * (1 + 11 * phase),
                       y + sinf(angle) * (1 + 3 * phase));
        }
        glEnd();
    }
}

void drawSnow()  // Azraf Bin Faruque Mahi | Draws moving snow in the winter scene.
{
    for (int i = 0; i < 64; i++)
    {
        float x = viewLeft + fmodf(i * 73.0f, viewRight - viewLeft)
                  + 10 * sinf(seconds + i);
        float y = viewTop - fmodf(i * 53.0f + seconds * (25 + i % 4 * 7),
                                  viewTop - viewBottom + 12);
        float size = 1.2f + (i % 4) * 0.42f;

        if (night)
            glColor4f(0.74f, 0.89f, 1.0f, 0.64f);
        else
            glColor4f(0.99f, 0.99f, 1.0f, 0.84f);
        oval(x, y, size, size);
    }
}

void drawImpact()  // Md. Abdur Rahman | Draws the impact effect at the collision point.
{
    float x = impactX;
    float y = impactY;
    float pulse = fmodf(impactTime, 1.0f);
    glow(x, y, 35, 1.0f, 0.33f, 0.13f, 0.55f * (1.0f - pulse));

    glColor4f(1.0f, 0.72f, 0.34f, 0.74f * (1.0f - pulse));
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 36; i++)
    {
        float a = i * 2.0f * PI / 36.0f;
        glVertex2f(x + (13 + pulse * 33) * cosf(a),
                   y + (13 + pulse * 33) * sinf(a));
    }
    glEnd();
    glLineWidth(1.0f);
}

void drawTraffic(bool northOfRail)  // Minhajul Islam | Draws the three cars on either side of the track.
{
    if ((carY >= TRACK_BOTTOM) == northOfRail)
        drawCar(carCenter(carY), carY, carScale(carY), braking || hit, 1);
    if ((followingY >= TRACK_BOTTOM) == northOfRail)
        drawCar(carCenter(followingY), followingY, carScale(followingY), followingBraking || hit, 2);
    if ((opposingY >= TRACK_BOTTOM) == northOfRail)
        drawCar(carCenter(opposingY, true), opposingY, carScale(opposingY), opposingBraking || hit, 3, true);
}

void display()  // Minhajul Islam | Draws the current scene in the correct order.
{
    glClear(GL_COLOR_BUFFER_BIT);
    glLoadIdentity();

    drawSky();
    drawLandscape();
    drawRoad();
    drawTrack();

    drawCrossingSign();
    drawRailSign(817, 404, 0.75f);
    drawStreetLamp(817, 406, -1, 0.85f);

    if (scene >= 4)
    {
        drawGate(391, -1, 0.71f);
        drawDetector();
    }

    drawTraffic(true);
    if (trainMoving)
        drawTrain();
    drawTraffic(false);

    drawStreetLamp(555, 197, 1, 1.01f);

    if (scene >= 4)
    {
        drawCabinet(796, 278);
        drawGate(266, 1, 0.98f);
    }

    if (hit)
        drawImpact();
    if (rain)
        drawRain();
    else if (winter)
        drawSnow();

    glutSwapBuffers();
}

// Crossing rules and timer animation.
void updateGate()  // Azraf Bin Faruque Mahi | Lowers the gate for the train and raises it after the train clears.
{
    if (scene < 4)
        return;

    bool lowerGate = trainInDetectionZone() || manualGate;

    if (lowerGate)
    {
        gateAngle -= 2.85f;
        if (gateAngle < 0)
            gateAngle = 0;
    }
    else
    {
        gateAngle += 2.5f;
        if (gateAngle > OPEN_ANGLE)
            gateAngle = OPEN_ANGLE;
    }

    warning = lowerGate || gateAngle < OPEN_ANGLE;
}

bool gateBlocksRoad()  // Azraf Bin Faruque Mahi | Checks whether traffic should stop at the gate.
{
    return scene >= 4 && (warning || manualGate || trainInDetectionZone());
}

bool moveNorth(float& y, float nextY, float otherY, bool yieldAtLine)  // Minhajul Islam | Moves a car while keeping space from the other car.
{
    float wantedY = nextY;
    if (nextY > y && otherY > y && nextY > otherY - CAR_GAP)
    {
        nextY = otherY - CAR_GAP;
        if (nextY < y)
            nextY = y;
    }
    else if (nextY < y && otherY < y && nextY < otherY + CAR_GAP)
    {
        nextY = otherY + CAR_GAP;
        if (nextY > y)
            nextY = y;
    }

    if (yieldAtLine && y <= STOP_CAR_Y + 0.001f && nextY > STOP_CAR_Y)
        nextY = STOP_CAR_Y;

    bool stopped = nextY <= y || nextY < wantedY;
    y = nextY;
    if (y > 522.0f)
    {
        y = viewBottom - 23.0f;
        if (otherY < y + CAR_GAP)
            y = otherY - CAR_GAP;
    }
    return stopped;
}

void moveCar(float nextY)  // Minhajul Islam | Updates the main car position and braking.
{
    if (nextY < viewBottom - 26.0f && nextY < carY)
        nextY = carY;

    braking = moveNorth(carY, nextY, followingY, gateBlocksRoad());
}

void moveBackgroundTraffic(float speed)  // Azraf Bin Faruque Mahi | Moves the other two cars and makes them yield when needed.
{
    // At the passive crossing these two drivers yield to the approaching train.
    bool approaching = trainMoving && trainX - TRAIN_LENGTH <= CLEAR_X;
    bool yieldAtLine = gateBlocksRoad() || (scene <= 3 && approaching);

    followingBraking = moveNorth(followingY, followingY + speed * 0.96f,
                                 carY, yieldAtLine);

    float next = opposingY - speed * 0.73f;
    opposingBraking = yieldAtLine && opposingY >= FAR_STOP_CAR_Y - 0.001f
                      && next < FAR_STOP_CAR_Y;
    if (opposingBraking)
        opposingY = FAR_STOP_CAR_Y;
    else
        opposingY = next;
    if (opposingY < viewBottom - 26.0f)
        opposingY = 512.0f;
}

bool touchesTrain(float y, bool facingDown)  // Md. Abdur Rahman | Checks whether a car and the train overlap.
{
    float x = carCenter(y, facingDown);
    float halfLength = CAR_HALF_LENGTH * carScale(y);
    float halfWidth = CAR_HALF_WIDTH * carScale(y);

    // Adapt the faculty Collision.cpp coordinate test to two moving rectangles.
    float carLeft = x - halfWidth;
    float carRight = x + halfWidth;
    float carBottom = y - halfLength;
    float carTop = y + halfLength;
    float trainLeft = trainX - TRAIN_LENGTH;
    float trainRight = trainX;

    if (carRight >= trainLeft && carLeft <= trainRight
        && carTop >= TRACK_BOTTOM && carBottom <= TRACK_TOP)
        return true;

    return false;
}

void detectCollision()  // Md. Abdur Rahman | Records a collision and starts the impact sound.
{
    if (!trainMoving || hit)
        return;

    float y;
    bool facingDown = false;

    if (touchesTrain(carY, false))
        y = carY;
    else if (touchesTrain(followingY, false))
        y = followingY;
    else if (touchesTrain(opposingY, true))
    {
        y = opposingY;
        facingDown = true;
    }
    else
        return;

    hit = true;
    braking = true;
    impactTime = 0;
    impactX = carCenter(y, facingDown);
    impactY = y + (facingDown ? -16 : 16);
    playCollisionSound();
}

// Timer and redraw follow the faculty Animation.cpp pattern.
void update(int value)  // Azraf Bin Faruque Mahi | Updates the crossing, traffic and audio on each timer tick.
{
    if (!paused)
    {
        seconds += 0.016f;

        if (trainMoving && !hit)
        {
            trainX += 6.25f;
            if (!hornPlayed && trainX >= HORN_X)
            {
                hornPlayed = true;
                playTrainHorn();
            }
            if (trainX - TRAIN_LENGTH > viewRight + 72.0f)
                trainMoving = false;
        }

        updateGate();

        if (!hit)
        {
            float speed = 1.72f;
            if (rain)
                speed = 1.42f;

            if (manualDriveTicks > 0)
                manualDriveTicks--;
            else if (scene != 2 || !trainMoving)
                moveCar(carY + speed);
            else
                braking = true;

            moveBackgroundTraffic(speed);
            detectCollision();
        }
        else
            impactTime += 0.016f;

        glutPostRedisplay();
    }

    updateSound(warning && !paused);
    glutTimerFunc(16, update, 0);
}

void resetMotion()  // Jannatul Fardus Natasha | Resets movement and sets the starting positions for a scene.
{
    seconds = 0;
    carY = 112.0f;
    opposingY = 498.0f;
    trainX = -104.0f;
    gateAngle = OPEN_ANGLE;
    manualDriveTicks = 0;
    impactTime = 0;
    paused = false;
    braking = false;
    warning = false;
    manualGate = false;
    hit = false;
    hornPlayed = false;
    followingBraking = false;
    opposingBraking = false;
    stopSceneSounds();

    // Scenes 3 and 6 use the same car and train starting positions.
    trainMoving = scene == 2 || scene == 3 || scene >= 5;
    if (scene == 2)
    {
        trainX = 60;
        carY = 166;
    }
    else if (scene == 5)
    {
        trainX = 175;
        carY = 96;
    }
    else if (scene == 7)
        trainX = 114;
    else if (scene == 8)
        trainX = 146;
    followingY = carY - 70.0f;
}

void selectScene(int next)  // Jannatul Fardus Natasha | Switches scenes and sets the weather for the new scene.
{
    if (next < 1)
        next = 8;
    if (next > 8)
        next = 1;

    scene = next;
    winter = scene == 6;
    spring = scene == 7;
    rain = scene == 8;
    resetMotion();
    glutPostRedisplay();
}

void reshape(int w, int h)  // Azraf Bin Faruque Mahi | Adjusts the view when the window size changes.
{
    if (w < 1)
        w = 1;
    if (h < 1)
        h = 1;

    windowWidth = w;
    windowHeight = h;
    float width = WIDTH;
    float height = HEIGHT;

    // Expand the camera for wider or taller screens and preserve object shapes.
    if ((float)w / h > (float)WIDTH / HEIGHT)
        width = height * w / h;
    else
        height = width * h / w;

    viewLeft = (WIDTH - width) / 2.0f;
    viewRight = viewLeft + width;
    viewBottom = (HEIGHT - height) / 2.0f;
    viewTop = viewBottom + height;

    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(viewLeft, viewRight, viewBottom, viewTop);
    glMatrixMode(GL_MODELVIEW);
}

void toggleFullScreen()  // Azraf Bin Faruque Mahi | Switches between fullscreen and windowed mode.
{
    if (fullScreen)
    {
        fullScreen = false;
#ifndef __APPLE__
        glutLeaveFullScreen();
#endif
        glutReshapeWindow(1100, 620);
        glutPositionWindow(65, 45);
    }
    else
    {
        fullScreen = true;
        glutFullScreen();
    }
}

// Keyboard callbacks follow the faculty Event_Listener.cpp switch structure.
void keyboard(unsigned char key, int x, int y)  // Jannatul Fardus Natasha | Handles scene numbers and other normal keys.
{
    if (key >= '1' && key <= '8')
    {
        selectScene(key - '0');
        return;
    }

    switch (key)
    {
        case 27:
            exit(0);
            break;

        case 't':
        case 'T':
            resetMotion();
            trainMoving = true;
            break;

        case 'g':
        case 'G':
            if (scene >= 4)
                manualGate = !manualGate;
            break;

        case 'n':
        case 'N':
            night = !night;
            break;

        case 'r':
        case 'R':
            rain = !rain;
            break;

        case ' ':
            paused = !paused;
            if (paused)
                stopSceneSounds();
            break;

        case 'm':
        case 'M':
            toggleMute();
            break;

        case 'f':
        case 'F':
            toggleFullScreen();
            break;
    }

    glutPostRedisplay();
}

void specialKeyboard(int key, int x, int y)  // Md. Abdur Rahman | Handles arrow keys for scenes and car movement.
{
    switch (key)
    {
        case GLUT_KEY_LEFT:
            selectScene(scene - 1);
            break;

        case GLUT_KEY_RIGHT:
            selectScene(scene + 1);
            break;

        case GLUT_KEY_UP:
        case GLUT_KEY_DOWN:
            if (!paused && !hit)
            {
                manualDriveTicks = 40;
                float step = 6.0f;
                if (key == GLUT_KEY_DOWN)
                    step = -6.0f;
                moveCar(carY + step);
                detectCollision();
            }
            break;
    }

    glutPostRedisplay();
}

int main(int argc, char** argv)  // Md. Abdur Rahman | Starts the window, audio and event callbacks.
{
    if (!setupSound(argc, argv))
        return 0;

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WIDTH, HEIGHT);
    glutCreateWindow("");

    glClearColor(0.09f, 0.15f, 0.18f, 1);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeyboard);

    selectScene(1);
    glutFullScreen();
    glutTimerFunc(16, update, 0);
    glutMainLoop();
    return 0;
}
