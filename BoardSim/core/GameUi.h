// GameUi: the menus and the riding HUD, as one state machine that both the browser page and Unreal
// run. Standard C++17, no engine dependency. It reads the ride and never changes it: it says what
// it would like done in `Commands`, and the host does it. Drawing goes through Ui.h.
#pragma once
#include "BoardSim.h"
#include "Courses.h"
#include "Ui.h"
#include <cstdint>
#include <map>
#include <memory>

namespace ui {

enum Pad : uint32_t { Cross = 1, Circle = 2, Square = 4, Triangle = 8, Up = 16, Down = 32, Left = 64, Right = 128, Options = 256 };

// What was pressed since the last frame. Keys go by Unreal's names: "A", "Up", "Enter", "SpaceBar",
// "Escape", "BackSpace", "One", "LeftShift" and so on.
struct MenuInput {
    std::vector<std::string> keys;
    uint32_t pressed = 0, held = 0;       // Pad bits
    double stickX = 0, stickY = 0;        // left stick, right and down positive
    bool hasPad = false;
    double mouseX = -1, mouseY = -1;      // in the 720-high picture
    bool click = false;
};

struct Entry { std::string key, name, about; bool passed = false; };  // key names it in saved times

// What board::Coach in Lessons.h reports, with its words already filled in. Drawn, never judged, here.
struct LessonText {
    enum Phase { None, Ready, Riding, Passed, Missed } phase = None;
    std::string title, goal, say;  // its name, what counts as a pass, what to do
    std::string cue, fix;          // live: what is missing right now; after a fall: which input was off
    double progress = 0;
    int step = 0, steps = 0;       // for lessons counted in repeats
};

struct RideView {
    const board::State* state = nullptr;
    const board::Tuning* tune = nullptr;
    const board::Course* course = nullptr;
    board::Input input;
    double time = 0, finish = 0;  // finish is 0 until the line is crossed
    std::string section;          // a hint for this stretch of the course, or empty
    LessonText lesson;
};

struct Commands {
    int course = 0;               // 1 for the first; 0 for no change
    int lesson = -1;              // from 0; -1 for no change, -2 to stop lessons
    bool restart = false, begin = false /* start the lesson waiting in Ready */, quit = false;
    bool settingsChanged = false; // apply `settings` and store `save()`
};

enum class Action { LeanLeft, LeanRight, FootLeft, FootRight, TwistLeft, TwistRight, Restart, ActionCount };

struct Settings {
    bool goofy = false, onTwos = false, swapSticks = false;
    double volume = 1, triggers = 1, rumble = 1;  // 0..1
    int hud = 0;                                  // 0 full, 1 only when it matters, 2 off
    std::string keys[int(Action::ActionCount)] = {"A", "D", "J", "L", "Q", "E", "R"};
};

class GameUi {
public:
    Settings settings;
    std::vector<Entry> courses, lessons;  // set once by the host

    // Once a frame, before the ride is stepped. Hold the ride, its sound and the triggers still while paused().
    Commands update(const MenuInput& in, const RideView& ride, double dt);
    bool paused() const;
    // Triangles for a window of this shape (width / height), in 720-high units.
    const std::vector<Vertex>& draw(const RideView& ride, double aspect);

    // Settings and best times as text, for the host to keep.
    std::string save() const;
    void load(const std::string& text);
};

}  // namespace ui
