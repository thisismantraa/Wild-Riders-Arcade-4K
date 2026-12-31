#pragma once
#include <string>
#include <array>
namespace wildhope
{
// Everything the launcher can change. Saved in the [wildhope] section.
struct Settings
{
	int language = 1;		// 0 French, 1 English, 2 Brazilian Portuguese
	int resolution = 0;		// 0 screen, 480, 720, 1080, 1440, 2160
	int format = 1;			// 0 4:3, 1 16:9, 2 ultra-wide
	int textures = 4;		// 1 original, 2, 4, 6
	int aniso = 16;			// 1, 4, 16
	int window = 0;			// 0 full screen, or an index in windowSizes
	bool vsync = true;
	bool showFps = false;
	int renderer = 0;		// 0 DirectX 11, 1 Vulkan, 2 OpenGL
	bool perPixel = false;	// per-pixel transparency
	int volume = 100;
	int version = 2;		// 0 Japan, 1 USA, 2 Export
	int difficulty = 2;
	bool skipTutorial = false;
	int steering = 1;		// keyboard steering: 0 soft, 1 normal, 2 fast
	bool rewind = true;
	int rewindMemory = 768;	// MB
	int fastSpeed = 3;		// 2, 3, 4, 0 = max
	bool multithread = true;
	bool updates = true;	// look for a new version when the launcher opens
	// cheats
	bool cheatPolice = false;
	int cheatPoints = 1;	// 1, 2, 5, 10
	int startSection = 0;	// 0 = normal

	void load();
	void save() const;
	void apply(bool live) const;	// to the engine
};
extern Settings opt;
// 0 is the full screen. The order is the one of version 1.0, plus the largest
constexpr int WINDOW_SIZES = 5;
constexpr int windowSizes[WINDOW_SIZES][2] { { 0, 0 }, { 1280, 720 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } };

enum Action { Gas, Brake, RearBrake, Left, Right, Pull, Push, Start, Forward, Rewind, Save, Load, Pause, ACTIONS };
struct Bindings
{
	std::array<int, ACTIONS> key;	// SDL scancodes
	std::array<int, ACTIONS> pad;	// SDL_GameControllerButton, or 100 + axis, or 200 + axis for the negative side, -1 none
	void defaults();
	void load();
	void save() const;
};
extern Bindings binds;

namespace input
{
void key(int scancode, bool pressed);
void padAdded(int index);
void padRemoved(int instance);
void update();				// once per displayed frame, after the events
void capture(Action a, bool pad);	// wait for the next key / button
bool capturing();
std::string keyName(int scancode);
std::string padName(int code);
bool takeStart();			// Start pressed on a pad while a menu is open
bool padConnected();
std::string padModel();
}
const char *romPath();		// where the game file is stored
bool romReady();
std::string importRom(const std::string& path);	// returns an error message, or empty
std::string browseRom();
constexpr int SECTIONS = 18;
extern const char *const sectionNames[SECTIONS + 2][2];
// Hud messages
void notify(const std::string& text, int ms = 1800);
}
