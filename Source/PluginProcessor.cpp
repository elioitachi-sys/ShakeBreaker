#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace sb;

static String bandId (int e, int b, const char* n) { return "eq" + String (e) + "_b" + String (b) + "_" + n; }

AudioProcessorValueTreeState::ParameterLayout ShakeBreakerProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    const char* eqName[3] = { "EQ Pre", "EQ 1", "EQ 2" };
    const float defF[6] = { 80.f, 220.f, 700.f, 1800.f, 5000.f, 10000.f };

    for (int e = 0; e < kEQs; ++e)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "eq" + String (e) + "_on", 1 },
                                                           String (eqName[e]) + " On", true));
        for (int b = 0; b < kBands; ++b)
        {
            const String n = String (eqName[e]) + " B" + String (b + 1);
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { bandId (e, b, "freq"), 1 }, n + " Freq",
                         NormalisableRange<float> (20.f, 20000.f, 0.f, 0.3f), defF[b]));
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { bandId (e, b, "gain"), 1 }, n + " Gain",
                         NormalisableRange<float> (-18.f, 18.f, 0.01f), 0.f));
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { bandId (e, b, "q"), 1 }, n + " Q",
                         NormalisableRange<float> (0.1f, 18.f, 0.f, 0.4f), (b == 0 || b == 5) ? 0.7f : 1.0f));
            p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { bandId (e, b, "ms"), 1 }, n + " Canal",
                         StringArray { "Stereo", "Mid", "Side" }, 0));
        }
    }

    for (int s = 0; s < kSlots; ++s)
    {
        const String n = "Motion " + String (s + 1);
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "mot" + String (s) + "_on", 1 }, n + " Play", false));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mot" + String (s) + "_rate", 1 }, n + " Rate",
                     NormalisableRange<float> (0.1f, 8.f, 0.f, 0.5f), 1.f));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mot" + String (s) + "_depth", 1 }, n + " Depth",
                     NormalisableRange<float> (0.f, 1.f, 0.001f), 1.f));
    }

    auto F = [&] (const char* id, const char* name, float lo, float hi, float def, float step = 0.001f)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def)); };

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "pre_type", 1 }, "Pre-Distortion",
                 StringArray { "Clip Color", "Tube", "Diode", "Fold" }, 0));
    F ("pre_amt", "Pre Amount", 0.f, 1.f, 0.3f);
    F ("wave_amt", "Waveshaper", 0.f, 1.f, 0.f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "fin_type", 1 }, "Final Distortion",
                 StringArray { "Warm", "Fuzz", "Destroy" }, 0));
    F ("fin_amt", "Final Amount", 0.f, 1.f, 0.f);
    F ("col_tilt", "Color Tilt", -1.f, 1.f, 0.f);
    F ("col_exc", "Color Exciter", 0.f, 1.f, 0.f);
    F ("col_bits", "Color Bits", 2.f, 16.f, 16.f, 1.f);
    F ("col_down", "Color Downsample", 1.f, 32.f, 1.f, 1.f);
    F ("mix", "Mix", 0.f, 1.f, 1.f);
    F ("out_db", "Output", -24.f, 12.f, 0.f, 0.1f);

    return { p.begin(), p.end() };
}

ShakeBreakerProcessor::ShakeBreakerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (int e = 0; e < kEQs; ++e)
    {
        eqOn[e] = apvts.getRawParameterValue ("eq" + String (e) + "_on");
        for (int b = 0; b < kBands; ++b)
        {
            eqFreq[e][b]   = apvts.getRawParameterValue (bandId (e, b, "freq"));
            eqGain[e][b]   = apvts.getRawParameterValue (bandId (e, b, "gain"));
            eqQ[e][b]      = apvts.getRawParameterValue (bandId (e, b, "q"));
            eqTarget[e][b] = apvts.getRawParameterValue (bandId (e, b, "ms"));
            shownOct[e][b] = 0.f; shownDb[e][b] = 0.f;
        }
    }
    for (int s = 0; s < kSlots; ++s)
    {
        motOn[s]    = apvts.getRawParameterValue ("mot" + String (s) + "_on");
        motRate[s]  = apvts.getRawParameterValue ("mot" + String (s) + "_rate");
        motDepth[s] = apvts.getRawParameterValue ("mot" + String (s) + "_depth");
        motionLen[s] = 0; motionEq[s] = 0; motionBand[s] = 0;
    }
    preType = apvts.getRawParameterValue ("pre_type");  preAmt = apvts.getRawParameterValue ("pre_amt");
    waveAmt = apvts.getRawParameterValue ("wave_amt");
    finType = apvts.getRawParameterValue ("fin_type");  finAmt = apvts.getRawParameterValue ("fin_amt");
    colTilt = apvts.getRawParameterValue ("col_tilt");  colExc = apvts.getRawParameterValue ("col_exc");
    colBits = apvts.getRawParameterValue ("col_bits");  colDown = apvts.getRawParameterValue ("col_down");
    mixP = apvts.getRawParameterValue ("mix");          outDb = apvts.getRawParameterValue ("out_db");
}

bool ShakeBreakerProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void ShakeBreakerProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    for (auto& e : bands) for (auto& b : e) for (auto& f : b) f.reset();
    for (int i = 0; i < 2; ++i) { lpTilt[i] = lpExc[i] = hold[i] = dcX[i] = dcY[i] = 0; dsCount[i] = 0; }
    for (auto& ph : motPhase) ph = 0;
}

// ---------- Capture Motion ----------
void ShakeBreakerProcessor::commitMotion (int slot, int eq, int band, const std::vector<float>& oct, const std::vector<float>& db)
{
    if (slot < 0 || slot >= kSlots) return;
    const int n = (int) std::min<size_t> (std::min (oct.size(), db.size()), (size_t) kMotionMax);
    {
        const SpinLock::ScopedLockType sl (motionLock);
        auto& m = motions[slot];
        m.eq = eq; m.band = band; m.length = n;
        for (int i = 0; i < n; ++i) { m.oct[i] = oct[(size_t) i]; m.db[i] = db[(size_t) i]; }
    }
    motPhase[slot] = 0;
    motionEq[slot] = eq; motionBand[slot] = band; motionLen[slot] = n;
}

void ShakeBreakerProcessor::clearMotion (int slot)
{
    if (slot < 0 || slot >= kSlots) return;
    { const SpinLock::ScopedLockType sl (motionLock); motions[slot].length = 0; }
    motionLen[slot] = 0;
}

void ShakeBreakerProcessor::computeMotion (int len, bool haveMotion)
{
    for (int e = 0; e < kEQs; ++e) for (int b = 0; b < kBands; ++b) { offOct[e][b] = 0; offDb[e][b] = 0; }
    if (! haveMotion) return;
    const double dt = len / sampleRate;
    for (int s = 0; s < kSlots; ++s)
    {
        const auto& m = motions[s];
        if (motOn[s]->load() < 0.5f || m.length < 2) continue;
        const double period = m.length / (double) kMotionHz;
        motPhase[s] = std::fmod (motPhase[s] + dt * motRate[s]->load(), period);
        const double idx = motPhase[s] * kMotionHz;
        const int i0 = std::min ((int) idx, m.length - 1), i1 = (i0 + 1) % m.length;
        const float fr = (float) (idx - i0), depth = motDepth[s]->load();
        offOct[m.eq][m.band] += (m.oct[i0] + (m.oct[i1] - m.oct[i0]) * fr) * depth;
        offDb[m.eq][m.band]  += (m.db[i0]  + (m.db[i1]  - m.db[i0])  * fr) * depth;
    }
}

void ShakeBreakerProcessor::updateCoeffs()
{
    for (int e = 0; e < kEQs; ++e)
        for (int b = 0; b < kBands; ++b)
        {
            const float f = eqFreq[e][b]->load() * std::exp2 (offOct[e][b]);
            const float g = std::clamp (eqGain[e][b]->load() + offDb[e][b], -24.f, 24.f);
            bandActive[e][b] = std::abs (g) > 0.02f;
            if (! bandActive[e][b]) continue;
            const int type = b == 0 ? 0 : (b == kBands - 1 ? 2 : 1);
            const auto c = makeBand (type, sampleRate, f, g, eqQ[e][b]->load());
            bands[e][b][0].c = c; bands[e][b][1].c = c;
        }
}

void ShakeBreakerProcessor::processEQ (int e, float* l, float* r, int len)
{
    bool anyMS = false;
    for (int b = 0; b < kBands; ++b)
    {
        if (! bandActive[e][b]) continue;
        const int t = (int) (eqTarget[e][b]->load() + 0.5f);
        if (t == 0)
            for (int i = 0; i < len; ++i) { l[i] = bands[e][b][0].process (l[i]); r[i] = bands[e][b][1].process (r[i]); }
        else anyMS = true;
    }
    if (! anyMS) return;

    float m[kChunk], s[kChunk];
    for (int i = 0; i < len; ++i) { m[i] = (l[i] + r[i]) * 0.5f; s[i] = (l[i] - r[i]) * 0.5f; }
    for (int b = 0; b < kBands; ++b)
    {
        if (! bandActive[e][b]) continue;
        const int t = (int) (eqTarget[e][b]->load() + 0.5f);
        if (t == 1) for (int i = 0; i < len; ++i) m[i] = bands[e][b][0].process (m[i]);
        else if (t == 2) for (int i = 0; i < len; ++i) s[i] = bands[e][b][1].process (s[i]);
    }
    for (int i = 0; i < len; ++i) { l[i] = m[i] + s[i]; r[i] = m[i] - s[i]; }
}

void ShakeBreakerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    const SpinLock::ScopedTryLockType lock (motionLock);
    const bool haveMotion = lock.isLocked();

    const int pT = (int) (preType->load() + 0.5f), fT = (int) (finType->load() + 0.5f);
    const float tPre = preAmt->load(), tWave = waveAmt->load(), tFin = finAmt->load();
    const float tTilt = colTilt->load(), tExc = colExc->load(), tMix = mixP->load();
    const float tOut = std::pow (10.f, outDb->load() / 20.f);
    const float bits = colBits->load();
    const int   down = (int) (colDown->load() + 0.5f);
    const float aTilt = 1.f - std::exp (-6.2831853f * 650.f / (float) sampleRate);
    const float aExc  = 1.f - std::exp (-6.2831853f * 3000.f / (float) sampleRate);

    for (int pos = 0; pos < n; pos += kChunk)
    {
        const int len = std::min (kChunk, n - pos);
        float* l = L + pos; float* r = R + pos;

        computeMotion (len, haveMotion);
        updateCoeffs();

        // suavizado de parámetros por bloque
        sPre  += (tPre  - sPre)  * 0.25f;  sWave += (tWave - sWave) * 0.25f;  sFin += (tFin - sFin) * 0.25f;
        sTilt += (tTilt - sTilt) * 0.25f;  sExc  += (tExc  - sExc)  * 0.25f;
        sMix  += (tMix  - sMix)  * 0.25f;  sOut  += (tOut  - sOut)  * 0.25f;

        float dryL[kChunk], dryR[kChunk];
        for (int i = 0; i < len; ++i) { dryL[i] = l[i]; dryR[i] = r[i]; }

        // 1) EQ Pre
        if (eqOn[0]->load() > 0.5f) processEQ (0, l, r, len);

        // 2) Pre-distorsión
        {
            const float drive = std::pow (10.f, sPre * 30.f / 20.f), blend = std::min (1.f, sPre * 4.f);
            if (blend > 0.f)
                for (int i = 0; i < len; ++i)
                {
                    l[i] += (preShape (pT, l[i] * drive) - l[i]) * blend;
                    r[i] += (preShape (pT, r[i] * drive) - r[i]) * blend;
                }
        }
        // 3) EQ 1 (mid/side)
        if (eqOn[1]->load() > 0.5f) processEQ (1, l, r, len);

        // 4) Waveshaper agresivo
        {
            const float blend = std::min (1.f, sWave * 4.f);
            if (blend > 0.f)
                for (int i = 0; i < len; ++i)
                {
                    l[i] += (waveShape (l[i], sWave) - l[i]) * blend;
                    r[i] += (waveShape (r[i], sWave) - r[i]) * blend;
                }
        }
        // 5) EQ 2 (mid/side)
        if (eqOn[2]->load() > 0.5f) processEQ (2, l, r, len);

        // 6) Distorsión final
        {
            const float blend = std::min (1.f, sFin * 4.f);
            if (blend > 0.f)
                for (int i = 0; i < len; ++i)
                {
                    l[i] += (finalShape (fT, l[i], sFin) - l[i]) * blend;
                    r[i] += (finalShape (fT, r[i], sFin) - r[i]) * blend;
                }
        }
        // 7) Color (efectos ocultos) + DC + salida + mix
        const float lg = std::pow (10.f, -sTilt * 6.f / 20.f), hg = std::pow (10.f, sTilt * 6.f / 20.f);
        const float q = std::pow (2.f, bits - 1.f);
        for (int ch = 0; ch < 2; ++ch)
        {
            float* x = ch == 0 ? l : r;
            const float* dry = ch == 0 ? dryL : dryR;
            for (int i = 0; i < len; ++i)
            {
                float y = x[i];
                lpTilt[ch] += aTilt * (y - lpTilt[ch]);
                y = lpTilt[ch] * lg + (y - lpTilt[ch]) * hg;
                lpExc[ch] += aExc * (y - lpExc[ch]);
                y += sExc * std::tanh ((y - lpExc[ch]) * 6.f) * 0.5f;
                if (bits < 15.5f) y = std::round (y * q) / q;
                if (down > 1) { if (dsCount[ch] == 0) hold[ch] = y; dsCount[ch] = (dsCount[ch] + 1) % down; y = hold[ch]; }
                const float dc = y - dcX[ch] + 0.995f * dcY[ch];
                dcX[ch] = y; dcY[ch] = dc;
                y = dc * sOut;
                y = dry[i] * (1.f - sMix) + y * sMix;
                if (! std::isfinite (y)) y = 0.f;
                x[i] = std::clamp (y, -2.f, 2.f);
            }
        }
    }
    for (int e = 0; e < kEQs; ++e) for (int b = 0; b < kBands; ++b) { shownOct[e][b] = offOct[e][b]; shownDb[e][b] = offDb[e][b]; }
}

// ---------- Estado ----------
void ShakeBreakerProcessor::getStateInformation (MemoryBlock& dest)
{
    auto xml = apvts.copyState().createXml();
    {
        const SpinLock::ScopedLockType sl (motionLock);
        for (int s = 0; s < kSlots; ++s)
        {
            const auto& m = motions[s];
            if (m.length < 2) continue;
            auto* c = xml->createNewChildElement ("MOTION");
            c->setAttribute ("slot", s); c->setAttribute ("eq", m.eq);
            c->setAttribute ("band", m.band); c->setAttribute ("len", m.length);
            MemoryBlock mb;
            mb.append (m.oct, (size_t) m.length * sizeof (float));
            mb.append (m.db,  (size_t) m.length * sizeof (float));
            c->setAttribute ("data", mb.toBase64Encoding());
        }
    }
    copyXmlToBinary (*xml, dest);
}

void ShakeBreakerProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;

    std::vector<std::unique_ptr<XmlElement>> saved;
    while (auto* c = xml->getChildByName ("MOTION"))
    {
        saved.push_back (std::make_unique<XmlElement> (*c));
        xml->removeChildElement (c, true);
    }
    if (xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (ValueTree::fromXml (*xml));

    for (int s = 0; s < kSlots; ++s) clearMotion (s);
    for (auto& c : saved)
    {
        const int s = c->getIntAttribute ("slot"), len = c->getIntAttribute ("len");
        MemoryBlock mb;
        if (! mb.fromBase64Encoding (c->getStringAttribute ("data"))) continue;
        if (len < 2 || len > kMotionMax || mb.getSize() < (size_t) len * 2 * sizeof (float)) continue;
        std::vector<float> o ((size_t) len), d ((size_t) len);
        std::memcpy (o.data(), mb.getData(), (size_t) len * sizeof (float));
        std::memcpy (d.data(), static_cast<const char*> (mb.getData()) + (size_t) len * sizeof (float), (size_t) len * sizeof (float));
        commitMotion (s, jlimit (0, kEQs - 1, c->getIntAttribute ("eq")), jlimit (0, kBands - 1, c->getIntAttribute ("band")), o, d);
    }
}

AudioProcessorEditor* ShakeBreakerProcessor::createEditor() { return new ShakeBreakerEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ShakeBreakerProcessor(); }
