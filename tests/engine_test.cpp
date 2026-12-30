#include <cstdio>
#include <chrono>
#include "../src/engine.hpp"
using namespace weq;
static int bad = 0; static void ok (bool b, const char* s, double v = 0) { printf ("%s %s (%.3f)\n", b ? "PASS" : "FAIL", s, v); if (!b) bad++; }
struct Run { Engine e; double ph = 0; float mx = 0, jump = 0, last = 0; double sq = 0; size_t n = 0;
 Run (double sr = 48000) { fs = sr; e.prepare (sr, 512); } double fs;
 void tone (double f, double amp, double sec, bool m = false) { float a[2][480], *io[2] = {a[0], a[1]}; sq = 0; n = 0; mx = jump = 0; int B = (int)(sec * fs / 480);
  for (int k = 0; k < B; ++k) { for (int i = 0; i < 480; ++i) { a[0][i] = a[1][i] = (float)(amp * sin (ph)); ph += 2 * M_PI * f / fs; } e.process (io, io, 2, 480);
   for (int i = 0; i < 480; ++i) { mx = std::max (mx, std::fabs (a[0][i])); jump = std::max (jump, std::fabs (a[0][i] - last)); last = a[0][i]; if (k > B / 2) { sq += a[0][i] * a[0][i]; n++; } } } }
 double db (double amp) { return 10 * log10 (sq / n / (amp * amp / 2)); } };
int main () {
 auto all = factory ();
 { double worst = 0; for (double sr : {44100., 48000., 96000.}) for (auto p : all) { p.foot = p.boom = p.harsh = 0; for (double f : {30., 60., 120., 300., 1000., 2600., 5000., 9000., 14000.}) { Run r (sr); r.e.set (p); r.tone (f, .05, .5); double d = std::fabs (r.db (.05) - curveDb (p, f, false)); if (d > .5) printf ("  %ls %.0f Hz at %.0f: heard %.2f drawn %.2f\n", p.name.c_str (), f, sr, r.db (.05), curveDb (p, f, false)); worst = std::max (worst, d); } } ok (worst < .5, "what you hear matches the drawn curve, all 16 profiles, 3 sample rates: worst gap dB", worst); }
 { Run r; r.e.set (all[7]); float a[2][480], b[2][480], *i[2] = {a[0], a[1]}, *o[2] = {b[0], b[1]}; bool same = true; for (int k = 0; k < 50; ++k) { for (int n = 0; n < 480; ++n) a[0][n] = a[1][n] = (float)((rand () % 2000 - 1000) / 900.); r.e.process (i, o, 2, 480); same &= !memcmp (a, b, sizeof a); } ok (same, "Flat leaves audio bit-for-bit unchanged"); }
 { // footsteps: learn a background, then compare quiet and loud steps
  auto p = all[7]; p.foot = 8; Run r; r.e.set (p); r.tone (2800, .02, 12); r.tone (2800, .006, 1.5); double q = r.db (.006); r.tone (2800, .2, 1.5); double l = r.db (.2); ok (q > 6.5, "quiet steps are lifted, dB", q); ok (l < 1, "loud ones are not, dB", l); }
 { auto p = all[7]; p.boom = 10; Run r; r.e.set (p); r.tone (60, .02, 12); double q = r.db (.02); r.tone (60, .4, 1); double l = r.db (.4); ok (q > -1.5, "normal bass is left alone, dB", q); ok (l < -8, "an explosion is held back, dB", l); }
 { auto p = all[15]; p.harsh = 8; Run r; r.e.set (p); r.tone (3500, .02, 12); double q = r.db (.02); r.tone (3500, .3, 1); double l = r.db (.3); ok (q > -1.5 && l < -6, "harshness only drops when loud, dB", l); }
 { float worst = 0; double limit = 0; Run r; r.e.set (all[0]); r.tone (200, .2, 1); for (int k = 0; k < 60; ++k) { r.e.set (all[k * 7 % 16]); r.tone (200, .2, .02 + .01 * (k % 5)); worst = std::max (worst, r.jump); } limit = .2 * 2 * M_PI * 200 / 48000 * 3; ok (worst < limit, "switching profiles quickly doesn't click", worst); }
 { Run r; auto p = all[0]; r.e.set (p); r.tone (200, .2, .5); float w = 0; for (int k = 0; k < 100; ++k) { p.bands[1].g = -12 + k * .24; p.bands[1].f = 150 + k * 5; r.e.set (p); r.tone (200, .2, .01); w = std::max (w, r.jump); } ok (w < .03, "dragging a dot doesn't click", w); }
 { auto p = all[7]; p.bass = p.voice = 8; for (auto& b : p.bands) b.g = 12; Run r; r.e.set (p); r.tone (120, 1, 1); ok (r.mx <= .981, "huge boosts never clip", r.mx); }
 { Run r; r.e.set (all[1]); float a[2][480], *io[2] = {a[0], a[1]}; for (auto& c : a) for (auto& x : c) x = NAN; r.e.process (io, io, 2, 480); r.tone (1000, .1, .5); ok (std::isfinite (r.db (.1)), "recovers from bad input", r.db (.1)); }
 { Run r; r.e.set (all[1]); auto t = std::chrono::steady_clock::now (); r.tone (500, .1, 20); double s = std::chrono::duration<double> (std::chrono::steady_clock::now () - t).count (); ok (s / 20 < .02, "CPU share of one core, percent", s / 20 * 100); }
 { bool g = true; for (auto& p : all) { Profile q; auto t = toText (p); g &= fromFields (split (t, L'\t'), 0, q) && toText (q) == t; } Profile q; g &= !fromFields (split (L"junk", L'\t'), 0, q); ok (g, "profiles survive saving and loading"); }
 printf ("%d failures\n", bad); return bad; }
