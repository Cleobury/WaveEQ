// WaveEQ window. Licensed under AGPL-3.0 (see LICENSE.md).
#pragma once
#include "apps.hpp"
#include <objidl.h>
#include <algorithm>
namespace Gdiplus { using std::max; using std::min; }
#include <gdiplus.h>
#include "public.sdk/source/common/pluginview.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace weq
{
namespace gp = Gdiplus;
using namespace Steinberg;

inline const gp::Color kRed (255, 213, 18, 42), kDeep (255, 179, 12, 32), kInk (255, 36, 20, 22), kSoft (255, 107, 76, 79), kPanel (255, 248, 239, 239),
	kLine (255, 236, 213, 214), kEdge (255, 168, 116, 120), kZone1 (255, 253, 244, 244), kZone2 (255, 251, 224, 225), kWhite (255, 255, 255, 255);

class View : public CPluginView, public IPlugViewContentScaleSupport
{
public:
	View (InstP i) : sel (i)
	{
		static std::once_flag once;
		std::call_once (once, [] { static ULONG_PTR t; gp::GdiplusStartupInput in; gp::GdiplusStartup (&t, &in, nullptr); });
		ViewRect r (0, 0, 1120, 740); setRect (r);
		msg = L"Click the pencil to name this channel, so it matches Wave Link.";
	}

	// ---- plugin window plumbing
	tresult PLUGIN_API isPlatformTypeSupported (FIDString t) SMTG_OVERRIDE { return !strcmp (t, kPlatformTypeHWND) ? kResultTrue : kResultFalse; }
	tresult PLUGIN_API canResize () SMTG_OVERRIDE { return kResultTrue; }
	tresult PLUGIN_API checkSizeConstraint (ViewRect* r) SMTG_OVERRIDE
	{
		r->right = std::max (r->right, r->left + (int32)(940 * scale));
		r->bottom = std::max (r->bottom, r->top + (int32)(600 * scale));
		return kResultTrue;
	}
	tresult PLUGIN_API setContentScaleFactor (ScaleFactor f) SMTG_OVERRIDE
	{
		if (f < .5f || f > 4.f) return kResultFalse;
		if (f == scale) return kResultTrue;
		const float k = f / scale; scale = f;
		ViewRect r (0, 0, (int32)(getRect ().getWidth () * k), (int32)(getRect ().getHeight () * k));
		if (plugFrame && wnd) plugFrame->resizeView (this, &r); else setRect (r);
		if (wnd) makeFont ();
		return kResultTrue;
	}
	tresult PLUGIN_API attached (void* parent, FIDString type) SMTG_OVERRIDE
	{
		HINSTANCE inst = (HINSTANCE)&__ImageBase;
		WNDCLASSW c = {}; c.style = CS_DBLCLKS; c.lpfnWndProc = proc; c.hInstance = inst; c.lpszClassName = L"WaveEQView"; c.hCursor = LoadCursor (nullptr, IDC_ARROW);
		RegisterClassW (&c);
		wnd = CreateWindowExW (0, c.lpszClassName, L"WaveEQ", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, getRect ().getWidth (), getRect ().getHeight (), (HWND)parent, nullptr, inst, this);
		if (!wnd) return kResultFalse;
		edit = CreateWindowExW (0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 10, 10, wnd, (HMENU)1, inst, nullptr);
		SetWindowLongPtrW (edit, GWLP_USERDATA, (LONG_PTR)this);
		editProc = (WNDPROC)SetWindowLongPtrW (edit, GWLP_WNDPROC, (LONG_PTR)onEdit);
		SendMessageW (edit, EM_SETLIMITTEXT, 40, 0);
		makeFont ();
		SetTimer (wnd, 1, 120, nullptr);
		return CPluginView::attached (parent, type);
	}
	tresult PLUGIN_API removed () SMTG_OVERRIDE
	{
		if (wnd) { KillTimer (wnd, 1); SetWindowLongPtrW (wnd, GWLP_USERDATA, 0); SetWindowLongPtrW (edit, GWLP_WNDPROC, (LONG_PTR)editProc); DestroyWindow (wnd); wnd = edit = nullptr; }
		if (font) { DeleteObject (font); font = nullptr; }
		return CPluginView::removed ();
	}
	tresult PLUGIN_API onSize (ViewRect* r) SMTG_OVERRIDE
	{
		CPluginView::onSize (r);
		if (wnd) MoveWindow (wnd, 0, 0, r->getWidth (), r->getHeight (), TRUE);
		return kResultTrue;
	}
	OBJ_METHODS (View, CPluginView)
	DEFINE_INTERFACES
		DEF_INTERFACE (IPlugViewContentScaleSupport)
	END_DEFINE_INTERFACES (CPluginView)
	REFCOUNT_METHODS (CPluginView)

private:
	using Fn = std::function<void ()>;
	using Pt = std::function<void (float, float)>;
	struct Hit { gp::RectF r; Fn click; Pt drag; std::function<void (int)> wheel; Fn twice, right; };
	enum Typing { kNone, kSearch, kRename, kSaveAs, kRenameProfile, kRenameGame, kFindApp };

	HWND wnd = nullptr, edit = nullptr;
	WNDPROC editProc = nullptr;
	HFONT font = nullptr;
	float scale = 1;
	InstP sel;
	std::vector<Hit> hits;
	Pt dragging;
	gp::Graphics* G = nullptr;
	float W = 0, H = 0, mx = -1, my = -1, scroll = 0, dx = 0, dy = 0, dg = 0;
	int tab = gTab, band = 0;
	bool onlyFavs = false;
	Typing typing = kNone;
	gp::RectF editAt;
	std::wstring query, msg, target;
	Rule targetGame;
	int gameRow = 0;
	bool picking = false, wasScanning = false;
	float appScroll = 0;
	std::wstring appQuery;
	std::vector<App> open;
	unsigned drawn = 0;
	double undoFrom = 0;

	// ---- drawing helpers, all in unscaled units
	static const wchar_t* family (bool head)
	{
		static const wchar_t* body = [] { for (auto* n : {L"Segoe UI", L"Arial", L"Liberation Sans", L"Tahoma"}) if (gp::FontFamily (n).IsAvailable ()) return n; return L"Microsoft Sans Serif"; } ();
		static const bool bahn = gp::FontFamily (L"Bahnschrift").IsAvailable ();
		return head && bahn ? L"Bahnschrift" : body;
	}
	void text (const std::wstring& s, float x, float y, float w, float size, gp::Color c, bool bold = false, int align = 0, bool head = false)
	{
		gp::FontFamily ff (family (head));
		gp::Font f (&ff, size, bold ? gp::FontStyleBold : gp::FontStyleRegular, gp::UnitPixel);
		gp::StringFormat sf; sf.SetFormatFlags (gp::StringFormatFlagsNoWrap); sf.SetTrimming (gp::StringTrimmingEllipsisCharacter);
		sf.SetAlignment (align == 1 ? gp::StringAlignmentCenter : align == 2 ? gp::StringAlignmentFar : gp::StringAlignmentNear);
		gp::SolidBrush b (c);
		G->DrawString (s.c_str (), -1, &f, gp::RectF (x, y, w, size * 1.6f), &sf, &b);
	}
	float width (const std::wstring& s, float size, bool bold = false, bool head = false)
	{
		gp::FontFamily ff (family (head)); gp::Font f (&ff, size, bold ? gp::FontStyleBold : gp::FontStyleRegular, gp::UnitPixel);
		gp::RectF r; G->MeasureString (s.c_str (), -1, &f, gp::PointF (0, 0), &r); return r.Width;
	}
	void box (float x, float y, float w, float h, float r, gp::Color fill, const gp::Color* edge = nullptr)
	{
		gp::GraphicsPath p; const float d = r * 2;
		p.AddArc (x, y, d, d, 180, 90); p.AddArc (x + w - d, y, d, d, 270, 90); p.AddArc (x + w - d, y + h - d, d, d, 0, 90); p.AddArc (x, y + h - d, d, d, 90, 90); p.CloseFigure ();
		gp::SolidBrush b (fill); G->FillPath (&b, &p);
		if (edge) { gp::Pen pen (*edge, 1); G->DrawPath (&pen, &p); }
	}
	bool over (const gp::RectF& r) const { return !dragging && r.Contains (mx, my); }
	Hit& hit (float x, float y, float w, float h, Fn f = nullptr) { hits.push_back ({gp::RectF (x, y, w, h), f}); return hits.back (); }
	void button (float x, float y, float w, float h, const std::wstring& s, int look, Fn f) // look: 0 outline, 1 red, 2 plain
	{
		const bool o = over (gp::RectF (x, y, w, h));
		if (look == 1) box (x, y, w, h, 5, o ? kDeep : kRed);
		else if (look == 0) box (x, y, w, h, 5, o ? kZone1 : kWhite, &kEdge);
		else if (o) box (x, y, w, h, 5, kZone2);
		text (s, x, y + h / 2 - 9.5f, w, 14, look == 1 ? kWhite : kInk, true, 1);
		hit (x, y, w, h, f);
	}
	void choice (float x, float y, float w, float h, const std::vector<std::wstring>& names, int on, std::function<void (int)> pick, gp::Color back)
	{
		box (x, y, w, h, 5, back);
		const float each = w / names.size ();
		for (int i = 0; i < (int)names.size (); ++i) button (x + each * i, y, each, h, names[i], i == on ? 1 : 2, [=] { pick (i); });
	}
	void star (float cx, float cy, bool on, gp::Color c)
	{
		gp::PointF p[10];
		for (int i = 0; i < 10; ++i) { const float r = i % 2 ? 3.6f : 8.2f, a = -1.5708f + i * .62832f; p[i] = gp::PointF (cx + r * std::cos (a), cy + r * std::sin (a)); }
		if (on) { gp::SolidBrush b (c); G->FillPolygon (&b, p, 10); }
		gp::Pen pen (c, 1.3f); pen.SetLineJoin (gp::LineJoinRound); G->DrawPolygon (&pen, p, 10);
	}
	void icon (int kind, float x, float y, gp::Color c)
	{
		gp::Pen p (c, 1.8f); p.SetStartCap (gp::LineCapRound); p.SetEndCap (gp::LineCapRound); p.SetLineJoin (gp::LineJoinRound);
		if (kind == kMusic) { G->DrawLine (&p, x + 7, y + 16, x + 7, y + 4); G->DrawLine (&p, x + 7, y + 4, x + 18, y + 2); G->DrawLine (&p, x + 18, y + 2, x + 18, y + 14); G->DrawEllipse (&p, x + 1, y + 13, 6.f, 6.f); G->DrawEllipse (&p, x + 12, y + 11, 6.f, 6.f); return; }
		gp::GraphicsPath g; g.AddArc (x, y + 4, 9.f, 13.f, 120, 150); g.AddArc (x + 11, y + 4, 9.f, 13.f, 270, 150); g.AddLine (x + 14, y + 13, x + 6, y + 13); g.CloseFigure (); G->DrawPath (&p, &g);
		G->DrawLine (&p, x + 4, y + 9, x + 8, y + 9); G->DrawLine (&p, x + 6, y + 7, x + 6, y + 11); G->DrawLine (&p, x + 14, y + 9, x + 14.2f, y + 9);
	}
	void pencil (float x, float y, gp::Color c)
	{
		gp::Pen p (c, 1.6f); p.SetLineJoin (gp::LineJoinRound);
		gp::PointF q[] = {{x, y + 14}, {x + 1, y + 10}, {x + 10, y + 1}, {x + 13, y + 4}, {x + 4, y + 13}}; G->DrawPolygon (&p, q, 5);
	}
	void slider (float x, float y, float w, const std::wstring& name, const std::wstring& value, const std::wstring& help, double at, std::function<void (double)> set, Fn reset, std::function<void (int)> step)
	{
		text (name, x - 3, y, w - 50, 14, kInk, true); text (value, x + w - 90, y, 93, 14, kInk, true, 2);
		const float ty = y + 31, tx = x + 8, tw = w - 16; const float k = tx + tw * (float)lim (at, 0, 1);
		box (tx - 3, ty - 3, tw + 6, 6, 3, kLine);
		if (k - tx > 1) box (tx - 3, ty - 3, k - tx + 3, 6, 3, kRed);
		gp::SolidBrush b (kRed), wb (kWhite); G->FillEllipse (&b, k - 9, ty - 9, 18.f, 18.f); G->FillEllipse (&wb, k - 4, ty - 4, 8.f, 8.f);
		if (!help.empty ()) text (help, x - 3, y + 45, w + 6, 12.5f, kSoft);
		auto& h = hit (x, y + 18, w, 26); h.drag = [=] (float px, float) { set (lim ((px - tx) / tw, 0, 1)); }; h.twice = reset; h.wheel = step;
	}

	// ---- actions
	void tell (const std::wstring& s) { msg = s; ++gUi; }
	void tweak (std::function<void (Profile&)> f)
	{
		change (sel, [&] (Live& l) { f (l.now ()); l.edited[l.kind] = true; l.off = false; });
		msg = L"Changed. Save it as a new profile to keep it.";
	}
	static std::wstring db (double v) { wchar_t b[32]; const int t = (int)std::lround (std::fabs (v) * 10); swprintf (b, 32, L"%ls%d%ls%ls dB", v < -.04 ? L"-" : v > .04 ? L"+" : L"", t / 10, t % 10 ? L"." : L"", t % 10 ? std::to_wstring (t % 10).c_str () : L""); return b; }
	static std::wstring hz (double f) { wchar_t b[32]; if (f < 1000) swprintf (b, 32, L"%d Hz", (int)std::lround (f)); else { const int t = (int)std::lround (f / 100); swprintf (b, 32, t % 10 ? L"%d.%d kHz" : L"%d kHz", t / 10, t % 10); } return b; }
	static double half (double v) { return std::round (v * 2) / 2; }
	std::wstring newId () { static int n = 0; return L"my" + std::to_wstring ((unsigned long long)time (nullptr)) + L"-" + std::to_wstring (++n); }
	bool keep () { if (saveShared ()) return true; tell (L"Couldn't save to your WaveEQ settings folder. The change lasts until Wave Link closes."); return false; }

	void type (Typing t, const std::wstring& start)
	{
		typing = t; SetWindowTextW (edit, start.c_str ()); ++gUi; paintNow ();
		ShowWindow (edit, SW_SHOW); SetFocus (edit); SendMessageW (edit, EM_SETSEL, 0, -1);
	}
	void doneTyping (bool ok)
	{
		if (typing == kNone) return;
		const Typing t = typing; typing = kNone;
		wchar_t b[64] = {}; GetWindowTextW (edit, b, 63);
		std::wstring s = clean (b, t == kRename ? 24 : 40);
		while (!s.empty () && s.back () == L' ') s.pop_back ();
		ShowWindow (edit, SW_HIDE); if (GetFocus () == edit) SetFocus (wnd);
		++gUi;
		if (t == kSearch) { if (!ok) query.clear (); return; }
		if (t == kFindApp) { if (!ok) appQuery.clear (); return; }
		if (!ok || s.empty ()) return;
		if (t == kRename) { change (sel, [&] (Live& l) { l.name = s; }); tell (L"Channel renamed to " + s + L"."); }
		if (t == kSaveAs)
		{
			Profile p = look (sel).now (); if (!p.user ()) p.note = L"Based on " + p.name + L".";
			p.id = newId (); p.name = s;
			{ Lock g (gLock); gUser.insert (gUser.begin (), p); gFavs.insert (p.id); }
			const Live was = look (sel); put (sel, p);
			if (was.away && p.kind == kGames) // tuned for a game, so the game keeps it and the default stays yours
			{
				{ Lock g (gLock); for (auto& r : gRules) if (r.label == was.game) r.id = p.id; }
				if (keep ()) tell (L"Saved as " + s + L". " + was.game + L" will use it from now on.");
			}
			else if (keep ()) tell (L"Saved as " + s + L".");
		}
		if (t == kRenameGame) { { Lock g (gLock); for (auto& r : gRules) if (r == targetGame) r.label = s; } if (keep ()) tell (L"Renamed to " + s + L"."); }
		if (t == kRenameProfile)
		{
			{ Lock g (gLock); for (auto& p : gUser) if (p.id == target) p.name = s; }
			for (auto& i : insts ()) change (i, [&] (Live& l) { for (auto& p : l.cur) if (p.id == target) p.name = s; if (l.home.id == target) l.home.name = s; });
			if (keep ()) tell (L"Renamed to " + s + L".");
		}
	}
	void profileMenu (const Profile& p)
	{
		if (!p.user ()) { tell (L"Built-in profiles can't be renamed or deleted. Change one and save it as your own."); return; }
		HMENU m = CreatePopupMenu (); AppendMenuW (m, 0, 1, L"Rename"); AppendMenuW (m, 0, 2, L"Delete");
		const int c = popup (m);
		if (c == 1) { target = p.id; type (kRenameProfile, p.name); }
		if (c == 2 && MessageBoxW (wnd, (L"Delete \"" + p.name + L"\"? This can't be undone.").c_str (), L"WaveEQ", MB_OKCANCEL | MB_ICONWARNING) == IDOK)
		{
			Profile flat; find (p.kind ? L"mflat" : L"flat", flat);
			{ Lock g (gLock); gUser.erase (std::remove_if (gUser.begin (), gUser.end (), [&] (auto& x) { return x.id == p.id; }), gUser.end ()); gFavs.erase (p.id); for (auto& r : gRules) if (r.id == p.id) r.id = L"flat"; }
			for (auto& i : insts ()) if (look (i).away && look (i).home.id == p.id) change (i, [&] (Live& l) { l.home = flat; });
			for (auto& i : insts ()) if (look (i).cur[p.kind].id == p.id) change (i, [&] (Live& l) { l.cur[p.kind] = flat; l.edited[p.kind] = false; });
			if (keep ()) tell (p.name + L" deleted.");
		}
	}
	int popup (HMENU m)
	{
		POINT c; GetCursorPos (&c); const int r = TrackPopupMenu (m, TPM_RETURNCMD | TPM_NONOTIFY, c.x, c.y, 0, wnd, nullptr); DestroyMenu (m); return r;
	}
	std::wstring pickProfile (const std::wstring& now)
	{
		HMENU m = CreatePopupMenu (); std::vector<std::wstring> ids;
		for (auto& p : allProfiles ()) if (p.kind == kGames) { ids.push_back (p.id); AppendMenuW (m, p.id == now ? MF_CHECKED : 0, ids.size (), p.name.c_str ()); }
		const int c = popup (m); return c > 0 ? ids[c - 1] : L"";
	}
	void showPicker () { picking = true; appQuery.clear (); appScroll = 0; scanApps (); wasScanning = true; open = openApps (); ++gUi; }
	static const Rule* listed (const App& a) // call with gLock held
	{
		for (auto& r : gRules) if (!r.path.empty () ? same (r.path, a.path) : same (r.label, a.name) || same (r.exe, fileOf (a.path))) return &r;
		return nullptr;
	}
	void drawPicker (const Live& L)
	{
		const bool busy = gScanning; if (wasScanning && !busy) { wasScanning = false; open = openApps (); }
		const float x = 256, r = W - 24, w = r - x;
		text (L"Add games", x - 5, 86, 300, 29, kInk, true, 0, true); text (L"New ones start with " + L.cur[kGames].name + L". You can change that afterwards.", x - 3, 124, w - 340, 14, kSoft);
		button (r - 90, 94, 90, 36, L"Done", 1, [this] { picking = false; ++gUi; });
		if (typing == kFindApp) field (r - 330, 95, 232, 34);
		else { box (r - 330, 95, 232, 34, 5, kWhite, &kEdge); text (appQuery.empty () ? L"Search games and apps" : appQuery, r - 320, 102, 212, 14, appQuery.empty () ? kSoft : kInk); hit (r - 330, 95, 232, 34, [this] { type (kFindApp, appQuery); }); }

		std::vector<App> all = open; std::vector<std::wstring> have;
		{
			Lock g (gLock);
			for (auto& a : gApps) if (std::none_of (open.begin (), open.end (), [&] (auto& o) { return same (o.path, a.path); })) all.push_back (a);
			for (auto& a : all) if (auto* q = listed (a)) { Profile p; have.push_back (find (q->id, p) ? p.name : L"Added"); } else have.push_back (L"");
		}
		const float y0 = 156, y1 = H - 92, rh = 38, g = 16; const int cols = w > 760 ? 3 : 2; const float cw = (w - g * (cols - 1)) / cols;
		std::wstring find; for (wchar_t c : appQuery) find += towlower (c);
		float y = y0 - appScroll; int any = 0;
		auto wheel = std::make_shared<float> (0.f); auto roll = [=, this] (int d) { appScroll = (float)lim (appScroll - d * 57, 0, *wheel); ++gUi; };
		hit (x, y0, w, y1 - y0).wheel = roll;
		G->SetClip (gp::RectF (x - 4, y0, w + 12, y1 - y0));
		for (int group = 0; group < 3; ++group)
		{
			int k = 0;
			for (size_t n = 0; n < all.size (); ++n)
			{
				const App& a = all[n]; if (a.group != group || (!find.empty () && !contains (a.name, find.c_str ()))) continue;
				if (!k) { text (group == 0 ? L"Open now" : group == 1 ? L"Installed games" : L"Other apps", x - 3, y + 2, w, 15, kInk, true); y += 28; }
				const float ax = x + (k % cols) * (cw + g), ay = y + (k / cols) * rh; ++k; ++any;
				if (ay + rh < y0 || ay > y1) continue;
				const float vy = std::max (ay, y0), vh = std::min (ay + rh - 5, y1) - vy; if (vh < 4) continue;
				const bool done = !have[n].empty (); const gp::RectF rr (ax, vy, cw, vh);
				box (ax, ay, cw, rh - 5, 5, !done && over (rr) ? kZone2 : kPanel);
				const std::wstring tag = done ? have[n] : a.from; const float tw = tag.empty () ? 0 : std::min (width (tag, 13), 110.f);
				if (done) { gp::Pen p (kRed, 2.2f); const float tx = ax + cw - tw - 24; gp::PointF t[] = {{tx, ay + 17}, {tx + 4, ay + 21}, {tx + 11, ay + 12}}; G->DrawLines (&p, t, 3); }
				text (a.name, ax + 8, ay + 7, cw - tw - (done ? 44 : 22), 14, kInk, true); text (tag, ax + cw - tw - 10, ay + 8, tw + 4, 13, kSoft);
				if (done) hit (ax, vy, cw, vh, [=, this] { tell (a.name + L" is already on your list."); }).wheel = roll;
				else hit (ax, vy, cw, vh, [=, this] { putGame (a.path, nullptr, L"", a.name); }).wheel = roll;
			}
			if (k) y += ((k + cols - 1) / cols) * rh + 12;
		}
		G->ResetClip ();
		const float full = y + appScroll - y0; *wheel = std::max (0.f, full - (y1 - y0)); if (appScroll > *wheel) { appScroll = *wheel; ++gUi; }
		if (*wheel > 0) { const float bh = y1 - y0, th = std::max (24.f, bh * bh / full); box (r + 8, y0, 4, bh, 2, kLine); box (r + 8, y0 + (bh - th) * appScroll / *wheel, 4, th, 2, kEdge); }
		if (!any) text (busy ? L"Looking for your games..." : find.empty () ? L"No installed games found. Choose the game's .exe below." : L"Nothing matches that. Choose the game's .exe below.", x - 3, y0 + 6, w, 14, kSoft);
		gp::Pen lp (kLine, 1); G->DrawLine (&lp, x, y1 + 8, r, y1 + 8);
		text (busy && any ? L"Still looking for games..." : L"Not in the list?", x - 3, y1 + 23, 200, 14, kInk); button (x + (busy && any ? 180 : 112), y1 + 15, 124, 34, L"Choose .exe...", 0, [this] { browseGame (nullptr); });
		text (msg, x - 3, H - 30, w, 13.5f, kInk);
	}
	// Opens on the last folder used, or on Steam's games the first time.
	bool browseExe (std::wstring& path)
	{
		static std::wstring dir;
		if (dir.empty ()) if (auto d = steamDir (); !d.empty ()) dir = d + L"steamapps\\common";
		wchar_t b[1024] = {}; OPENFILENAMEW o = {}; o.lStructSize = sizeof o; o.hwndOwner = wnd; o.lpstrTitle = L"Choose the game's .exe"; o.lpstrFilter = L"Programs (*.exe)\0*.exe\0"; o.lpstrFile = b; o.nMaxFile = 1024; o.lpstrInitialDir = dir.empty () ? nullptr : dir.c_str ();
		o.Flags = OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
		if (!GetOpenFileNameW (&o)) return false;
		path = b; dir = dirOf (path); return true;
	}
	void browseGame (const Rule* old)
	{
		const bool swap = old != nullptr; const Rule was = swap ? *old : Rule (); std::wstring f; if (!browseExe (f)) return;
		if (f.size () < 5 || !same (f.substr (f.size () - 4), L".exe")) { tell (L"That isn't a program. Choose the game's .exe file."); return; }
		putGame (realGame (f), swap ? &was : nullptr, f);
	}
	void putGame (const std::wstring& path, const Rule* swap, const std::wstring& chosen = L"", const std::wstring& known = L"")
	{
		const Live v = look (sel); std::wstring name = known.empty () ? gameName (chosen.empty () ? path : chosen) : known;
		Lock g (gLock);
		if (std::any_of (gRules.begin (), gRules.end (), [&] (auto& r) { return same (r.label, name) && !r.path.empty (); })) if (auto d = fileOf (dirOf (path)); d.size () > 0) name = clean (name + L" (" + d + L")", 40);
		for (auto& r : gRules) if (!(swap && r == *swap) && (r.path.empty () ? same (r.exe, fileOf (path)) : same (r.path, path)))
		{
			if (r.path.empty () && !swap) { r.path = path; r.exe = fileOf (path); if (keep ()) tell (r.label + L" was already listed. It now uses the program you chose."); }
			else tell (r.label + L" already uses that program.");
			return;
		}
		const std::wstring extra = !chosen.empty () && !same (chosen, path) ? L" " + fileOf (chosen) + L" only starts the game, so WaveEQ watches " + fileOf (path) + L"." : L"";
		if (swap) { for (auto& r : gRules) if (r == *swap) { r.exe = fileOf (path); r.path = path; } if (keep ()) tell (swap->label + L" now uses " + fileOf (path) + L"." + extra); return; }
		gRules.push_back ({fileOf (path), name, v.cur[kGames].id, path}); gameRow = 9999;
		if (keep ()) tell (name + L" added with " + v.cur[kGames].name + L"." + extra);
	}
	void gameMenu (const Rule& r)
	{
		HMENU m = CreatePopupMenu (); std::wstring t = r.path.empty () ? r.exe : r.path; for (size_t k = 0; (k = t.find (L'&', k)) != std::wstring::npos; k += 2) t.insert (k, L"&");
		AppendMenuW (m, MF_GRAYED, 9, t.c_str ()); AppendMenuW (m, MF_SEPARATOR, 0, nullptr); AppendMenuW (m, 0, 1, L"Rename"); AppendMenuW (m, 0, 2, L"Choose a different .exe...");
		const int c = popup (m);
		if (c == 1) { targetGame = r; type (kRenameGame, r.label); }
		if (c == 2) browseGame (&r);
	}
	bool fileBox (bool save, std::wstring& path)
	{
		wchar_t b[1024] = {}; std::wstring s = path; for (auto& c : s) if (wcschr (L"\\/:*?\"<>|", c)) c = L' '; wcsncpy (b, s.c_str (), 1000);
		OPENFILENAMEW o = {}; o.lStructSize = sizeof o; o.hwndOwner = wnd; o.lpstrFilter = L"WaveEQ profile (*.waveeq)\0*.waveeq\0"; o.lpstrFile = b; o.nMaxFile = 1024; o.lpstrDefExt = L"waveeq";
		o.Flags = OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
		if (!(save ? GetSaveFileNameW (&o) : GetOpenFileNameW (&o))) return false;
		path = b; return true;
	}
	void doExport ()
	{
		const Profile p = look (sel).now (); std::wstring f = p.name; if (!fileBox (true, f)) return;
		tell (writeFile (f, utf8 (L"WaveEQ profile 1\n" + toText (p))) ? p.name + L" exported." : L"Couldn't write that file. Try another folder.");
	}
	void doImport ()
	{
		std::wstring f; if (!fileBox (false, f)) return;
		std::string t; Profile p; auto lines = readFile (f, t) ? split (wide (t), L'\n') : std::vector<std::wstring> {};
		if (lines.size () < 2 || lines[0] != L"WaveEQ profile 1" || !fromFields (split (lines[1], L'\t'), 0, p)) { tell (L"That file isn't a WaveEQ profile."); return; }
		p.id = newId ();
		{ Lock g (gLock); gUser.insert (gUser.begin (), p); gFavs.insert (p.id); }
		change (sel, [&] (Live& l) { l.kind = p.kind; }); use (sel, p); if (keep ()) tell (p.name + L" imported.");
	}
	void copyReport ()
	{
		std::wstring r = L"WaveEQ report, version " + wide (WEQ_VERSION) + L"\r\n";
		for (auto& i : insts ())
		{
			const Live l = look (i); const Profile& p = l.now ();
			r += l.name + L": " + (l.kind ? L"music" : L"games") + L", " + p.name + (l.edited[l.kind] ? L" (edited)" : L"") + (l.off ? L", off" : L"") + L", auto " + (l.autoOn ? L"on" : L"off") +
			     L", " + std::to_wstring (i->rate) + L" Hz, blocks " + std::to_wstring (i->blocks) + L", saved " + std::to_wstring (i->saves) + L", restored " + std::to_wstring (i->loads) + L"\r\n";
		}
		{ Lock g (gLock); r += L"Window " + std::to_wstring (getRect ().getWidth ()) + L" x " + std::to_wstring (getRect ().getHeight ()) + L", your profiles " + std::to_wstring (gUser.size ()) + L", games " + std::to_wstring (gRules.size ()) + L", in front " + gFront + L"\r\n"; }
		bool ok = false;
		if (OpenClipboard (wnd))
		{
			EmptyClipboard (); const size_t n = (r.size () + 1) * sizeof (wchar_t);
			if (HGLOBAL g = GlobalAlloc (GMEM_MOVEABLE, n)) { memcpy (GlobalLock (g), r.c_str (), n); GlobalUnlock (g); ok = SetClipboardData (CF_UNICODETEXT, g) != nullptr; if (!ok) GlobalFree (g); }
			CloseClipboard ();
		}
		tell (ok ? L"Report copied. Paste it into the chat." : L"Couldn't reach the clipboard. Try again.");
	}

	// ---- the window
	void draw ()
	{
		hits.clear ();
		{ Lock g (gLock); if (!gNews.empty ()) { msg = gNews; gNews.clear (); } }
		auto all = insts (); if (all.empty ()) return;
		if (std::find (all.begin (), all.end (), sel) == all.end ()) sel = all.front ();
		const Live L = look (sel);
		gp::SolidBrush white (kWhite); G->FillRectangle (&white, 0.f, 0.f, W, H);
		if (L.kind == kMusic) picking = false;
		drawTop (all); drawSide (L); if (picking) drawPicker (L); else drawMain (L);
	}
	void drawTop (const std::vector<InstP>& all)
	{
		gp::SolidBrush red (kRed); G->FillRectangle (&red, 0.f, 0.f, W, 76.f);
		text (L"WaveEQ", 20, 20, 200, 27, kWhite, true, 0, true);
		const float x0 = 248, n = (float)all.size (), w = std::min (240.f, (W - x0 - 24 - 8 * (n - 1)) / n);
		for (size_t k = 0; k < all.size (); ++k)
		{
			const InstP i = all[k]; const Live l = look (i); const bool on = i == sel; const float x = x0 + k * (w + 8); const gp::RectF r (x, 12, w, 52);
			box (x, 12, w, 52, 6, on ? kWhite : over (r) ? gp::Color (255, 155, 8, 26) : kDeep);
			const gp::Color c = on ? kInk : kWhite; const bool roomy = w > 110;
			if (roomy) icon (l.kind, x + 12, 28, on ? kRed : kWhite);
			const float tx = roomy ? x + 40 : x + 6;
			const bool tag = l.kind == kGames && l.autoOn && w > 150; if (tag) text (L"Auto", x + w - 50, 18, 42, 12.5f, c, false, 2);
			text (l.name, tx, 17, x + w - tx - (tag ? 42 : 4), 14.5f, c, true); text (l.off ? L"EQ off" : l.now ().name + (l.edited[l.kind] ? L", edited" : L""), tx, 38, x + w - tx - 4, 13, c);
			hit (x, 12, w, 52, [=, this] { sel = i; query.clear (); scroll = 0; band = 0; tell (l.name + L" uses " + l.now ().name + L"."); });
		}
		if (all.size () == 1 && W > 860) text (L"Add WaveEQ to another channel and it appears here too.", x0 + w + 20, 28, W - x0 - w - 40, 14, kWhite);
	}
	void drawSide (const Live& L)
	{
		const float w = 232, x = 16, iw = w - 32;
		gp::SolidBrush pb (kPanel); G->FillRectangle (&pb, 0.f, 76.f, w, H - 76);
		if (typing == kRename) field (x, 86, iw, 30);
		else
		{
			const std::wstring s = L"Use " + L.name + L" for"; const float tw = std::min (width (s, 14, true), iw - 30);
			text (s, x, 91, tw + 2, 14, kInk, true); pencil (x + tw + 8, 93, over (gp::RectF (x, 84, tw + 30, 30)) ? kRed : kSoft);
			hit (x, 84, tw + 30, 30, [=, this] { type (kRename, L.name); });
		}
		choice (x, 120, iw, 36, {L"Games", L"Music"}, L.kind, [this] (int k) { change (sel, [&] (Live& l) { l.kind = k; }); query.clear (); scroll = 0; band = 0; if (k && tab == 2) tab = 0; tell (look (sel).name + (k ? L" is set up for music." : L" is set up for games.")); }, kWhite);
		if (typing == kSearch) field (x, 168, iw, 34);
		else
		{
			box (x, 168, iw, 34, 5, kWhite, &kEdge); text (query.empty () ? L"Search profiles" : query, x + 10, 175, iw - 20, 14, query.empty () ? kSoft : kInk);
			hit (x, 168, iw, 34, [this] { type (kSearch, query); });
		}
		choice (x, 210, iw, 34, {L"All", L"Favourites"}, onlyFavs, [this] (int k) { onlyFavs = k; scroll = 0; ++gUi; }, kPanel);

		std::vector<Profile> list; std::set<std::wstring> favs; { Lock g (gLock); favs = gFavs; }
		auto low = [] (std::wstring s) { for (auto& c : s) c = towlower (c); return s; };
		for (auto& p : allProfiles ()) if (p.kind == L.kind && (!onlyFavs || favs.count (p.id)) && low (p.name).find (low (query)) != std::wstring::npos) list.push_back (p);
		const float y0 = 252, y1 = H - 62, rh = 40; const float most = std::max (0.f, list.size () * rh - (y1 - y0)); scroll = std::min (scroll, most);
		hit (0, y0, w, y1 - y0).wheel = [=, this] (int d) { scroll = (float)lim (scroll - d * 40, 0, most); ++gUi; };
		auto wheel = hits.back ().wheel;
		G->SetClip (gp::RectF (0, y0, w, y1 - y0));
		for (size_t k = 0; k < list.size (); ++k)
		{
			const Profile p = list[k]; const float y = y0 + k * rh - scroll; if (y + rh < y0 || y > y1) continue;
			const bool on = p.id == L.now ().id, fav = favs.count (p.id); const float vy = std::max (y, y0), vh = std::min (y + rh - 2, y1) - vy; if (vh < 4) continue;
			if (typing == kRenameProfile && p.id == target) { field (x, y + 3, iw, 32); continue; }
			if (on) box (x, y, iw, rh - 2, 5, kRed); else if (L.kind == kGames && L.away && p.id == L.home.id) box (x, y + .5f, iw, rh - 3, 5, kWhite, &kRed); // your default, waiting else if (over (gp::RectF (x, vy, iw, vh))) box (x, y, iw, rh - 2, 5, kZone2);
			const gp::Color c = on ? kWhite : kInk;
			gp::PointF t[23]; for (int j = 0; j < 23; ++j) t[j] = gp::PointF (x + 10 + j * 1.6f, y + 19 - (float)lim (curveDb (p, 20 * std::pow (1000., j / 22.), false) * .95, -13, 13));
			gp::Pen pen (c, 1.8f); pen.SetLineJoin (gp::LineJoinRound); G->DrawLines (&pen, t, 23);
			text (p.name, x + 49, y + 9, iw - 76, 14, c, true); star (x + iw - 17, y + 19, fav, c);
			auto& h = hit (x, vy, iw - 32, vh, [=, this] { use (sel, p); band = 0; tell (look (sel).name + L" uses " + p.name + L"."); }); h.right = [=, this] { profileMenu (p); }; h.wheel = wheel;
			hit (x + iw - 32, vy, 32, vh, [=, this] { { Lock g (gLock); if (fav) gFavs.erase (p.id); else gFavs.insert (p.id); } ++gUi; keep (); }).wheel = wheel;
		}
		if (list.empty ()) text (query.empty () ? L"Star a profile to keep it here." : L"No profile matches that.", x, y0 + 8, iw, 13.5f, kSoft);
		G->ResetClip ();
		button (x, H - 52, iw / 2 - 4, 36, L"Import", 0, [this] { doImport (); }); button (x + iw / 2 + 4, H - 52, iw / 2 - 4, 36, L"Export", 0, [this] { doExport (); });
	}
	void field (float x, float y, float w, float h) { box (x, y, w, h, 5, kWhite, &kRed); editAt = gp::RectF (x + 9, y + h / 2 - 10, w - 18, 20); }

	void drawMain (const Live& L)
	{
		const Profile& p = L.now (); const float x = 256, r = W - 24, w = r - x; const bool edited = L.edited[L.kind], music = L.kind == kMusic;
		if (music && tab == 2) tab = 0;
		// title row
		float bx = r;
		auto put = [&] (const std::wstring& s, int look, float bw, Fn f) { bx -= bw; button (bx, 94, bw, 36, s, look, f); bx -= 8; };
		put (L.off ? L"EQ is off" : L"Turn EQ off", L.off, 116, [=, this] { const bool o = !L.off; change (sel, [&] (Live& l) { l.off = o; }); tell (o ? L"You are hearing " + L.name + L" with no EQ." : L.name + L" uses " + L.now ().name + L"."); });
		if (typing == kSaveAs) { bx -= 220; field (bx, 95, 220, 34); bx -= 8; text (L"Name it, then press Enter", bx - 200, 103, 196, 13.5f, kSoft, false, 2); bx -= 204; }
		else if (edited)
		{
			put (L"Save as new", 1, 116, [this] { type (kSaveAs, L"My profile"); });
			put (L"Undo changes", 0, 124, [=, this] { Profile q; if (!find (L.now ().id, q)) find (L.kind ? L"mflat" : L"flat", q); weq::put (sel, q); band = 0; tell (L"Changes undone."); });
		}
		text (p.name, x - 5, 86, bx - x, 29, kInk, true, 0, true); text (!music && L.away ? L.game + (L.gamePid ? L" is open. Back to " + L.home.name + L" when it closes." : L" has closed. Save or undo your changes to go back to " + L.home.name + L".") : p.note, x - 3, 124, bx - x, 14, kSoft);

		const float panel = tab == 0 ? 78.f : tab == 1 ? 128.f : 172.f, gy = 154, gb = H - 40 - panel - 56, gh = gb - gy;
		drawGraph (L, x, gy, w, gh);
		// legend and tabs
		const float ly = gb + 10; gp::Pen q (kRed, 4), l (kInk, 2); l.SetDashStyle (gp::DashStyleDash);
		G->DrawLine (&q, x, ly + 17, x + 26, ly + 17); text (L"When it's quiet", x + 32, ly + 7, 140, 13.5f, kInk); G->DrawLine (&l, x + 160, ly + 17, x + 186, ly + 17); text (L"When it gets loud", x + 192, ly + 7, 150, 13.5f, kInk);
		std::vector<std::wstring> tabs = {L"Simple", L"Advanced"}; if (!music) tabs.push_back (L"Auto-switch"); const float tw = tabs.size () * 104.f;
		choice (r - tw, ly, tw, 34, tabs, tab, [this] (int k) { tab = k; { Lock g (gLock); gTab = k; } ++gUi; keep (); }, kPanel);
		const float py = ly + 46;
		if (tab == 0) drawSimple (p, music, x, py, w); else if (tab == 1) drawAdvanced (p, x, py, w); else drawGames (L, x, py, w, panel);
		text (msg, x - 3, H - 30, w - 110, 13.5f, kInk);
		const gp::RectF rr (r - 100, H - 34, 100, 28); text (L"Copy report", r - 100, H - 30, 100, 13, over (rr) ? kRed : kSoft, false, 2); hit (rr.X, rr.Y, rr.Width, rr.Height, [this] { copyReport (); });
	}
	void drawGraph (const Live& L, float x, float y, float w, float h)
	{
		const Profile p = L.now (); const float ph = h - 26, top = 15;
		auto X = [=] (double f) { return x + w * (float)(std::log (f / 20) / std::log (1000.)); };
		auto F = [=] (float px) { return lim (20 * std::pow (1000., (px - x) / w), 20, 20000); };
		auto Y = [=] (double g) { return y + ph / 2 - (float)(g / top) * (ph / 2 - 4); };
		struct Z { double a, b; const wchar_t* n; const gp::Color* c; };
		const Z games[] = {{20, 120, L"Explosions", nullptr}, {120, 400, L"Engines, rumble", &kZone1}, {400, 1500, L"Voices", nullptr}, {1500, 5500, L"Footsteps, reloads", &kZone2}, {5500, 20000, L"Glass, air, hiss", nullptr}};
		const Z song[] = {{20, 60, L"Sub bass", nullptr}, {60, 250, L"Bass, kick", &kZone1}, {250, 1000, L"Warmth", nullptr}, {1000, 4500, L"Vocals, guitars", &kZone2}, {4500, 20000, L"Cymbals, air", nullptr}};
		for (auto& z : L.kind ? song : games)
		{
			if (z.c) { gp::SolidBrush b (*z.c); G->FillRectangle (&b, X (z.a), y, X (z.b) - X (z.a), ph); }
			text (z.n, X (z.a), y + ph + 4, X (z.b) - X (z.a), 13.5f, kSoft, false, 1);
		}
		for (int g : {12, 6, 0, -6, -12}) { gp::Pen pen (g ? kLine : kEdge, 1); G->DrawLine (&pen, x, Y (g), x + w, Y (g)); text (g == 12 ? L"+12 dB" : (g > 0 ? L"+" : L"") + std::to_wstring (g), x + 2, Y (g) - 19, 60, 12.5f, kSoft); }
		const int N = 160; std::vector<gp::PointF> q (N), l (N), a (N * 2);
		for (int i = 0; i < N; ++i)
		{
			const float px = x + w * i / (N - 1); const double f = F (px);
			auto cut = [&] (double g) { return (float)lim (Y (g), y + 1, y + ph - 1); };
			q[i] = gp::PointF (px, cut (curveDb (p, f, false))); l[i] = gp::PointF (px, cut (curveDb (p, f, true))); a[i] = q[i]; a[N * 2 - 1 - i] = l[i];
		}
		const BYTE fade = L.off ? 70 : 255; auto dim = [&] (gp::Color c) { return gp::Color (fade, c.GetR (), c.GetG (), c.GetB ()); };
		{ gp::SolidBrush b (gp::Color (L.off ? 12 : 42, 213, 18, 42)); G->FillPolygon (&b, a.data (), N * 2); gp::Pen lp (dim (kInk), 2), qp (dim (kRed), 3.5f); lp.SetDashStyle (gp::DashStyleDash); qp.SetLineJoin (gp::LineJoinRound); G->DrawLines (&lp, l.data (), N); G->DrawLines (&qp, q.data (), N); }
		{ gp::Pen e (kLine, 1); G->DrawRectangle (&e, x, y, w, ph); }
		hit (x, y, w, ph).twice = [=, this] { if (p.bands.size () >= (size_t)kMaxBands) { tell (L"Ten bands is the most a profile can have."); return; } const double f = std::round (F (mx)); band = (int)p.bands.size (); tab = 1; tweak ([=] (Profile& e) { e.bands.push_back ({kBell, f, 0, 1}); }); };
		for (int i = 0; i < (int)p.bands.size (); ++i)
		{
			const Band b = p.bands[i]; const float cx = X (b.f), cy = (float)lim (Y (curveDb (p, b.f, false)), y + 10, y + ph - 10); const bool big = over (gp::RectF (cx - 15, cy - 15, 30, 30));
			gp::SolidBrush f (tab == 1 && i == band ? kRed : kWhite); gp::Pen e (dim (kInk), 2.6f); const float s = big ? 9.f : 7.5f; G->FillEllipse (&f, cx - s, cy - s, s * 2, s * 2); G->DrawEllipse (&e, cx - s, cy - s, s * 2, s * 2);
			auto& t = hit (cx - 15, cy - 15, 30, 30, [=, this] { band = i; dx = mx - cx; dy = my; dg = (float)b.g; ++gUi; });
			t.drag = [=, this] (float px, float py) { tweak ([&] (Profile& e) { if (i >= (int)e.bands.size ()) return; e.bands[i].f = std::round (F (px - dx)); if (b.t != kLowCut) e.bands[i].g = half (lim (dg + (dy - py) / (ph / 2 - 4) * top, -12, 12)); }); };
			t.wheel = [=, this] (int d) { band = i; tweak ([&] (Profile& e) { e.bands[i].q = lim (e.bands[i].q * std::pow (1.12, d), .1, 10); }); };
			t.right = [=, this] { removeBand (i); };
		}
	}
	void removeBand (int i) { tweak ([&] (Profile& e) { if (i < (int)e.bands.size ()) e.bands.erase (e.bands.begin () + i); }); band = std::max (0, band - 1); }
	void drawSimple (const Profile& p, bool music, float x, float y, float w)
	{
		struct S { const wchar_t *n, *h; double Profile::*m; double a, b; };
		const S s[] = {{L"Bass", L"Weight and rumble", &Profile::bass, -8, 8}, {music ? L"Vocals" : L"Voice", music ? L"Singers and leads" : L"Speech and mid-range", &Profile::voice, -8, 8}, {L"Treble", L"Detail and brightness", &Profile::treble, -8, 8},
			music ? S {L"Harshness", L"Softens sharp, loud highs", &Profile::harsh, 0, 10} : S {L"Footsteps", L"Lifts steps when it's quiet", &Profile::foot, 0, 10}, {L"Boom control", L"Holds back loud bass", &Profile::boom, 0, 12}};
		const float g = 22, sw = (w - g * 4) / 5;
		for (int i = 0; i < 5; ++i)
		{
			const S c = s[i]; const double v = p.*c.m; const bool down = i == 4 || (music && i == 3);
			auto set = [=, this] (double n) { tweak ([&] (Profile& e) { e.*c.m = half (lim (n, c.a, c.b)); }); };
			slider (x + i * (sw + g), y, sw, c.n, db (down ? -v : v), c.h, (v - c.a) / (c.b - c.a), [=] (double k) { set (c.a + k * (c.b - c.a)); }, [=] { set (0); }, [=] (int d) { set (v + d * .5); });
		}
	}
	void drawAdvanced (const Profile& p, float x, float y, float w)
	{
		const int n = (int)p.bands.size (); band = std::max (0, std::min (band, n - 1));
		for (int i = 0; i < n; ++i) button (x + i * 40, y, 34, 34, std::to_wstring (i + 1), i == band ? 1 : 0, [=, this] { band = i; ++gUi; });
		if (n < kMaxBands) button (x + n * 40, y, 92, 34, L"Add band", 0, [=, this] { band = n; tweak ([] (Profile& e) { e.bands.push_back ({kBell, 1000, 0, 1}); }); });
		if (!n) { text (L"This profile has no bands. Add one to start shaping.", x, y + 50, w, 14, kSoft); return; }
		const Band b = p.bands[band]; const int i = band;
		button (x + w - 112, y, 112, 34, L"Remove band", 0, [=, this] { removeBand (i); });
		const float py = y + 46, cw = 300, g = 22, sw = (w - cw - g * 3) / 3;
		text (L"Shape", x - 3, py, 100, 14, kInk, true);
		choice (x, py + 22, cw, 32, {L"Bell", L"Low", L"High", L"Low cut"}, b.t, [=, this] (int k) { tweak ([&] (Profile& e) { e.bands[i].t = k; if (k == kLowCut) e.bands[i].g = 0; }); }, kPanel);
		auto set = [=, this] (std::function<void (Band&)> f) { tweak ([&] (Profile& e) { if (i < (int)e.bands.size ()) f (e.bands[i]); }); };
		float sx = x + cw + g;
		slider (sx, py, sw, L"Frequency", hz (b.f), L"", std::log (b.f / 20) / std::log (1000.), [=] (double k) { set ([=] (Band& e) { e.f = std::round (20 * std::pow (1000., k)); }); }, nullptr, [=] (int d) { set ([=] (Band& e) { e.f = std::round (lim (e.f * std::pow (1.03, d), 20, 20000)); }); }); sx += sw + g;
		slider (sx, py, sw, L"Gain", b.t == kLowCut ? L"Not used" : db (b.g), L"", (b.g + 12) / 24, [=] (double k) { if (b.t != kLowCut) set ([=] (Band& e) { e.g = half (k * 24 - 12); }); }, [=] { set ([] (Band& e) { e.g = 0; }); }, [=] (int d) { if (b.t != kLowCut) set ([=] (Band& e) { e.g = lim (e.g + d * .5, -12, 12); }); }); sx += sw + g;
		wchar_t qs[16]; const int t = (int)std::lround (b.q * 100); swprintf (qs, 16, L"Q %d.%02d", t / 100, t % 100);
		slider (sx, py, sw, L"Width", qs, L"", 1 - std::log (b.q / .1) / std::log (100.), [=] (double k) { set ([=] (Band& e) { e.q = lim (.1 * std::pow (100., 1 - k), .1, 10); }); }, [=] { set ([] (Band& e) { e.q = e.t == kBell ? 1 : .7; }); }, [=] (int d) { set ([=] (Band& e) { e.q = lim (e.q * std::pow (1.12, -d), .1, 10); }); });
	}
	void drawGames (const Live& L, float x, float y, float w, float h)
	{
		const bool on = L.autoOn; const gp::RectF c (x, y, 330, 32);
		if (on) box (x, y + 6, 20, 20, 4, kRed); else box (x, y + 6, 20, 20, 4, kWhite, &kEdge);
		if (on) { gp::Pen p (kWhite, 2.4f); gp::PointF t[] = {{x + 5, y + 16}, {x + 9, y + 20}, {x + 15, y + 11}}; G->DrawLines (&p, t, 3); }
		text (L"Use a game's profile while it's open, otherwise " + L.base ().name, x + 27, y + 6, w - 150, 14, kInk, true);
		hit (c.X, c.Y, c.Width, c.Height, [=, this] { change (sel, [&] (Live& l) { l.autoOn = !on; }); tell (on ? L"Auto-switching is off for " + L.name + L"." : L"Auto-switching is on for " + L.name + L"."); if (!on) applyRunning (); });
		button (x + w - 112, y, 112, 34, L"Add games", 1, [this] { showPicker (); });
		std::vector<Rule> rules; { Lock g (gLock); rules = gRules; }
		const int cols = w > 1150 ? 3 : 2; const float g = 28, cw = (w - g * (cols - 1)) / cols; const float y0 = y + 42, rh = 34; const int rows = (int)((h - 42) / rh);
		const int allRows = ((int)rules.size () + cols - 1) / cols, most = std::max (0, allRows - rows); gameRow = std::max (0, std::min (gameRow, most)); const int first = gameRow * cols;
		auto wheel = [=, this] (int d) { gameRow = std::max (0, std::min (gameRow - d, most)); ++gUi; };
		hit (x, y0, w, rows * rh).wheel = wheel;
		if (most) { const float bh = rows * rh, th = bh * rows / allRows; box (x + w + 8, y0, 4, bh, 2, kLine); box (x + w + 8, y0 + (bh - th) * gameRow / most, 4, th, 2, kEdge); }
		for (int k = first; k < std::min ((int)rules.size (), first + rows * cols); ++k)
		{
			const Rule r = rules[k]; const int j = k - first; const float rx = x + (j % cols) * (cw + g), ry = y0 + (j / cols) * rh;
			Profile p; const bool known = find (r.id, p); const float half = cw * .5f;
			const gp::RectF nr (rx, ry + 2, half - 8, rh - 4); bool front; { Lock g2 (gLock); auto* q = ruleFor (gFrontPath); front = q && *q == r; }
			if (typing == kRenameGame && r == targetGame) field (rx, ry + 2, half - 8, rh - 5);
			else { text (r.label, rx - 3, ry + 7, half - 4, 14, front || over (nr) ? kRed : kInk, true); auto& h = hit (nr.X, nr.Y, nr.Width, nr.Height, [=, this] { gameMenu (r); }); h.right = h.click; h.wheel = wheel; }
			const gp::RectF pr (rx + half, ry + 2, cw - half - 30, rh - 4); text (known ? p.name : L"Choose a profile", rx + half, ry + 7, cw - half - 44, 14, over (pr) ? kRed : kInk);
			gp::Pen pen (kRed, 1.8f); const float ax = rx + cw - 42; gp::PointF t[] = {{ax, ry + 15}, {ax + 4, ry + 19}, {ax + 8, ry + 15}}; G->DrawLines (&pen, t, 3);
			hit (pr.X, pr.Y, pr.Width, pr.Height, [=, this] { auto id = pickProfile (r.id); if (id.empty ()) return; { Lock g2 (gLock); for (auto& e : gRules) if (e == r) e.id = id; } applyRunning (); if (keep ()) { Profile n; find (id, n); tell (r.label + L" will use " + n.name + L"."); } }).wheel = wheel;
			const gp::RectF xr (rx + cw - 26, ry + 3, 26, rh - 6); gp::Pen xp (over (xr) ? kRed : kSoft, 1.7f); const float cx = rx + cw - 13, cy = ry + rh / 2; G->DrawLine (&xp, cx - 4, cy - 4, cx + 4, cy + 4); G->DrawLine (&xp, cx + 4, cy - 4, cx - 4, cy + 4);
			hit (xr.X, xr.Y, xr.Width, xr.Height, [=, this] { { Lock g2 (gLock); gRules.erase (std::remove_if (gRules.begin (), gRules.end (), [&] (auto& e) { return e == r; }), gRules.end ()); } if (keep ()) tell (r.label + L" removed."); });
			gp::Pen lp (kLine, 1); G->DrawLine (&lp, rx, ry + rh, rx + cw, ry + rh);
		}
		if (rules.empty ()) text (L"No games yet. Choose Add games to pick from the ones you have installed.", x, y0 + 8, w, 14, kSoft);
	}

	// ---- Windows messages
	void makeFont ()
	{
		if (font) DeleteObject (font);
		font = CreateFontW (-(int)(14 * scale), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
		SendMessageW (edit, WM_SETFONT, (WPARAM)font, TRUE);
	}
	void paintNow () { InvalidateRect (wnd, nullptr, FALSE); UpdateWindow (wnd); }
	void render (HDC d, const RECT& r, gp::TextRenderingHint hint)
	{
		gp::Graphics g (d); g.SetSmoothingMode (gp::SmoothingModeAntiAlias); g.SetPixelOffsetMode (gp::PixelOffsetModeHalf); g.SetTextRenderingHint (hint); g.ScaleTransform (scale, scale);
		G = &g; W = r.right / scale; H = r.bottom / scale; draw (); G = nullptr;
	}
	void paint ()
	{
		drawn = gUi;
		PAINTSTRUCT ps; HDC d = BeginPaint (wnd, &ps); RECT r; GetClientRect (wnd, &r);
		HDC mem = CreateCompatibleDC (d); HBITMAP bm = CreateCompatibleBitmap (d, std::max (1L, r.right), std::max (1L, r.bottom)); HGDIOBJ o = SelectObject (mem, bm);
		render (mem, r, gp::TextRenderingHintClearTypeGridFit);
		BitBlt (d, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY); SelectObject (mem, o); DeleteObject (bm); DeleteDC (mem); EndPaint (wnd, &ps);
		if (typing != kNone) { RECT e; GetWindowRect (edit, &e); MapWindowPoints (nullptr, wnd, (POINT*)&e, 2); const int ex = (int)(editAt.X * scale), ey = (int)(editAt.Y * scale); if (e.left != ex || e.top != ey) MoveWindow (edit, ex, ey, (int)(editAt.Width * scale), (int)(editAt.Height * scale), TRUE); }
	}
	Hit* at (float x, float y, int need) // the topmost thing here that answers to this
	{
		for (auto i = hits.rbegin (); i != hits.rend (); ++i)
			if (i->r.Contains (x, y) && (need == 0 ? (i->click || i->drag) : need == 1 ? !!i->wheel : need == 2 ? !!i->twice : !!i->right)) return &*i;
		return nullptr;
	}
	static LRESULT CALLBACK onEdit (HWND h, UINT m, WPARAM a, LPARAM b)
	{
		auto* v = (View*)GetWindowLongPtrW (h, GWLP_USERDATA);
		if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
		if (m == WM_CHAR && (a == VK_RETURN || a == VK_ESCAPE || a == VK_TAB)) return 0;
		if (m == WM_KEYDOWN && (a == VK_RETURN || a == VK_ESCAPE)) { v->doneTyping (a == VK_RETURN); return 0; }
		if (m == WM_KILLFOCUS) { auto r = CallWindowProcW (v->editProc, h, m, a, b); v->doneTyping (v->typing != kSaveAs); return r; }
		return CallWindowProcW (v->editProc, h, m, a, b);
	}
	static LRESULT CALLBACK proc (HWND h, UINT m, WPARAM a, LPARAM b)
	{
		if (m == WM_NCCREATE) SetWindowLongPtrW (h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)b)->lpCreateParams);
		auto* v = (View*)GetWindowLongPtrW (h, GWLP_USERDATA);
		return v ? v->message (h, m, a, b) : DefWindowProcW (h, m, a, b);
	}
	LRESULT message (HWND h, UINT m, WPARAM a, LPARAM b)
	{
		const float x = GET_X_LPARAM (b) / scale, y = GET_Y_LPARAM (b) / scale;
		IPtr<View> stay (this); // a click may close the window
		switch (m)
		{
			case WM_TIMER: if (drawn != gUi) InvalidateRect (h, nullptr, FALSE); return 0;
			case WM_ERASEBKGND: return 1;
			case WM_PAINT: paint (); return 0;
			case WM_PRINTCLIENT: { RECT r; GetClientRect (h, &r); render ((HDC)a, r, gp::TextRenderingHintAntiAlias); return 0; } // clean pictures at any size
			case WM_LBUTTONDOWN:
			case WM_LBUTTONDBLCLK:
			{
				SetFocus (h); mx = x; my = y;
				if (m == WM_LBUTTONDBLCLK) if (auto* t = at (x, y, 2)) if (auto* c = at (x, y, 0); !c || c == t || !c->click) { Fn f = t->twice; f (); paintNow (); return 0; }
				if (auto* t = at (x, y, 0)) { Fn c = t->click; Pt d = t->drag; if (c) c (); if (d) { dragging = d; SetCapture (h); if (!c) d (x, y); } }
				if (wnd) paintNow ();
				return 0;
			}
			case WM_MOUSEMOVE:
			{
				TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0}; TrackMouseEvent (&t);
				auto* was = at (mx, my, 0); const gp::RectF wr = was ? was->r : gp::RectF (); mx = x; my = y;
				if (dragging) { Pt d = dragging; d (x, y); InvalidateRect (h, nullptr, FALSE); return 0; }
				auto* now = at (x, y, 0); if ((now != nullptr) != (was != nullptr) || (now && !now->r.Equals (wr))) InvalidateRect (h, nullptr, FALSE);
				return 0;
			}
			case WM_MOUSELEAVE: mx = my = -1; InvalidateRect (h, nullptr, FALSE); return 0;
			case WM_LBUTTONUP: if (dragging) { dragging = nullptr; ReleaseCapture (); InvalidateRect (h, nullptr, FALSE); } return 0;
			case WM_CAPTURECHANGED: dragging = nullptr; return 0;
			case WM_RBUTTONUP: mx = x; my = y; if (auto* t = at (x, y, 3)) { Fn f = t->right; f (); paintNow (); } return 0;
			case WM_MOUSEWHEEL:
			{
				POINT p = {GET_X_LPARAM (b), GET_Y_LPARAM (b)}; ScreenToClient (h, &p); const int d = GET_WHEEL_DELTA_WPARAM (a) > 0 ? 1 : -1;
				if (auto* t = at (p.x / scale, p.y / scale, 1)) { auto f = t->wheel; f (d); InvalidateRect (h, nullptr, FALSE); return 0; }
				break;
			}
			case WM_SETCURSOR: if (LOWORD (b) == HTCLIENT && (HWND)a == h) { POINT p; GetCursorPos (&p); ScreenToClient (h, &p); SetCursor (LoadCursor (nullptr, at (p.x / scale, p.y / scale, 0) ? IDC_HAND : IDC_ARROW)); return TRUE; } break;
			case WM_COMMAND: if (HIWORD (a) == EN_CHANGE && (typing == kSearch || typing == kFindApp)) { wchar_t t[64] = {}; GetWindowTextW (edit, t, 63); if (typing == kSearch) { query = t; scroll = 0; } else { appQuery = t; appScroll = 0; } InvalidateRect (h, nullptr, FALSE); } return 0;
		}
		return DefWindowProcW (h, m, a, b);
	}
};
}
