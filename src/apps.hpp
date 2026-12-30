// WaveEQ: finds installed games and apps. Licensed under AGPL-3.0 (see LICENSE.md).
// Reads the lists that Steam, Epic, GOG, Ubisoft and Xbox keep on this PC, then Start menu and desktop shortcuts.
#pragma once
#include "shared.hpp"
#include <objbase.h>

namespace weq
{
struct App
{
	std::wstring name, path, from; // a path ending in a backslash means everything inside that folder
	int group = 0;                 // 0 open now, 1 installed games, 2 other apps
};
inline std::vector<App> gApps; // guarded by gLock
inline std::atomic<bool> gScanning {false};

inline std::wstring slashed (std::wstring s) { for (auto& c : s) if (c == L'/') c = L'\\'; while (!s.empty () && s.back () == L'\\') s.pop_back (); return s.empty () ? s : s + L'\\'; }
inline bool exists (const std::wstring& p) { return GetFileAttributesW (p.c_str ()) != INVALID_FILE_ATTRIBUTES; }

// The text after "key" in Steam's and Epic's files, starting at `at`. Moves `at` past it.
inline std::wstring value (const std::wstring& t, const wchar_t* key, size_t& at)
{
	const std::wstring k = L"\"" + std::wstring (key) + L"\"";
	size_t p = t.find (k, at); if (p == std::wstring::npos) { at = p; return L""; }
	p = t.find (L'"', p + k.size ()); if (p == std::wstring::npos) { at = p; return L""; }
	std::wstring r;
	for (++p; p < t.size () && t[p] != L'"'; ++p)
	{
		if (t[p] != L'\\' || p + 1 >= t.size ()) { r += t[p]; continue; }
		if (t[++p] == L'u' && p + 4 < t.size ()) { r += (wchar_t)wcstoul (t.substr (p + 1, 4).c_str (), nullptr, 16); p += 4; } else r += t[p];
	}
	at = p; return r;
}
inline std::wstring value (const std::wstring& t, const wchar_t* key) { size_t at = 0; return value (t, key, at); }
inline std::wstring readText (const std::wstring& p) { std::string s; return readFile (p, s) ? wide (s) : L""; }
inline std::wstring reg (HKEY root, const std::wstring& key, const wchar_t* name)
{
	wchar_t b[1024] = {}; DWORD n = sizeof b;
	return RegGetValueW (root, key.c_str (), name, RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY, nullptr, b, &n) == ERROR_SUCCESS ? b : L"";
}
template <class F> void eachKey (const wchar_t* key, F f)
{
	HKEY h; if (RegOpenKeyExW (HKEY_LOCAL_MACHINE, key, 0, KEY_READ | KEY_WOW64_32KEY, &h) != ERROR_SUCCESS) return;
	wchar_t n[256]; for (DWORD i = 0, z = 256; RegEnumKeyExW (h, i, n, &z, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; ++i, z = 256) f (std::wstring (key) + L"\\" + n);
	RegCloseKey (h);
}
template <class F> void eachFile (const std::wstring& pattern, F f)
{
	WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW (pattern.c_str (), &d); if (h == INVALID_HANDLE_VALUE) return;
	do if (d.cFileName[0] != L'.') f (std::wstring (d.cFileName), (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0); while (FindNextFileW (h, &d));
	FindClose (h);
}
inline bool contains (std::wstring s, const wchar_t* part) { for (auto& c : s) c = towlower (c); return s.find (part) != std::wstring::npos; }
inline std::wstring steamDir () { auto s = slashed (reg (HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath")); return s.empty () ? slashed (reg (HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath")) : s; }

inline std::vector<App> findApps ()
{
	std::vector<App> v;
	auto game = [&] (std::wstring name, std::wstring dir, const wchar_t* from) {
		dir = slashed (dir); name = clean (name, 40);
		if (name.empty () || dir.size () < 6 || std::count (dir.begin (), dir.end (), L'\\') < 2 || !exists (dir)) return; // never a whole drive
		for (auto& a : v) if (same (a.path, dir)) return;
		v.push_back ({name, dir, from, 1});
	};
	if (const std::wstring steam = steamDir (); !steam.empty ())
	{
		std::vector<std::wstring> libs {steam}; const std::wstring t = readText (steam + L"steamapps\\libraryfolders.vdf");
		for (size_t at = 0; at != std::wstring::npos;) if (auto p = slashed (value (t, L"path", at)); !p.empty () && std::none_of (libs.begin (), libs.end (), [&] (auto& x) { return same (x, p); })) libs.push_back (p);
		for (auto& l : libs)
			eachFile (l + L"steamapps\\appmanifest_*.acf", [&] (const std::wstring& f, bool) {
				const std::wstring m = readText (l + L"steamapps\\" + f), n = value (m, L"name"), d = value (m, L"installdir");
				if (d.empty () || contains (n, L"redistributable") || contains (n, L"steam linux runtime") || n.rfind (L"Proton ", 0) == 0) return;
				game (n, l + L"steamapps\\common\\" + d, L"Steam");
			});
	}
	wchar_t* pd = nullptr;
	if (SHGetKnownFolderPath (FOLDERID_ProgramData, 0, nullptr, &pd) == S_OK)
	{
		const std::wstring d = std::wstring (pd) + L"\\Epic\\EpicGamesLauncher\\Data\\Manifests\\";
		eachFile (d + L"*.item", [&] (const std::wstring& f, bool) { const std::wstring m = readText (d + f); if (m.find (L"\"games\"") != std::wstring::npos) game (value (m, L"DisplayName"), value (m, L"InstallLocation"), L"Epic"); });
	}
	CoTaskMemFree (pd);
	eachKey (L"SOFTWARE\\GOG.com\\Games", [&] (const std::wstring& k) { game (reg (HKEY_LOCAL_MACHINE, k, L"gameName"), reg (HKEY_LOCAL_MACHINE, k, L"path"), L"GOG"); });
	eachKey (L"SOFTWARE\\Ubisoft\\Launcher\\Installs", [&] (const std::wstring& k) { auto d = slashed (reg (HKEY_LOCAL_MACHINE, k, L"InstallDir")); if (!d.empty ()) game (fileOf (d.substr (0, d.size () - 1)), d, L"Ubisoft"); });
	for (wchar_t c = L'A'; c <= L'Z'; ++c)
	{
		const std::wstring r = std::wstring (1, c) + L":\\"; if (GetDriveTypeW (r.c_str ()) != DRIVE_FIXED) continue;
		eachFile (r + L"XboxGames\\*", [&] (const std::wstring& n, bool dir) { if (dir && !same (n, L"GameSave")) game (n, r + L"XboxGames\\" + n, L"Xbox"); });
	}
	// shortcuts cover everything else, such as EA, Rockstar and Battle.net games
	IShellLinkW* link = nullptr; IPersistFile* file = nullptr;
	if (SUCCEEDED (CoCreateInstance (CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&link)) && SUCCEEDED (link->QueryInterface (IID_IPersistFile, (void**)&file)))
	{
		std::function<void (std::wstring, int)> walk = [&] (std::wstring dir, int deep) {
			eachFile (dir + L"\\*", [&] (const std::wstring& n, bool isDir) {
				if (isDir) { if (deep < 3) walk (dir + L"\\" + n, deep + 1); return; }
				if (n.size () < 5 || !same (n.substr (n.size () - 4), L".lnk") || v.size () > 1500) return;
				wchar_t p[1024] = {}; if (FAILED (file->Load ((dir + L"\\" + n).c_str (), STGM_READ)) || link->GetPath (p, 1024, nullptr, 0) != S_OK) return;
				const std::wstring e = p, name = clean (n.substr (0, n.size () - 4), 40);
				if (e.size () < 5 || !same (e.substr (e.size () - 4), L".exe") || !ordinary (fileOf (e))) return;
				for (auto* bad : {L"uninstall", L"readme", L"documentation", L"website", L"release notes"}) if (contains (name, bad)) return;
				if (contains (e, L"\\windows\\") || contains (fileOf (e), L"unins") || contains (e, L"\\installer\\")) return;
				for (auto& a : v) if (same (a.path, e) || (a.group == 1 && contains (e, [&] { std::wstring l = a.path; for (auto& c : l) c = towlower (c); return l; } ().c_str ()))) return;
				v.push_back ({name, e, L"App", 2});
			});
		};
		for (auto* id : {&FOLDERID_Programs, &FOLDERID_CommonPrograms, &FOLDERID_Desktop, &FOLDERID_PublicDesktop}) { wchar_t* p = nullptr; if (SHGetKnownFolderPath (*id, 0, nullptr, &p) == S_OK) walk (p, 0); CoTaskMemFree (p); }
	}
	if (file) file->Release ();
	if (link) link->Release ();
	std::stable_sort (v.begin (), v.end (), [] (const App& a, const App& b) { return a.group != b.group ? a.group < b.group : _wcsicmp (a.name.c_str (), b.name.c_str ()) < 0; });
	return v;
}
// Looks in the background, so a slow disk never holds up the mixer.
inline void scanApps ()
{
	if (gScanning.exchange (true)) return;
	HMODULE self = nullptr; GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&scanApps, &self); // stays loaded until the search ends
	HANDLE h = CreateThread (nullptr, 0, [] (void* m) -> DWORD {
		{
			const bool com = SUCCEEDED (CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED));
			auto v = findApps ();
			{ Lock g (gLock); gApps = std::move (v); }
			if (com) CoUninitialize ();
			gScanning = false; ++gUi;
		}
		FreeLibraryAndExitThread ((HMODULE)m, 0);
	}, self, 0, nullptr);
	if (h) CloseHandle (h); else { gScanning = false; if (self) FreeLibrary (self); }
}
// Apps with a window right now. One that belongs to an installed game is shown as that game.
inline std::vector<App> openApps ()
{
	std::vector<std::wstring> p; std::vector<App> v;
	EnumWindows ([] (HWND w, LPARAM a) -> BOOL { auto& l = *(std::vector<std::wstring>*)a; DWORD pid = 0; if (IsWindowVisible (w) && GetWindowTextLengthW (w) > 0 && GetWindowThreadProcessId (w, &pid)) if (auto e = pathOf (pid); ordinary (fileOf (e))) l.push_back (e); return l.size () < 200; }, (LPARAM)&p);
	Lock g (gLock);
	for (auto& r : gRecent) if (exists (r)) p.push_back (r);
	for (auto& e : p)
	{
		App a {L"", e, L"", 0};
		for (auto& x : gApps) if (x.group == 1 ? !_wcsnicmp (x.path.c_str (), e.c_str (), x.path.size ()) : same (x.path, e)) { a = x; a.group = 0; break; }
		if (a.name.empty ()) a.name = gameName (e);
		if (std::none_of (v.begin (), v.end (), [&] (auto& x) { return same (x.path, a.path); })) v.push_back (a);
	}
	return v;
}
}
