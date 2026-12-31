#pragma once
#include <string>
namespace wildhope::update
{
enum class Phase { Idle, Checking, UpToDate, Available, Downloading, Ready, Restarting, Failed };
bool available();		// Windows only
Phase phase();
std::string current();	// version of this program
std::string latest();
float progress();		// of the download, 0 to 1
void check(bool asked);
void install();
void tick(double now);	// every frame of the launcher
void finish();			// end of the program: starts the new version
}
