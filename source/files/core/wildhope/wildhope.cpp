// Wild Hope: Wild Riders (SEGA / WOW Entertainment, 2001) as a PC game
#include "wildhope.h"
#include "wh_config.h"
#include "wh_rewind.h"
#include "emulator.h"
#include "archive/archive.h"
#include "cfg/option.h"
#include "cfg/cfg.h"
#include "hw/naomi/naomi_flashrom.h"
#include "hw/sh4/sh4_mem.h"
#include "stdclass.h"
#include "ui/gui.h"
#include "nowide/fstream.hpp"
#include "nowide/cstdio.hpp"
#include "nowide/cstdlib.hpp"
#include <algorithm>
#include <chrono>
#include <memory>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include "nowide/convert.hpp"
#endif

namespace wildhope
{
Settings opt;
Host host;

void parseHost(int argc, const char *const argv[])
{
	// its variables, in UTF-8 on every system
	if (const char *v = nowide::getenv("RECOMPLAUNCHER"); v != nullptr && !strcmp(v, "1"))
	{
		host.play = true;
		host.updates = false;
		if (const char *d = nowide::getenv("RECOMPLAUNCHER_DATA"); d != nullptr)
			host.data = d;
	}
	for (int i = 1; i < argc; i++)
	{
		const std::string a = argv[i];
		if (a.rfind("--rom=", 0) == 0)
			host.rom = a.substr(6);
		else if (a.rfind("--data=", 0) == 0)
			host.data = a.substr(7);
		else if (a == "--play")
			host.play = true;
		else if (a == "--no-update-check")
			host.updates = false;
	}
	while (host.data.size() > 3 && (host.data.back() == '/' || host.data.back() == '\\'))
		host.data.pop_back();
}

const char *const sectionNames[SECTIONS + 2][2] {
	{ "Départ normal", "Normal start" },
	{ "2 · La falaise", "2 · The cliff" },
	{ "3 · La piscine", "3 · The pool" },
	{ "4 · La villa", "4 · The villa" },
	{ "5 · Le pont", "5 · The bridge" },
	{ "6 · Le camion-citerne", "6 · The tank truck" },
	{ "7 · Le carrefour", "7 · The crossroads" },
	{ "8 · L'hôtel", "8 · The hotel" },
	{ "9 · Le parc", "9 · The park" },
	{ "10 · L'autoroute", "10 · The highway" },
	{ "11 · Le chantier", "11 · The building site" },
	{ "12 · Le poste de police", "12 · The police station" },
	{ "13 · La gare", "13 · The station" },
	{ "14 · La banque", "14 · The bank" },
	{ "15 · Les ruelles", "15 · The back alleys" },
	{ "16 · Le front de mer", "16 · The bayside" },
	{ "17 · Le port", "17 · The harbour" },
	{ "18 · La dernière ligne", "18 · The last stretch" },
	{ "Générique de fin", "Ending credits" },
	{ "", "" },
};

// ---------------------------------------------------------------- settings
#define FIELDS(X) X(language) X(resolution) X(format) X(textures) X(aniso) X(window) X(vsync) X(showFps) X(renderer) X(perPixel) \
	X(volume) X(version) X(difficulty) X(skipTutorial) X(steering) X(rewind) X(rewindMemory) X(fastSpeed) X(multithread) X(updates) \
	X(cheatPolice) X(cheatPoints) X(startSection)

void Settings::load()
{
#define X(f) f = config::loadInt("wildhope", #f, f);
	FIELDS(X)
#undef X
}
void Settings::save() const
{
#define X(f) config::saveInt("wildhope", #f, f);
	FIELDS(X)
#undef X
}
void Settings::apply(bool live) const
{
#ifdef WH_TEST
	if (getenv("WH_PORT") != nullptr)
		return;
#endif
	int res = resolution;
	if (res == 0)
		res = std::clamp(settings.display.height, 480, 4320);
	config::RenderResolution = res;
	config::Widescreen = format != 0;
	config::SuperWidescreen = format == 2;
	config::WidescreenGameHacks = false;
	config::TextureUpscale = textures;
	config::MaxFilteredTextureSize = 1024;
	config::AnisotropicFiltering = aniso;
	config::VSync = vsync;
	config::ShowFPS = false;
	config::AudioVolume.set(volume);
	config::AudioVolume.calcDbPower();
	config::ThreadedRendering.set(multithread);
	config::Region = version;
	config::UseMipmaps = true;
	config::DelayFrameSwapping = true;
	config::AutoSkipFrame = 0;
	config::SkipFrame = 0;
	config::UploadCrashLogs = false;
	config::DiscordPresence = false;
	config::EnableUPnP = false;
	config::NetworkEnable = false;
	config::AutoLoadState = false;
	config::AutoSaveState = false;
	config::SavestateSlot = 0;
	rewind::enabled = rewind;
	rewind::memoryMB = rewindMemory;
#ifdef _WIN32
	static const RenderType types[][2] { { RenderType::DirectX11, RenderType::DirectX11_OIT },
		{ RenderType::Vulkan, RenderType::Vulkan_OIT }, { RenderType::OpenGL, RenderType::OpenGL_OIT } };
#else
	static const RenderType types[][2] { { RenderType::OpenGL, RenderType::OpenGL_OIT },
		{ RenderType::Vulkan, RenderType::Vulkan_OIT }, { RenderType::OpenGL, RenderType::OpenGL_OIT } };
#endif
	config::RendererType = types[std::clamp(renderer, 0, 2)][perPixel];
	(void)live;
}

bool rendererFailed()
{
	if (opt.renderer == 1)
	{
#ifdef _WIN32
		opt.renderer = 0;	// Vulkan -> DirectX 11
#else
		opt.renderer = 2;
#endif
		opt.perPixel = false;
	}
	else if (opt.perPixel)
		opt.perPixel = false;
	else if (opt.renderer != 2)
		opt.renderer = 2;
	else
		return false;
	WARN_LOG(COMMON, "Wild Riders Arcade 4K: nothing is drawn, changing the graphics engine: %d", opt.renderer);
	opt.save();
	opt.apply(true);
	notify(tr("Souci graphique : passage en ", "Graphics problem: changed to ") + std::string(opt.renderer == 0 ? "DirectX 11" : "OpenGL"), 6000);
	return true;
}

void displayChanged()
{
#ifdef WH_TEST
	if (getenv("WH_PORT") != nullptr)
		return;
#endif
	// "Screen" follows the window. A minimized window has no size
	if (opt.resolution == 0 && settings.display.height >= 200)
		config::RenderResolution = std::clamp(settings.display.height, 480, 4320);
}

// ---------------------------------------------------------------- the game file
static std::string romFile() { return get_writable_data_path("wldrider.zip"); }
static int romState = -1;

const char *romPath()
{
	static std::string p;
	p = romFile();
	return p.c_str();
}
static const u32 romCrcs[] { 0x8acafa5b, 0x943bc32a, 0xf71d87e5, 0x689e783e, 0xe5b8c5e5, 0x95c35866, 0x6288848f, 0x19298892, 0x67d7b659, 0xa5f4f6af, 0x67aa15a9 };

static std::string checkRom(const std::string& path)
{
	std::unique_ptr<Archive> zip;
	try {
		zip.reset(OpenArchive(path));
	} catch (...) { }
	if (zip == nullptr)
		return tr("Ce fichier n'est pas une archive .zip ou .7z lisible.", "This file is not a readable .zip or .7z archive.");
	int found = 0;
	for (u32 crc : romCrcs)
	{
		std::unique_ptr<ArchiveFile> f(zip->OpenFileByCrc(crc));
		found += f != nullptr;
	}
	if (found == 0)
		return tr("Ce n'est pas Wild Riders : il faut l'archive wldrider.zip.", "This is not Wild Riders: the wldrider.zip archive is needed.");
	if (found < (int)std::size(romCrcs))
		return std::string(tr("Archive incomplète : ", "Incomplete archive: ")) + std::to_string(found) + "/" + std::to_string(std::size(romCrcs))
			+ tr(" fichiers reconnus.", " files recognized.");
	return {};
}
bool romReady()
{
	if (romState < 0)
	{
		const std::string p = romFile();
		romState = file_exists(p) && checkRom(p).empty();
	}
	return romState == 1;
}
std::string importRom(const std::string& path)
{
	std::string error = checkRom(path);
	if (!error.empty())
		return error;
	const std::string dest = romFile();
	if (path != dest)
	{
		nowide::ifstream in(path, std::ios::binary);
		nowide::ofstream out(dest + ".tmp", std::ios::binary | std::ios::trunc);
		out << in.rdbuf();
		out.close();
		if (!in || !out)
		{
			nowide::remove((dest + ".tmp").c_str());
			return tr("Copie impossible : disque plein ou dossier protégé ?", "Copy failed: disk full or protected folder?");
		}
		nowide::remove(dest.c_str());
		nowide::rename((dest + ".tmp").c_str(), dest.c_str());
	}
	romState = -1;
	return {};
}
std::string browseRom()
{
#ifdef _WIN32
	wchar_t file[4096]{};
	OPENFILENAMEW ofn{};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = GetActiveWindow();
	ofn.lpstrFilter = L"Wild Riders (wldrider.zip)\0*.zip;*.7z\0";
	ofn.lpstrFile = file;
	ofn.nMaxFile = (DWORD)std::size(file);
	const std::wstring title = nowide::widen(tr("Choisis ton fichier wldrider.zip", "Choose your wldrider.zip file"));
	ofn.lpstrTitle = title.c_str();
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_EXPLORER;
	if (GetOpenFileNameW(&ofn))
		return nowide::narrow(file);
#else
	FILE *f = popen("zenity --file-selection --file-filter='*.zip *.7z' 2>/dev/null", "r");
	if (f != nullptr)
	{
		char buf[4096]{};
		char *r = fgets(buf, sizeof(buf), f);
		pclose(f);
		if (r != nullptr) {
			std::string s = buf;
			while (!s.empty() && s.back() == '\n')
				s.pop_back();
			return s;
		}
	}
#endif
	return {};
}

// ---------------------------------------------------------------- in the game
// Variables of the game, found by observing it
constexpr u32 MODE = 0x0cb682c0;			// 2 attract, 3 playing
constexpr u32 SCENE = 0x0cadd2a4;			// -> scene controller: +4 state (1 character select, 5 riding), +0x28 section
constexpr u32 START_SECTION = 0x0cafd870;
constexpr u32 POLICE_DISTANCE = 0x0cb67cb0;	// float, metres
constexpr u32 WILD_POINTS = 0x0cb69a98;
constexpr u32 DIFFICULTY = 0x0cafd801;		// byte, 0 very easy .. 4 very hard

static u32 rd(u32 a) { return ReadMem32_nommu(a); }
static u32 sceneState()
{
	const u32 p = rd(SCENE) & 0x1fffffff;
	return p >= 0x0c000000 && p < 0x0e000000 && (p & 3) == 0 ? rd(p + 4) : 0;
}
static bool gameLoaded;
static u32 lastPoints;
static bool tutorialScreen;
static std::chrono::steady_clock::time_point nextFrame;

bool skipTutorialNow() { return opt.skipTutorial && tutorialScreen; }

// Emulation thread, 60 times per game second
void onVblank()
{
	if (settings.input.fastForwardMode && opt.fastSpeed > 0)
	{
		const auto now = std::chrono::steady_clock::now();
		const auto step = std::chrono::microseconds(16683 / opt.fastSpeed);
		nextFrame = std::max(nextFrame + step, now - step * 4);
		if (nextFrame > now)
			std::this_thread::sleep_until(nextFrame);
	}
	pace::frame();
	if (!gameLoaded || rewind::rewinding())
		return;
	const u32 mode = rd(MODE);
	if ((mode == 2 || mode == 3) && opt.difficulty >= 0 && opt.difficulty <= 4 && ReadMem8_nommu(DIFFICULTY) <= 4
			&& ReadMem8_nommu(DIFFICULTY) != opt.difficulty)
		WriteMem8_nommu(DIFFICULTY, opt.difficulty);
	if (mode != 3) {
		tutorialScreen = false;
		lastPoints = 0;
		return;
	}
	const u32 state = sceneState();
	tutorialScreen = state == 1;
	if (state == 1)
	{
		if (opt.startSection > 0 && opt.startSection <= SECTIONS && rd(START_SECTION) != (u32)opt.startSection)
			WriteMem32_nommu(START_SECTION, opt.startSection);
		lastPoints = 0;
	}
	else if (state == 5)
	{
		if (opt.cheatPolice)
		{
			u32 raw = rd(POLICE_DISTANCE);
			float dist;
			memcpy(&dist, &raw, 4);
			if (!(dist >= 60.f))
				WriteMem32_nommu(POLICE_DISTANCE, 0x42700000);	// 60 metres, the maximum
		}
		const u32 points = rd(WILD_POINTS);
		if (opt.cheatPoints > 1 && points > lastPoints && lastPoints != 0xffffffff && points - lastPoints < 100000)
		{
			const u32 v = std::min<u32>(lastPoints + (points - lastPoints) * opt.cheatPoints, 9999999);
			WriteMem32_nommu(WILD_POINTS, v);
			lastPoints = v;
		}
		else
			lastPoints = points;
	}
}

static void eventCallback(Event event, void *)
{
	switch (event)
	{
	case Event::Resume:
		pace::start();
		break;
	case Event::Start:
		pace::start();
		gameLoaded = true;
		lastPoints = 0;
		rewind::start(rewind::enabled);
		break;
	case Event::LoadState:
		lastPoints = 0xffffffff;
		rewind::clear();
		break;
	case Event::Terminate:
		gameLoaded = false;
		rewind::start(false);
		break;
	default:
		break;
	}
}

void init()
{
	opt.load();
	binds.load();
	opt.apply(false);
#ifdef WH_TEST
	if (getenv("WH_PORT") == nullptr)
#endif
	{
		// the size is set with the window, once the monitor is known
		config::saveBool("window", "fullscreen", opt.window == 0);
		config::saveBool("window", "maximized", false);
		config::Settings::instance().save();
	}
	EventManager::listen(Event::Start, eventCallback);
	EventManager::listen(Event::Resume, eventCallback);
	EventManager::listen(Event::LoadState, eventCallback);
	EventManager::listen(Event::Terminate, eventCallback);
}

std::string command(const std::string& name, const std::string& args)
{
	if (name == "rewind") {
		rewind::hold(args == " 1");
		return "ok " + std::to_string(rewind::depth);
	}
	if (name == "police") opt.cheatPolice = args == " 1";
	else if (name == "points") opt.cheatPoints = atoi(args.c_str());
	else if (name == "section") opt.startSection = atoi(args.c_str());
	else if (name == "ff") { settings.input.fastForwardMode = args == " 1"; opt.fastSpeed = 0; }
	else return "?";
	return "ok";
}
}
