// WaveEQ: profiles and how they are saved. Licensed under AGPL-3.0 (see LICENSE.md).
#pragma once
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <string>
#include <vector>

namespace weq
{
enum Kind { kGames = 0, kMusic = 1 };
enum Shape { kBell = 0, kLowShelf, kHighShelf, kLowCut, kShapes };
static constexpr int kMaxBands = 10;

struct Band { int t = kBell; double f = 1000, g = 0, q = 0.8; };

struct Profile
{
	std::wstring id, name, note;
	int kind = kGames;
	std::vector<Band> bands;
	double bass = 0, voice = 0, treble = 0; // -8..8 dB
	double foot = 0;                        // games: lift for quiet steps, 0..10 dB
	double harsh = 0;                       // music: cut for loud sharp highs, 0..10 dB
	double boom = 0;                        // cut for loud bass, 0..12 dB
	bool user () const { return id.rfind (L"my", 0) == 0; }
};

inline std::vector<Profile> factory ()
{
	auto B = [] (int t, double f, double g, double q) { return Band {t, f, g, q}; };
	const int P = kBell, L = kLowShelf, H = kHighShelf, C = kLowCut;
	auto G = [] (const wchar_t* id, const wchar_t* n, const wchar_t* t, std::vector<Band> b, double foot, double boom) { Profile p; p.id = id; p.name = n; p.note = t; p.kind = kGames; p.bands = b; p.foot = foot; p.boom = boom; return p; };
	auto M = [] (const wchar_t* id, const wchar_t* n, const wchar_t* t, std::vector<Band> b, double harsh, double boom) { Profile p; p.id = id; p.name = n; p.note = t; p.kind = kMusic; p.bands = b; p.harsh = harsh; p.boom = boom; return p; };
	return {
		G (L"fps", L"Competitive FPS", L"Steps and reloads forward, explosions held back.", {B (C, 45, 0, .7), B (P, 220, -3, .9), B (P, 2600, 3.5, 1), B (H, 8500, 1.5, .7)}, 5, 6),
		G (L"steps", L"Footsteps", L"The strongest lift for quiet movement. Less natural, more information.", {B (C, 80, 0, .7), B (P, 350, -4, .8), B (P, 3200, 4, 1.1), B (H, 10000, -2, .7)}, 8, 9),
		G (L"cinema", L"Immersive", L"Deep low end and open highs for story games.", {B (L, 90, 4, .7), B (P, 400, -1.5, .9), B (P, 2000, 1, .8), B (H, 9000, 2.5, .7)}, 0, 2),
		G (L"race", L"Racing", L"Engine body and tyre noise, with less wind hiss.", {B (L, 70, 2.5, .7), B (P, 160, 3, 1), B (P, 1400, 2, 1), B (H, 7000, -2.5, .7)}, 0, 2),
		G (L"world", L"Open world", L"Balanced for driving, dialogue and the odd shoot-out.", {B (L, 80, 2, .7), B (P, 300, -2, .9), B (P, 1800, 2.5, .8), B (H, 9000, 1, .7)}, 2, 4),
		G (L"voice", L"Dialogue", L"Characters stay clear over music and effects.", {B (C, 60, 0, .7), B (P, 250, -2.5, .9), B (P, 1700, 4, .7), B (H, 9000, -1, .7)}, 0, 5),
		G (L"night", L"Night mode", L"Quiet details up, sudden bangs down.", {B (L, 110, -4, .7), B (P, 2200, 2, .8), B (H, 9000, -1, .7)}, 4, 10),
		G (L"flat", L"Flat", L"No changes. A clean start for your own profile.", {B (P, 120, 0, .8), B (P, 900, 0, .8), B (P, 5000, 0, .8)}, 0, 0),
		M (L"warm", L"Warm", L"Fuller low mids and a soft top for long listening.", {B (L, 100, 2, .7), B (P, 300, 1.5, .7), B (H, 8000, -1.5, .7)}, 2, 0),
		M (L"bassy", L"Bass boost", L"Extra weight, kept clear of vocals.", {B (L, 75, 5, .7), B (P, 280, -2, .9), B (P, 3000, 1, .8)}, 0, 3),
		M (L"vocal", L"Vocal focus", L"Brings singers and podcasts to the front.", {B (C, 35, 0, .7), B (P, 220, -2, .8), B (P, 2200, 3, .7), B (H, 10000, 1, .7)}, 3, 0),
		M (L"rock", L"Rock and metal", L"Punchy drums and guitars without the sting.", {B (L, 90, 2.5, .7), B (P, 450, -1.5, .9), B (P, 1800, 1.5, .9), B (H, 9000, 1.5, .7)}, 4, 1),
		M (L"edm", L"Electronic", L"Deep sub, clean middle, crisp hats.", {B (L, 60, 4, .7), B (P, 350, -2, .8), B (H, 8000, 2.5, .7)}, 2, 2),
		M (L"acou", L"Acoustic", L"A light touch for strings, piano and voice.", {B (P, 180, 1, .8), B (P, 3500, 1, .8), B (H, 11000, 1.5, .7)}, 0, 0),
		M (L"late", L"Late night", L"Keeps low-volume listening full, with peaks held down.", {B (L, 110, 3, .7), B (H, 8000, 2, .7)}, 3, 5),
		M (L"mflat", L"Flat", L"No changes. Music as it was mixed.", {B (P, 120, 0, .8), B (P, 900, 0, .8), B (P, 5000, 0, .8)}, 0, 0),
	};
}

// ---- text form: tab separated, numbers in thousandths so no locale can break them
inline std::wstring clean (std::wstring s, size_t max)
{
	for (auto& c : s) if (c < 32) c = L' ';
	return s.substr (0, max);
}
inline std::vector<std::wstring> split (const std::wstring& s, wchar_t by)
{
	std::vector<std::wstring> v (1);
	for (wchar_t c : s) if (c == by) v.emplace_back (); else v.back () += c;
	return v;
}
inline std::wstring num (double v) { return std::to_wstring ((long long)std::llround (v * 1000)); }
inline double lim (double v, double a, double b) { return std::isfinite (v) ? std::min (b, std::max (a, v)) : a; }

inline std::wstring toText (const Profile& p)
{
	std::wstring s = clean (p.id, 40) + L"\t" + clean (p.name, 40) + L"\t" + clean (p.note, 120) + L"\t" + std::to_wstring (p.kind);
	for (double v : {p.bass, p.voice, p.treble, p.foot, p.harsh, p.boom}) s += L"\t" + num (v);
	for (auto& b : p.bands) s += L"\t" + std::to_wstring (b.t) + L"\t" + num (b.f) + L"\t" + num (b.g) + L"\t" + num (b.q);
	return s;
}
// Reads fields from position `at`. Every number is limited to a safe range.
inline bool fromFields (const std::vector<std::wstring>& f, size_t at, Profile& p)
{
	if (f.size () < at + 10 || (f.size () - at - 10) % 4) return false;
	auto n = [&] (size_t i) { return wcstoll (f[at + i].c_str (), nullptr, 10) / 1000.0; };
	p.id = clean (f[at], 40); p.name = clean (f[at + 1], 40); p.note = clean (f[at + 2], 120);
	if (p.id.empty () || p.name.empty ()) return false;
	p.kind = f[at + 3] == L"1" ? kMusic : kGames;
	p.bass = lim (n (4), -8, 8); p.voice = lim (n (5), -8, 8); p.treble = lim (n (6), -8, 8);
	p.foot = p.kind == kGames ? lim (n (7), 0, 10) : 0; p.harsh = p.kind == kMusic ? lim (n (8), 0, 10) : 0; p.boom = lim (n (9), 0, 12);
	p.bands.clear ();
	for (size_t i = 10; at + i + 3 < f.size () && p.bands.size () < (size_t)kMaxBands; i += 4)
		p.bands.push_back ({(int)lim ((double)wcstoll (f[at + i].c_str (), nullptr, 10), 0, kShapes - 1), lim (n (i + 1), 20, 20000), lim (n (i + 2), -12, 12), lim (n (i + 3), .1, 10)});
	return true;
}

// ---- curve drawing: response of one band in dB
inline double bandDb (const Band& b, double f)
{
	const double pi = 3.14159265358979323846, fs = 384000, w0 = 2 * pi * b.f / fs, c = std::cos (w0), a = std::sin (w0) / (2 * b.q), A = std::pow (10., b.g / 40);
	double n[3], d[3];
	if (b.t == kBell) { n[0] = 1 + a * A; n[1] = -2 * c; n[2] = 1 - a * A; d[0] = 1 + a / A; d[1] = -2 * c; d[2] = 1 - a / A; }
	else if (b.t == kLowCut) { n[0] = n[2] = (1 + c) / 2; n[1] = -(1 + c); d[0] = 1 + a; d[1] = -2 * c; d[2] = 1 - a; }
	else
	{
		const double k = b.t == kLowShelf ? 1 : -1, s = 2 * std::sqrt (A) * a;
		n[0] = A * (A + 1 - k * (A - 1) * c + s); n[1] = k * 2 * A * (A - 1 - k * (A + 1) * c); n[2] = A * (A + 1 - k * (A - 1) * c - s);
		d[0] = A + 1 + k * (A - 1) * c + s; d[1] = -k * 2 * (A - 1 + k * (A + 1) * c); d[2] = A + 1 + k * (A - 1) * c - s;
	}
	// written with sin^2(w/2) so low frequencies keep their precision
	const double ph = std::pow (std::sin (pi * f / fs), 2);
	auto mag = [&] (const double* v) { const double s = v[0] + v[1] + v[2]; return s * s - 4 * (v[0] * v[1] + 4 * v[0] * v[2] + v[1] * v[2]) * ph + 16 * v[0] * v[2] * ph * ph; };
	return 10 * std::log10 (std::max (1e-30, mag (n)) / std::max (1e-30, mag (d)));
}
inline const Band kBassTone {kLowShelf, 110, 0, .7}, kVoiceTone {kBell, 1500, 0, .6}, kTrebleTone {kHighShelf, 6000, 0, .7};
inline const Band kFootBand {kBell, 2800, 0, .9}, kHarshBand {kBell, 3500, 0, 1}, kBoomBand {kLowShelf, 130, 0, .7};
inline Band withGain (Band b, double g) { b.g = g; return b; }
inline double curveDb (const Profile& p, double f, bool loud)
{
	double s = bandDb (withGain (kBassTone, p.bass), f) + bandDb (withGain (kVoiceTone, p.voice), f) + bandDb (withGain (kTrebleTone, p.treble), f);
	for (auto& b : p.bands) s += bandDb (b, f);
	return loud ? s + bandDb (withGain (kBoomBand, -p.boom), f) + bandDb (withGain (kHarshBand, -p.harsh), f) : s + bandDb (withGain (kFootBand, p.foot), f);
}
}
