#pragma once
#include "types.h"
#include <string>
namespace wildhope {
void init();
// Started by another launcher, such as RecompLauncher. Without these options nothing changes:
// --rom=<file>  --data=<folder for everything that is written>  --play  --no-update-check
struct Host
{
	std::string rom, data;
	bool play = false;		// straight into the game
	bool updates = true;	// false: the other launcher installs the new versions
};
extern Host host;
void parseHost(int argc, const char *const argv[]);
void onVblank();	// emulation thread, every frame
bool skipTutorialNow();
const char *tr(const char *f, const char *e);	// the text in the chosen language
void displayChanged();		// size of the window or of the screen
namespace pace
{
void start();
void frame();				// emulation thread, once per vertical blank
void presentQueued();
void presentDone(unsigned count);
void soundLow(bool low);	// not enough sound in advance: catch up
bool on();					// the sound must not set the speed
}
bool rendererFailed();	// nothing gets drawn: change the graphics engine. False if there is no other one
void drawLauncher();
void drawPause();
void drawLoading(float progress);
void drawHud();
bool ownsWindow();
void loadFonts();
void resetFocus();
void say(const std::string& s, bool bad = false, float seconds = 6);
bool dropFile(const std::string& path);
std::string command(const std::string& name, const std::string& args);
#ifdef WH_TEST
void testAudio(s16 l, s16 r);
void testFrameEnd();
bool testSkip();
#endif
}
