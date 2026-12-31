// What differs between Windows, Mac and Linux: a window with a picture in it, sound out, MIDI in, and where files go.
#pragma once
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>

struct Canvas {      // what a window shows and whom it tells; places are in pixels of the 480x270 picture
    static constexpr int W = 480, H = 270;
    virtual const uint32_t* tick() = 0;                      // about 30 times a second: draw, and hand over the picture
    virtual void mouse(int what, int x, int y) = 0;          // what: 0 move, 1 left down, 2 left up, 3 right down
    virtual void wheel(int x, int y, int d) = 0;
    virtual bool key(int code, bool down) = 0;               // a PC scan code; true when it was used
    virtual bool undo(bool redo) = 0;                        // Ctrl+Z, or Cmd+Z; false when there is nothing to take back
    virtual void blur() = 0;                                 // the keyboard went elsewhere
    virtual ~Canvas() {}
};
struct Window { virtual void resize(int w, int h) = 0; virtual void* handle() = 0; virtual ~Window() {} };
Window* openWindow(void* parent, int w, int h, Canvas& c, void* loop = nullptr);      // inside a window of the host. loop: Linux only
std::string keyName(int code);                                                        // what is printed on this key, "" when unknown
FILE* openFile(const char* name, bool write);                                         // in the folder for own sounds; writing goes to a new file...
void keepFile(const char* name);                                                      // ...that takes the old one's place here

// ---- the program on its own ----
struct Player { virtual void render(float* stereo, int frames, double rate) = 0; virtual void midi(int status, int a, int b) = 0; virtual ~Player() {} };
int runProgram(const char* title, Canvas& c, Player& p, bool test);      // returns when the window is closed. test: no window on the screen, no sound
