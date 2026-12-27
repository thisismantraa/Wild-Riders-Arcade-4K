// Wild Hope: scripted test bench (development builds only)
#ifdef WH_TEST
#include "wildhope.h"
#include "types.h"
#include "emulator.h"
#include "cfg/option.h"
#include "input/gamepad_device.h"
#include "hw/sh4/sh4_mem.h"
#include "hw/pvr/Renderer_if.h"
#include "serialize.h"
#include "ui/mainui.h"
#include <stb_image_write.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <cstdio>
#include <sstream>
#include <map>
#include <memory>

extern u8 *EEPROM;
namespace wildhope {
static int srv = -1, cli = -1;
static int remaining;
static bool ran;
static bool fullDraw;
static FILE *wav;
static u32 wavFrames;
static std::string inbuf;
u32 testFrame;
static std::map<u32, u32> freezes;

void testAudio(s16 l, s16 r) {
	if (wav) { s16 d[2]{l, r}; fwrite(d, 4, 1, wav); wavFrames++; }
}
static void reply(const std::string& s) {
	std::string o = s + "\n";
	if (write(cli, o.data(), o.size()) < 0) {}
}
bool testSkip() { return remaining > 3 && !fullDraw; }
static bool shot(const char *fn) {
	std::vector<u8> d; int w = 0, h = 0;
	if (renderer == nullptr || !renderer->GetLastFrame(d, w, h)) return false;
	stbi_flip_vertically_on_write(0);
	return stbi_write_png(fn, w, h, 3, d.data(), 0) != 0;
}
static u32 key(const std::string& k) {
	static const std::map<std::string, u32> m{{"start",DC_BTN_START},{"coin",DC_BTN_D},{"up",DC_DPAD_UP},{"down",DC_DPAD_DOWN},
		{"left",DC_DPAD_LEFT},{"right",DC_DPAD_RIGHT},{"a",DC_BTN_A},{"b",DC_BTN_B},{"x",DC_BTN_X},{"y",DC_BTN_Y},{"c",DC_BTN_C},{"z",DC_BTN_Z},
		{"service",DC_DPAD2_UP},{"test",DC_DPAD2_DOWN}};
	auto it = m.find(k); return it == m.end() ? 0 : it->second;
}
static void exec(const std::string& line) {
	std::istringstream is(line); std::string c; is >> c;
	if (c == "run") { is >> remaining; ran = true; return; }
	std::string a; is >> a;
	if (c == "press") kcode[0] &= ~key(a);
	else if (c == "release") kcode[0] |= key(a);
	else if (c == "steer") joyx[0] = (s16)std::stoi(a);
	else if (c == "gas") rt[0] = (u16)std::stoi(a);
	else if (c == "brake") lt[0] = (u16)std::stoi(a);
	else if (c == "rear") rt2[0] = (u16)std::stoi(a);
	else if (c == "shot") { reply(shot(a.c_str()) ? "ok" : "noframe"); return; }
	else if (c == "dump") { FILE *f = fopen(a.c_str(), "wb"); fwrite(GetMemPtr(0x0c000000, RAM_SIZE), 1, RAM_SIZE, f); fclose(f); }
	else if (c == "peek") { u32 ad = std::stoul(a, 0, 16); int n = 4; is >> n; std::ostringstream o;
		for (int i = 0; i < n; i++) { char b[12]; snprintf(b, 12, "%08x ", *(u32 *)GetMemPtr(ad + i * 4, 4)); o << b; } reply(o.str()); return; }
	else if (c == "poke") { std::string v; is >> v; *(u32 *)GetMemPtr(std::stoul(a, 0, 16), 4) = std::stoul(v, 0, 16); }
	else if (c == "freeze") { std::string v; is >> v; freezes[std::stoul(a, 0, 16)] = std::stoul(v, 0, 16); }
	else if (c == "unfreeze") freezes.clear();
	else if (c == "save") { Serializer s; dc_serialize(s); std::vector<u8> d(s.size()); Serializer s2(d.data(), d.size()); dc_serialize(s2);
		FILE *f = fopen(a.c_str(), "wb"); fwrite(d.data(), 1, d.size(), f); fclose(f); reply("ok " + std::to_string(d.size())); return; }
	else if (c == "load") { FILE *f = fopen(a.c_str(), "rb"); fseek(f, 0, SEEK_END); std::vector<u8> d(ftell(f)); rewind(f);
		if (fread(d.data(), 1, d.size(), f) != d.size()) {} fclose(f); Deserializer s(d.data(), d.size()); emu.loadstate(s); }
	else if (c == "wav") { wav = fopen(a.c_str(), "wb"); wavFrames = 0; }
	else if (c == "wavend") { if (wav) fclose(wav); wav = nullptr; }
	else if (c == "cmd") { std::string rest; std::getline(is, rest); reply(command(a, rest)); return; }
	else if (c == "eeprom") { std::ostringstream o; for (int i = 0; i < 128; i++) { char b[4]; snprintf(b, 4, "%02x", EEPROM[i]); o << b; } reply(o.str()); return; }
	else if (c == "fulldraw") fullDraw = a == "1";
	else if (c == "quit") { reply("ok"); _exit(0); }
	else { reply("?"); return; }
	reply("ok");
}
void testFrameEnd() {
	static int port = getenv("WH_PORT") ? atoi(getenv("WH_PORT")) : 0;
	if (!port) return;
	if (srv < 0) {
		srv = socket(AF_INET, SOCK_STREAM, 0); int one = 1; setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &one, 4);
		sockaddr_in sa{}; sa.sin_family = AF_INET; sa.sin_port = htons(port); sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		if (bind(srv, (sockaddr *)&sa, sizeof(sa))) die("bind"); listen(srv, 1);
	}
	testFrame++;
	for (auto& [a, v] : freezes) *(u32 *)GetMemPtr(a, 4) = v;
	if (remaining > 0 && --remaining > 0) return;
	if (ran) { ran = false; reply("ok " + std::to_string(testFrame)); }
	while (remaining == 0) {
		size_t p = inbuf.find('\n');
		if (p != std::string::npos) { std::string l = inbuf.substr(0, p); inbuf.erase(0, p + 1); exec(l); continue; }
		if (cli < 0) { cli = accept(srv, nullptr, nullptr); continue; }
		char b[4096]; ssize_t n = read(cli, b, sizeof b);
		if (n <= 0) { close(cli); cli = -1; } else inbuf.append(b, n);
	}
}
}
#endif
