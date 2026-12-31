// Wild Hope: rewind. Keeps a small state plus the memory pages modified after it, every few frames.
#include "wildhope.h"
#include "wh_rewind.h"
#include "emulator.h"
#include "serialize.h"
#include "cfg/option.h"
#include "hw/mem/mem_watch.h"
#include "hw/pvr/Renderer_if.h"
#include "rend/TexCache.h"
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace wildhope::rewind
{
struct Pages
{
	memwatch::PageMap ram, vram, aram, elan;

	void take()
	{
		memwatch::ramWatcher.getPages(ram);
		memwatch::vramWatcher.getPages(vram);
		memwatch::aramWatcher.getPages(aram);
		memwatch::elanWatcher.getPages(elan);
	}
	size_t bytes() const {
		return (ram.size() + vram.size() + aram.size() + elan.size()) * (PAGE_SIZE + 64);
	}
	void restore() const
	{
		for (const auto& p : ram)
			memcpy(memwatch::ramWatcher.getMemPage(p.first), &p.second.data[0], PAGE_SIZE);
		for (const auto& p : vram)
		{
			memcpy(memwatch::vramWatcher.getMemPage(p.first), &p.second.data[0], PAGE_SIZE);
			VramLockedWriteOffset(p.first);
		}
		for (const auto& p : aram)
			memcpy(memwatch::aramWatcher.getMemPage(p.first), &p.second.data[0], PAGE_SIZE);
		for (const auto& p : elan)
			memcpy(memwatch::elanWatcher.getMemPage(p.first), &p.second.data[0], PAGE_SIZE);
	}
};
struct Snap
{
	std::vector<u8> state;
	Pages pages;		// content, at the time of this state, of the pages modified later
	size_t bytes() const { return state.size() + pages.bytes(); }
};

static std::deque<Snap> snaps;
static size_t totalBytes;
static std::atomic<bool> wanted;	// the player holds the rewind control
static std::atomic<bool> available;
static bool active;					// currently going back
static int vblanks;
static bool stopRequested;
static bool enabledForGame;
static u64 lastPresent;
static std::chrono::steady_clock::time_point lastStep;
static size_t stateCapacity = 4_MB;
std::atomic<int> depth;

int memoryMB = 768;
bool enabled = true;

bool tracking() { return enabledForGame; }
bool rewinding() { return active; }
void hold(bool on) { wanted = on && available; }
float seconds() { return depth * INTERVAL / 60.f; }

void clear()
{
	snaps.clear();
	totalBytes = 0;
	depth = 0;
	vblanks = 0;
	active = false;
	available = false;
	stopRequested = false;
}
// Called when a game starts, before the CPU runs
void start(bool on)
{
	clear();
	wanted = false;
	enabledForGame = on;
}

static void capture()
{
#ifdef WH_TEST
	const auto t0 = std::chrono::steady_clock::now();
	size_t testPages = 0;
#endif
	Snap snap;
	snap.state.resize(stateCapacity);
	size_t size = 0;
	for (;;)
	{
		try {
			Serializer ser(snap.state.data(), snap.state.size(), true);
			dc_serialize(ser);
			size = ser.size();
			break;
		} catch (const Serializer::Exception&) {
			if (stateCapacity >= 64_MB)
			{
				WARN_LOG(COMMON, "Rewind: cannot save the state");
				return;
			}
			stateCapacity *= 2;
			snap.state.resize(stateCapacity);
		}
	}
	snap.state.resize(size);
	snap.state.shrink_to_fit();
	memwatch::protect();
	if (!snaps.empty())
	{
		snaps.back().pages.take();
#ifdef WH_TEST
		testPages = snaps.back().pages.bytes() / (PAGE_SIZE + 64);
#endif
		totalBytes += snaps.back().pages.bytes();
	}
	else
	{
		Pages ignored;
		ignored.take();
	}
	totalBytes += snap.state.size();
	snaps.push_back(std::move(snap));
	while (snaps.size() > 2 && totalBytes > (size_t)memoryMB * 1024 * 1024)
	{
		totalBytes -= snaps.front().bytes();
		snaps.pop_front();
	}
	depth = (int)snaps.size();
	available = snaps.size() > 1;
#ifdef WH_TEST
	if (getenv("WH_STATS"))
		printf("SNAP %.2f ms pages %zu n %zu\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), testPages, snaps.size());
#endif
}

// The CPU is about to run again (game start, end of a pause, state loaded)
void onStart()
{
	stopRequested = false;
	vblanks = 0;
	active = false;
	capture();
}

// Restore the most recent state. Memory must be described by: live pages + snaps.back()
static void restoreTop()
{
	rend_start_rollback();
	memwatch::unprotect();
	Pages live;
	live.take();
	live.restore();
	Deserializer deser(snaps.back().state.data(), snaps.back().state.size(), true);
	dc_deserialize(deser);
	rend_allow_rollback();
	memwatch::reset();
	memwatch::protect();
}
static bool stepBack()
{
	if (snaps.size() < 2)
		return false;
	// Back to the state we already are derived from, then to the previous one
	rend_start_rollback();
	memwatch::unprotect();
	Pages live;
	live.take();
	live.restore();
	totalBytes -= snaps.back().bytes();
	snaps.pop_back();
	Snap& top = snaps.back();
	totalBytes -= top.pages.bytes();
	top.pages.restore();
	top.pages = Pages{};
	Deserializer deser(top.state.data(), top.state.size(), true);
	dc_deserialize(deser);
	rend_allow_rollback();
	memwatch::reset();
	memwatch::protect();
	depth = (int)snaps.size();
	return true;
}

// On each vertical blank, emulation thread. Returns true if the CPU must stop now.
bool onVblank()
{
	if (!enabledForGame)
		return false;
	vblanks++;
	const bool due = active ? vblanks >= 3 : (wanted || vblanks >= INTERVAL);
	if (due)
		stopRequested = true;
	return due;
}

// CPU stopped, emulation thread
void onStopped()
{
	if (!stopRequested)
		return;
	stopRequested = false;
	vblanks = 0;
	if (wanted && available)
	{
		if (!active)
		{
			active = true;
			lastStep = std::chrono::steady_clock::now();
		}
		else
		{
			lastStep += std::chrono::milliseconds(66);
			const auto now = std::chrono::steady_clock::now();
			if (lastStep > now)
				std::this_thread::sleep_until(lastStep);
			else
				lastStep = now;
		}
		if (!stepBack())
			restoreTop();
	}
	else if (active)
	{
		// The player lets go: replay from the state on screen
		restoreTop();
		active = false;
		vblanks = 0;
	}
	else
		capture();
}
}
