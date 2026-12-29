#include "PluginEditor.h"

using namespace juce;
using namespace sb;

static const Colour kBg     (0xff12141a);
static const Colour kPanel  (0xff1b1e27);
static const Colour kAccent (0xffff6a3d);
static const Colour kBandCol[6] = { Colour (0xffff5a5a), Colour (0xffffa63d), Colour (0xffe8e03d),
                                    Colour (0xff4fe08a), Colour (0xff3dc1ff), Colour (0xffb06bff) };

//==============================================================================
EQView::EQView (ShakeBreakerProcessor& p) : proc (p) { startTimerHz (60); }

float EQView::xOf (float f) const { auto a = area(); return a.getX() + a.getWidth() * std::log (f / 20.f) / std::log (1000.f); }
float EQView::yOf (float g) const { auto a = area(); return a.getY() + a.getHeight() * (0.5f - g / 36.f); }
float EQView::fOf (float x) const { auto a = area(); return 20.f * std::pow (1000.f, jlimit (0.f, 1.f, (x - a.getX()) / a.getWidth())); }
float EQView::gOf (float y) const { auto a = area(); return jlimit (-18.f, 18.f, (0.5f - (y - a.getY()) / a.getHeight()) * 36.f); }

RangedAudioParameter* EQView::par (int b, const char* n) const
{
    return proc.apvts.getParameter ("eq" + String (eq) + "_b" + String (b) + "_" + n);
}
float EQView::val (int b, const char* n) const { auto* p = par (b, n); return p->convertFrom0to1 (p->getValue()); }
void EQView::setVal (int b, const char* n, float v) { auto* p = par (b, n); p->setValueNotifyingHost (p->convertTo0to1 (v)); }

int EQView::hit (Point<float> pt) const
{
    int best = -1; float bd = 14.f;
    for (int b = 0; b < kBands; ++b)
    {
        const float f = val (b, "freq") * std::exp2 (proc.shownOct[eq][b].load());
        const float g = val (b, "gain") + proc.shownDb[eq][b].load();
        const float d = pt.getDistanceFrom ({ xOf (jlimit (20.f, 20000.f, f)), yOf (jlimit (-18.f, 18.f, g)) });
        if (d < bd) { bd = d; best = b; }
    }
    return best;
}

void EQView::paint (Graphics& g)
{
    auto a = area();
    g.setColour (kPanel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    g.setColour (Colours::white.withAlpha (0.07f));
    for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f }) g.drawVerticalLine ((int) xOf (f), a.getY(), a.getBottom());
    for (float db : { -12.f, -6.f, 0.f, 6.f, 12.f }) g.drawHorizontalLine ((int) yOf (db), a.getX(), a.getRight());
    g.setColour (Colours::white.withAlpha (0.35f)); g.setFont (10.f);
    const float lblF[3] = { 100.f, 1000.f, 10000.f };
    const char* lblT[3] = { "100", "1k", "10k" };
    for (int i = 0; i < 3; ++i)
        g.drawText (lblT[i], (int) xOf (lblF[i]) + 2, (int) a.getBottom() - 12, 30, 12, Justification::left);

    // curva total
    const double sr = proc.getSR() > 0 ? proc.getSR() : 44100.0;
    Path curve;
    for (int i = 0; i <= 300; ++i)
    {
        const float f = 20.f * std::pow (1000.f, i / 300.f);
        double db = 0;
        for (int b = 0; b < kBands; ++b)
        {
            const float gain = val (b, "gain") + proc.shownDb[eq][b].load();
            if (std::abs (gain) < 0.02f) continue;
            const auto c = makeBand (b == 0 ? 0 : (b == 5 ? 2 : 1), sr, val (b, "freq") * std::exp2 (proc.shownOct[eq][b].load()), gain, val (b, "q"));
            db += magnitudeDb (c, f, sr);
        }
        const float x = xOf (f), y = yOf ((float) jlimit (-18.0, 18.0, db));
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }
    g.setColour (kAccent); g.strokePath (curve, PathStrokeType (2.f));

    for (int b = 0; b < kBands; ++b)
    {
        const float f = val (b, "freq") * std::exp2 (proc.shownOct[eq][b].load());
        const float gn = val (b, "gain") + proc.shownDb[eq][b].load();
        const float x = xOf (jlimit (20.f, 20000.f, f)), y = yOf (jlimit (-18.f, 18.f, gn));
        const float r = b == selBand ? 8.f : 6.f;
        g.setColour (kBandCol[b]);
        g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
        g.setColour (Colours::black.withAlpha (0.7f)); g.setFont (Font (FontOptions (10.f, Font::bold)));
        g.drawText (String (b + 1), (int) (x - r), (int) (y - r), (int) (2 * r), (int) (2 * r), Justification::centred);
        if (b == selBand) { g.setColour (Colours::white); g.drawEllipse (x - r, y - r, 2 * r, 2 * r, 1.5f); }
    }
    if (capturing)
    {
        g.setColour (Colours::red); g.fillEllipse (a.getRight() - 70.f, a.getY() + 6.f, 10.f, 10.f);
        g.setColour (Colours::white); g.setFont (12.f);
        g.drawText ("REC " + String (captureSlot + 1), (int) a.getRight() - 56, (int) a.getY() + 3, 52, 16, Justification::left);
    }
}

void EQView::mouseDown (const MouseEvent& e)
{
    const int b = hit (e.position);
    if (b < 0) return;
    selBand = b; dragBand = b;
    if (onBandSelected) onBandSelected (b);
    par (b, "freq")->beginChangeGesture(); par (b, "gain")->beginChangeGesture();
    startF = curF = val (b, "freq"); startG = curG = val (b, "gain");
    if (captureArmed)
    {
        capturing = true; capOct.clear(); capDb.clear();
        capOct.push_back (0.f); capDb.push_back (0.f);
    }
    repaint();
}

void EQView::mouseDrag (const MouseEvent& e)
{
    if (dragBand < 0) return;
    const float offO = proc.shownOct[eq][dragBand].load(), offD = proc.shownDb[eq][dragBand].load();
    float f = jlimit (20.f, 20000.f, fOf (e.position.x) / std::exp2 (offO));
    float gn = jlimit (-18.f, 18.f, gOf (e.position.y) - offD);
    setVal (dragBand, "freq", f); setVal (dragBand, "gain", gn);
    curF = f; curG = gn;
}

void EQView::timerCallback()
{
    if (capturing && (int) capOct.size() < kMotionMax - 10)
    {
        capOct.push_back (std::log2 (curF / startF));
        capDb.push_back (curG - startG);
    }
    repaint();
}

void EQView::mouseUp (const MouseEvent&)
{
    if (dragBand < 0) return;
    const int b = dragBand;
    par (b, "freq")->endChangeGesture(); par (b, "gain")->endChangeGesture();
    if (capturing && capOct.size() >= 6)
    {
        // rampa de retorno al origen para que el loop sea suave
        const float o = capOct.back(), d = capDb.back();
        for (int k = 1; k <= 8; ++k) { const float t = k / 8.f; capOct.push_back (o * (1.f - t)); capDb.push_back (d * (1.f - t)); }
        proc.commitMotion (captureSlot, eq, b, capOct, capDb);
        if (auto* on = proc.apvts.getParameter ("mot" + String (captureSlot) + "_on"))
        { on->beginChangeGesture(); on->setValueNotifyingHost (1.f); on->endChangeGesture(); }
        if (onCaptured) onCaptured();
    }
    capturing = false; dragBand = -1;
    repaint();
}

void EQView::mouseDoubleClick (const MouseEvent& e)
{
    const int b = hit (e.position);
    if (b < 0) return;
    par (b, "gain")->beginChangeGesture(); setVal (b, "gain", 0.f); par (b, "gain")->endChangeGesture();
}

void EQView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    int b = hit (e.position); if (b < 0) b = selBand;
    auto* q = par (b, "q");
    q->beginChangeGesture();
    setVal (b, "q", jlimit (0.1f, 18.f, val (b, "q") * std::exp (w.deltaY * 0.8f)));
    q->endChangeGesture();
}

//==============================================================================
ShakeBreakerEditor::ShakeBreakerEditor (ShakeBreakerProcessor& p)
    : AudioProcessorEditor (&p), proc (p), view (p)
{
    setSize (940, 640);

    addAndMakeVisible (view);
    view.onBandSelected = [this] (int) { bindBand(); };
    view.onCaptured = [this]
    {
        view.captureSlot = (view.captureSlot + 1) % kSlots;
        recBtn[view.captureSlot].setToggleState (true, dontSendNotification);
    };

    const char* tabNames[3] = { "EQ PRE", "EQ 1", "EQ 2" };
    for (int i = 0; i < 3; ++i)
    {
        eqTab[i].setButtonText (tabNames[i]);
        eqTab[i].setClickingTogglesState (true);
        eqTab[i].setRadioGroupId (101);
        eqTab[i].setColour (TextButton::buttonOnColourId, kAccent);
        eqTab[i].onClick = [this, i] { selectEQ (i); };
        addAndMakeVisible (eqTab[i]);
    }
    eqTab[0].setToggleState (true, dontSendNotification);
    addAndMakeVisible (eqOnBtn);
    captureBtn.onClick = [this] { view.captureArmed = captureBtn.getToggleState(); };
    addAndMakeVisible (captureBtn);

    addKnob (kFreq, "Freq", "eq0_b0_freq");
    addKnob (kGain, "Gain", "eq0_b0_gain");
    addKnob (kQ,    "Q",    "eq0_b0_q");
    targetBox.addItemList ({ "Stereo", "Mid", "Side" }, 1);
    addAndMakeVisible (targetBox);
    targetLbl.setText ("Canal (M/S)", dontSendNotification); targetLbl.setFont (Font (FontOptions (11.f)));
    addAndMakeVisible (targetLbl);

    for (int s = 0; s < kSlots; ++s)
    {
        recBtn[s].setButtonText ("REC " + String (s + 1));
        recBtn[s].setClickingTogglesState (true);
        recBtn[s].setRadioGroupId (102);
        recBtn[s].setColour (TextButton::buttonOnColourId, Colours::red);
        recBtn[s].onClick = [this, s] { view.captureSlot = s; };
        addAndMakeVisible (recBtn[s]);
        playBtn[s].setButtonText ("Play");
        addAndMakeVisible (playBtn[s]);
        playAtt[s] = std::make_unique<BA> (proc.apvts, "mot" + String (s) + "_on", playBtn[s]);
        addKnob (kRate[s], "Rate", "mot" + String (s) + "_rate");
        addKnob (kDepth[s], "Depth", "mot" + String (s) + "_depth");
        clearBtn[s].setButtonText ("X");
        clearBtn[s].onClick = [this, s] { proc.clearMotion (s); };
        addAndMakeVisible (clearBtn[s]);
        infoLbl[s].setFont (Font (FontOptions (11.f)));
        addAndMakeVisible (infoLbl[s]);
    }
    recBtn[0].setToggleState (true, dontSendNotification);

    preBox.addItemList ({ "Clip Color", "Tube", "Diode", "Fold" }, 1);
    finBox.addItemList ({ "Warm", "Fuzz", "Destroy" }, 1);
    addAndMakeVisible (preBox); addAndMakeVisible (finBox);
    preAtt = std::make_unique<CA> (proc.apvts, "pre_type", preBox);
    finAtt = std::make_unique<CA> (proc.apvts, "fin_type", finBox);
    addKnob (kPre, "Drive", "pre_amt");   addKnob (kWave, "Waveshaper", "wave_amt"); addKnob (kFin, "Amount", "fin_amt");
    addKnob (kTilt, "Tilt", "col_tilt");  addKnob (kExc, "Exciter", "col_exc");
    addKnob (kBits, "Bits", "col_bits");  addKnob (kDown, "Downsmp", "col_down");
    addKnob (kMix, "Mix", "mix");         addKnob (kOut, "Out dB", "out_db");

    selectEQ (0);
    startTimerHz (8);
}

ShakeBreakerEditor::~ShakeBreakerEditor() = default;

void ShakeBreakerEditor::addKnob (Knob& k, const String& name, const String& id)
{
    k.s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (Slider::TextBoxBelow, false, 66, 16);
    k.s.setColour (Slider::rotarySliderFillColourId, kAccent);
    addAndMakeVisible (k.s);
    k.l.setText (name, dontSendNotification);
    k.l.setJustificationType (Justification::centred);
    k.l.setFont (Font (FontOptions (11.f)));
    addAndMakeVisible (k.l);
    k.att = std::make_unique<SA> (proc.apvts, id, k.s);
}

void ShakeBreakerEditor::bindBand()
{
    const String pre = "eq" + String (curEQ) + "_b" + String (view.selBand) + "_";
    kFreq.att.reset(); kGain.att.reset(); kQ.att.reset(); targetAtt.reset();
    kFreq.att = std::make_unique<SA> (proc.apvts, pre + "freq", kFreq.s);
    kGain.att = std::make_unique<SA> (proc.apvts, pre + "gain", kGain.s);
    kQ.att    = std::make_unique<SA> (proc.apvts, pre + "q", kQ.s);
    targetAtt = std::make_unique<CA> (proc.apvts, pre + "ms", targetBox);
    kFreq.l.setText ("Freq B" + String (view.selBand + 1), dontSendNotification);
}

void ShakeBreakerEditor::selectEQ (int e)
{
    curEQ = e; view.eq = e;
    eqOnAtt.reset();
    eqOnAtt = std::make_unique<BA> (proc.apvts, "eq" + String (e) + "_on", eqOnBtn);
    bindBand();
    repaint();
}

void ShakeBreakerEditor::timerCallback()
{
    static const char* names[3] = { "Pre", "EQ1", "EQ2" };
    for (int s = 0; s < kSlots; ++s)
    {
        const int len = proc.motionLen[s].load();
        infoLbl[s].setText (len > 1 ? String (names[proc.motionEq[s].load()]) + " · B" + String (proc.motionBand[s].load() + 1)
                                      + " · " + String (len / (float) kMotionHz, 1) + " s"
                                    : String ("vacío"), dontSendNotification);
    }
}

void ShakeBreakerEditor::place (Knob& k, int x, int y)
{
    k.l.setBounds (x, y, 72, 14);
    k.s.setBounds (x, y + 14, 72, 74);
}

void ShakeBreakerEditor::paint (Graphics& g)
{
    g.fillAll (kBg);
    g.setColour (Colours::white); g.setFont (Font (FontOptions (22.f, Font::bold)));
    g.drawText ("SHAKE", 14, 8, 70, 30, Justification::left);
    g.setColour (kAccent); g.drawText ("BREAKER", 80, 8, 120, 30, Justification::left);

    auto panel = [&] (Rectangle<int> r, const String& title)
    {
        g.setColour (kPanel); g.fillRoundedRectangle (r.toFloat(), 8.f);
        g.setColour (Colours::white.withAlpha (0.55f)); g.setFont (Font (FontOptions (11.f, Font::bold)));
        g.drawText (title, r.getX() + 10, r.getY() + 4, r.getWidth() - 20, 14, Justification::left);
    };
    panel ({ 640, 46, 290, 270 }, "MOTION  (captura hasta 4 movimientos)");
    panel ({ 10, 322, 620, 100 }, "BANDA SELECCIONADA");
    panel ({ 10, 432, 250, 198 }, "BREAK IT · PRE + WAVESHAPER");
    panel ({ 270, 432, 140, 198 }, "FINAL");
    panel ({ 420, 432, 330, 198 }, "COLOR (efectos ocultos)");
    panel ({ 760, 432, 170, 198 }, "SALIDA");
    panel ({ 640, 322, 290, 100 }, "AYUDA");
    g.setColour (Colours::white.withAlpha (0.6f)); g.setFont (11.f);
    g.drawFittedText ("Arrastra los puntos del EQ. Doble clic = gain 0. Rueda = Q.\nActiva CAPTURE MOTION, elige REC 1-4 y mueve un punto: se graba y se reproduce en bucle.",
                      { 650, 340, 270, 78 }, Justification::topLeft, 5);
    g.drawText ("Orden: EQ Pre > Pre-Dist > EQ 1 > Waveshaper > EQ 2 > Final > Color", 10, 624, 620, 14, Justification::left);
}

void ShakeBreakerEditor::resized()
{
    for (int i = 0; i < 3; ++i) eqTab[i].setBounds (230 + i * 70, 10, 66, 26);
    eqOnBtn.setBounds (445, 10, 56, 26);
    captureBtn.setBounds (505, 10, 150, 26);
    view.setBounds (10, 46, 620, 270);

    place (kFreq, 20, 336); place (kGain, 100, 336); place (kQ, 180, 336);
    targetLbl.setBounds (280, 344, 100, 14); targetBox.setBounds (280, 360, 110, 24);

    for (int s = 0; s < kSlots; ++s)
    {
        const int y = 64 + s * 62;
        recBtn[s].setBounds (648, y, 54, 22);
        playBtn[s].setBounds (648, y + 26, 54, 22);
        clearBtn[s].setBounds (706, y, 24, 22);
        infoLbl[s].setBounds (648, y + 46, 100, 14);
        kRate[s].l.setBounds (748, y - 2, 80, 12);   kRate[s].s.setBounds (748, y + 8, 80, 52);
        kDepth[s].l.setBounds (838, y - 2, 80, 12);  kDepth[s].s.setBounds (838, y + 8, 80, 52);
        kRate[s].s.setTextBoxStyle (Slider::TextBoxRight, false, 34, 14);
        kDepth[s].s.setTextBoxStyle (Slider::TextBoxRight, false, 34, 14);
    }

    preBox.setBounds (20, 454, 110, 24);
    place (kPre, 20, 482); place (kWave, 120, 482);
    finBox.setBounds (280, 454, 120, 24);
    place (kFin, 304, 482);
    place (kTilt, 430, 454); place (kExc, 510, 454); place (kBits, 590, 454); place (kDown, 670, 454);
    place (kMix, 775, 454);  place (kOut, 855, 454);
}
