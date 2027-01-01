// WaveEQ: settings shared by every copy in the mixer. Licensed under AGPL-3.0 (see LICENSE.md).
#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <commdlg.h>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include "profiles.hpp"
#define WEQ_VERSION "0.3.1"

namespace weq
{
struct Live // one channel's settings
{
	int kind = kGames;
	bool off = false, autoOn = true;
	std::wstring name;
	Profile cur[2];
	bool edited[2] = {false, false};
	// While a listed game is open the channel is "away" on that game's profile, and `home` is the default you picked.
	bool away = false;
	Profile home;
	std::wstring game, gamePath, holdPath;
	DWORD gamePid = 0, holdPid = 0; // hold: you picked something else during this game, so leave it alone
	const Profile& base () const { return away ? home : cur[kGames]; }
	Profile& now () { return cur[kind]; }
	const Profile& now () const { return cur[kind]; }
};
struct Inst
{
	std::mutex m;
	Live v;
	std::atomic<unsigned> rev {1};
	std::atomic<int> blocks {0}, saves {0}, loads {0}, rate {0};
	int number = 0;
};
using InstP = std::shared_ptr<Inst>;
struct Rule // a game: matched by its folder (path ends in a backslash), its full path, or just its file name
{
	std::wstring exe, label, id, path;
	bool operator== (const Rule& o) const { return exe == o.exe && path == o.path; }
};

inline std::atomic<unsigned> gUi {1}; // goes up whenever a window should redraw
inline std::recursive_mutex gLock;
inline std::vector<InstP> gInsts;
inline std::vector<Profile> gUser;
inline std::set<std::wstring> gFavs;
inline std::vector<Rule> gRules;
inline std::vector<std::wstring> gRecent; // full paths
inline std::wstring gFront, gFrontPath, gNews;
inline int gNumber = 0, gTab = 0; // gTab: the view you last used
inline bool gLoaded = false;
using Lock = std::lock_guard<std::recursive_mutex>;

inline std::string utf8 (const std::wstring& s)
{
	int n = WideCharToMultiByte (CP_UTF8, 0, s.data (), (int)s.size (), nullptr, 0, nullptr, nullptr);
	std::string r (n, 0); WideCharToMultiByte (CP_UTF8, 0, s.data (), (int)s.size (), r.data (), n, nullptr, nullptr); return r;
}
inline std::wstring wide (const std::string& s)
{
	int n = MultiByteToWideChar (CP_UTF8, 0, s.data (), (int)s.size (), nullptr, 0);
	std::wstring r (n, 0); MultiByteToWideChar (CP_UTF8, 0, s.data (), (int)s.size (), r.data (), n); return r;
}
inline bool same (const std::wstring& a, const std::wstring& b) { return !_wcsicmp (a.c_str (), b.c_str ()); }

inline Live look (const InstP& i) { std::lock_guard<std::mutex> g (i->m); return i->v; }
template <class F> void change (const InstP& i, F f) { { std::lock_guard<std::mutex> g (i->m); f (i->v); ++i->rev; } ++gUi; }
inline void copySound (Profile& d, const Live& l) // no memory is allocated here
{
	const Profile& s = l.now ();
	d.kind = s.kind;
	if (l.off) { d.bands.clear (); d.bass = d.voice = d.treble = d.foot = d.harsh = d.boom = 0; return; }
	d.bands.assign (s.bands.begin (), s.bands.end ());
	d.bass = s.bass; d.voice = s.voice; d.treble = s.treble; d.foot = s.foot; d.harsh = s.harsh; d.boom = s.boom;
}
inline std::vector<Profile> allProfiles ()
{
	static const auto f = factory ();
	Lock g (gLock);
	auto v = gUser; v.insert (v.end (), f.begin (), f.end ()); return v;
}
inline bool find (const std::wstring& id, Profile& out)
{
	for (auto& p : allProfiles ()) if (p.id == id) { out = p; return true; }
	return false;
}
inline void put (const InstP& i, const Profile& p) { change (i, [&] (Live& l) { l.cur[p.kind] = p; l.edited[p.kind] = false; l.off = false; }); }
inline void use (const InstP& i, const Profile& p) // your own choice: it becomes the channel's default
{
	change (i, [&] (Live& l) {
		l.cur[p.kind] = p; l.edited[p.kind] = false; l.off = false;
		if (p.kind == kGames && l.away) { l.away = false; l.holdPath = l.gamePath; l.holdPid = l.gamePid; l.gamePid = 0; }
	});
}

// ---- a channel's state, kept by the mixer
inline std::wstring stateText (const Live& l)
{
	std::wstring s = L"WaveEQ1\nch\t" + std::to_wstring (l.kind) + L"\t" + std::to_wstring (l.off) + L"\t" + std::to_wstring (l.autoOn) + L"\t" + clean (l.name, 24);
	for (int k = 0; k < 2; ++k) s += L"\nset\t" + std::to_wstring (l.edited[k]) + L"\t" + toText (l.cur[k]);
	if (l.away) s += L"\nhome\t" + clean (l.game, 40) + L"\t" + toText (l.home);
	return s;
}
inline bool readState (const std::wstring& t, Live& l)
{
	auto lines = split (t, L'\n');
	if (lines.size () < 4 || lines[0] != L"WaveEQ1") return false;
	Live n;
	auto c = split (lines[1], L'\t');
	if (c.size () < 5) return false;
	n.kind = c[1] == L"1"; n.off = c[2] == L"1"; n.autoOn = c[3] == L"1"; n.name = clean (c[4], 24);
	for (int k = 0; k < 2; ++k)
	{
		auto f = split (lines[2 + k], L'\t');
		if (f.size () < 2 || !fromFields (f, 2, n.cur[k])) return false;
		n.cur[k].kind = k; n.edited[k] = f[1] == L"1";
	}
	if (lines.size () > 4)
		if (auto f = split (lines[4], L'\t'); f[0] == L"home" && f.size () > 2 && fromFields (f, 2, n.home) && n.home.kind == kGames) { n.away = true; n.game = clean (f[1], 40); }
	l = n;
	return true;
}

// ---- your profiles, favourites and games, kept in one file
inline std::wstring folder ()
{
	wchar_t* p = nullptr; std::wstring r;
	if (SHGetKnownFolderPath (FOLDERID_RoamingAppData, 0, nullptr, &p) == S_OK) r = std::wstring (p) + L"\\WaveEQ";
	CoTaskMemFree (p);
	return r;
}
inline bool readFile (const std::wstring& path, std::string& out)
{
	HANDLE h = CreateFileW (path.c_str (), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) return false;
	LARGE_INTEGER z {}; DWORD n = 0; bool ok = GetFileSizeEx (h, &z) && z.QuadPart < (1 << 20);
	if (ok) { out.assign ((size_t)z.QuadPart, 0); ok = ReadFile (h, out.data (), (DWORD)out.size (), &n, nullptr) && n == out.size (); }
	CloseHandle (h); return ok;
}
inline bool writeFile (const std::wstring& path, const std::string& s) // the old file stays until the new one is complete
{
	const std::wstring tmp = path + L".new";
	HANDLE h = CreateFileW (tmp.c_str (), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) return false;
	DWORD n = 0; bool ok = WriteFile (h, s.data (), (DWORD)s.size (), &n, nullptr) && n == s.size () && FlushFileBuffers (h);
	CloseHandle (h);
	return ok && MoveFileExW (tmp.c_str (), path.c_str (), MOVEFILE_REPLACE_EXISTING);
}
inline bool saveShared ()
{
	Lock g (gLock);
	std::wstring s = L"WaveEQ settings 1\n";
	s += L"view\t" + std::to_wstring (gTab) + L"\n";
	for (auto& f : gFavs) s += L"fav\t" + f + L"\n";
	for (auto& r : gRules) s += L"game\t" + clean (r.exe, 100) + L"\t" + clean (r.label, 60) + L"\t" + r.id + L"\t" + clean (r.path, 500) + L"\n";
	for (auto& p : gUser) s += L"profile\t" + toText (p) + L"\n";
	auto d = folder (); if (d.empty ()) return false;
	CreateDirectoryW (d.c_str (), nullptr);
	return writeFile (d + L"\\settings.txt", utf8 (s));
}
inline void loadShared ()
{
	Lock g (gLock);
	if (gLoaded) return;
	gLoaded = true;
	std::string t;
	if (readFile (folder () + L"\\settings.txt", t) && t.rfind ("WaveEQ settings 1", 0) == 0)
	{
		for (auto& line : split (wide (t), L'\n'))
		{
			auto f = split (line, L'\t'); Profile p;
			if (f[0] == L"view" && f.size () == 2) gTab = (int)lim ((double)wcstol (f[1].c_str (), nullptr, 10), 0, 2);
			if (f[0] == L"fav" && f.size () == 2) gFavs.insert (f[1]);
			if (f[0] == L"game" && f.size () >= 4) gRules.push_back ({f[1], f[2], f[3], f.size () > 4 ? f[4] : L""});
			if (f[0] == L"profile" && fromFields (f, 1, p) && p.user ()) gUser.push_back (p);
		}
		return;
	}
	gFavs = {L"fps", L"world", L"night", L"warm", L"edm"};
	gRules = {{L"cs2.exe", L"Counter-Strike 2", L"fps"}, {L"GTA5.exe", L"GTA V", L"world"}, {L"GTA5_Enhanced.exe", L"GTA V Enhanced", L"world"},
	          {L"ForzaHorizon5.exe", L"Forza Horizon 5", L"race"}, {L"Cyberpunk2077.exe", L"Cyberpunk 2077", L"cinema"}, {L"WellDweller.exe", L"Well Dweller", L"cinema"}};
}

// ---- copies in the mixer
inline InstP addInst ()
{
	loadShared ();
	auto i = std::make_shared<Inst> ();
	Lock g (gLock);
	i->number = ++gNumber;
	i->v.name = L"Channel " + std::to_wstring (i->number);
	find (L"flat", i->v.cur[0]); find (L"mflat", i->v.cur[1]);
	gInsts.push_back (i); ++gUi;
	return i;
}
inline void removeInst (const InstP& i) { Lock g (gLock); gInsts.erase (std::remove (gInsts.begin (), gInsts.end (), i), gInsts.end ()); ++gUi; }
inline std::vector<InstP> insts () { Lock g (gLock); return gInsts; }

// ---- which app is in front
inline std::wstring pathOf (DWORD pid)
{
	std::wstring r;
	if (HANDLE h = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid))
	{
		wchar_t b[1024]; DWORD n = 1024;
		if (QueryFullProcessImageNameW (h, 0, b, &n)) r.assign (b, n);
		CloseHandle (h);
	}
	return r;
}
inline std::wstring fileOf (const std::wstring& path) { auto p = path.find_last_of (L"\\/"); return p == std::wstring::npos ? path : path.substr (p + 1); }
inline std::wstring dirOf (const std::wstring& path) { auto p = path.find_last_of (L"\\/"); return p == std::wstring::npos ? L"" : path.substr (0, p); }
inline std::wstring exeOf (DWORD pid) { return fileOf (pathOf (pid)); }

// Unreal games start through a small launcher. The window belongs to a second program deeper in the folder.
inline std::wstring realGame (const std::wstring& path)
{
	std::vector<std::wstring> found; WIN32_FIND_DATAW d;
	const std::wstring dir = dirOf (path), stem = fileOf (path).substr (0, fileOf (path).find_last_of (L'.'));
	HANDLE h = FindFirstFileW ((dir + L"\\*").c_str (), &d);
	if (h == INVALID_HANDLE_VALUE) return path;
	do
	{
		if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || d.cFileName[0] == L'.' || same (d.cFileName, L"Engine")) continue;
		for (auto* sub : {L"\\Binaries\\Win64\\", L"\\Binaries\\WinGDK\\"})
		{
			const std::wstring in = dir + L"\\" + d.cFileName + sub; WIN32_FIND_DATAW e;
			HANDLE k = FindFirstFileW ((in + L"*-Shipping.exe").c_str (), &e);
			if (k == INVALID_HANDLE_VALUE) continue;
			do { found.push_back (in + e.cFileName); if (same (d.cFileName, stem)) { FindClose (k); FindClose (h); return found.back (); } } while (FindNextFileW (k, &e) && found.size () < 20);
			FindClose (k);
		}
	} while (FindNextFileW (h, &d));
	FindClose (h);
	return found.size () == 1 ? found[0] : path; // several and no clear match: keep what was chosen
}
// A readable name: the Steam folder, then the name inside the file, then the file name.
inline std::wstring gameName (const std::wstring& path)
{
	auto parts = split (path, L'\\');
	for (size_t i = 0; i + 2 < parts.size (); ++i) if (same (parts[i], L"steamapps") && same (parts[i + 1], L"common") && i + 3 < parts.size ()) return clean (parts[i + 2], 40);
	DWORD z = 0; const DWORD n = GetFileVersionInfoSizeW (path.c_str (), &z);
	if (n > 0 && n < 1 << 20)
	{
		std::vector<char> v (n); struct { WORD l, c; }* t = nullptr; UINT u = 0;
		if (GetFileVersionInfoW (path.c_str (), 0, n, v.data ()) && VerQueryValueW (v.data (), L"\\VarFileInfo\\Translation", (void**)&t, &u) && u >= 4)
		{
			wchar_t q[80]; swprintf (q, 80, L"\\StringFileInfo\\%04x%04x\\ProductName", t->l, t->c); wchar_t* s = nullptr;
			if (VerQueryValueW (v.data (), q, (void**)&s, &u) && u > 1) { std::wstring r = clean (std::wstring (s, wcsnlen (s, u)), 40); while (!r.empty () && r.back () == L' ') r.pop_back (); if (r.size () > 1 && !same (r, L"BootstrapPackagedGame") && !same (r, L"UnrealGame")) return r; }
		}
	}
	const std::wstring f = fileOf (path); return clean (f.substr (0, f.find_last_of (L'.')), 40);
}
inline bool ordinary (const std::wstring& e)
{
	for (auto* x : {L"", L"explorer.exe", L"SearchHost.exe", L"StartMenuExperienceHost.exe", L"ShellExperienceHost.exe", L"ShellHost.exe", L"LockApp.exe", L"ApplicationFrameHost.exe", L"TextInputHost.exe", L"SystemSettings.exe"}) if (same (e, x)) return false;
	return !same (e, exeOf (GetCurrentProcessId ()));
}
inline const Rule* ruleFor (const std::wstring& path) // call with gLock held
{
	for (auto& r : gRules) if (!r.path.empty () && same (r.path, path)) return &r;
	const Rule* in = nullptr; // the closest folder wins
	for (auto& r : gRules) if (!r.path.empty () && r.path.back () == L'\\' && !_wcsnicmp (r.path.c_str (), path.c_str (), r.path.size ()) && (!in || r.path.size () > in->path.size ())) in = &r;
	if (in) return in;
	for (auto& r : gRules) if (r.path.empty () && same (r.exe, fileOf (path))) return &r;
	// a game that moved, for example to another drive, still counts unless the name is shared
	const Rule* one = nullptr; int n = 0;
	for (auto& r : gRules) if (!r.exe.empty () && !r.path.empty () && same (r.exe, fileOf (path)) && GetFileAttributesW (r.path.c_str ()) == INVALID_FILE_ATTRIBUTES) { one = &r; ++n; }
	return n == 1 ? one : nullptr;
}
inline bool running (const std::wstring& path, DWORD pid)
{
	if (!pid) return false;
	HANDLE h = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
	if (!h) return GetLastError () == ERROR_ACCESS_DENIED;
	DWORD code = 0; const bool live = GetExitCodeProcess (h, &code) && code == STILL_ACTIVE;
	CloseHandle (h);
	return live && same (pathOf (pid), path); // Windows reuses numbers, so check it's still the same program
}
// Gives a game's channels its profile. Each one remembers its default, to go back to when the game closes.
inline void applyRule (const std::wstring& path, DWORD pid)
{
	Lock g (gLock);
	auto* found = ruleFor (path); if (!found) return;
	const Rule r = *found;
	Profile p; if (!find (r.id, p) || p.kind != kGames) return;
	std::wstring moved, kept; int n = 0;
	for (auto& i : gInsts)
	{
		const Live l = look (i);
		if (l.kind != kGames || !l.autoOn || (l.holdPid == pid && same (l.holdPath, path))) continue;
		const bool there = l.cur[kGames].id == p.id;
		if (l.away && there && l.gamePid == pid && l.game == r.label) continue;
		if (l.edited[kGames] && !(l.away && there)) { kept = l.name; continue; }
		change (i, [&] (Live& v) { // a channel you turned off stays off
			if (!v.away) v.home = v.cur[kGames];
			if (!there) v.cur[kGames] = p;
			v.away = true; v.game = r.label; v.gamePath = path; v.gamePid = pid; v.holdPid = 0;
		});
		if (!there) { moved = l.name; ++n; }
	}
	if (n) gNews = r.label + L" is in front, so " + (n == 1 ? moved + L" uses " : std::to_wstring (n) + L" channels use ") + p.name + L".";
	else if (!kept.empty ()) gNews = r.label + L" is in front, but " + kept + L" has unsaved changes, so it stayed as it is.";
}
// Sends channels back to their default once their game has closed, left the list, or auto-switch is off.
inline void goHome ()
{
	Lock g (gLock);
	std::wstring back, to, game; int n = 0;
	for (auto& i : gInsts)
	{
		const Live l = look (i);
		if (l.holdPid && !running (l.holdPath, l.holdPid)) change (i, [] (Live& v) { v.holdPid = 0; v.holdPath.clear (); });
		if (!l.away || (l.autoOn && ruleFor (l.gamePath) && running (l.gamePath, l.gamePid))) continue;
		if (l.edited[kGames]) { if (l.gamePid) change (i, [] (Live& v) { v.gamePid = 0; }); continue; } // waits for you to save or undo
		change (i, [] (Live& v) { v.cur[kGames] = v.home; v.away = false; v.gamePid = 0; });
		if (l.cur[kGames].id != l.home.id) { back = l.name; to = l.home.name; game = l.game; ++n; }
	}
	if (n == 1) gNews = back + L" is back to " + to + L" after " + game + L".";
	if (n > 1) gNews = std::to_wstring (n) + L" channels are back to their defaults after " + game + L".";
}
inline std::wstring gGamePath; // the last listed game that was in front
inline DWORD gGamePid = 0;
inline void applyRunning () // after a change to the list or the tick box
{
	Lock g (gLock);
	if (running (gGamePath, gGamePid)) applyRule (gGamePath, gGamePid);
}
inline void watchGames ()
{
	static std::atomic<ULONGLONG> last {0};
	const ULONGLONG t = GetTickCount64 ();
	if (t - last < 700) return;
	last = t;
	static DWORD before = 0;
	DWORD pid = 0;
	if (HWND w = GetForegroundWindow ()) GetWindowThreadProcessId (w, &pid);
	Lock g (gLock);
	if (pid != before)
	{
		before = pid;
		gFrontPath = pid ? pathOf (pid) : L""; gFront = fileOf (gFrontPath); ++gUi;
		if (ordinary (gFront))
		{
			const std::wstring full = gFrontPath;
			gRecent.erase (std::remove_if (gRecent.begin (), gRecent.end (), [&] (auto& x) { return same (x, full); }), gRecent.end ());
			gRecent.insert (gRecent.begin (), full);
			if (gRecent.size () > 8) gRecent.pop_back ();
			if (ruleFor (full)) { gGamePath = full; gGamePid = pid; applyRule (full, pid); }
		}
	}
	goHome ();
}
}
