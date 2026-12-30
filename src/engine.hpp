// WaveEQ audio engine, built on the filters from ZL Equalizer 2 (Copyright (C) 2026 zsliu98).
// Licensed under AGPL-3.0 (see LICENSE.md).
#pragma once
#include <array>
#include <memory>
#include <vector>
#include "dsp/filter/dynamic_filter/dynamic_tdf.hpp"
#include "dsp/histogram/histogram.hpp"
#include "profiles.hpp"

namespace weq
{
namespace zf = zldsp::filter;

inline zf::FilterParameters toZL (const Band& b)
{
	static const zf::FilterType t[] = {zf::kPeak, zf::kLowShelf, zf::kHighShelf, zf::kHighPass};
	return {t[b.t], 2, b.f, b.t == kLowCut ? 0. : b.g, b.q};
}

// A filter whose gain moves from `quiet` to `loud` as its part of the sound rises
// above its usual level. The usual level is learned over about ten seconds.
class Mover
{
public:
	void prepare (double sr, size_t max)
	{
		rate = sr;
		handler.prepare (sr, .041); handler.setRMSLength (.010); handler.setRMSMix (1.);
		filter.prepare (sr, 2, max); listen.prepare (sr, 2, max);
		window = std::max<size_t> (1, (size_t)(sr * .02));
		hist.setDecay (std::pow (.9, .02));
		side[0].assign (max, 0); side[1].assign (max, 0);
	}
	void start (const Band& b, const zf::FilterParameters& ear, double quiet, double loud, double above, double attack, double release)
	{
		over = above;
		auto p = toZL (b); p.gain = quiet;
		filter.getFilter ().forceUpdate (p); filter.reset ();
		listen.forceUpdate (ear); listen.reset ();
		handler.reset ();
		handler.getFollower ().setAttack (attack); handler.getFollower ().setRelease (release); handler.getFollower ().setSmooth (.5);
		move (quiet, loud); filter.resetDynamic ();
		hist.reset (); sum = 0; count = 0; level = -40; aim ();
	}
	void move (double quiet, double loud) { handler.setBaseGain (quiet); handler.setTargetGain (loud); }
	void process (std::span<double*> io, size_t n)
	{
		std::array<double*, 2> s {side[0].data (), side[1].data ()};
		for (int c = 0; c < 2; ++c) std::copy_n (io[c], n, s[c]);
		listen.process (std::span<double*> (s), n);
		for (size_t i = 0; i < n; ++i)
		{
			sum += s[0][i] * s[0][i] + s[1][i] * s[1][i];
			if (++count < window) continue;
			const double db = 10 * std::log10 (std::max (1e-15, sum / (double)window));
			sum = 0; count = 0;
			if (db <= -75) continue; // silence teaches us nothing
			hist.push (std::min (db, 0.));
			std::array ps {.5}; std::array<double, 1> t {}, r {};
			hist.getPercentiles (ps, t, r);
			level = r[0];
		}
		aim ();
		filter.template processDynamic<false, true, false> (io, std::span<double*> (s), n);
	}
	double now () { return handler.getCurrentGain (); }

private:
	void aim () { handler.setKnee<false> (5.); handler.setThreshold (std::min (level + over, -3.)); }
	zf::DynamicSideHandler<double> handler;
	zf::DynamicTDF<double, 1> filter {handler};
	zf::TDF<double, 1> listen;
	zldsp::histogram::Histogram<double> hist {-80, 0, 80};
	std::array<std::vector<double>, 2> side;
	double rate = 48000, sum = 0, level = -40, over = 0;
	size_t window = 960, count = 0;
};

class Chain
{
public:
	void prepare (double sr, size_t max)
	{
		for (auto& f : fixed) f.prepare (sr, 2, max);
		foot.prepare (sr, max); harsh.prepare (sr, max); boom.prepare (sr, max);
	}
	// Two profiles with the same shape can glide into each other. Others need a crossfade.
	static unsigned shapeOf (const Profile& p)
	{
		unsigned k = (unsigned)p.bands.size ();
		for (auto& b : p.bands) k = k * 5 + (unsigned)b.t + 1;
		return k * 8 + (p.foot > 0) + 2 * (p.harsh > 0) + 4 * (p.boom > 0);
	}
	static bool flat (const Profile& p)
	{
		if (p.bass != 0 || p.voice != 0 || p.treble != 0 || p.foot != 0 || p.harsh != 0 || p.boom != 0) return false;
		for (auto& b : p.bands) if (b.t == kLowCut || b.g != 0) return false;
		return true;
	}
	void set (const Profile& p, bool restart)
	{
		num = 0;
		auto put = [&] (const Band& b) { auto& f = fixed[num++]; if (restart) { f.forceUpdate (toZL (b)); f.reset (); } else f.updateParas (toZL (b)); };
		put (withGain (kBassTone, p.bass)); put (withGain (kVoiceTone, p.voice)); put (withGain (kTrebleTone, p.treble));
		for (size_t i = 0; i < p.bands.size () && i < (size_t)kMaxBands; ++i) put (p.bands[i]);
		hasFoot = p.foot > 0; hasHarsh = p.harsh > 0; hasBoom = p.boom > 0; pass = flat (p);
		if (restart)
		{
			foot.start (kFootBand, {zf::kBandPass, 2, 2800., 0., .7}, p.foot, 0, 5, 15, 250);
			harsh.start (kHarshBand, {zf::kBandPass, 2, 3500., 0., .8}, 0, -p.harsh, 5, 5, 120);
			boom.start (kBoomBand, {zf::kLowPass, 2, 150., 0., .7}, 0, -p.boom, 8, 5, 300);
		}
		else { foot.move (p.foot, 0); harsh.move (0, -p.harsh); boom.move (0, -p.boom); }
	}
	void process (std::span<double*> io, size_t n)
	{
		if (pass) return;
		// the movers listen to the untouched sound's balance, so they run first
		if (hasFoot) foot.process (io, n);
		if (hasHarsh) harsh.process (io, n);
		if (hasBoom) boom.process (io, n);
		for (size_t i = 0; i < num; ++i) fixed[i].process (io, n);
	}
	bool pass = true;

private:
	std::array<zf::TDF<double, 1>, kMaxBands + 3> fixed {};
	size_t num = 0;
	Mover foot, harsh, boom;
	bool hasFoot = false, hasHarsh = false, hasBoom = false;
};

class Engine
{
public:
	void prepare (double sr, size_t max)
	{
		maxN = std::max<size_t> (max, 16);
		for (auto& c : chain) c.prepare (sr, maxN);
		for (auto& b : buf) b.assign (maxN, 0);
		fadeStep = 1. / (.03 * sr); recover = std::exp (-1. / (.08 * sr));
		fade = 1; duck = 1; ready = waiting = false; next.bands.reserve (kMaxBands);
	}
	// Call on the audio thread, or before processing starts.
	void set (const Profile& p)
	{
		const unsigned s = Chain::shapeOf (p);
		const bool f = Chain::flat (p);
		if (ready && s == shape && f == isFlat) { chain[cur].set (p, false); return; }
		if (ready && fade < 1) { if (&p != &next) next = p; waiting = true; return; }
		if (ready) { cur ^= 1; fade = 0; }
		chain[cur].set (p, true);
		shape = s; isFlat = f; ready = true;
	}
	void process (float* const* in, float* const* out, int channels, size_t total)
	{
		for (size_t at = 0; at < total; at += maxN)
		{
			const size_t n = std::min (maxN, total - at);
			if (fade >= 1 && waiting) { waiting = false; set (next); }
			const bool fading = fade < 1;
			if (!fading && chain[cur].pass && duck > .9999)
			{
				for (int c = 0; c < channels; ++c) if (in[c] != out[c]) std::copy_n (in[c] + at, n, out[c] + at);
				continue;
			}
			std::array<double*, 2> a {buf[0].data (), buf[1].data ()}, b {buf[2].data (), buf[3].data ()};
			for (int c = 0; c < 2; ++c) { const float* s = in[c < channels ? c : 0] + at; for (size_t i = 0; i < n; ++i) a[c][i] = std::isfinite (s[i]) ? s[i] : 0; }
			if (fading) { for (int c = 0; c < 2; ++c) std::copy_n (a[c], n, b[c]); chain[cur ^ 1].process (std::span<double*> (b), n); }
			chain[cur].process (std::span<double*> (a), n);
			for (size_t i = 0; i < n; ++i)
			{
				if (fading) { const double k = fade; for (int c = 0; c < 2; ++c) a[c][i] = b[c][i] + k * (a[c][i] - b[c][i]); fade = std::min (1., fade + fadeStep); }
				// Boosts can push loud moments past full scale. Turn those down instead of clipping.
				const double top = std::max (std::fabs (a[0][i]), std::fabs (a[1][i]));
				duck = 1 - (1 - duck) * recover;
				if (top * duck > .98) duck = .98 / top;
				for (int c = 0; c < channels && c < 2; ++c) out[c][at + i] = (float)(a[c][i] * duck);
			}
		}
	}

private:
	std::array<Chain, 2> chain {};
	std::array<std::vector<double>, 4> buf;
	Profile next;
	size_t maxN = 512;
	int cur = 0;
	unsigned shape = 0;
	bool isFlat = true, ready = false, waiting = false;
	double fade = 1, fadeStep = 0, duck = 1, recover = 0;
};
}
