// Wild Riders Arcade 4K: launcher and pause menu, drawn like an inked comic page
#define IMGUI_DEFINE_MATH_OPERATORS
#include "wildhope.h"
#include "wh_config.h"
#include "wh_rewind.h"
#include "wh_update.h"
#include "types.h"
#include "emulator.h"
#include "cfg/option.h"
#include "ui/gui.h"
#include "ui/mainui.h"
#include "ui/gui_util.h"
#include "ui/imgui_driver.h"
#include <stb_image.h>
#include "imgui.h"
#include "oslib/oslib.h"
#include "oslib/resources.h"
#include "stdclass.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

void sdl_wh_window(int mode);
void sdl_wh_display(int& width, int& height);
void dc_exit();

namespace wildhope
{
#ifndef IM_PI
#define IM_PI 3.14159265f
#endif
static ImFont *fTitle, *fPop, *fText;

static ImFont *loadFont(const char *name)
{
	size_t size;
	std::unique_ptr<u8[]> data = resource::load(name, size);
	if (data == nullptr)
		return nullptr;
	return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(data.release(), (int)size, 24.f);
}
void loadFonts()
{
	fTitle = loadFont("fonts/Knewave-Regular.ttf");
	fPop = loadFont("fonts/Bangers-Regular.ttf");
	fText = loadFont("fonts/ComicNeue-Bold.ttf");
}

// ------------------------------------------------------------------ colours and drawing helpers
constexpr ImU32 rgb(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }
constexpr ImU32 INK = rgb(16, 12, 24), PAPER = rgb(250, 246, 232), WHITE = rgb(255, 255, 255);
constexpr ImU32 YELLOW = rgb(255, 214, 0), PINK = rgb(255, 46, 136), SEGABLUE = rgb(0, 88, 196), RED = rgb(232, 36, 32);
constexpr ImU32 GREY = rgb(120, 112, 128), GREEN = rgb(0, 160, 96);

static ImDrawList *dl;
static float S = 1.f;
static ImVec2 O;
static ImVec2 screen;
static double now;

// ImGui's own clock assumes 60 frames per second
static double clockNow()
{
	static const auto t0 = std::chrono::steady_clock::now();
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}
static double pageOpened;

static ImVec2 P(float x, float y) { return ImVec2(O.x + x * S, O.y + y * S); }
static const char *L(const char *const t[2]) { return tr(t[0], t[1]); }
static const char *L(const char *f, const char *e) { return tr(f, e); }

static ImVec2 textSize(ImFont *f, float size, const std::string& s) {
	ImVec2 v = f->CalcTextSizeA(size * S, FLT_MAX, 0.f, s.c_str());
	return ImVec2(v.x / S, v.y / S);
}
static void text(ImFont *f, float size, float x, float y, ImU32 col, const std::string& s, float align = 0.f, float wrap = 0.f)
{
	if (align != 0.f)
		x -= textSize(f, size, s).x * align;
	dl->AddText(f, size * S, P(x, y), col, s.c_str(), nullptr, wrap * S);
}
static void quad(ImVec2 a, ImVec2 b, ImVec2 c, ImVec2 d, ImU32 col, float border = 0.f)
{
	const ImVec2 p[4] { P(a.x, a.y), P(b.x, b.y), P(c.x, c.y), P(d.x, d.y) };
	dl->AddConvexPolyFilled(p, 4, col);
	if (border > 0.f)
		dl->AddPolyline(p, 4, INK, ImDrawFlags_Closed, border * S);
}
static ImU32 mix(ImU32 a, ImU32 b, float t)
{
	t = std::clamp(t, 0.f, 1.f);
	auto c = [&](int s) { return (int)(((a >> s) & 255) + ((int)((b >> s) & 255) - (int)((a >> s) & 255)) * t); };
	return IM_COL32(c(IM_COL32_R_SHIFT), c(IM_COL32_G_SHIFT), c(IM_COL32_B_SHIFT), c(IM_COL32_A_SHIFT));
}
// Lettering: thick ink outline, extruded shadow, vertical gradient, slant and rotation around (x, y)
static void lettering(ImFont *f, float size, float x, float y, const std::string& s, ImU32 top, ImU32 bottom, float outline, float depth,
		ImU32 shadow, float angle, float slant, float align = 0.f, float scale = 1.f)
{
	const ImVec2 ts = textSize(f, size, s);
	const float ox = x - ts.x * align;
	auto put = [&](float dx, float dy, ImU32 c1, ImU32 c2) {
		const int start = dl->VtxBuffer.Size;
		dl->AddText(f, size * S, P(ox + dx, y + dy), WHITE, s.c_str());
		const ImVec2 pivot = P(x, y + ts.y / 2);
		const float ca = cosf(angle) * scale, sa = sinf(angle) * scale;
		const float y0 = P(0, y + dy + ts.y * 0.18f).y, y1 = P(0, y + dy + ts.y * 0.85f).y;
		for (int i = start; i < dl->VtxBuffer.Size; i++)
		{
			ImDrawVert& v = dl->VtxBuffer[i];
			v.col = mix(c1, c2, (v.pos.y - y0) / (y1 - y0));
			ImVec2 r = v.pos - pivot;
			r.x -= r.y * slant;
			v.pos = pivot + ImVec2(r.x * ca - r.y * sa, r.x * sa + r.y * ca);
		}
	};
	if (depth > 0.f)
		for (float d = depth; d > 0.f; d -= 2.f)
			for (int i = 0; i < 8; i++)
				put(d + cosf(i * IM_PI / 4) * outline, d + sinf(i * IM_PI / 4) * outline, shadow, shadow);
	for (int i = 0; i < 16; i++)
		put(cosf(i * IM_PI / 8) * outline, sinf(i * IM_PI / 8) * outline, INK, INK);
	put(0, 0, top, bottom);
}
static void burst(float x, float y, float r1, float r2, int n, float rot, ImU32 col, float border)
{
	std::vector<ImVec2> p;
	for (int i = 0; i < n * 2; i++)
	{
		const float a = rot + i * IM_PI / n;
		const float wob = 1.f + 0.10f * sinf(i * 2.4f);
		const float r = (i & 1 ? r2 : r1 * wob);
		p.push_back(P(x + cosf(a) * r * 1.25f, y + sinf(a) * r));
	}
	dl->AddConcavePolyFilled(p.data(), (int)p.size(), col);
	dl->AddPolyline(p.data(), (int)p.size(), INK, ImDrawFlags_Closed, border * S);
}
static void halftone(float x0, float y0, float x1, float y1, float step, ImU32 col, const std::function<float(float, float)>& f)
{
	int row = 0;
	for (float y = y0; y < y1; y += step * 0.866f, row++)
		for (float x = x0 + (row & 1 ? step / 2 : 0); x < x1; x += step)
		{
			const float r = f(x, y) * step * 0.6f;
			if (r > 0.4f)
				dl->AddCircleFilled(P(x, y), r * S, col, 10);
		}
}

// ------------------------------------------------------------------ the picture behind the launcher
// The arcade machine, seen behind the launcher (already softly blurred)
class Photo : public ImguiTexture
{
public:
	ImTextureID getId() override
	{
		static const std::string name = "wildriders:arcade";
		ImTextureID id = imguiDriver->getTexture(name);
		if (id != ImTextureID{})
			return id;
		if (pixels == nullptr)
		{
			size_t size = 0;
			std::unique_ptr<u8[]> data = resource::load("picture/wildriders_arcade.jpg", size);
			int n;
			if (data != nullptr)
				pixels = stbi_load_from_memory(data.get(), (int)size, &w, &h, &n, STBI_rgb_alpha);
			if (pixels == nullptr)
				return {};
		}
		try {
			id = imguiDriver->updateTextureAndAspectRatio(name, pixels, w, h, false);
		} catch (...) {
			// vulkan can throw during resizing
		}
		return id;
	}
private:
	u8 *pixels = nullptr;	// kept: the graphics engine can be changed at any time
	int w = 0, h = 0;
};
static Photo photo;

// x of the slanted edge between the photo and the settings
static float edge(float y) { return 784 - (y - 64) * 0.0906f; }
static void drawPhoto()
{
	const float x0 = -O.x / S, y0 = 40, y1 = 900 + O.y / S;
	const float wide = edge(y0) - x0, high = y1 - y0;
	const ImTextureID id = photo.getId();
	if (id != ImTextureID{})
	{
		// fill the whole area, showing the top of the machine
		const float ar = imguiDriver->getAspectRatio(id);
		float du = 1.f, dv = ar * high / wide;
		if (dv > 1.f) {
			du = 1.f / dv;
			dv = 1.f;
		}
		const float u0 = (1.f - du) / 2, v0 = std::min(0.035f, 1.f - dv);
		auto uv = [&](float x, float y) { return ImVec2(u0 + du * (x - x0) / wide, v0 + dv * (y - y0) / high); };
		dl->AddImageQuad(id, P(x0, y0), P(edge(y0), y0), P(edge(y1), y1), P(x0, y1),
				uv(x0, y0), uv(edge(y0), y0), uv(edge(y1), y1), uv(x0, y1));
	}
	else
		dl->AddQuadFilled(P(x0, y0), P(edge(y0), y0), P(edge(y1), y1), P(x0, y1), INK);
}

// ------------------------------------------------------------------ widgets
struct Item
{
	ImVec2 a, b;
	int zone;
	std::function<void(int)> act;	// 0 = confirm, -1 / +1 = previous / next
	std::string help;
};
static std::vector<Item> items, previous;
static int focus = 0;
static int tab;
static std::string message;
static double messageEnd;
static bool messageBad;
static bool keysUsed;

void say(const std::string& s, bool bad, float seconds)
{
	message = s;
	messageBad = bad;
	messageEnd = now + seconds;
}
static bool add(ImVec2 a, ImVec2 b, int zone, const std::string& help, std::function<void(int)> act)
{
	const int id = (int)items.size();
	items.push_back({ a, b, zone, std::move(act), help });
	return id == focus;
}
static bool hovered(const Item& i)
{
	const ImVec2 m = ImGui::GetIO().MousePos, a = P(i.a.x, i.a.y), b = P(i.b.x, i.b.y);
	return m.x >= a.x && m.x < b.x && m.y >= a.y && m.y < b.y;
}
static bool pressed(ImGuiKey k, bool repeat = true) { return ImGui::IsKeyPressed(k, repeat); }

static int nearest(int dx, int dy)
{
	const Item& c = previous[focus];
	const ImVec2 cc = (c.a + c.b) * 0.5f;
	int best = -1;
	float bestD = 1e9f;
	for (int i = 0; i < (int)previous.size(); i++)
	{
		if (i == focus)
			continue;
		const ImVec2 v = (previous[i].a + previous[i].b) * 0.5f - cc;
		const float along = v.x * dx + v.y * dy, side = fabsf(v.x * dy) + fabsf(v.y * dx);
		if (along < 4)
			continue;
		// inside a list, stay in the list
		const float d = along + side * (dy != 0 && previous[i].zone == c.zone ? 0.2f : 1.6f);
		if (d < bestD) {
			bestD = d;
			best = i;
		}
	}
	return best;
}
static void beginItems()
{
	previous.swap(items);
	items.clear();
	if (previous.empty() || input::capturing())
		return;
	focus = std::clamp(focus, 0, (int)previous.size() - 1);
	const ImGuiIO& io = ImGui::GetIO();
	if (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)
	{
		keysUsed = false;
		for (int i = 0; i < (int)previous.size(); i++)
			if (hovered(previous[i]))
				focus = i;
	}
	auto act = [](int v) {
		const auto f = previous[focus].act;	// keep a copy: the action may rebuild the page
		if (f)
			f(v);
	};
	const int zone = previous[focus].zone;
	if (pressed(ImGuiKey_Enter, false) || pressed(ImGuiKey_Space, false)) {
		keysUsed = true;
		act(0);
	}
	else if (pressed(ImGuiKey_LeftArrow) || pressed(ImGuiKey_RightArrow))
	{
		keysUsed = true;
		const int d = pressed(ImGuiKey_RightArrow) ? 1 : -1;
		if (zone == 2)
			act(d);
		else {
			const int n = nearest(d, 0);
			if (n >= 0) focus = n;
		}
	}
	else if (pressed(ImGuiKey_UpArrow) || pressed(ImGuiKey_DownArrow))
	{
		keysUsed = true;
		const int n = nearest(0, pressed(ImGuiKey_DownArrow) ? 1 : -1);
		if (n >= 0)
			focus = n;
	}
	if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && focus < (int)previous.size() && hovered(previous[focus]))
	{
		// rows: the left arrow goes back, the rest goes forward
		const Item& it = previous[focus];
		const float mx = (io.MousePos.x - O.x) / S;
		act(it.zone == 2 && mx > it.b.x - 360 && mx < it.b.x - 200 ? -1 : 0);
	}
}

template<typename T>
static void cycle(T& value, std::initializer_list<T> choices, int dir)
{
	std::vector<T> c(choices);
	int i = (int)(std::find(c.begin(), c.end(), value) - c.begin());
	if (i == (int)c.size())
		i = 0;
	const int n = (int)c.size();
	value = c[(i + (dir < 0 ? n - 1 : 1)) % n];
}
static void changed()
{
	opt.save();
	opt.apply(true);
	config::Settings::instance().save();
}
static float rowY, rowH, rowX0, rowX1;
static void row(const std::string& label, const std::string& value, const std::string& help, std::function<void(int)> act, bool on = false)
{
	const float y = rowY;
	rowY += rowH;
	const float slant = (y - 160) * -0.055f;
	const bool f = add(ImVec2(rowX0 + slant, y), ImVec2(rowX1, y + rowH - 6), 2, help, [act](int d) { act(d); changed(); });
	if (f)
	{
		quad({rowX0 + slant - 6, y + 4}, {rowX1 + 4, y - 3}, {rowX1 - 6, y + rowH - 4}, {rowX0 + slant + 4, y + rowH - 9}, YELLOW, 4);
	}
	const float ty = y + (rowH - 6) / 2;
	text(fText, 27, rowX0 + slant + 18, ty - 16, INK, label);
	const float vx = rowX1 - 200;
	const ImU32 vcol = on ? RED : f ? INK : rgb(0, 70, 170);
	text(fPop, 28, vx, ty - 15, vcol, value, 0.5f);
	const float aw = 160;
	const float bob = f ? sinf(now * 8) * 3 : 0;
	for (int d = -1; d <= 1; d += 2)
	{
		const float ax = vx + d * (aw + 8 + bob);
		dl->AddTriangleFilled(P(ax + d * 13, ty), P(ax - d * 6, ty - 12), P(ax - d * 6, ty + 12), f ? INK : rgb(190, 184, 200));
	}
}
static std::string onOff(bool b) { return b ? L("OUI", "ON") : L("NON", "OFF"); }

static std::string pictureSize(int h)
{
	const int w = opt.format == 0 ? h * 4 / 3 : opt.format == 1 ? (h * 16 / 9 + 1) / 2 * 2 : h * settings.display.width / std::max(settings.display.height, 1);
	return std::to_string(w) + "×" + std::to_string(h);
}
static void pageImage()
{
	int dw, dh;
	sdl_wh_display(dw, dh);
	const int h = opt.resolution;
	const bool bigger = h > dh;
	row(L("Résolution du jeu", "Game resolution"), h == 0 ? std::string(L("ÉCRAN", "SCREEN")) + " · " + pictureSize(opt.window == 0 ? dh : settings.display.height) : pictureSize(h),
		bigger ? L("Plus grand que ton moniteur : contours plus fins, mais bien plus lourd pour la carte graphique.", "Larger than your monitor: finer edges, but much heavier for the graphics card.")
		: L("La 3D est vraiment calculée à cette taille : rien n'est agrandi, tout reste net jusqu'en 4K. « Écran » suit ton moniteur.",
		  "The 3D is really drawn at this size: nothing is stretched, everything stays sharp up to 4K. \"Screen\" follows your monitor."),
		[](int d) { cycle(opt.resolution, {0, 480, 720, 1080, 1440, 2160}, d); });
	row(L("Format", "Aspect ratio"), opt.format == 0 ? "4/3 ORIGINAL" : opt.format == 1 ? "16/9" : L("ULTRA-LARGE", "ULTRA-WIDE"),
		L("16/9 et ultra-large montrent plus de décor sur les côtés, sans étirer l'image. Ultra-large remplit toute la fenêtre.",
		  "16/9 and ultra-wide show more scenery on both sides, without stretching. Ultra-wide fills the whole window."),
		[](int d) { cycle(opt.format, {0, 1, 2}, d); });
	row(L("Textures", "Textures"), opt.textures == 1 ? L("D'ORIGINE", "ORIGINAL") : std::string("HD ×") + std::to_string(opt.textures),
		L("Redessine les textures du jeu (logos, blousons, façades, compteurs) plus finement. ×4 est l'idéal en 4K.",
		  "Redraws the game textures (logos, jackets, buildings, counters) with finer lines. ×4 is ideal in 4K."),
		[](int d) { cycle(opt.textures, {1, 2, 4, 6}, d); });
	row(L("Netteté des routes", "Road sharpness"), opt.aniso == 1 ? L("D'ORIGINE", "ORIGINAL") : std::string("×") + std::to_string(opt.aniso),
		L("Garde le bitume et les marquages nets jusqu'au bout de la route.", "Keeps the asphalt and the markings sharp all the way down the road."),
		[](int d) { cycle(opt.aniso, {1, 4, 16}, d); });
	row(L("Fenêtre", "Window"), opt.window == 0 ? std::string(L("PLEIN ÉCRAN", "FULL SCREEN")) : std::to_string(windowSizes[opt.window][0]) + "×" + std::to_string(windowSizes[opt.window][1]),
		L("Seules les tailles possibles sur ton moniteur sont proposées. F11 ou Alt+Entrée bascule aussi pendant le jeu.",
		  "Only the sizes your monitor can show are listed. F11 or Alt+Enter also switches during the game."),
		[dw, dh](int d) {
			do
				opt.window = (opt.window + (d < 0 ? WINDOW_SIZES - 1 : 1)) % WINDOW_SIZES;
			while (opt.window != 0 && (windowSizes[opt.window][0] > dw || windowSizes[opt.window][1] > dh));
			sdl_wh_window(opt.window);
		});
	row(L("Synchro verticale", "Vertical sync"), onOff(opt.vsync), L("Évite les images coupées en deux et cale le jeu sur ton écran, pour une fluidité régulière. À laisser activée.",
		"Avoids torn images, and locks the game to your monitor for a steady ride. Best left on."), [](int) { opt.vsync = !opt.vsync; });
	row(L("Transparences", "Transparency"), opt.perPixel ? L("PARFAITES", "PERFECT") : L("RAPIDES", "FAST"),
		L("« Parfaites » trie chaque pixel : pour une bonne carte graphique.", "\"Perfect\" sorts every pixel: for a good graphics card."), [](int) { opt.perPixel = !opt.perPixel; });
	row(L("Moteur graphique", "Graphics engine"), opt.renderer == 0 ? "DIRECTX 11" : opt.renderer == 1 ? "VULKAN" : "OPENGL",
		L("À changer seulement si l'image pose problème sur ton PC.", "Only change this if the picture misbehaves on your PC."), [](int d) { cycle(opt.renderer, {0, 1, 2}, d); });
	row(L("Compteur d'images", "Frame counter"), onOff(opt.showFps), L("Affiche les images par seconde et la taille réelle de l'image.", "Shows the frames per second and the real size of the picture."), [](int) { opt.showFps = !opt.showFps; });
}
static bool inGame() { return emu.running() || !settings.content.path.empty(); }
static std::string nextStart(const char *f, const char *e)
{
	std::string s = L(f, e);
	if (inGame())
		s += L(" (Au prochain démarrage du jeu.)", " (Next time the game starts.)");
	return s;
}
static void pageGame()
{
	row(L("Volume", "Volume"), std::to_string(opt.volume) + " %", L("Musique, moteurs et sirènes.", "Music, engines and sirens."),
		[](int d) { opt.volume = d < 0 ? std::max(opt.volume - 10, 0) : d > 0 ? std::min(opt.volume + 10, 100) : opt.volume >= 100 ? 0 : opt.volume + 10; });
	row(L("Version du jeu", "Game version"), opt.version == 0 ? L("JAPON", "JAPAN") : opt.version == 1 ? L("ÉTATS-UNIS", "USA") : L("EXPORT", "EXPORT"),
		nextStart("Export : anglais, mètres et km/h. États-Unis : anglais, pieds et mph. Japon : japonais, mètres et km/h.", "Export: English, metres and km/h. USA: English, feet and mph. Japan: Japanese, metres and km/h."),
		[](int d) { cycle(opt.version, {0, 1, 2}, d); });
	static const char *const diff[5][2] { {"TRÈS FACILE","VERY EASY"}, {"FACILE","EASY"}, {"NORMALE","NORMAL"}, {"DURE","HARD"}, {"TRÈS DURE","VERY HARD"} };
	row(L("Difficulté", "Difficulty"), L(diff[std::clamp(opt.difficulty, 0, 4)]),
		L("Le vrai réglage caché de la borne d'arcade.", "The real hidden setting of the arcade machine."), [](int d) { cycle(opt.difficulty, {0, 1, 2, 3, 4}, d); });
	row(L("Passer les consignes", "Skip the instructions"), onOff(opt.skipTutorial),
		L("Enlève les bulles d'aide du début, comme la pédale de frein + Start sur la borne.", "Removes the help balloons, like the brake pedal + Start on the machine."), [](int) { opt.skipTutorial = !opt.skipTutorial; });
	row(L("Guidon au clavier", "Keyboard steering"), opt.steering == 0 ? L("DOUX", "SOFT") : opt.steering == 1 ? L("NORMAL", "NORMAL") : L("NERVEUX", "FAST"),
		L("La vitesse à laquelle le guidon tourne avec les flèches.", "How fast the handlebar turns with the arrow keys."), [](int d) { cycle(opt.steering, {0, 1, 2}, d); });
	row(L("Retour en arrière", "Rewind"), !opt.rewind ? L("NON", "OFF") : opt.rewindMemory <= 384 ? L("COURT", "SHORT") : opt.rewindMemory <= 768 ? L("MOYEN", "MEDIUM") : L("LONG", "LONG"),
		nextStart("Garde la partie en mémoire pour remonter le temps. Court 384 Mo, moyen 768 Mo, long 2 Go de mémoire.",
			"Keeps the game in memory to go back in time. Short 384 MB, medium 768 MB, long 2 GB of memory."),
		[](int d) {
			int v = opt.rewind ? opt.rewindMemory : 0;
			cycle(v, {0, 384, 768, 2048}, d);
			opt.rewind = v != 0;
			if (v) opt.rewindMemory = v;
		});
	row(L("Avance rapide", "Fast forward"), opt.fastSpeed == 0 ? "MAX" : std::string("×") + std::to_string(opt.fastSpeed),
		L("La vitesse tant que la touche est tenue.", "The speed while the key is held."), [](int d) { cycle(opt.fastSpeed, {2, 3, 4, 0}, d); });
	row(L("Processeur", "Processor"), opt.multithread ? L("MULTI-CŒURS", "MULTI-CORE") : L("SIMPLE", "SINGLE"),
		nextStart("Multi-cœurs : le plus fluide. À changer seulement en cas de souci.", "Multi-core: the smoothest. Only change it if something is wrong."), [](int) { opt.multithread = !opt.multithread; });
	if (update::available())
		row(L("Chercher les mises à jour", "Check for updates"), onOff(opt.updates),
			L("À l'ouverture du lanceur, demande à GitHub s'il existe une version plus récente. Rien ne s'installe sans ton accord.",
			  "When the launcher opens, asks GitHub if there is a newer version. Nothing is installed unless you say so."), [](int) { opt.updates = !opt.updates; });
}
static void pageCheats()
{
	row(L("Police semée", "Outrun the police"), onOff(opt.cheatPolice),
		L("La voiture de police ne peut plus te rattraper : la distance reste au maximum.", "The police car can't catch you any more: the distance stays at its maximum."),
		[](int) { opt.cheatPolice = !opt.cheatPolice; }, opt.cheatPolice);
	row(L("Points Wild", "Wild points"), std::string("×") + std::to_string(opt.cheatPoints),
		L("Multiplie tous les points gagnés.", "Multiplies every point you earn."), [](int d) { cycle(opt.cheatPoints, {1, 2, 5, 10}, d); }, opt.cheatPoints > 1);
	row(L("Départ", "Start at"), L(sectionNames[opt.startSection]),
		L("Commence directement dans la section choisie. Se règle avant de choisir ton pilote.", "Starts right in the chosen section. Set it before you choose your rider."),
		[](int d) { opt.startSection = (opt.startSection + (d < 0 ? SECTIONS : 1)) % (SECTIONS + 1); }, opt.startSection > 0);
}
static void pageControls()
{
	static const char *const names[ACTIONS][2] {
		{ "Accélérer", "Accelerate" }, { "Freiner", "Brake" }, { "Frein arrière : déraper", "Rear brake: drift" }, { "Guidon à gauche", "Turn left" }, { "Guidon à droite", "Turn right" },
		{ "Tirer : sauter", "Pull: jump" }, { "Pousser : glisser", "Push: slide" }, { "Start / valider", "Start" },
		{ "Avance rapide", "Fast forward" }, { "Retour arrière", "Rewind" }, { "Sauvegarder", "Save" }, { "Charger", "Load" }, { "Menu pause", "Pause menu" } };
	const float cw = 236;
	const std::string padTitle = input::padConnected() ? input::padModel().substr(0, 26) : L("Manette (débranchée)", "Pad (not connected)");
	text(fPop, 23, rowX1 - cw * 1.5f - 14, rowY - 4, SEGABLUE, L("CLAVIER", "KEYBOARD"), 0.5f);
	text(fPop, 23, rowX1 - cw * 0.5f, rowY - 4, SEGABLUE, padTitle, 0.5f);
	rowY += 26;
	const float h = 41.5f;
	static int waitingA = -1;
	static bool waitingPad;
	for (int i = 0; i < ACTIONS; i++)
	{
		const float y = rowY + i * h;
		text(fText, 25, rowX0 + (y - 160) * -0.055f + 18, y + 6, INK, L(names[i]));
		for (int c = 0; c < 2; c++)
		{
			const float x0 = rowX1 - cw * (2 - c) - (c ? 0 : 14), x1 = x0 + cw - 8;
			const bool cap = input::capturing() && waitingA == i && waitingPad == (c == 1);
			const bool f = add({x0, y}, {x1, y + h - 6}, 4, c == 0
				? L("Entrée ou clic, puis appuie sur la nouvelle touche. Échap annule.", "Enter or click, then press the new key. Esc cancels.")
				: L("Entrée ou clic, puis appuie sur le bouton de la manette.", "Enter or click, then press the pad button."),
				[i, c](int) { waitingA = i; waitingPad = c == 1; input::capture((Action)i, c == 1); });
			quad({x0 + 5, y + 1}, {x1, y - 1}, {x1 - 5, y + h - 8}, {x0, y + h - 6}, cap ? PINK : f ? YELLOW : WHITE, f || cap ? 4 : 2.5f);
			text(fPop, 23, (x0 + x1) / 2, y + 7, cap ? WHITE : INK, cap ? L("APPUIE !", "PRESS!") : c == 0 ? input::keyName(binds.key[i]) : input::padName(binds.pad[i]), 0.5f);
		}
	}
	const float y = rowY + ACTIONS * h + 4;
	const std::string s = L("Tout remettre d'origine", "Restore the defaults");
	const float w = textSize(fPop, 22, s).x;
	const bool f = add({rowX1 - w - 30, y}, {rowX1, y + 34}, 4, L("Remet les touches et les boutons de départ.", "Puts the first keys and buttons back."),
			[](int) { binds.defaults(); binds.save(); });
	text(fPop, 22, rowX1 - w - 14, y + 5, f ? PINK : GREY, s);
}

static void settingsPanel(bool paused)
{
	// tabs
	const char *const tabs[4][2] { { "IMAGE", "PICTURE" }, { "JEU & SON", "GAME & SOUND" }, { "COMMANDES", "CONTROLS" }, { "TRICHES", "CHEATS" } };
	float x = 806;
	const int tabItem = (int)items.size();
	for (int i = 0; i < 4; i++)
	{
		const float w = textSize(fPop, 30, L(tabs[i])).x + 46;
		const bool f = add({x, 76}, {x + w, 134}, 1, L("Page Haut / Page Bas (ou LB / RB) change de page.", "Page Up / Page Down (or LB / RB) changes the page."), [i](int) { tab = i; });
		const bool on = tab == i;
		const float up = on ? 10 : 0;
		quad({x + 12, 84 - up}, {x + w, 80 - up}, {x + w - 8, 144}, {x, 144}, on ? PINK : f ? YELLOW : WHITE, 5);
		text(fPop, 30, x + w / 2 + 2, 96 - up, on ? WHITE : INK, L(tabs[i]), 0.5f);
		x += w + 8;
	}
	if (!input::capturing())
	{
		const int dir = pressed(ImGuiKey_PageDown, false) ? 1 : pressed(ImGuiKey_PageUp, false) ? 3 : 0;
		if (dir != 0) {
			tab = (tab + dir) % 4;
			focus = tabItem + tab;
		}
	}
	// panel with its shadow
	quad({796, 154}, {1584, 146}, {1584, 778}, {760, 786}, INK);
	quad({788, 144}, {1572, 136}, {1572, 766}, {752, 774}, PAPER, 7);
	halftone(1330, 560, 1566, 762, 13, rgb(0, 88, 196, 42), [](float x, float y) { return std::clamp((x - 1330) / 330 + (y - 560) / 300 - 0.62f, 0.f, 0.75f); });
	rowX0 = 802;
	rowX1 = 1548;
	rowY = 160;
	rowH = 66;
	switch (tab)
	{
	case 0: pageImage(); break;
	case 1: pageGame(); break;
	case 2: pageControls(); break;
	default: pageCheats(); break;
	}
	if (tab == 3)
	{
		text(fTitle, 34, 1150, 470, rgb(200, 192, 208), L("Ici, pas de police.", "No cops around here."), 0.5f);
		text(fText, 23, 1150, 520, GREY, L("Les triches marchent aussi en pleine course, depuis le menu pause.", "Cheats also work during the ride, from the pause menu."), 0.5f);
	}
	(void)paused;
}
// Speech balloon: help of the selected item, or a message
static void balloon(float x0, float y0, float x1, float y1, float tailX, float tailY)
{
	const bool msg = !message.empty() && now < messageEnd;
	const std::string s = msg ? message : focus < (int)items.size() ? items[focus].help : "";
	if (s.empty())
		return;
	const ImU32 bg = msg && messageBad ? rgb(255, 226, 222) : WHITE;
	const ImVec2 tail[3] { P(x0 + 70, y1 - 22), P(tailX, tailY), P(x0 + 24, y0 + 40) };
	dl->AddTriangle(tail[0], tail[1], tail[2], INK, 8 * S);
	dl->AddRectFilled(P(x0, y0), P(x1, y1), bg, 26 * S);
	dl->AddRect(P(x0, y0), P(x1, y1), INK, 26 * S, 0, 5 * S);
	dl->AddTriangleFilled(tail[0], tail[1], tail[2], bg);
	const float wrap = x1 - x0 - 56;
	const ImVec2 ts = fText->CalcTextSizeA(25 * S, FLT_MAX, wrap * S, s.c_str());
	text(fText, 25, x0 + 28, (y0 + y1) / 2 - ts.y / S / 2, msg && messageBad ? RED : INK, s, 0, wrap);
}

static void frame()
{
	now = clockNow();
	screen = ImGui::GetIO().DisplaySize;
	S = std::min(screen.x / 1600.f, screen.y / 900.f);
	O = ImVec2((screen.x - 1600 * S) / 2, (screen.y - 900 * S) / 2);
	dl = ImGui::GetBackgroundDrawList();
}

static void launch()
{
	if (!romReady())
	{
		const std::string p = browseRom();
		if (p.empty())
			return;
		const std::string error = importRom(p);
		if (!error.empty())
			say(error, true);
		else
			say(L("ROM ajoutée. Mets les gaz !", "ROM added. Hit the gas!"));
		return;
	}
	changed();
	gui_start_game(romPath());
}
bool dropFile(const std::string& path)
{
	const std::string error = importRom(path);
	if (!error.empty())
		say(error, true);
	else
		say(L("ROM ajoutée. Mets les gaz !", "ROM added. Hit the gas!"));
	return true;
}

static void blueStrip()
{
	dl->AddRectFilled(ImVec2(0, 0), ImVec2(screen.x, O.y + 46 * S), SEGABLUE);
	for (int i = 0; i < 6; i++)
	{
		const float y = 8 + i * 6.4f, x = 960 + i * 34;
		dl->AddRectFilledMultiColor(P(x, y), P(x + 300, y + 3.2f), rgb(255, 255, 255, 0), WHITE, WHITE, rgb(255, 255, 255, 0));
		dl->AddRectFilled(P(x + 300, y), ImVec2(screen.x, P(0, y + 3.2f).y), rgb(255, 255, 255, 60));
	}
	dl->AddLine(ImVec2(0, O.y + 46 * S), ImVec2(screen.x, O.y + 46 * S), INK, 6 * S);
	text(fText, 21, 34, 10, WHITE, "SEGA NAOMI 2  ·  WOW ENTERTAINMENT  ·  2001");
}
static void smallLink(float& x, float y, const std::string& s, const std::string& help, std::function<void(int)> act, bool on = false)
{
	const float w = textSize(fPop, 24, s).x + 30;
	x -= w;
	const bool f = add({x, y}, {x + w, y + 36}, 3, help, std::move(act));
	quad({x + 5, y}, {x + w, y}, {x + w - 5, y + 34}, {x, y + 34}, on ? PINK : f ? YELLOW : WHITE, 3);
	text(fPop, 24, x + w / 2, y + 5, on ? WHITE : INK, s, 0.5f);
	x -= 10;
}

// Sticker on the photo when a new version exists, then the download
static void drawUpdate()
{
	const update::Phase p = update::phase();
	const bool busy = p == update::Phase::Downloading || p == update::Phase::Ready || p == update::Phase::Restarting;
	if (p != update::Phase::Available && !busy)
		return;
	const float x0 = 30, y0 = 78;
	const std::string title = "VERSION " + update::latest();
	const std::string line = busy ? std::string(L("TÉLÉCHARGEMENT", "DOWNLOADING")) + " " + std::to_string((int)(update::progress() * 100)) + " %" : L("METTRE À JOUR", "UPDATE NOW");
	const float w = std::max(textSize(fTitle, 40, title).x, textSize(fPop, 34, line).x) + 70;
	const bool f = add({x0, y0}, {x0 + w, y0 + 116}, 3, busy
			? L("Le programme redémarre tout seul à la fin. Tu peux jouer en attendant : ta partie ne sera pas coupée.",
				"The program restarts by itself at the end. You can play meanwhile: your game won't be interrupted.")
			: L("Télécharge et installe la nouvelle version, puis redémarre. Ta ROM, ta sauvegarde et tes réglages sont gardés.",
				"Downloads and installs the new version, then restarts. Your ROM, save and settings are kept."), [](int) { update::install(); });
	quad({x0 + 10, y0 + 14}, {x0 + w + 8, y0 + 4}, {x0 + w + 2, y0 + 116}, {x0 + 6, y0 + 126}, INK);
	quad({x0 + 4, y0 + 8}, {x0 + w, y0 - 2}, {x0 + w - 6, y0 + 108}, {x0, y0 + 118}, busy ? WHITE : f ? YELLOW : PINK, 6);
	if (busy)
	{
		const float r = (w - 20) * update::progress();
		quad({x0 + 10, y0 + 62}, {x0 + 10 + r, y0 + 62 - r * 0.036f}, {x0 + 10 + r, y0 + 108 - r * 0.036f}, {x0 + 8, y0 + 109}, YELLOW);
	}
	const ImU32 c = busy || f ? INK : WHITE;
	text(fTitle, 40, x0 + w / 2, y0 + 8, c, title, 0.5f);
	text(fPop, 34, x0 + w / 2, y0 + 64, c, line, 0.5f);
}

void drawLauncher()
{
	frame();
	// Straight into the game. The first frames only set the size of the window
	static int starting = host.play ? 3 : 0;
	if (starting > 0)
	{
		dl->AddRectFilled(ImVec2(0, 0), screen, INK);
		if (--starting > 0)
			return;
		const std::string error = romReady() || host.rom.empty() ? "" : importRom(host.rom);
		if (!error.empty())
			say(error, true, 20);
		else if (romReady())
			launch();
		return;
	}
	update::tick(now);
	beginItems();
	// colours of the machine: yellow, orange, red
	const ImU32 cy = rgb(255, 214, 40), co = rgb(246, 128, 32), cr = rgb(206, 40, 28);
	dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(screen.x, screen.y * 0.5f), cy, cy, co, co);
	dl->AddRectFilledMultiColor(ImVec2(0, screen.y * 0.5f), screen, co, co, cr, cr);
	drawPhoto();
	const float bottom = 900 + O.y / S;
	dl->AddRectFilledMultiColor(ImVec2(0, P(0, 610).y), ImVec2(P(edge(bottom), 0).x, screen.y), rgb(16, 12, 24, 0), rgb(16, 12, 24, 0), rgb(16, 12, 24, 215), rgb(16, 12, 24, 215));
	dl->AddLine(P(edge(40), 40), P(edge(bottom), bottom), INK, 9 * S);
	blueStrip();

	// start button first: it has the focus when the launcher opens
	const bool ready = romReady();
	const float bx = 580, by = 764;
	const bool f = add({bx - 160, by - 108}, {bx + 160, by + 108}, 0, ready
			? L("Tout est prêt. Mets les gaz !", "Everything is ready. Hit the gas!")
			: L("Choisis ton fichier wldrider.zip, ou glisse-le sur cette fenêtre. Aucun autre fichier n'est nécessaire.",
				"Choose your wldrider.zip file, or drop it on this window. No other file is needed."), [](int) { launch(); });
	const float pulse = f ? 1.06f + 0.04f * sinf(now * 7) : 1.f;
	burst(bx + 8, by + 10, 128 * pulse, 88 * pulse, 13, 0.1f, INK, 4);
	burst(bx, by, 128 * pulse, 88 * pulse, 13, 0.1f, f ? YELLOW : WHITE, 7);
	burst(bx, by, 104 * pulse, 74 * pulse, 13, 0.1f, f ? RED : rgb(255, 120, 60), 0.1f);
	if (ready)
		lettering(fPop, 62, bx, by - 34, L("FONCER !", "RIDE!"), WHITE, YELLOW, 4, 5, INK, -0.10f, 0.12f, 0.5f, pulse);
	else
	{
		lettering(fPop, 42, bx, by - 48, L("AJOUTER", "ADD"), WHITE, YELLOW, 3.5f, 4, INK, -0.10f, 0.12f, 0.5f, pulse);
		lettering(fPop, 42, bx, by - 2, L("MA ROM", "MY ROM"), WHITE, YELLOW, 3.5f, 4, INK, -0.10f, 0.12f, 0.5f, pulse);
	}
	// title
	const float wob = sinf(now * 1.3f) * 0.008f;
	lettering(fTitle, 82, 30, 654, "WILD RIDERS", rgb(255, 240, 60), rgb(255, 60, 20), 7, 9, PINK, -0.055f + wob, 0.12f);
	lettering(fTitle, 66, 40, 744, "ARCADE 4K", WHITE, rgb(170, 215, 255), 6, 8, SEGABLUE, -0.055f + wob, 0.12f);

	settingsPanel(false);

	// small links
	float x = 1580;
	smallLink(x, 6, L("QUITTER", "QUIT"), L("À bientôt sur la route.", "See you on the road."), [](int) { dc_exit(); });
	// both languages are always shown, the one in use is highlighted
	smallLink(x, 6, "PORTUGUÊS (BR)", L("Affiche le lanceur en portugais du Brésil.", "Shows the launcher in Brazilian Portuguese."), [](int) { opt.language = 2; opt.save(); }, opt.language == 2);
	smallLink(x, 6, "FRANÇAIS", L("Affiche le lanceur en français.", "Shows the launcher in French."), [](int) { opt.language = 0; opt.save(); }, opt.language == 0);
	smallLink(x, 6, "ENGLISH", L("Affiche le lanceur en anglais.", "Shows the launcher in English."), [](int) { opt.language = 1; opt.save(); }, opt.language == 1);
	if (ready)
	{
		float lx = 232;
		smallLink(lx, 822, L("CHANGER DE ROM", "CHANGE ROM"), L("Remplace le fichier du jeu.", "Replaces the game file."), [](int) {
			const std::string p = browseRom();
			if (!p.empty())
				dropFile(p);
		});
	}
	if (update::available())
	{
		const std::string s = "VERSION " + update::current();
		float lx = 242 + textSize(fPop, 24, s).x + 30;
		smallLink(lx, 822, s, L("Cherche maintenant une nouvelle version sur GitHub.", "Looks for a new version on GitHub now."), [](int) { update::check(true); });
		drawUpdate();
	}
	balloon(800, 794, 1572, 880, 706, 808);
	if (!input::capturing() && pressed(ImGuiKey_Escape, false))
		focus = 0;
	if (input::takeStart())
		launch();
}

void drawPause()
{
	frame();
	beginItems();
	dl->AddRectFilled(ImVec2(0, 0), screen, rgb(10, 4, 30, 165));
	// torn strip on the left
	std::vector<ImVec2> p { ImVec2(-20, -20) };
	for (int i = 0; i <= 14; i++)
		p.push_back(ImVec2(P(640 - i * 9 + (i & 1 ? 16 : -10), 0).x, screen.y * i / 14.f));
	p.push_back(ImVec2(-20, screen.y + 20));
	dl->AddConcavePolyFilled(p.data(), (int)p.size(), YELLOW);
	dl->AddPolyline(p.data(), (int)p.size(), INK, ImDrawFlags_Closed, 9 * S);
	halftone(-O.x / S, 420, 560, 900 + O.y / S, 18, rgb(255, 140, 0, 130), [](float x, float y) { return std::clamp((y - 420) / 700 - (x - 300) / 1400, 0.f, 0.66f); });
	blueStrip();
	lettering(fTitle, 150, 60, 70, L("PAUSE", "PAUSE"), WHITE, rgb(255, 200, 220), 9, 14, PINK, -0.05f, 0.12f);

	struct Entry { const char *f, *e, *hf, *he; std::function<void(int)> act; };
	const bool hasSave = dc_getStateCreationDate(config::SavestateSlot) != 0;
	const Entry entries[] {
		{ "REPRENDRE", "RESUME", "On repart exactement où tu t'es arrêté.", "Back exactly where you stopped.", [](int) { gui_setState(GuiState::Closed); } },
		{ "SAUVEGARDER", "SAVE", "Enregistre la partie ici. Aussi avec F8.", "Saves the game right here. Also with F8.", [](int) {
			gui_saveState(false);
			gui_setState(GuiState::Closed);
			notify(L("Partie sauvegardée", "Game saved")); } },
		{ "CHARGER", "LOAD", hasSave ? "Revient à la sauvegarde. Aussi avec F9." : "Aucune sauvegarde pour le moment.", hasSave ? "Back to the saved game. Also with F9." : "No saved game yet.", [hasSave](int) {
			if (!hasSave)
				return;
			dc_loadstate(config::SavestateSlot);
			gui_setState(GuiState::Closed);
			notify(L("Partie chargée", "Game loaded")); } },
		{ "RECOMMENCER", "RESTART", "Relance le jeu depuis le début.", "Restarts the game from the beginning.", [](int) { gui_start_game(romPath()); } },
		host.play ? Entry { "QUITTER", "QUIT", "À bientôt sur la route.", "See you on the road.", [](int) { dc_exit(); } }
			: Entry { "LANCEUR", "LAUNCHER", "Quitte la partie et revient au lanceur.", "Leaves the game, back to the launcher.", [](int) { gui_stop_game(); } },
	};
	for (int i = 0; i < 5; i++)
	{
		const float y = 268 + i * 92, x = 74 - i * 4;
		const bool f = add({x - 20, y}, {x + 430, y + 82}, 0, L(entries[i].hf, entries[i].he), entries[i].act);
		if (f)
			quad({x - 26, y + 8}, {x + 440 + sinf(now * 8) * 5, y - 2}, {x + 424, y + 76}, {x - 14, y + 82}, PINK, 6);
		lettering(fPop, 58, x, y + 8, L(entries[i].f, entries[i].e), f ? WHITE : INK, f ? WHITE : INK, f ? 4 : 0.01f, f ? 4 : 0, INK, -0.02f, 0.1f);
	}
	settingsPanel(true);
	balloon(800, 794, 1572, 880, 640, 820);
	// the key that opened the menu must not close it
	if (!input::capturing() && now - pageOpened > 0.35 && (pressed(ImGuiKey_Escape, false) || input::takeStart()))
		gui_setState(GuiState::Closed);
}

void drawLoading(float progress)
{
	frame();
	items.clear();
	focus = 0;
	dl->AddRectFilled(ImVec2(0, 0), screen, INK);
	for (int i = 0; i < 60; i++)
	{
		const unsigned h = (unsigned)(i + (int)(now * 12) * 71) * 2654435761u;
		const float an = (h & 0xffff) / 65535.f * 2 * IM_PI, r0 = 330 + (h >> 16) % 200;
		dl->AddLine(P(800 + cosf(an) * r0 * 1.5f, 430 + sinf(an) * r0), P(800 + cosf(an) * 1700, 430 + sinf(an) * 1100), rgb(255, 255, 255, 70), (2 + (h & 7)) * S);
	}
	lettering(fTitle, 130, 800, 330, L("MOTEUR !", "START YOUR ENGINE!"), rgb(255, 240, 60), rgb(255, 60, 20), 8, 12, PINK, -0.05f, 0.12f, 0.5f);
	quad({500, 560}, {1110, 552}, {1100, 596}, {490, 604}, WHITE, 6);
	const float w = 590 * std::clamp(progress, 0.02f, 1.f);
	quad({506, 568}, {506 + w, 568 - w * 0.013f}, {498 + w, 590 - w * 0.013f}, {498, 596}, PINK);
}

// ------------------------------------------------------------------ over the game
static std::mutex noteMutex;
static std::string note;
static double noteEnd;
void notify(const std::string& s, int ms)
{
	std::lock_guard<std::mutex> _(noteMutex);
	note = s;
	noteEnd = clockNow() + ms / 1000.0;
}
void drawHud()
{
	if (fPop == nullptr)
		return;
	frame();
	dl = ImGui::GetForegroundDrawList();
	auto tag = [](float y, const std::string& s, ImU32 col) {
		const float w = textSize(fPop, 34, s).x + 44;
		const float x = -O.x / S + 26;
		quad({x + 8, y}, {x + w, y - 3}, {x + w - 8, y + 48}, {x, y + 50}, col, 5);
		text(fPop, 34, x + w / 2, y + 7, col == YELLOW ? INK : WHITE, s, 0.5f);
	};
	const float y = 780 + O.y / S;
	if (rewind::rewinding())
	{
		const float blink = 0.5f + 0.5f * sinf(now * 12);
		const float x = -O.x / S + 58, yy = y + 25;
		tag(y, "         " + std::string(L("RETOUR", "REWIND")), PINK);
		for (int i = 0; i < 2; i++)
			dl->AddTriangleFilled(P(x + i * 22, yy), P(x + 22 + i * 22, yy - 13), P(x + 22 + i * 22, yy + 13), rgb(255, 255, 255, 120 + (int)(135 * blink)));
	}
	else if (settings.input.fastForwardMode)
	{
		const float x = -O.x / S + 58, yy = y + 25;
		tag(y, "         " + std::string(L("AVANCE", "FORWARD")) + (opt.fastSpeed ? " ×" + std::to_string(opt.fastSpeed) : ""), SEGABLUE);
		for (int i = 0; i < 2; i++)
			dl->AddTriangleFilled(P(x + 22 + i * 22, yy), P(x + i * 22, yy - 13), P(x + i * 22, yy + 13), WHITE);
	}
	else
	{
		std::lock_guard<std::mutex> _(noteMutex);
		if (!note.empty() && now < noteEnd)
			tag(y, note, YELLOW);
	}
	if (opt.showFps)
	{
		static double last;
		static u32 lastCount;
		static float fps;
		if (now - last >= 0.5)
		{
			fps = (float)((MainFrameCount - lastCount) / (now - last));
			last = now;
			lastCount = MainFrameCount;
		}
		char buf[64];
		snprintf(buf, sizeof(buf), "%.0f FPS · %s", fps, pictureSize(config::RenderResolution).c_str());
		const float w = textSize(fPop, 26, buf).x;
		const float x = 1600 + O.x / S - w - 20;
		for (int i = 0; i < 8; i++)
			text(fPop, 26, x + cosf(i * IM_PI / 4) * 2, -O.y / S + 12 + sinf(i * IM_PI / 4) * 2, INK, buf);
		text(fPop, 26, x, -O.y / S + 12, YELLOW, buf);
	}
}
void resetFocus() {
	focus = 0;
	message.clear();
	items.clear();
	pageOpened = clockNow();
}
}
