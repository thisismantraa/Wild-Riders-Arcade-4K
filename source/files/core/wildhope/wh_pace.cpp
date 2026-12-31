// Wild Riders Arcade 4K: steady speed.
// The machine draws 59.94 pictures per second and a monitor shows 60. Following the sound clock makes both drift
// apart: smooth for a while, then stutters, then smooth again. Here the monitor gives the beat when it is a 60 Hz
// one with vertical sync, a precise clock does otherwise, and the sound adapts by a few thousandths.
#include "wildhope.h"
#include "wh_config.h"
#include "wh_rewind.h"
#include "cfg/option.h"
#include "types.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

namespace wildhope::pace
{
using clock = std::chrono::steady_clock;
static std::mutex mutex;
static std::condition_variable cond;
static unsigned queued, shown;			// pictures handed to the display thread / displayed
static std::atomic<bool> active;
static clock::time_point next;

static std::atomic<bool> hurry;
void soundLow(bool low) { hurry = low; }
bool on() { return active; }

void presentQueued()
{
	std::lock_guard<std::mutex> _(mutex);
	queued++;
}
void presentDone(unsigned count)
{
	{
		std::lock_guard<std::mutex> _(mutex);
		shown += count;
	}
	cond.notify_all();
}

static void sleepUntil(clock::time_point t)
{
	// The system wakes us up to 1 or 2 ms late: finish by hand
	const auto early = t - std::chrono::microseconds(1500);
	if (early > clock::now())
		std::this_thread::sleep_until(early);
	while (clock::now() < t)
		std::this_thread::yield();
}

void start()
{
#ifdef _WIN32
	static bool period = timeBeginPeriod(1) == TIMERR_NOERROR;
	(void)period;
#endif
	std::lock_guard<std::mutex> _(mutex);
	queued = shown = 0;
	next = {};
}

// Emulation thread, at each vertical blank of the machine
void frame()
{
#ifdef WH_TEST
	if (getenv("WH_STATS"))
	{
		static clock::time_point t0 = clock::now(), t1 = t0;
		static int n;
		static double worst;
		const auto t = clock::now();
		worst = std::max(worst, std::chrono::duration<double, std::milli>(t - t1).count());
		t1 = t;
		if (++n == 300) {
			static unsigned q; printf("PACE drawn %u/300 pending %d %.3f fps worst %.1f ms ff %d\n", queued - q, (int)(queued - shown), 300000. / std::chrono::duration<double, std::milli>(t - t0).count(), worst, settings.input.fastForwardMode);
			q = queued; t0 = t; n = 0; worst = 0;
		}
	}
#endif
	active = config::ThreadedRendering && !settings.input.fastForwardMode;
#ifdef WH_TEST
	if (getenv("WH_PORT") != nullptr || getenv("WH_OLDPACE") != nullptr)
		active = false;
#endif
	if (!active || rewind::rewinding())
	{
		next = {};
		return;
	}
	// Follow the monitor as long as the graphics card keeps up. If it does not, the game must keep its speed and
	// skip pictures, not slow down: leave the monitor alone for a while.
	static clock::time_point retry;
	static std::chrono::seconds patience { 2 };
	static bool locked;
	static int steady;
	if (hurry)
	{
		// After a hiccup, run freely until there is enough sound again
		next = clock::now();
		return;
	}
	const bool possible = opt.vsync && settings.display.refreshRate >= 59.5f && settings.display.refreshRate <= 60.5f;
	const auto now = clock::now();
	std::unique_lock<std::mutex> lock(mutex);
	const bool follow = possible && queued != shown && now >= retry;
	// Slightly too fast when the monitor holds us back
	next = std::max(next + std::chrono::microseconds(follow ? 16600 : 16683), now - std::chrono::milliseconds(8));
	if (!follow)
		locked = false;
	else
	{
		// One picture is displayed, one is waiting and the next one is prepared.
		// The first wait is longer, to take the rhythm of the monitor.
		const auto ready = [] { return (int)(queued - shown) <= 2; };
		if (cond.wait_until(lock, std::max(now, next) + std::chrono::milliseconds(locked ? 5 : 18), ready))
		{
			locked = true;
			if (++steady == 1200)
				patience = std::chrono::seconds(2);
			next = std::max(next, clock::now() - std::chrono::milliseconds(1));
		}
		else
		{
			locked = false;
			steady = 0;
			retry = now + patience;
			patience = std::min(patience * 2, std::chrono::seconds(32));
		}
	}
	lock.unlock();
	if (next > clock::now())
		sleepUntil(next);
#ifdef WH_TEST
	if (getenv("WH_STATS"))
	{
		static int n, l;
		l += locked;
		if (++n == 300) {
			printf("PACE locked %d/300\n", l);
			n = l = 0;
		}
	}
#endif
}
}
