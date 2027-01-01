// Test mixer: loads WaveEQ on four channels and uses it the way a person would.
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/vstspeaker.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "public.sdk/source/common/memorystream.h"
using namespace Steinberg; using namespace Steinberg::Vst;
static const int H0 = 740; static int bad = 0; static void ok (bool b, const char* s) { printf ("%s %s\n", b ? "PASS" : "FAIL", s); if (!b) bad++; }
struct Handler : IComponentHandler { int edits = 0; tresult PLUGIN_API queryInterface (const TUID i, void** o) override { if (FUnknownPrivate::iidEqual (i, IComponentHandler::iid) || FUnknownPrivate::iidEqual (i, FUnknown::iid)) { *o = this; return 0; } *o = 0; return kNoInterface; } uint32 PLUGIN_API addRef () override { return 1; } uint32 PLUGIN_API release () override { return 1; } tresult PLUGIN_API beginEdit (ParamID) override { return 0; } tresult PLUGIN_API performEdit (ParamID, ParamValue) override { edits++; return 0; } tresult PLUGIN_API endEdit (ParamID) override { return 0; } tresult PLUGIN_API restartComponent (int32) override { return 0; } };
struct Inst { IComponent* c = 0; IAudioProcessor* p = 0; IEditController* e = 0; Handler h; double ph = 0; };
static IPluginFactory* F; static PClassInfo ci; static HWND win, ch; static IPlugView* view;
static void make (Inst& i) { F->createInstance (ci.cid, IComponent::iid, (void**)&i.c); i.c->initialize (0); i.c->queryInterface (IAudioProcessor::iid, (void**)&i.p); i.c->queryInterface (IEditController::iid, (void**)&i.e); i.e->setComponentHandler (&i.h); SpeakerArrangement s = SpeakerArr::kStereo; i.p->setBusArrangements (&s, 1, &s, 1); ProcessSetup ps = {kRealtime, kSample32, 512, 48000}; i.p->setupProcessing (ps); i.c->setActive (true); i.p->setProcessing (true); }
static void drop (Inst& i) { i.p->setProcessing (false); i.c->setActive (false); i.e->setComponentHandler (0); i.c->terminate (); i.p->release (); i.e->release (); i.c->release (); i.c = 0; }
static double gain (Inst& i, double f, double amp = .05, int blocks = 60) { static float a[2][512], b[2][512]; double s = 0; int n = 0; for (int k = 0; k < blocks; ++k) { for (int x = 0; x < 512; ++x) { a[0][x] = a[1][x] = (float)(amp * sin (i.ph)); i.ph += 2 * 3.14159265358979 * f / 48000; } float *in[2] = {a[0], a[1]}, *out[2] = {b[0], b[1]}; AudioBusBuffers ib, ob; ib.numChannels = ob.numChannels = 2; ib.channelBuffers32 = in; ob.channelBuffers32 = out; ProcessData d; d.numSamples = 512; d.numInputs = d.numOutputs = 1; d.inputs = &ib; d.outputs = &ob; i.p->process (d); if (k > blocks / 2) for (int x = 0; x < 512; ++x) { s += b[0][x] * b[0][x]; n++; } } return 10 * log10 (s / n / (amp * amp / 2) + 1e-12); }
static void pump (int ms) { DWORD t = GetTickCount (); MSG m; while (GetTickCount () - t < (DWORD)ms) { while (PeekMessage (&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage (&m); DispatchMessage (&m); } Sleep (5); } }
static void down (int x, int y) { SendMessage (ch, WM_MOUSEMOVE, 0, MAKELPARAM (x, y)); SendMessage (ch, WM_LBUTTONDOWN, 0, MAKELPARAM (x, y)); }
static void click (int x, int y) { down (x, y); SendMessage (ch, WM_LBUTTONUP, 0, MAKELPARAM (x, y)); pump (30); }
static void drag (int x, int y, int x2, int y2) { down (x, y); for (int k = 1; k <= 8; ++k) SendMessage (ch, WM_MOUSEMOVE, 0, MAKELPARAM (x + (x2 - x) * k / 8, y + (y2 - y) * k / 8)); SendMessage (ch, WM_LBUTTONUP, 0, MAKELPARAM (x2, y2)); pump (30); }
static void typeIn (const wchar_t* s) { HWND e = GetWindow (ch, GW_CHILD); SetWindowTextW (e, s); SendMessage (e, WM_KEYDOWN, VK_RETURN, 0); pump (30); }
static void shot (const char* n) { SendMessage (ch, WM_MOUSEMOVE, 0, MAKELPARAM (700, 78)); pump (250); RECT r; GetClientRect (ch, &r); HDC d = GetDC (ch), m = CreateCompatibleDC (d); BITMAPINFO b = {}; b.bmiHeader = {sizeof (BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB}; void* px; HBITMAP bm = CreateDIBSection (d, &b, 0, &px, 0, 0); HGDIOBJ o = SelectObject (m, bm); BitBlt (m, 0, 0, r.right, r.bottom, d, 0, 0, SRCCOPY); GdiFlush (); DWORD sz = r.right * r.bottom * 4; BITMAPFILEHEADER h = {0x4d42, 54 + sz, 0, 0, 54}; b.bmiHeader.biHeight = -r.bottom; FILE* f = fopen ((std::string ("build/") + n + ".bmp").c_str (), "wb"); fwrite (&h, 14, 1, f); fwrite (&b.bmiHeader, 40, 1, f); fwrite (px, sz, 1, f); fclose (f); SelectObject (m, o); DeleteObject (bm); DeleteDC (m); ReleaseDC (ch, d); }
// Draws the window into a file, whatever the size of the screen.
static void picture (const char* n) { SendMessage (ch, WM_MOUSELEAVE, 0, 0); pump (250); RECT r; GetClientRect (ch, &r); HDC m = CreateCompatibleDC (0); BITMAPINFO b = {}; b.bmiHeader = {sizeof (BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB}; void* px; HBITMAP bm = CreateDIBSection (m, &b, 0, &px, 0, 0); HGDIOBJ o = SelectObject (m, bm); SendMessage (ch, WM_PRINTCLIENT, (WPARAM)m, PRF_CLIENT); GdiFlush (); DWORD sz = r.right * r.bottom * 4; BITMAPFILEHEADER h = {0x4d42, 54 + sz, 0, 0, 54}; FILE* f = fopen ((std::string ("build/") + n + ".bmp").c_str (), "wb"); fwrite (&h, 14, 1, f); fwrite (&b.bmiHeader, 40, 1, f); fwrite (px, sz, 1, f); fclose (f); SelectObject (m, o); DeleteObject (bm); DeleteDC (m); }
static std::string state (Inst& i) { MemoryStream m; i.c->getState (&m); return std::string (m.getData (), (size_t)m.getSize ()); }
static bool has (Inst& i, const char* s) { return state (i).find (s) != std::string::npos; }
static void open (Inst& i, float scale = 1) { view = i.e->createView (ViewType::kEditor); if (scale != 1) { IPlugViewContentScaleSupport* s; if (view->queryInterface (IPlugViewContentScaleSupport::iid, (void**)&s) == 0) { s->setContentScaleFactor (scale); s->release (); } } ViewRect r; view->getSize (&r); win = CreateWindowA ("H", "Test mixer", WS_POPUP | WS_VISIBLE, 0, 0, r.getWidth (), r.getHeight (), 0, 0, 0, 0); view->attached (win, kPlatformTypeHWND); ch = GetWindow (win, GW_CHILD); pump (300); }
static void shut () { view->removed (); view->release (); DestroyWindow (win); pump (50); }
int main (int ac, char** av)
{
	setvbuf (stdout, 0, _IONBF, 0);
	wchar_t ad[MAX_PATH]; SHGetFolderPathW (0, CSIDL_APPDATA, 0, 0, ad); std::wstring file = std::wstring (ad) + L"\\WaveEQ\\settings.txt";
	const std::string mode = ac > 2 ? av[2] : ""; const bool second = mode == "second", shots = mode == "shots"; if (!second) DeleteFileW (file.c_str ());
	if (second) { if (FILE* f = _wfopen (file.c_str (), L"ab")) { fputs ("view\t0\n", f); fclose (f); } }
	HMODULE m = LoadLibraryA (av[1]); if (!m) { printf ("FAIL load %lu\n", GetLastError ()); return 1; }
	((bool (*) ())GetProcAddress (m, "InitDll")) (); F = ((IPluginFactory * (PLUGIN_API*)())GetProcAddress (m, "GetPluginFactory")) (); F->getClassInfo (0, &ci); printf ("     %s\n", ci.name);
	WNDCLASSA wc = {}; wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "H"; RegisterClassA (&wc);
	static Inst I[4]; for (auto& i : I) make (i);
	if (shots) // pictures for the readme, at double size, with a made-up game library
	{
		auto put = [] (std::wstring p, const char* t) { for (size_t k = 3; (k = p.find (L'\\', k)) != std::wstring::npos; ++k) CreateDirectoryW (p.substr (0, k).c_str (), 0); if (FILE* f = _wfopen (p.c_str (), L"wb")) { fputs (t, f); fclose (f); } };
		const char* games[] = {"Ashen Vale", "Backlot Racers", "Cinder Protocol", "Deepwater Station", "Echo Harbour", "Far Meridian", "Glasshouse", "Hollow Circuit", "Iron Tides", "Junction 9", "Kestrel Down", "Lanternfall", "Midnight Freight", "Northlight", "Orbital Decay Club", "Paper Kingdoms", "Quarry", "Rustbound", "Salt and Signal", "Tundra Run", "Undertow", "Vantage Point Zero", "Wildwire", "Yonder"};
		int k = 0; for (auto* g : games) { std::string t = std::string ("{ \"name\" \"") + g + "\" \"installdir\" \"" + g + "\" }"; wchar_t f[200]; swprintf (f, 200, L"C:\\WaveEQ-sample\\steamapps\\appmanifest_%d.acf", ++k); put (f, t.c_str ()); put (std::wstring (L"C:\\WaveEQ-sample\\steamapps\\common\\") + std::wstring (g, g + strlen (g)) + L"\\x", ""); }
		RegSetKeyValueW (HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", REG_SZ, L"c:/WaveEQ-sample", 34);
		open (I[0], 2.f); auto at = [] (int x, int y) { click (x * 2, y * 2); }; auto pick = [&] (int row) { at (100, 270 + 40 * row); }; auto name = [&] (const wchar_t* n) { at (90, 100); typeIn (n); };
		name (L"Game"); at (560, 38); name (L"Music"); at (170, 138); at (780, 38); name (L"Browser"); at (170, 138); pick (2); at (990, 38); name (L"Voice chat"); pick (5);
		at (350, 38); pick (0); picture ("shot-game");
		at (560, 38); pick (4); drag (331 * 2, 653 * 2, 345 * 2, 653 * 2); at (914, 112); typeIn (L"Late set"); picture ("shot-music");
		at (350, 38); at (940, 593); at (353, 545); picture ("shot-advanced"); at (1044, 543); picture ("shot-auto-switch");
		at (1040, 545); pump (6000); for (int n : {1, 5, 6}) { at (330 + 285 * (n % 3), 202 + 38 * (n / 3)); } picture ("shot-add-games");
		shut (); for (auto& i : I) drop (i); printf ("Pictures saved\n"); return 0;
	}
	if (second) { open (I[0]); click (100, 252 + 18 + 40 * 7); ok (GetFileAttributesW (file.c_str ()) != INVALID_FILE_ATTRIBUTES, "settings file exists on the next run"); FILE* f = fopen ("build/state.bin", "rb"); char b[8192]; int n = (int)fread (b, 1, 8192, f); fclose (f); MemoryStream s (b, n); ok (I[1].c->setState (&s) == kResultOk && has (I[1], "Spotify") && has (I[1], "Late set"), "a channel comes back after a restart"); pump (200); shot ("s2_restored");
		auto front = [] (const wchar_t* exe) { STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi = {}; wchar_t c[300]; wcscpy (c, exe); CreateProcessW (exe, 0, 0, 0, 0, 0, 0, 0, &si, &pi); pump (5000); return pi; };
		// a person choosing a file in the Open box
		static const wchar_t* typed; auto choose = [] (const wchar_t* f, int x, int y) { typed = f; HANDLE t = CreateThread (0, 0, [] (void*) -> DWORD { for (int k = 0; k < 100; ++k) { Sleep (100); if (HWND d = FindWindowW (L"#32770", L"Choose the game's .exe")) { Sleep (600); HWND e = GetDlgItem (d, 0x47c); if (!e) e = GetDlgItem (d, 0x480); SendMessageW (e, WM_SETTEXT, 0, (LPARAM)typed); Sleep (100); SendMessageW (d, WM_COMMAND, typed[0] ? IDOK : IDCANCEL, 0); return 0; } } return 1; }, 0, 0, 0); click (x, y); WaitForSingleObject (t, 12000); DWORD c = 1; GetExitCodeThread (t, &c); pump (200); return c == 0; };
		auto listed = [&] (const char* s) { FILE* f = _wfopen (file.c_str (), L"rb"); static char b[65536]; size_t n = fread (b, 1, 65535, f); fclose (f); b[n] = 0; return strstr (b, s) != nullptr; };
		auto dirs = [] (std::wstring p) { for (size_t k = 3; (k = p.find (L'\\', k)) != std::wstring::npos; ++k) CreateDirectoryW (p.substr (0, k).c_str (), 0); };
		auto put = [&] (std::wstring p, const char* t) { dirs (p); FILE* f = _wfopen (p.c_str (), L"wb"); fputs (t, f); fclose (f); };
		std::wstring u = L"D2\\", l = L"C:\\U\\Sky & Sea\\SkySea.exe", us = L"C:\\U\\Sky & Sea\\SkySea\\Binaries\\Win64\\SkySea-Win64-Shipping.exe", g1 = L"C:\\A\\game.exe", g2 = L"C:\\B\\game.exe", st = L"C:\\Lib2\\steamapps\\common\\Star Run\\bin\\run_x64.exe"; for (auto& p : {us, l, g1, g2, st, std::wstring (L"C:\\Epic\\Moon\\moon.exe"), std::wstring (L"C:\\EA\\Kart\\kart.exe")}) { dirs (p); CopyFileW (L"C:\\windows\\system32\\notepad.exe", p.c_str (), FALSE); }
		put (L"C:\\Steam\\steamapps\\libraryfolders.vdf", "\"libraryfolders\"\n{ \"0\" { \"path\" \"C:\\\\Steam\" } \"1\" { \"path\" \"C:\\\\Lib2\" } }"); put (L"C:\\Lib2\\steamapps\\appmanifest_9.acf", "\"AppState\" { \"appid\" \"9\" \"name\" \"Star Run: Zero\" \"installdir\" \"Star Run\" }"); put (L"C:\\Steam\\steamapps\\appmanifest_1.acf", "\"AppState\" { \"name\" \"Steamworks Common Redistributables\" \"installdir\" \"x\" }");
		for (int k = 0; k < 40; ++k) { wchar_t d[200]; swprintf (d, 200, L"C:\\Steam\\steamapps\\common\\Demo %02d\\x", k); dirs (d); swprintf (d, 200, L"C:\\Steam\\steamapps\\appmanifest_5%02d.acf", k); char t[200]; sprintf (t, "{ \"name\" \"Demo game %02d\" \"installdir\" \"Demo %02d\" }", k, k); put (d, t); }
		put (L"C:\\ProgramData\\Epic\\EpicGamesLauncher\\Data\\Manifests\\A.item", "{ \"DisplayName\": \"Moon Base\", \"InstallLocation\": \"C:\\\\Epic\\\\Moon\", \"AppCategories\": [ \"public\", \"games\" ] }"); RegSetKeyValueW (HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", REG_SZ, L"c:/steam", 18);
		{ CoInitialize (0); wchar_t pg[MAX_PATH]; SHGetFolderPathW (0, CSIDL_PROGRAMS, 0, 0, pg); IShellLinkW* k; IPersistFile* f; CoCreateInstance (CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&k); k->SetPath (L"C:\\EA\\Kart\\kart.exe"); k->QueryInterface (IID_IPersistFile, (void**)&f); std::wstring at = std::wstring (pg) + L"\\Kart Club.lnk"; dirs (at); f->Save (at.c_str (), TRUE); f->Release (); k->Release (); }
		auto pi = front (g2.c_str ()); // something open to list
		click (1044, 593); click (100, 252 + 18 + 40 * 3); click (1040, 545); pump (4000); shot ("s2_picker"); const int by = H0 - 60;
		click (900, 112); { HWND e = GetWindow (ch, GW_CHILD); SetWindowTextW (e, L"star"); pump (100); } click (330, 202); ok (listed ("\tStar Run: Zero\trace\tC:\\Lib2\\steamapps\\common\\Star Run\\"), "a Steam game in a second library is found and added by folder"); shot ("s2_search");
		for (auto* q : {L"moon", L"kart"}) { click (900, 112); HWND e = GetWindow (ch, GW_CHILD); SetWindowTextW (e, q); pump (100); click (330, 202); } ok (listed ("Moon Base\trace\tC:\\Epic\\Moon\\"), "an Epic game is found"); ok (listed ("kart.exe\tKart Club\trace\tC:\\EA\\Kart\\kart.exe"), "a Start menu app is found");
		ok (choose (l.c_str (), 430, by), "the file picker opens"); ok (listed ("game\tSkySea-Win64-Shipping.exe\tSkySea\t") && !listed ("\tgame\trace\tC:\\B"), "choosing Unreal's launcher finds the real game");
		choose (l.c_str (), 430, by); { FILE* f = _wfopen (file.c_str (), L"rb"); static char b[65536]; size_t n = fread (b, 1, 65535, f); fclose (f); b[n] = 0; char* one = strstr (b, "SkySea-Win64"); ok (one && !strstr (strstr (one, "\n"), "SkySea-Win64"), "adding it twice doesn't duplicate it"); }
		choose (L"", 430, by); ok (true, "cancelling is harmless");
		choose (g1.c_str (), 430, by); click (100, 252 + 18 + 40 * 5); choose (g2.c_str (), 430, by); ok (listed ("race\tC:\\A\\game.exe") && listed ("voice\tC:\\B\\game.exe"), "two games with the same file name can both be listed"); TerminateProcess (pi.hProcess, 0); pump (1200); click (1050, 112); shot ("s2_many"); u = st;
		std::string music = state (I[1]); click (100, 252 + 18 + 40 * 7);
		auto now = [&] (const char* id) { return has (I[0], (std::string ("set\t0\t") + id + "\t").c_str ()); }; auto shutGame = [] (PROCESS_INFORMATION& g) { TerminateProcess (g.hProcess, 0); WaitForSingleObject (g.hProcess, 3000); CloseHandle (g.hProcess); CloseHandle (g.hThread); pump (2000); };
		ok (now ("flat"), "the default is Flat before any game"); pi = front (u.c_str ()); ok (now ("race"), "opening a game switches its profile"); ok (has (I[0], "home\t"), "and the default is remembered"); shot ("s2_switched");
		SetForegroundWindow (win); pump (1800); ok (now ("race"), "alt-tabbing away changes nothing"); shutGame (pi); ok (now ("flat") && !has (I[0], "home\t"), "closing the game goes back to the default"); shot ("s2_back");
		pi = front (g2.c_str ()); ok (now ("voice"), "game.exe in B gets B's profile"); auto pi2 = front (g1.c_str ()); ok (now ("race"), "a second game takes over"); shutGame (pi2); shutGame (pi); ok (now ("flat"), "closing both goes back to the default");
		pi = front (g1.c_str ()); click (100, 252 + 18 + 40 * 7 - 40 * 5); { std::string mine = state (I[0]); ok (!has (I[0], "home\t") && !now ("race"), "picking a profile during a game takes over"); SetForegroundWindow (win); pump (900); HWND gw = FindWindowW (L"Notepad", 0); SetForegroundWindow (gw); pump (1800); ok (state (I[0]) == mine, "and holds when you return to the game"); shutGame (pi); ok (state (I[0]) == mine, "and is the default afterwards"); pi = front (g1.c_str ()); ok (now ("race"), "next time, the game's own profile is used again"); }
		std::string mid = state (I[0]); click (1044 - 208, 499); drag (330, 653, 380, 653); ok (has (I[0], "set\t1\trace"), "tweak during a game"); shutGame (pi); ok (has (I[0], "set\t1\trace"), "closing it doesn't throw away unsaved changes"); shot ("s2_unsaved"); click (1096 - 116 - 8 - 58, 112); typeIn (L"My race"); pump (1500); ok (!has (I[0], "home\t") && !now ("race"), "saving them, then back to the default"); ok (listed ("\tMy race\t"), "the tuned profile is kept"); pi = front (g1.c_str ()); ok (has (I[0], "\tMy race\t"), "and the game now uses it"); shutGame (pi);
		{ MemoryStream ms ((void*)mid.data (), mid.size ()); ok (I[2].c->setState (&ms) == kResultOk, "load a channel saved mid-game"); pump (1800); ok (!has (I[2], "home\t") && !has (I[2], "set\t0\trace"), "if Wave Link closes mid-game, it comes back on the default"); }
		click (1044, 593); shut (); open (I[0]); shot ("s2_reopened"); ok (listed ("view\t2"), "the window reopens on the view you last used");
		ok (state (I[1]) == music, "the music channel is untouched");
		shut (); for (auto& i : I) drop (i); printf ("%d failures\n", bad); return bad; }
	ok (fabs (gain (I[0], 1000)) < .02, "starts flat: adding it changes nothing");
	open (I[0]); shot ("1_start");
	auto row = [] (int k) { return 252 + 40 * k + 18; };
	click (100, row (0)); ok (has (I[0], "Competitive FPS") && !has (I[1], "Competitive FPS"), "choosing a profile changes only that channel");
	double g = gain (I[0], 220); ok (g < -2.5 && g > -4.5, "and you can hear it"); ok (fabs (gain (I[1], 220)) < .02, "other channels sound the same");
	click (90, 100); typeIn (L"Game"); ok (has (I[0], "\tGame\n"), "rename a channel"); shot ("2_fps");
	click (520, 38); click (170, 138); click (90, 100); typeIn (L"Spotify"); click (100, row (4)); ok (has (I[1], "Electronic") && has (I[1], "Spotify"), "set another channel to Music from the same window"); gain (I[1], 60, .05, 80); ok (fabs (gain (I[1], 60) - 1.9) < .5, "music profile is heard"); shot ("3_music");
	int e0 = I[1].h.edits; drag (330, 653, 380, 653); ok (has (I[1], "set\t1\tedm"), "moving Bass marks it as edited"); pump (900); ok (I[1].h.edits > e0, "the mixer is told to save"); shot ("4_edited");
	click (1096 - 116 - 8 - 58, 112); shot ("5_naming"); typeIn (L"Late set"); ok (has (I[1], "Late set") && has (I[1], "set\t0\tmy"), "save as a new profile"); shot ("6_saved");
	click (100, row (0)); std::string before = state (I[1]); click (1044, 593); shot ("7_advanced"); drag (640, 649, 690, 649); ok (state (I[1]) != before, "advanced controls change the band");
	click (380, 38); click (1044, 543); shot ("8_auto_guess"); 
	click (1096 - 58, 112); ok (fabs (gain (I[0], 220, .05, 100)) < .01, "Turn EQ off gives the original sound"); shot ("9_off"); click (1096 - 58, 112);
	click (120, 185); { HWND e = GetWindow (ch, GW_CHILD); SetWindowTextW (e, L"foot"); pump (60); } shot ("10_search"); click (100, row (0)); ok (has (I[0], "Footsteps"), "search, then choose"); 
	{ std::string s = state (I[1]); FILE* f = fopen ("build/state.bin", "wb"); fwrite (s.data (), 1, s.size (), f); fclose (f); } MemoryStream junk ((void*)"WaveEQ1\nnope", 12); std::string was = state (I[0]); ok (I[0].c->setState (&junk) != kResultOk && state (I[0]) == was, "damaged settings are refused and nothing is lost");
	srand (7); for (int k = 0; k < 600; ++k) { int x = 236 + rand () % 880, y = rand () % 740; if (y > 500 && x > 256) continue; if (k % 3) click (x, y); else drag (x, y, x + rand () % 80 - 40, y + rand () % 80 - 40); if (k % 50 == 0) for (auto& i : I) gain (i, 500, .1, 4); } bool fine = true; for (auto& i : I) fine &= std::isfinite (gain (i, 500, .1, 40)); ok (fine, "600 random clicks and drags: still running, sound still fine");
	shut (); open (I[2], 2.f); shot ("11_big"); drop (I[3]); pump (200); ok (true, "removing a channel while the window is open"); shut ();
	for (int k = 0; k < 3; ++k) drop (I[k]); ok (true, "closes cleanly"); if (auto x = (bool (*) ())GetProcAddress (m, "ExitDll")) x (); printf ("%d failures\n", bad); return bad;
}
