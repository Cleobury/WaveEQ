// WaveEQ: the VST3 plugin and what all its copies share. Licensed under AGPL-3.0 (see LICENSE.md).
#include "shared.hpp"
#include "engine.hpp"
#include "view.hpp"
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"

using namespace Steinberg;
using namespace Steinberg::Vst;
static const FUID kUID (0x7B2E90D1, 0x4C6A4F38, 0x8E15D3A7, 0x629C0B4E);

class WaveEQ;
static std::mutex gTimerLock;
static std::map<UINT_PTR, WaveEQ*> gTimers;
static void CALLBACK onPoll (HWND, UINT, UINT_PTR, DWORD);

class WaveEQ : public SingleComponentEffect
{
public:
	weq::InstP inst;
	weq::Engine engine;
	weq::Profile heard;
	unsigned seen = 0, sent = 1, last = 1;
	bool sentOff = false, flip = false;
	UINT_PTR timer = 0;

	static FUnknown* create (void*) { return (IAudioProcessor*)new WaveEQ; }

	tresult PLUGIN_API initialize (FUnknown* ctx) SMTG_OVERRIDE
	{
		if (auto r = SingleComponentEffect::initialize (ctx); r != kResultOk) return r;
		addAudioInput (STR16 ("Input"), SpeakerArr::kStereo);
		addAudioOutput (STR16 ("Output"), SpeakerArr::kStereo);
		parameters.addParameter (STR16 ("EQ off"), nullptr, 1, 0, ParameterInfo::kCanAutomate | ParameterInfo::kIsBypass, 0);
		parameters.addParameter (STR16 ("Settings changed"), nullptr, 1, 0, 0, 1); // tells the mixer to save
		heard.bands.reserve (weq::kMaxBands);
		inst = weq::addInst ();
		sent = last = inst->rev;
		std::lock_guard<std::mutex> g (gTimerLock);
		timer = SetTimer (nullptr, 0, 250, onPoll);
		if (timer) gTimers[timer] = this;
		return kResultOk;
	}
	tresult PLUGIN_API terminate () SMTG_OVERRIDE
	{
		{
			std::lock_guard<std::mutex> g (gTimerLock);
			if (timer) { gTimers.erase (timer); KillTimer (nullptr, timer); timer = 0; }
		}
		if (inst) weq::removeInst (inst);
		return SingleComponentEffect::terminate ();
	}
	void poll ()
	{
		weq::watchGames ();
		const unsigned r = inst->rev;
		if (r != sent && r == last) // wait until a drag has settled
		{
			sent = r;
			const bool off = weq::look (inst).off;
			auto tell = [&] (ParamID id, double v) { SingleComponentEffect::setParamNormalized (id, v); beginEdit (id); performEdit (id, v); endEdit (id); };
			if (off != sentOff) { sentOff = off; tell (0, off); }
			tell (1, flip = !flip);
			FUnknownPtr<IComponentHandler2> h2 (getComponentHandler ());
			if (h2) h2->setDirty (true);
		}
		last = r;
	}
	tresult PLUGIN_API setParamNormalized (ParamID id, ParamValue v) SMTG_OVERRIDE
	{
		if (id == 0 && inst && (v >= .5) != weq::look (inst).off) { sentOff = v >= .5; weq::change (inst, [&] (weq::Live& l) { l.off = v >= .5; }); }
		return SingleComponentEffect::setParamNormalized (id, v);
	}
	tresult PLUGIN_API setBusArrangements (SpeakerArrangement* in, int32 ni, SpeakerArrangement* out, int32 no) SMTG_OVERRIDE
	{
		if (ni != 1 || no != 1 || in[0] != out[0] || (in[0] != SpeakerArr::kStereo && in[0] != SpeakerArr::kMono)) return kResultFalse;
		return SingleComponentEffect::setBusArrangements (in, ni, out, no) == kResultTrue ? kResultTrue : retune (in[0]);
	}
	tresult retune (SpeakerArrangement a)
	{
		if (auto* b = FCast<AudioBus> (audioInputs.at (0).get ())) b->setArrangement (a);
		if (auto* b = FCast<AudioBus> (audioOutputs.at (0).get ())) b->setArrangement (a);
		return kResultTrue;
	}
	tresult PLUGIN_API canProcessSampleSize (int32 s) SMTG_OVERRIDE { return s == kSample32 ? kResultTrue : kResultFalse; }
	tresult PLUGIN_API setupProcessing (ProcessSetup& s) SMTG_OVERRIDE
	{
		engine.prepare (s.sampleRate > 0 ? s.sampleRate : 48000, (size_t)std::max<int32> (s.maxSamplesPerBlock, 16));
		inst->rate = (int)s.sampleRate;
		seen = 0;
		return SingleComponentEffect::setupProcessing (s);
	}
	tresult PLUGIN_API process (ProcessData& d) SMTG_OVERRIDE
	{
		if (d.inputParameterChanges)
			for (int32 i = 0; i < d.inputParameterChanges->getParameterCount (); ++i)
				if (auto* q = d.inputParameterChanges->getParameterData (i); q && q->getParameterId () == 0)
				{
					int32 at; ParamValue v;
					if (q->getPointCount () > 0 && q->getPoint (q->getPointCount () - 1, at, v) == kResultOk)
						if (std::unique_lock<std::mutex> g (inst->m, std::try_to_lock); g && inst->v.off != (v >= .5)) { inst->v.off = v >= .5; ++inst->rev; ++weq::gUi; }
				}
		if (d.numInputs < 1 || d.numOutputs < 1 || d.numSamples <= 0) return kResultOk;
		auto &in = d.inputs[0], &out = d.outputs[0];
		if (!in.channelBuffers32 || !out.channelBuffers32 || in.numChannels < 1 || out.numChannels < 1) return kResultOk;
		if (const unsigned r = inst->rev; r != seen)
			if (std::unique_lock<std::mutex> g (inst->m, std::try_to_lock); g) // never wait on the audio thread
			{
				weq::copySound (heard, inst->v);
				seen = r;
				g.unlock ();
				engine.set (heard);
			}
		const int ch = std::min<int> (std::min (in.numChannels, out.numChannels), 2);
		engine.process (in.channelBuffers32, out.channelBuffers32, ch, (size_t)d.numSamples);
		for (int32 c = ch; c < out.numChannels; ++c) memset (out.channelBuffers32[c], 0, sizeof (float) * d.numSamples);
		out.silenceFlags = 0;
		++inst->blocks;
		return kResultOk;
	}
	tresult PLUGIN_API getState (IBStream* s) SMTG_OVERRIDE
	{
		if (!s) return kResultFalse;
		const std::string t = weq::utf8 (weq::stateText (weq::look (inst)));
		++inst->saves;
		return s->write ((void*)t.data (), (int32)t.size (), nullptr);
	}
	tresult load (IBStream* s)
	{
		if (!s) return kResultFalse;
		std::string t; char b[4096]; int32 n = 0;
		while (t.size () < 1 << 20 && s->read (b, sizeof b, &n) == kResultOk && n > 0) t.append (b, n);
		weq::Live l = weq::look (inst);
		if (!weq::readState (weq::wide (t), l)) return kResultFalse;
		weq::change (inst, [&] (weq::Live& v) { v = l; });
		SingleComponentEffect::setParamNormalized (0, l.off);
		sentOff = l.off; sent = last = inst->rev;
		++inst->loads;
		return kResultOk;
	}
	tresult PLUGIN_API setState (IBStream* s) SMTG_OVERRIDE { return load (s); }
	tresult PLUGIN_API setComponentState (IBStream* s) SMTG_OVERRIDE { load (s); return kResultOk; }
	IPlugView* PLUGIN_API createView (FIDString name) SMTG_OVERRIDE { return name && !strcmp (name, ViewType::kEditor) ? new weq::View (inst) : nullptr; }
};

static void CALLBACK onPoll (HWND, UINT, UINT_PTR id, DWORD)
{
	WaveEQ* p = nullptr;
	{
		std::lock_guard<std::mutex> g (gTimerLock);
		if (auto i = gTimers.find (id); i != gTimers.end ()) p = i->second;
	}
	if (p) p->poll ();
}

BEGIN_FACTORY_DEF ("WaveEQ", "", "")
	DEF_CLASS2 (INLINE_UID_FROM_FUID (kUID), PClassInfo::kManyInstances, kVstAudioEffectClass, "WaveEQ", 0, "Fx|EQ", WEQ_VERSION, kVstVersionString, WaveEQ::create)
END_FACTORY
