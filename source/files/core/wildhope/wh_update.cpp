// Wild Riders Arcade 4K: updates from the project's GitHub releases.
// Only the program is replaced. The "data" folder (ROM, save) and wildriders.cfg are never touched.
#include "wh_update.h"
#include "wildhope.h"
#include "wh_config.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#include <wininet.h>
#include <zip.h>
#include "json.hpp"
#include "nowide/convert.hpp"
#endif

void dc_exit();

namespace wildhope::update
{
#ifdef _WIN32
#ifndef WH_UPDATE_API
#define WH_UPDATE_API "https://api.github.com/repos/thisismantraa/Wild-Riders-Arcade-4K/releases/latest"
#define WH_UPDATE_FILES "https://github.com/thisismantraa/Wild-Riders-Arcade-4K/releases/download/"
#endif
constexpr size_t MAX_FILE = 200 * 1024 * 1024;

struct Version
{
	int n[3] {};
	bool operator<(const Version& o) const { return std::lexicographical_compare(n, n + 3, o.n, o.n + 3); }
	std::string str() const {
		return std::to_string(n[0]) + "." + std::to_string(n[1]) + (n[2] ? "." + std::to_string(n[2]) : "");
	}
};
struct State
{
	std::mutex mutex;	// protects the strings and the version
	std::atomic<Phase> phase { Phase::Idle };
	std::atomic<size_t> received { 0 }, total { 0 };
	Version latest;
	std::string url, sha256;
	const char *errorF = "", *errorE = "";
	std::atomic<bool> tell { false };	// the player asked: say the result, even when there is nothing new
};
// Never freed: a download may still be running when the program ends
static State& st = *new State;
static bool restart;

// Read once: the running file gets renamed
static const std::wstring& exePath()
{
	static const std::wstring path = [] {
		std::vector<wchar_t> p(32768);
		return std::wstring(p.data(), GetModuleFileNameW(nullptr, p.data(), (DWORD)p.size()));
	}();
	return path;
}
static bool fileVersion(const std::wstring& path, Version& v)
{
	DWORD dummy;
	const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &dummy);
	if (size == 0)
		return false;
	std::vector<u8> data(size);
	VS_FIXEDFILEINFO *info;
	UINT len;
	if (!GetFileVersionInfoW(path.c_str(), 0, size, data.data()) || !VerQueryValueW(data.data(), L"\\", (void **)&info, &len) || len < sizeof(*info))
		return false;
	v.n[0] = HIWORD(info->dwFileVersionMS);
	v.n[1] = LOWORD(info->dwFileVersionMS);
	v.n[2] = HIWORD(info->dwFileVersionLS);
	return true;
}
static const Version& mine()
{
	static const Version v = [] { Version v; fileVersion(exePath(), v); return v; }();
	return v;
}

static std::string sha256(const std::vector<u8>& in)
{
	static const u32 K[64] {
		0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
		0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
		0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
		0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
	u32 h[8] { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
	std::vector<u8> d(in);
	d.push_back(0x80);
	while (d.size() % 64 != 56)
		d.push_back(0);
	for (int i = 7; i >= 0; i--)
		d.push_back((u8)(((u64)in.size() * 8) >> (i * 8)));
	auto ror = [](u32 x, int n) { return (x >> n) | (x << (32 - n)); };
	for (size_t p = 0; p < d.size(); p += 64)
	{
		u32 w[64], v[8];
		for (int i = 0; i < 16; i++)
			w[i] = (u32)d[p + i * 4] << 24 | d[p + i * 4 + 1] << 16 | d[p + i * 4 + 2] << 8 | d[p + i * 4 + 3];
		for (int i = 16; i < 64; i++)
			w[i] = w[i - 16] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] + (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ (w[i - 2] >> 10));
		memcpy(v, h, sizeof(v));
		for (int i = 0; i < 64; i++)
		{
			const u32 a = v[7] + (ror(v[4], 6) ^ ror(v[4], 11) ^ ror(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
			const u32 b = (ror(v[0], 2) ^ ror(v[0], 13) ^ ror(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
			memmove(v + 1, v, 7 * sizeof(u32));
			v[4] += a;
			v[0] = a + b;
		}
		for (int i = 0; i < 8; i++)
			h[i] += v[i];
	}
	char s[65];
	for (int i = 0; i < 8; i++)
		snprintf(s + i * 8, 9, "%08x", h[i]);
	return s;
}

static bool download(const std::string& url, std::vector<u8>& out, bool progress)
{
	bool ok = false;
	HINTERNET net = InternetOpenA("WildRidersArcade4K", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
	if (net == nullptr)
		return false;
	DWORD timeout = 20000;
	InternetSetOptionA(net, INTERNET_OPTION_CONNECT_TIMEOUT, &timeout, sizeof(timeout));
	InternetSetOptionA(net, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof(timeout));
	// a redirection from https to http is refused by default
	const DWORD flags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_COOKIES | INTERNET_FLAG_NO_UI
			| (url.rfind("https:", 0) == 0 ? INTERNET_FLAG_SECURE : 0);
	HINTERNET req = InternetOpenUrlA(net, url.c_str(), nullptr, 0, flags, 0);
	if (req != nullptr)
	{
		DWORD status = 0, size = sizeof(status);
		HttpQueryInfoA(req, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &status, &size, nullptr);
		if (status == 200)
		{
			out.clear();
			std::vector<u8> buf(65536);
			DWORD n;
			while (true)
			{
				if (!InternetReadFile(req, buf.data(), (DWORD)buf.size(), &n))
					break;
				if (n == 0) {
					ok = true;
					break;
				}
				out.insert(out.end(), buf.begin(), buf.begin() + n);
				if (progress)
					st.received = out.size();
				if (out.size() > MAX_FILE)
					break;
			}
		}
		else
			WARN_LOG(COMMON, "Update: status %d", (int)status);
		InternetCloseHandle(req);
	}
	else
		WARN_LOG(COMMON, "Update: no connection, error %d", (int)GetLastError());
	InternetCloseHandle(net);
	return ok;
}

static void fail(const char *f, const char *e)
{
	std::lock_guard<std::mutex> _(st.mutex);
	st.errorF = f;
	st.errorE = e;
	st.phase = Phase::Failed;
}

static void checkThread()
{
	std::vector<u8> data;
	if (!download(WH_UPDATE_API, data, false)) {
		fail("Impossible de joindre GitHub. Vérifie ta connexion et réessaie.", "GitHub can't be reached. Check your connection and try again.");
		return;
	}
	try {
		const auto j = nlohmann::json::parse(data.begin(), data.end());
		Version v;
		const std::string tag = j.at("tag_name").get<std::string>();
		const size_t digit = tag.find_first_of("0123456789");
		if (digit == tag.npos || sscanf(tag.c_str() + digit, "%d.%d.%d", &v.n[0], &v.n[1], &v.n[2]) < 1)
			throw std::runtime_error("tag");
		if (!(mine() < v)) {
			st.phase = Phase::UpToDate;
			return;
		}
		auto endsWith = [](const std::string& s, const char *e) { const size_t n = strlen(e); return s.size() > n && _stricmp(s.c_str() + s.size() - n, e) == 0; };
		for (const char *ext : { ".zip", ".exe" })
			for (const auto& a : j.at("assets"))
			{
				const std::string url = a.at("browser_download_url").get<std::string>();
				const std::string digest = a.contains("digest") && a["digest"].is_string() ? a["digest"].get<std::string>() : "";
				// only this project's own files, with their fingerprint
				if (!endsWith(url, ext) || url.rfind(WH_UPDATE_FILES, 0) != 0 || digest.rfind("sha256:", 0) != 0)
					continue;
				std::lock_guard<std::mutex> _(st.mutex);
				st.url = url;
				st.sha256 = digest.substr(7);
				st.total = a.at("size").get<size_t>();
				st.latest = v;
				st.phase = Phase::Available;
				return;
			}
		// published, but its file is not there yet
		st.phase = Phase::UpToDate;
	} catch (const std::exception& e) {
		WARN_LOG(COMMON, "Update: unexpected answer: %s", e.what());
		fail("Réponse de GitHub illisible. Réessaie plus tard.", "GitHub's answer can't be read. Try again later.");
	}
}

// The program inside the archive
static bool extract(const std::vector<u8>& data, std::vector<u8>& exe)
{
	if (data.size() > 2 && data[0] == 'M' && data[1] == 'Z') {
		exe = data;
		return true;
	}
	zip_error_t error;
	zip_error_init(&error);
	zip_source_t *source = zip_source_buffer_create(data.data(), data.size(), 0, &error);
	if (source == nullptr)
		return false;
	zip_t *zip = zip_open_from_source(source, ZIP_RDONLY, &error);
	if (zip == nullptr) {
		zip_source_free(source);
		return false;
	}
	bool ok = false;
	for (zip_int64_t i = 0; i < zip_get_num_entries(zip, 0) && !ok; i++)
	{
		zip_stat_t s;
		if (zip_stat_index(zip, i, 0, &s) != 0 || s.size > MAX_FILE)
			continue;
		const std::string name = s.name;
		if (name.size() < 4 || _stricmp(name.c_str() + name.size() - 4, ".exe") != 0)
			continue;
		zip_file_t *f = zip_fopen_index(zip, i, 0);
		if (f == nullptr)
			continue;
		exe.resize((size_t)s.size);
		size_t got = 0;
		zip_int64_t n;
		while (got < exe.size() && (n = zip_fread(f, exe.data() + got, exe.size() - got)) > 0)
			got += (size_t)n;
		// closing also reports a wrong checksum
		ok = zip_fclose(f) == 0 && got == exe.size() && got > 2 && exe[0] == 'M' && exe[1] == 'Z';
	}
	zip_discard(zip);
	return ok;
}

static void installThread()
{
	std::string url, sum;
	{
		std::lock_guard<std::mutex> _(st.mutex);
		url = st.url;
		sum = st.sha256;
	}
	std::vector<u8> data, exe;
	if (!download(url, data, true)) {
		fail("Téléchargement interrompu. Rien n'a changé : tu peux réessayer.", "The download was interrupted. Nothing was changed: you can try again.");
		return;
	}
	if (_stricmp(sha256(data).c_str(), sum.c_str()) != 0 || !extract(data, exe)) {
		fail("Fichier téléchargé abîmé. Rien n'a changé : tu peux réessayer.", "The downloaded file is damaged. Nothing was changed: you can try again.");
		return;
	}
	const std::wstring path = exePath() + L".new";
	HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	DWORD written = 0;
	const bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, exe.data(), (DWORD)exe.size(), &written, nullptr) && written == exe.size() && FlushFileBuffers(h);
	if (h != INVALID_HANDLE_VALUE)
		CloseHandle(h);
	if (!ok)
	{
		DeleteFileW(path.c_str());
		fail("Écriture impossible : disque plein ou dossier protégé ? Rien n'a changé.", "Can't write the file: disk full or protected folder? Nothing was changed.");
		return;
	}
	Version v;
	if (!fileVersion(path, v) || !(mine() < v))
	{
		DeleteFileW(path.c_str());
		fail("Le fichier publié n'est pas plus récent que le tien. Rien n'a changé.", "The published file is not newer than yours. Nothing was changed.");
		return;
	}
	st.phase = Phase::Ready;
}

// The running program can be renamed, not overwritten
static bool swap()
{
	const std::wstring exe = exePath(), fresh = exe + L".new", old = exe + L".old";
	DeleteFileW(old.c_str());
	if (!MoveFileExW(exe.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING))
		return false;
	if (MoveFileExW(fresh.c_str(), exe.c_str(), MOVEFILE_WRITE_THROUGH))
		return true;
	MoveFileExW(old.c_str(), exe.c_str(), MOVEFILE_REPLACE_EXISTING);
	return false;
}

bool available() { return host.updates; }
Phase phase() { return st.phase; }
std::string current() { return mine().str(); }
std::string latest()
{
	std::lock_guard<std::mutex> _(st.mutex);
	return st.latest.str();
}
float progress()
{
	const size_t total = st.total;
	return total == 0 ? 0.f : std::min(1.f, (float)st.received / total);
}
void check(bool asked)
{
	const Phase p = st.phase;
	if (p == Phase::Checking || p == Phase::Downloading || p == Phase::Ready || p == Phase::Restarting)
		return;
	st.tell = asked;
	st.phase = Phase::Checking;
	std::thread(checkThread).detach();
}
void install()
{
	if (st.phase != Phase::Available)
		return;
	st.received = 0;
	st.tell = true;
	st.phase = Phase::Downloading;
	std::thread(installThread).detach();
}

// From the launcher only: a game in progress is never interrupted
void tick(double now)
{
	static double started = -1;
	static int cleaning;
	static bool updated;
	if (!available())
		return;
	if (started < 0)
	{
		started = now;
		const std::wstring exe = exePath();
		DeleteFileW((exe + L".new").c_str());	// left by an interrupted update
		updated = GetFileAttributesW((exe + L".old").c_str()) != INVALID_FILE_ATTRIBUTES;
		if (opt.updates)
			check(false);
	}
	// This version works: the previous one can go
	if (updated && now - started > 1 + cleaning * 2)
	{
		if (cleaning == 0)
			say(std::string(tr("Mise à jour réussie : version ", "Update done: version ")) + current()
				+ tr(". Ta ROM, ta sauvegarde et tes réglages sont toujours là.", ". Your ROM, save and settings are still here."), false, 9);
		if (DeleteFileW((exePath() + L".old").c_str()) || ++cleaning > 10)
			updated = false;
	}
	switch (st.phase.load())
	{
	case Phase::UpToDate:
		if (st.tell.exchange(false))
			say(std::string(tr("Tu as la dernière version : ", "You have the latest version: ")) + current() + ".");
		break;
	case Phase::Failed:
		{
			std::string s;
			{
				std::lock_guard<std::mutex> _(st.mutex);
				s = tr(st.errorF, st.errorE);
			}
			if (st.tell.exchange(false))
				say(s, true, 9);
			// what was found stays on offer
			st.phase = st.url.empty() ? Phase::Idle : Phase::Available;
		}
		break;
	case Phase::Ready:
		if (swap())
		{
			st.phase = Phase::Restarting;
			restart = true;
			dc_exit();
		}
		else
		{
			DeleteFileW((exePath() + L".new").c_str());
			fail("Dossier protégé : déplace le dossier du jeu, par exemple sur le Bureau, et réessaie. Rien n'a changé.", "Protected folder: move the game's folder, to the Desktop for example, and try again. Nothing was changed.");
			st.tell = true;
		}
		break;
	default:
		break;
	}
}

// At the very end, once everything is saved and closed
void finish()
{
	if (!restart)
		return;
	const std::wstring& path = exePath();
	std::wstring cmd = L"\"" + path + L"\"";
	const std::wstring dir = path.substr(0, path.find_last_of(L"\\/"));
	STARTUPINFOW si {};
	si.cb = sizeof(si);
	PROCESS_INFORMATION pi {};
	if (CreateProcessW(path.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi))
	{
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
	}
}
#else
bool available() { return false; }
Phase phase() { return Phase::Idle; }
std::string current() { return {}; }
std::string latest() { return {}; }
float progress() { return 0; }
void check(bool) {}
void install() {}
void tick(double) {}
void finish() {}
#endif
}
