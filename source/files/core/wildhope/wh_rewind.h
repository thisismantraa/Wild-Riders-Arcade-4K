#pragma once
#include <atomic>
namespace wildhope::rewind
{
constexpr int INTERVAL = 12;	// frames between two states
extern int memoryMB;
extern bool enabled;
extern std::atomic<int> depth;
bool tracking();	// memory pages are being tracked
bool rewinding();
void hold(bool on);
float seconds();
void start(bool on);
void clear();
bool onVblank();
void onStopped();
void onStart();
}
