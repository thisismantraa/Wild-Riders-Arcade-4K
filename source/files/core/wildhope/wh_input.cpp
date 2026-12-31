// Wild Hope: keyboard and game pad, both fully configurable
#include "wildhope.h"
#include "wh_config.h"
#include "wh_rewind.h"
#include "types.h"
#include "emulator.h"
#include "cfg/cfg.h"
#include "input/gamepad_device.h"
#include "ui/gui.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <map>

namespace wildhope
{
Bindings binds;

void Bindings::defaults()
{
	key = { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LCTRL, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_SPACE, SDL_SCANCODE_LSHIFT,
		SDL_SCANCODE_RETURN, SDL_SCANCODE_TAB, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_ESCAPE };
	pad = { 100 + SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 100 + SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_CONTROLLER_BUTTON_B,
		200 + SDL_CONTROLLER_AXIS_LEFTX, 100 + SDL_CONTROLLER_AXIS_LEFTX,
		SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_START,
		SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
		SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_BACK };
}
static const char *const actionKeys[ACTIONS] { "gas", "brake", "rearbrake", "left", "right", "pull", "push", "start", "forward", "rewind", "save", "load", "pause" };

void Bindings::load()
{
	defaults();
	for (int i = 0; i < ACTIONS; i++)
	{
		key[i] = config::loadInt("wildhope", std::string("key.") + actionKeys[i], key[i]);
		pad[i] = config::loadInt("wildhope", std::string("pad.") + actionKeys[i], pad[i]);
	}
}
void Bindings::save() const
{
	for (int i = 0; i < ACTIONS; i++)
	{
		config::saveInt("wildhope", std::string("key.") + actionKeys[i], key[i]);
		config::saveInt("wildhope", std::string("pad.") + actionKeys[i], pad[i]);
	}
}

namespace input
{
static bool keys[SDL_NUM_SCANCODES];	// held, or tapped since the last update
static bool released[SDL_NUM_SCANCODES];
static std::map<int, SDL_GameController *> pads;
static int waiting = -1;
static bool waitPad;
static bool ignoreUntilRelease;
static float steer;
static Uint32 lastTicks;
static bool lastAction[ACTIONS];
static bool lastNav[8];
static bool lastStart, menuStart;

bool takeStart() {
	const bool r = menuStart;
	menuStart = false;
	return r;
}

void padAdded(int index)
{
	if (!SDL_IsGameController(index))
		return;
	SDL_GameController *c = SDL_GameControllerOpen(index);
	if (c != nullptr)
	{
		const int id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c));
		if (pads.count(id) != 0)
			SDL_GameControllerClose(c);
		else
			pads[id] = c;
	}
}
void padRemoved(int instance)
{
	auto it = pads.find(instance);
	if (it != pads.end())
	{
		SDL_GameControllerClose(it->second);
		pads.erase(it);
		// Don't let the bike crash while the player looks for batteries
		if (!gui_is_open())
			gui_open_settings();
	}
}
bool padConnected() { return !pads.empty(); }
std::string padModel()
{
	if (pads.empty())
		return {};
	const char *name = SDL_GameControllerName(pads.begin()->second);
	return name != nullptr ? name : "?";
}

static float padValue(SDL_GameController *c, int code)
{
	if (code < 0)
		return 0.f;
	if (code >= 100)
	{
		const bool neg = code >= 200;
		const SDL_GameControllerAxis axis = (SDL_GameControllerAxis)(code - (neg ? 200 : 100));
		float v = SDL_GameControllerGetAxis(c, axis) / 32767.f;
		if (neg)
			v = -v;
		const float dead = axis >= SDL_CONTROLLER_AXIS_TRIGGERLEFT ? 0.03f : 0.12f;
		return v <= dead ? 0.f : std::min((v - dead) / (0.97f - dead), 1.f);
	}
	return SDL_GameControllerGetButton(c, (SDL_GameControllerButton)code) ? 1.f : 0.f;
}
static float padAction(Action a)
{
	float v = 0.f;
	for (auto& [id, c] : pads)
		v = std::max(v, padValue(c, binds.pad[a]));
	return v;
}
static bool down(Action a) {
	return (binds.key[a] > 0 && keys[binds.key[a]]) || padAction(a) > 0.5f;
}

void capture(Action a, bool pad)
{
	waiting = a;
	waitPad = pad;
	ignoreUntilRelease = true;
}
bool capturing() { return waiting >= 0; }

template<size_t N>
static void assign(std::array<int, N>& table, int action, int code)
{
	// a control does one thing: swap with the action that used it
	for (auto& other : table)
		if (other == code)
			other = table[action];
	table[action] = code;
}

void key(int scancode, bool pressed)
{
	if (scancode <= 0 || scancode >= SDL_NUM_SCANCODES)
		return;
	// A very short tap must be seen by one update at least
	if (pressed) {
		keys[scancode] = true;
		released[scancode] = false;
	}
	else
		released[scancode] = true;
	if (waiting >= 0)
	{
		if (!pressed)
			return;
		if (scancode == SDL_SCANCODE_ESCAPE && waiting != Pause) {
			waiting = -1;
			return;
		}
		if (!waitPad)
		{
			assign(binds.key, waiting, scancode);
			binds.save();
			waiting = -1;
			ignoreUntilRelease = true;
		}
		return;
	}
	if (!ignoreUntilRelease || !pressed)
		gui_keyboard_key(scancode, pressed);
}

static void capturePad()
{
	bool any = false;
	for (auto& [id, c] : pads)
	{
		for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++)
			if (SDL_GameControllerGetButton(c, (SDL_GameControllerButton)b))
			{
				any = true;
				if (!ignoreUntilRelease) {
					assign(binds.pad, waiting, b);
					goto done;
				}
			}
		for (int a = 0; a < SDL_CONTROLLER_AXIS_MAX; a++)
		{
			const int v = SDL_GameControllerGetAxis(c, (SDL_GameControllerAxis)a);
			if (std::abs(v) > 20000)
			{
				any = true;
				if (!ignoreUntilRelease) {
					assign(binds.pad, waiting, (v > 0 ? 100 : 200) + a);
					goto done;
				}
			}
		}
	}
	if (!any)
		ignoreUntilRelease = false;
	return;
done:
	binds.save();
	waiting = -1;
	ignoreUntilRelease = true;
}

void update()
{
#ifdef WH_TEST
	static const bool bench = getenv("WH_PORT") != nullptr;
	if (bench)
		return;
	if (getenv("WH_VPAD"))
	{
		// virtual pad, driven by a file: "b button 0/1" or "a axis value"
		static SDL_Joystick *vp;
		if (vp == nullptr)
			vp = SDL_JoystickOpen(SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0));
		if (FILE *f = fopen(getenv("WH_VPAD"), "r"))
		{
			char k; int n, v;
			while (fscanf(f, " %c %d %d", &k, &n, &v) == 3)
				if (k == 'b') SDL_JoystickSetVirtualButton(vp, n, v); else SDL_JoystickSetVirtualAxis(vp, n, v);
			fclose(f);
		}
	}
#endif
	const Uint32 now = SDL_GetTicks();
	const float dt = std::min((now - lastTicks) / 1000.f, 0.1f);
	lastTicks = now;

	if (waiting >= 0 && waitPad)
		capturePad();
	else if (ignoreUntilRelease)
	{
		bool any = std::any_of(std::begin(keys), std::end(keys), [](bool k) { return k; });
		for (auto& [id, c] : pads)
			for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++)
				any |= SDL_GameControllerGetButton(c, (SDL_GameControllerButton)b) != 0;
		if (!any)
			ignoreUntilRelease = false;
	}

	u32 buttons = 0;
	float gas = 0.f, brake = 0.f, rear = 0.f, target = 0.f;
	const bool playing = !gui_is_open();
	auto edge = [](Action a, bool v) {
		const bool r = v && !lastAction[a];
		lastAction[a] = v;
		return r;
	};
	if (playing)
	{
		lastStart = true;
		menuStart = false;
		gas = binds.key[Gas] > 0 && keys[binds.key[Gas]] ? 1.f : padAction(Gas);
		brake = binds.key[Brake] > 0 && keys[binds.key[Brake]] ? 1.f : padAction(Brake);
		rear = binds.key[RearBrake] > 0 && keys[binds.key[RearBrake]] ? 1.f : padAction(RearBrake);
		const float digital = (keys[binds.key[Right]] ? 1.f : 0.f) - (keys[binds.key[Left]] ? 1.f : 0.f);
		float analog = padAction(Right) - padAction(Left);
		float dpad = 0.f;
		for (auto& [id, c] : pads)
			dpad += SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) - SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
		if (std::abs(analog) > 0.01f)
			steer = target = std::clamp(analog, -1.f, 1.f);
		else
		{
			// The arrows turn the handlebar progressively, it comes back to the centre faster
			target = std::clamp(digital + dpad, -1.f, 1.f);
			static const float speeds[] { 2.2f, 3.8f, 8.f };
			const float speed = speeds[std::clamp(opt.steering, 0, 2)] * (target == 0.f || target * steer < 0.f ? 2.2f : 1.f);
			if (steer < target)
				steer = std::min(steer + speed * dt, target);
			else
				steer = std::max(steer - speed * dt, target);
		}
		if (down(Pull))
			buttons |= DC_DPAD_DOWN;
		if (down(Push))
			buttons |= DC_DPAD_UP;
		if (down(Start))
			buttons |= DC_BTN_START;
		rewind::hold(down(Rewind));
		settings.input.fastForwardMode = down(Forward) && !rewind::rewinding();
		if (edge(Save, down(Save)))
			gui_saveState();
		if (edge(Load, down(Load)))
			gui_loadState();
		if (edge(Pause, down(Pause)))
			gui_open_settings();
	}
	else
	{
		steer = 0.f;
		settings.input.fastForwardMode = false;
		rewind::hold(false);
		for (bool& a : lastAction)
			a = true;
		// Menus: pad navigation
		static const int nav[8] { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
				SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_PAGEDOWN };
		bool state[8]{};
		bool startHeld = false;
		for (auto& [id, c] : pads)
		{
			auto b = [&](SDL_GameControllerButton n) { return SDL_GameControllerGetButton(c, n) != 0; };
			const int x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX);
			const int y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
			state[0] |= b(SDL_CONTROLLER_BUTTON_DPAD_UP) || y < -18000;
			state[1] |= b(SDL_CONTROLLER_BUTTON_DPAD_DOWN) || y > 18000;
			state[2] |= b(SDL_CONTROLLER_BUTTON_DPAD_LEFT) || x < -18000;
			state[3] |= b(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || x > 18000;
			state[4] |= b(SDL_CONTROLLER_BUTTON_A);
			startHeld |= b(SDL_CONTROLLER_BUTTON_START);
			state[5] |= b(SDL_CONTROLLER_BUTTON_B) || b(SDL_CONTROLLER_BUTTON_BACK);
			state[6] |= b(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
			state[7] |= b(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
		}
		if (startHeld && !lastStart && waiting < 0 && !ignoreUntilRelease)
			menuStart = true;
		lastStart = startHeld;
		for (int i = 0; i < 8; i++)
		{
			if (waiting >= 0 || ignoreUntilRelease)
				state[i] = false;
			if (state[i] != lastNav[i])
				gui_keyboard_key(nav[i], state[i]);
			lastNav[i] = state[i];
		}
	}
	if (skipTutorialNow())
		rear = 1.f;
	kcode[0] = ~buttons;
	joyx[0] = (s16)(steer * 32767.f);
	joyy[0] = 0;
	rt[0] = (u16)(gas * 65535.f);
	lt[0] = (u16)(brake * 65535.f);
	rt2[0] = (u16)(rear * 65535.f);	// the foot brake of the machine
	for (int i = 0; i < SDL_NUM_SCANCODES; i++)
		if (released[i])
			keys[i] = released[i] = false;
}

std::string keyName(int scancode)
{
	if (scancode <= 0)
		return "-";
	auto T = [](const char *f, const char *e, const char *p) { return opt.language == 0 ? f : opt.language == 2 ? p : e; };
	switch (scancode)
	{
	case SDL_SCANCODE_UP: return T("Haut", "Up", "Cima");
	case SDL_SCANCODE_DOWN: return T("Bas", "Down", "Baixo");
	case SDL_SCANCODE_LEFT: return T("Gauche", "Left", "Esquerda");
	case SDL_SCANCODE_RIGHT: return T("Droite", "Right", "Direita");
	case SDL_SCANCODE_SPACE: return T("Espace", "Space", "Espaço");
	case SDL_SCANCODE_LSHIFT: return T("Maj gauche", "Left Shift", "Shift esq.");
	case SDL_SCANCODE_RSHIFT: return T("Maj droite", "Right Shift", "Shift dir.");
	case SDL_SCANCODE_RETURN: return T("Entrée", "Enter", "Enter");
	case SDL_SCANCODE_BACKSPACE: return T("Retour arr.", "Backspace", "Backspace");
	case SDL_SCANCODE_ESCAPE: return T("Échap", "Esc", "Esc");
	case SDL_SCANCODE_LCTRL: return T("Ctrl gauche", "Left Ctrl", "Ctrl esq.");
	case SDL_SCANCODE_RCTRL: return T("Ctrl droit", "Right Ctrl", "Ctrl dir.");
	default: break;
	}
	// The label printed on the key, whatever the layout (AZERTY, QWERTY...)
	const char *n = SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)scancode));
	if (n == nullptr || *n == 0)
		n = SDL_GetScancodeName((SDL_Scancode)scancode);
	return n != nullptr && *n != 0 ? n : "?";
}
std::string padName(int code)
{
	auto T = [](const char *f, const char *e, const char *p) { return opt.language == 0 ? f : opt.language == 2 ? p : e; };
	if (code < 0)
		return "-";
	if (code >= 100)
	{
		const bool neg = code >= 200;
		switch (code % 100)
		{
		case SDL_CONTROLLER_AXIS_LEFTX: return neg ? (T("Stick G gauche", "L stick left", "Analóg. E esq.")) : (T("Stick G droite", "L stick right", "Analóg. E dir."));
		case SDL_CONTROLLER_AXIS_LEFTY: return neg ? (T("Stick G haut", "L stick up", "Analóg. E cima")) : (T("Stick G bas", "L stick down", "Analóg. E baixo"));
		case SDL_CONTROLLER_AXIS_RIGHTX: return neg ? (T("Stick D gauche", "R stick left", "Analóg. D esq.")) : (T("Stick D droite", "R stick right", "Analóg. D dir."));
		case SDL_CONTROLLER_AXIS_RIGHTY: return neg ? (T("Stick D haut", "R stick up", "Analóg. D cima")) : (T("Stick D bas", "R stick down", "Analóg. D baixo"));
		case SDL_CONTROLLER_AXIS_TRIGGERLEFT: return "LT / L2";
		case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: return "RT / R2";
		}
		return "?";
	}
	static const char *const names[] { "A / Croix", "B / Rond", "X / Carré", "Y / Triangle", "Back / Select", "Guide", "Start",
			"L3", "R3", "LB / L1", "RB / R1", "Croix haut", "Croix bas", "Croix gauche", "Croix droite" };
	static const char *const namesEn[] { "A / Cross", "B / Circle", "X / Square", "Y / Triangle", "Back / Select", "Guide", "Start",
			"L3", "R3", "LB / L1", "RB / R1", "D-pad up", "D-pad down", "D-pad left", "D-pad right" };
	static const char *const namesPt[] { "A / X", "B / Círculo", "X / Quadrado", "Y / Triângulo", "Back / Select", "Guide", "Start",
			"L3", "R3", "LB / L1", "RB / R1", "Direc. cima", "Direc. baixo", "Direc. esq.", "Direc. dir." };
	if (code < (int)std::size(names))
		return T(names[code], namesEn[code], namesPt[code]);
	return T("Bouton ", "Button ", "Botão ") + std::to_string(code);
}
}
}
