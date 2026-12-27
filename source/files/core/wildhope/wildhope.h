#pragma once
#include "types.h"
#include <string>
namespace wildhope {
void init();
void onVblank();	// emulation thread, every frame
bool skipTutorialNow();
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
