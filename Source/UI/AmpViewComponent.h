#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterIDs.h"
#include "CustomLookAndFeel.h"

class FlatResetIconButton : public juce::Button
{
public:
    explicit FlatResetIconButton(const juce::String& name = "FlatReset")
        : juce::Button(name) {}

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto b = getLocalBounds().toFloat().reduced(1.0f);
        const float r = 6.0f;

        juce::Colour bg = shouldDrawButtonAsDown
                        ? juce::Colour(0xff0284c7).withAlpha(0.95f)
                        : (shouldDrawButtonAsHighlighted
                           ? juce::Colour(0xff1e293b).withAlpha(0.96f)
                           : juce::Colour(0xff10141f).withAlpha(0.90f));

        g.setColour(bg);
        g.fillRoundedRectangle(b, r);
        g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff38bdf8) : juce::Colours::white.withAlpha(0.32f));
        g.drawRoundedRectangle(b, r, 1.1f);

        g.setColour(shouldDrawButtonAsDown ? juce::Colours::white : juce::Colour(0xffe2e8f0));
        g.setFont(juce::FontOptions(juce::jlimit(9.5f, 14.0f, b.getHeight() * 0.44f), juce::Font::bold));
        g.drawText("FLAT", b.toNearestInt(), juce::Justification::centred);
    }
};

class AmpViewComponent : public juce::Component,
                         private juce::AudioProcessorValueTreeState::Listener
{
public:
    std::function<void()> onFlatApplied;

    explicit AmpViewComponent(juce::AudioProcessorValueTreeState& state,
                            std::function<void(const juce::String&)> onHover = nullptr)
        : apvts(state), hoverCallback(std::move(onHover))
    {
        apvts.addParameterListener(ParamIDs::ampModel, this);
        apvts.addParameterListener(ParamIDs::ampBypass, this);

        addChildComponent(prevAmpBtn);
        addChildComponent(nextAmpBtn);
        addChildComponent(ampSelector);
        addAndMakeVisible(bypassBtn);
        addAndMakeVisible(flatResetBtn);

        const juce::StringArray models {
            "1. Fender Twin Reverb",
            "2. Vox AC30 Top Boost",
            "3. Mesa/Boogie Lone Star",
            "4. Friedman BE-100",
            "5. Soldano SLO-100",
            "6. Diezel VH4",
            "7. Peavey 5150",
            "8. PRS Archon",
            "9. Ampeg SVT Bass"
        };
        ampSelector.addItemList(models, 1);

        const char* shortNames[9] = {
            "TWIN '65", "AC30", "LONE STAR", "BE-100", "SLO-100", "VH4", "5150", "ARCHON", "SVT BASS"
        };
        for (int i = 0; i < 9; ++i)
        {
            quickAmpBtns[i].setButtonText(shortNames[i]);
            quickAmpBtns[i].setClickingTogglesState(false);
            quickAmpBtns[i].onClick = [this, i] { ampSelector.setSelectedItemIndex(i, juce::sendNotification); };
            addAndMakeVisible(quickAmpBtns[i]);
        }

        ampModelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::ampModel, ampSelector);
        bypassAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::ampBypass, bypassBtn);

        prevAmpBtn.onClick = [this]
        {
            int cur = ampSelector.getSelectedItemIndex();
            int next = (cur <= 0) ? 8 : cur - 1;
            ampSelector.setSelectedItemIndex(next, juce::sendNotification);
        };

        nextAmpBtn.onClick = [this]
        {
            int cur = ampSelector.getSelectedItemIndex();
            int next = (cur >= 8) ? 0 : cur + 1;
            ampSelector.setSelectedItemIndex(next, juce::sendNotification);
        };

        ampSelector.onChange = [this]
        {
            refreshAmpStyle();
        };

        flatResetBtn.onClick = [this]
        {
            applyFlatControlsForModel(ampSelector.getSelectedItemIndex());
            if (onFlatApplied)
                onFlatApplied();
            if (hoverCallback)
                hoverCallback("FLAT: Mandos del amplificador devueltos a posicion neutral (5.0) (deshacible con UNDO / Ctrl+Z).");
        };

        auto setupKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& name)
        {
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.setScrollWheelEnabled(true);
            addAndMakeVisible(s);

            l.setText(name, juce::dontSendNotification);
            l.setJustificationType(juce::Justification::centred);
            addAndMakeVisible(l);
        };

        setupKnob(gainSlider,     gainLabel,     "GAIN");
        setupKnob(bassSlider,     bassLabel,     "BASS");
        setupKnob(midSlider,      midLabel,      "MID");
        setupKnob(trebleSlider,   trebleLabel,   "TREBLE");
        setupKnob(presenceSlider, presenceLabel, "PRESENCE");
        setupKnob(depthSlider,    depthLabel,    "DEPTH");
        setupKnob(masterSlider,   masterLabel,   "MASTER");
        setupKnob(extra1Slider,   extra1Label,   "VOICING");
        setupKnob(extra2Slider,   extra2Label,   "DYNAMICS");

        gainAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampGain, gainSlider);
        bassAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampBass, bassSlider);
        midAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampMid, midSlider);
        trebleAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampTreble, trebleSlider);
        presenceAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampPresence, presenceSlider);
        depthAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampDepth, depthSlider);
        masterAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampMaster, masterSlider);
        extra1Att   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampExtra1, extra1Slider);
        extra2Att   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampExtra2, extra2Slider);

        addAndMakeVisible(switch1Btn);
        addAndMakeVisible(switch2Btn);
        switch1Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::ampSwitch1, switch1Btn);
        switch2Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::ampSwitch2, switch2Btn);

        installHoverHelp();
        refreshAmpStyle();
    }

    ~AmpViewComponent() override
    {
        apvts.removeParameterListener(ParamIDs::ampModel, this);
        apvts.removeParameterListener(ParamIDs::ampBypass, this);
    }

    void setInputDriveLevel(float preAmpPeak)
    {
        if (std::abs(preAmpPeak - preAmpDriveLevel) > 0.01f)
        {
            preAmpDriveLevel = preAmpPeak;
            repaint();
        }
    }

    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs(wheel.deltaY) < 0.001f)
            return;

        int cur = ampSelector.getSelectedItemIndex();
        int delta = (wheel.deltaY > 0.0f) ? -1 : 1;
        int next = (cur + delta + 9) % 9;
        selectAmpWithFlatControls(next);
    }

    void paint(juce::Graphics& g) override
    {
        const float w = (float)getWidth();
        const float s = w / 1060.0f;

        const int model = juce::jlimit(0, 8, (int)apvts.getRawParameterValue(ParamIDs::ampModel)->load());
        const bool bypassed = apvts.getRawParameterValue(ParamIDs::ampBypass)->load() > 0.5f;
        const AmpTheme t = getThemeForModel(model);
        const juce::Colour safeFaceText = SuiteLookAndFeel::getContrastingTextColour(t.faceplateBg);

        auto headBounds = getHeadRect();

        // Asa superior estilo cabezal boutique
        auto handleArea = juce::Rectangle<float>(headBounds.getCentreX() - 95.0f * s, headBounds.getY() - 12.0f * s, 190.0f * s, 14.0f * s);
        g.setColour(juce::Colour(0xff475569));
        g.fillRoundedRectangle(handleArea.getX(), handleArea.getY() + 4.0f * s, 20.0f * s, 10.0f * s, 3.0f * s);
        g.fillRoundedRectangle(handleArea.getRight() - 20.0f * s, handleArea.getY() + 4.0f * s, 20.0f * s, 10.0f * s, 3.0f * s);
        juce::ColourGradient leatherGrad(juce::Colour(0xff78350f), handleArea.getCentreX(), handleArea.getY(),
                                         juce::Colour(0xff451a03), handleArea.getCentreX(), handleArea.getBottom(), false);
        g.setGradientFill(leatherGrad);
        g.fillRoundedRectangle(handleArea.reduced(14.0f * s, 1.0f * s), 5.0f * s);
        g.setColour(juce::Colour(0xffd97706).withAlpha(0.55f));
        g.drawRoundedRectangle(handleArea.reduced(14.0f * s, 1.0f * s), 5.0f * s, 1.0f);

        // Sombra profunda del cabezal
        g.setColour(juce::Colours::black.withAlpha(0.74f));
        g.fillRoundedRectangle(headBounds.translated(0.0f, 8.0f * s), 14.0f * s);

        drawTolexOrMetal(g, headBounds, t, model, s);
        drawCornerProtectors(g, headBounds, t, s);

        g.setColour(t.pipingColor.withAlpha(0.85f));
        g.drawRoundedRectangle(headBounds.reduced(2.0f * s), 14.0f * s, 2.2f * s);

        const float insetX = 20.0f * s;
        const float insetY = 12.0f * s;
        const float grillH = headBounds.getHeight() * 0.34f;
        auto grillArea = headBounds.reduced(insetX, insetY).removeFromTop(grillH);
        drawGrille(g, grillArea, t, model, !bypassed, s);

        // Placa central del amplificador con contraste garantizado
        auto badge = grillArea.withSizeKeepingCentre(310.0f * s, 42.0f * s);
        g.setColour(juce::Colours::black.withAlpha(0.65f));
        g.fillRoundedRectangle(badge.translated(0.0f, 3.0f * s), 7.0f * s);

        juce::ColourGradient badgeGrad(t.faceplateBg.brighter(0.14f), badge.getX(), badge.getY(),
                                       t.faceplateBg.darker(0.18f), badge.getX(), badge.getBottom(), false);
        g.setGradientFill(badgeGrad);
        g.fillRoundedRectangle(badge, 7.0f * s);
        g.setColour(t.pipingColor);
        g.drawRoundedRectangle(badge, 7.0f * s, 1.6f * s);

        SuiteLookAndFeel::drawScrew(g, badge.getX() + 10.0f * s, badge.getCentreY(), 2.6f * s);
        SuiteLookAndFeel::drawScrew(g, badge.getRight() - 10.0f * s, badge.getCentreY(), 2.6f * s);

        g.setColour(safeFaceText);
        g.setFont(juce::FontOptions(juce::jlimit(13.5f, 25.0f, 18.5f * s), juce::Font::bold));
        g.drawText(t.displayTitle, badge.toNearestInt(), juce::Justification::centred);

        // Panel frontal de controles
        auto panelArea = headBounds.reduced(insetX, insetY).withTrimmedTop(grillH + 8.0f * s);
        drawFaceplate(g, panelArea, t, model, s);

        const float scrOff = 9.0f * s;
        const float scrR = 3.2f * s;
        SuiteLookAndFeel::drawScrew(g, panelArea.getX() + scrOff,     panelArea.getY() + scrOff,     scrR);
        SuiteLookAndFeel::drawScrew(g, panelArea.getRight() - scrOff, panelArea.getY() + scrOff,     scrR);
        SuiteLookAndFeel::drawScrew(g, panelArea.getX() + scrOff,     panelArea.getBottom() - scrOff, scrR);
        SuiteLookAndFeel::drawScrew(g, panelArea.getRight() - scrOff, panelArea.getBottom() - scrOff, scrR);

        // Indicador suave de GAIN / CLIP de entrada al ampli + Piloto Jewel
        const float ledCx = panelArea.getRight() - 34.0f * s;
        const float ledCy = panelArea.getY() + 21.0f * s;
        SuiteLookAndFeel::drawHardwareLed(g, ledCx, ledCy, 6.2f * s, !bypassed, t.ledColor);

        const float clipCx = ledCx - 98.0f * s;
        const float clipCy = ledCy;
        const bool isHot = preAmpDriveLevel > 0.65f;
        const bool isClipping = preAmpDriveLevel > 0.92f;
        juce::Colour clipCol = isClipping ? juce::Colour(0xffef4444)
                             : (isHot ? juce::Colour(0xfff59e0b) : juce::Colour(0xff22c55e));
        SuiteLookAndFeel::drawHardwareLed(g, clipCx, clipCy, 4.2f * s, preAmpDriveLevel > 0.08f, clipCol);

        g.setColour(isClipping ? juce::Colour(0xfffca5a5) : safeFaceText.withAlpha(0.95f));
        g.setFont(juce::FontOptions(juce::jlimit(8.5f, 13.0f, 10.0f * s), juce::Font::bold));
        g.drawText(isClipping ? "IN CLIP" : "IN DRIVE",
                   juce::Rectangle<float>(clipCx + 9.0f * s, clipCy - 8.0f * s, 68.0f * s, 16.0f * s).toNearestInt(),
                   juce::Justification::centredLeft);

        // Base estilo tolex de pantalla para la barra rapida de 9 amplis
        auto dockRect = getQuickDockRect();
        g.setColour(juce::Colour(0xff0b0f19).withAlpha(0.84f));
        g.fillRoundedRectangle(dockRect, 10.0f * s);
        g.setColour(juce::Colours::white.withAlpha(0.20f));
        g.drawRoundedRectangle(dockRect, 10.0f * s, 1.1f * s);
    }

    void resized() override
    {
        const float w = (float)getWidth();
        const float s = w / 1060.0f;
        auto S = [s](float v) { return juce::roundToInt(v * s); };

        auto topBar = getLocalBounds().reduced(S(46.0f), S(5.0f)).removeFromTop(S(28.0f));
        flatResetBtn.setBounds(topBar.removeFromRight(S(56.0f)));
        topBar.removeFromRight(S(10.0f));
        bypassBtn.setBounds(topBar.removeFromRight(S(122.0f)));

        auto headBounds = getHeadRect().toNearestInt();
        const int insetX = S(20.0f);
        const int insetY = S(12.0f);
        const int grillH = juce::roundToInt(headBounds.getHeight() * 0.34f);
        auto panelArea = headBounds.reduced(insetX, insetY).withTrimmedTop(grillH + S(8.0f));

        auto swRow = panelArea.reduced(S(24.0f), S(8.0f)).removeFromTop(S(26.0f));
        switch1Btn.setBounds(swRow.removeFromLeft(S(136.0f)));
        swRow.removeFromLeft(S(12.0f));
        switch2Btn.setBounds(swRow.removeFromLeft(S(136.0f)));

        auto controlsZone = panelArea.reduced(S(14.0f), S(6.0f)).withTrimmedTop(S(34.0f));
        const int totalCtrlH = juce::jmin(controlsZone.getHeight(), S(112.0f));
        auto centeredRow = controlsZone.withSizeKeepingCentre(controlsZone.getWidth(), totalCtrlH);

        juce::Slider* sliders[9] = {
            &gainSlider, &bassSlider, &midSlider, &trebleSlider,
            &presenceSlider, &depthSlider, &extra1Slider, &extra2Slider, &masterSlider
        };
        juce::Label* labels[9] = {
            &gainLabel, &bassLabel, &midLabel, &trebleLabel,
            &presenceLabel, &depthLabel, &extra1Label, &extra2Label, &masterLabel
        };

        const float labelFont = juce::jlimit(9.5f, 16.5f, 11.2f * s);
        const int labelH = S(18.0f);
        const int knobSide = juce::jmin(S(82.0f), totalCtrlH - labelH - S(2.0f));

        int slotW = centeredRow.getWidth() / 9;
        for (int i = 0; i < 9; ++i)
        {
            auto col = centeredRow.removeFromLeft(slotW);
            labels[i]->setFont(juce::FontOptions(labelFont, juce::Font::bold));
            labels[i]->setBounds(col.removeFromTop(labelH));
            sliders[i]->setBounds(col.withSizeKeepingCentre(knobSide, knobSide));
        }

        // Fila inferior de acceso directo a los 9 amplis
        auto dock = getQuickDockRect().toNearestInt().reduced(S(8.0f), S(5.0f));
        int btnW = dock.getWidth() / 9;
        for (int i = 0; i < 9; ++i)
        {
            auto slot = dock.removeFromLeft(btnW).reduced(S(3.0f), 0);
            quickAmpBtns[i].setBounds(slot);
        }
    }

private:
    juce::Rectangle<float> getHeadRect() const
    {
        const float w = (float)getWidth();
        const float h = (float)getHeight();
        const float s = w / 1060.0f;
        return juce::Rectangle<float>(46.0f * s, 44.0f * s, w - 92.0f * s, h - 98.0f * s);
    }

    juce::Rectangle<float> getQuickDockRect() const
    {
        const float w = (float)getWidth();
        const float h = (float)getHeight();
        const float s = w / 1060.0f;
        return juce::Rectangle<float>(46.0f * s, h - 44.0f * s, w - 92.0f * s, 36.0f * s);
    }

    struct AmpTheme
    {
        juce::String displayTitle;
        juce::Colour chassisBg;
        juce::Colour grillBg;
        juce::Colour grillPattern;
        juce::Colour faceplateBg;
        juce::Colour pipingColor;
        juce::Colour textColor;
        juce::Colour accentColor;
        juce::Colour knobBodyColor;
        juce::Colour ledColor;
        juce::String sw1Name;
        juce::String sw2Name;
        juce::String presName;
        juce::String extra1Name;
        juce::String extra2Name;
        juce::String sw1Help;
        juce::String sw2Help;
        juce::String presHelp;
        juce::String extra1Help;
        juce::String extra2Help;
    };

    static AmpTheme getThemeForModel(int model)
    {
        switch (model)
        {
            case 0:
                return { "TWIN REVERB '65", juce::Colour(0xff14161a), juce::Colour(0xff2b303a), juce::Colour(0xffcbd5e1),
                         juce::Colour(0xff111317), juce::Colour(0xffe2e8f0), juce::Colours::white,
                         juce::Colour(0xff38bdf8), juce::Colour(0xff1e222a), juce::Colour(0xff3b82f6),
                         "BRIGHT", "FAT", "PRESENCE", "BRILLIANCE", "HEADROOM",
                         "Realza el brillo cristalino en agudos limpios.",
                         "Engrosa graves y medios-bajos para acordes con cuerpo.",
                         "Ajusta el brillo de la etapa de potencia.",
                         "Ajuste fino de aire y ataque agudo del previo.",
                         "Ajuste de respuesta dinamica y techo limpio del cabezal." };
            case 1:
                return { "AC30 TOP BOOST", juce::Colour(0xff241712), juce::Colour(0xff3c2419), juce::Colour(0xffeab308),
                         juce::Colour(0xff6b1d26), juce::Colour(0xffe2b955), juce::Colour(0xfffef3c7),
                         juce::Colour(0xfffbbf24), juce::Colour(0xfff5ebd6), juce::Colour(0xffef4444),
                         "TOP BOOST", "HOT BOOST", "TOP CUT", "CHIME", "CLASS-A SAG",
                         "Activa el canal Top Boost con agudos definidos y medios vivos.",
                         "Aumenta la ganancia y el empuje del previo en el canal.",
                         "Recorta agudos extremos de forma suave y musical en la salida.",
                         "Realce de campanilleo caracteristico en medios-agudos.",
                         "Regula la compresion elastica de la etapa de potencia." };
            case 2:
                return { "LONE STAR BOUTIQUE", juce::Colour(0xff292118), juce::Colour(0xff423424), juce::Colour(0xffd6b98c),
                         juce::Colour(0xff1d1914), juce::Colour(0xffe6cca3), juce::Colour(0xfffaf3e8),
                         juce::Colour(0xffeab308), juce::Colour(0xff26211b), juce::Colour(0xff22c55e),
                         "BRIGHT", "DRIVE", "PRESENCE", "WARMTH", "SUSTAIN",
                         "Anade ataque y claridad en las frecuencias altas.",
                         "Activa mayor saturacion cremosa para solos y crunch denso.",
                         "Define el filo y la presencia final de potencia.",
                         "Aporta calidez en graves medios sin perder definicion.",
                         "Controla la compresion y el sustain en notas largas." };
            case 3:
                return { "BE-100 BRITISH", juce::Colour(0xff121316), juce::Colour(0xff202227), juce::Colour(0xff717a8a),
                         juce::Colour(0xff181715), juce::Colour(0xffd4af37), juce::Colour(0xfffef08a),
                         juce::Colour(0xfff59e0b), juce::Colour(0xff1c1d21), juce::Colour(0xffef4444),
                         "TIGHT", "HBE", "PRESENCE", "FAT", "THUMP",
                         "Aprieta los graves antes de saturar para riffs mas rapidos.",
                         "Activa el modo HBE con mas ganancia y saturacion armonica.",
                         "Ajusta el brillo de presencia de la etapa de potencia.",
                         "Engrosa la senal de entrada para mayor peso.",
                         "Controla el golpe grave de la etapa de potencia." };
            case 4:
                return { "SLO-100 LEAD", juce::Colour(0xff22262e), juce::Colour(0xff2f343f), juce::Colour(0xffcbd5e1),
                         juce::Colour(0xff191c22), juce::Colour(0xffe2e8f0), juce::Colours::white,
                         juce::Colour(0xff60a5fa), juce::Colour(0xffe2e8f0), juce::Colour(0xffa855f7),
                         "BRIGHT", "OVERDRIVE+", "PRESENCE", "LIQUID", "PUNCH",
                         "Abre los agudos del canal de ganancia para mayor ataque.",
                         "Eleva la saturacion y el empuje armonico del canal lead.",
                         "Afila o suaviza el rango alto en la etapa de potencia.",
                         "Suaviza el grano para un tono solista fluido y cantarin.",
                         "Refuerza el impacto transitorio en ataques de pua." };
            case 5:
                return { "VH4 GERMAN", juce::Colour(0xff12161f), juce::Colour(0xff181d28), juce::Colour(0xff93c5fd),
                         juce::Colour(0xff7e8a9e), juce::Colour(0xfff8fafc), juce::Colour(0xff090d16),
                         juce::Colour(0xff3b82f6), juce::Colour(0xff1b212c), juce::Colour(0xff38bdf8),
                         "TIGHT", "CH4 BOOST", "PRESENCE", "FOCUS", "LOW END",
                         "Controla y aprieta el grave para mantener precision en riffs.",
                         "Anade extra de ganancia y mordida en el canal de alta saturacion.",
                         "Ajusta la claridad y definicion de agudos de potencia.",
                         "Enfoca los medios para destacar en la mezcla.",
                         "Ajusta la profundidad y firmeza de los graves." };
            case 6:
                return { "5150 HIGH GAIN", juce::Colour(0xff101114), juce::Colour(0xff1a1c21), juce::Colour(0xff64748b),
                         juce::Colour(0xff15161a), juce::Colour(0xffef4444), juce::Colours::white,
                         juce::Colour(0xffef4444), juce::Colour(0xff1c1e24), juce::Colour(0xffef4444),
                         "TIGHT", "LEAD+", "PRESENCE", "BITE", "CRUNCH",
                         "Recorta exceso de graves previos para palm mutes mas firmes.",
                         "Aumenta la ganancia y saturacion agresiva del canal principal.",
                         "Controla el brillo metalico y la presencia de potencia.",
                         "Aumenta la mordida en medios-agudos.",
                         "Ajusta el grano y la agresividad general de la distorsion." };
            case 7:
                return { "ARCHON MODERN", juce::Colour(0xff101319), juce::Colour(0xff19202b), juce::Colour(0xff475569),
                         juce::Colour(0xff141924), juce::Colour(0xff60a5fa), juce::Colour(0xffe0f2fe),
                         juce::Colour(0xff38bdf8), juce::Colour(0xff1c222e), juce::Colour(0xff38bdf8),
                         "BRIGHT", "GAIN BOOST", "PRESENCE", "CLARITY", "SUB TIGHT",
                         "Aumenta la definicion aguda para afinaciones graves y djent.",
                         "Activa un extra de ganancia manteniendo separacion de notas.",
                         "Ajusta el brillo final de la etapa de potencia.",
                         "Mantiene cada cuerda clara incluso con mucha ganancia.",
                         "Controla el apriete de subgraves en afinaciones bajas." };
            case 8:
            default:
                return { "SVT CLASSIC BASS", juce::Colour(0xff121418), juce::Colour(0xff1d2129), juce::Colour(0xffcbd5e1),
                         juce::Colour(0xffb8c2d1), juce::Colour(0xffe2e8f0), juce::Colour(0xff090d16),
                         juce::Colour(0xff0ea5e9), juce::Colour(0xff191d24), juce::Colour(0xffef4444),
                         "ULTRA HI", "ULTRA LO", "PRESENCE", "SUB DRIVE", "TUBE SQUEEZE",
                         "Realza agudos y ataque de cuerdas para bajo moderno o slap.",
                         "Realza subgraves y da un ligero recorte medio clasico.",
                         "Define el brillo y ataque de la etapa de potencia.",
                         "Aporta calidez y saturacion suave a los graves del bajo.",
                         "Ajusta la compresion natural de valvulas en el bajo." };
        }
    }

    static void drawCornerProtectors(juce::Graphics& g, juce::Rectangle<float> b, const AmpTheme& t, float s)
    {
        const float cs = 22.0f * s;
        g.setColour(t.pipingColor.darker(0.35f));
        g.fillRoundedRectangle(b.getX(), b.getY(), cs, cs, 6.0f * s);
        g.fillRoundedRectangle(b.getRight() - cs, b.getY(), cs, cs, 6.0f * s);
        g.fillRoundedRectangle(b.getX(), b.getBottom() - cs, cs, cs, 6.0f * s);
        g.fillRoundedRectangle(b.getRight() - cs, b.getBottom() - cs, cs, cs, 6.0f * s);

        SuiteLookAndFeel::drawScrew(g, b.getX() + cs * 0.45f, b.getY() + cs * 0.45f, 2.5f * s);
        SuiteLookAndFeel::drawScrew(g, b.getRight() - cs * 0.45f, b.getY() + cs * 0.45f, 2.5f * s);
        SuiteLookAndFeel::drawScrew(g, b.getX() + cs * 0.45f, b.getBottom() - cs * 0.45f, 2.5f * s);
        SuiteLookAndFeel::drawScrew(g, b.getRight() - cs * 0.45f, b.getBottom() - cs * 0.45f, 2.5f * s);
    }

    static void drawTolexOrMetal(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& t, int model, float s)
    {
        if (model == 4 || model == 5)
        {
            juce::ColourGradient metalGrad(t.chassisBg.brighter(0.22f), bounds.getX(), bounds.getY(),
                                           t.chassisBg.darker(0.28f), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(metalGrad);
            g.fillRoundedRectangle(bounds, 14.0f * s);

            g.setColour(juce::Colours::white.withAlpha(0.04f));
            for (float y = bounds.getY() + 2.0f; y < bounds.getBottom(); y += 3.0f)
                g.drawHorizontalLine((int)y, bounds.getX() + 4.0f, bounds.getRight() - 4.0f);
        }
        else
        {
            g.setColour(t.chassisBg);
            g.fillRoundedRectangle(bounds, 14.0f * s);

            juce::Random rng(100 + model * 37);
            const int count = (int)(bounds.getWidth() * bounds.getHeight() * 0.015f);
            for (int i = 0; i < count; ++i)
            {
                float px = bounds.getX() + 4.0f + rng.nextFloat() * (bounds.getWidth() - 8.0f);
                float py = bounds.getY() + 4.0f + rng.nextFloat() * (bounds.getHeight() - 8.0f);
                bool lightSpeck = rng.nextBool();
                g.setColour(lightSpeck ? juce::Colours::white.withAlpha(0.045f) : juce::Colours::black.withAlpha(0.18f));
                g.fillRect(px, py, 2.0f, 1.5f);
            }
        }
    }

    static void drawGrille(juce::Graphics& g, juce::Rectangle<float> area, const AmpTheme& t, int model, bool isPoweredOn, float s)
    {
        g.setColour(t.grillBg);
        g.fillRoundedRectangle(area, 8.0f * s);

        g.saveState();
        juce::Path clip;
        clip.addRoundedRectangle(area, 8.0f * s);
        g.reduceClipRegion(clip);

        if (isPoweredOn)
        {
            const int numTubes = 4;
            const float span = area.getWidth() * 0.56f;
            const float startX = area.getCentreX() - span * 0.5f;
            for (int i = 0; i < numTubes; ++i)
            {
                float tx = startX + (span * i / (float)(numTubes - 1));
                float ty = area.getCentreY() + 4.0f * s;
                float glowR = 46.0f * s;
                juce::ColourGradient tubeGlow(juce::Colour(0xfff97316).withAlpha(0.30f), tx, ty,
                                              juce::Colours::transparentBlack, tx + glowR, ty + glowR, true);
                g.setGradientFill(tubeGlow);
                g.fillEllipse(tx - glowR, ty - glowR, glowR * 2.0f, glowR * 2.0f);

                g.setColour(juce::Colour(0xfffbbf24).withAlpha(0.32f));
                g.fillRoundedRectangle(tx - 4.0f * s, ty - 14.0f * s, 8.0f * s, 28.0f * s, 3.0f * s);
            }
        }

        g.setColour(t.grillPattern.withAlpha((model == 5 || model == 8) ? 0.50f : 0.36f));
        if (model == 1)
        {
            const float step = 18.0f * s;
            for (float x = area.getX() - area.getHeight(); x < area.getRight() + area.getHeight(); x += step)
            {
                g.drawLine(x, area.getY(), x + area.getHeight(), area.getBottom(), 1.3f * s);
                g.drawLine(x + area.getHeight(), area.getY(), x, area.getBottom(), 1.3f * s);
            }
        }
        else if (model == 4 || model == 6)
        {
            for (float y = area.getY() + 6.0f * s; y < area.getBottom(); y += 9.0f * s)
            {
                g.setColour(juce::Colours::black.withAlpha(0.55f));
                g.fillRect(area.getX(), y, area.getWidth(), 3.2f * s);
                g.setColour(t.grillPattern.withAlpha(0.32f));
                g.fillRect(area.getX(), y + 3.2f * s, area.getWidth(), 1.2f * s);
            }
        }
        else
        {
            const float step = 6.5f * s;
            for (float x = area.getX(); x < area.getRight(); x += step)
                g.drawLine(x, area.getY(), x, area.getBottom(), 1.0f);
            for (float y = area.getY(); y < area.getBottom(); y += step)
                g.drawLine(area.getX(), y, area.getRight(), y, 1.0f);
        }

        juce::ColourGradient topShadow(juce::Colours::black.withAlpha(0.55f), area.getX(), area.getY(),
                                      juce::Colours::transparentBlack, area.getX(), area.getY() + 26.0f * s, false);
        g.setGradientFill(topShadow);
        g.fillRect(area);

        g.restoreState();

        g.setColour(t.pipingColor.withAlpha(0.55f));
        g.drawRoundedRectangle(area, 8.0f * s, 1.4f * s);
    }

    static void drawFaceplate(juce::Graphics& g, juce::Rectangle<float> area, const AmpTheme& t, int model, float s)
    {
        g.setColour(t.faceplateBg);
        g.fillRoundedRectangle(area, 8.0f * s);

        if (model == 5 || model == 8)
        {
            juce::ColourGradient sheen(juce::Colours::white.withAlpha(0.24f), area.getX(), area.getY(),
                                       juce::Colours::black.withAlpha(0.10f), area.getX(), area.getBottom(), false);
            g.setGradientFill(sheen);
            g.fillRoundedRectangle(area, 8.0f * s);
        }

        g.setColour(t.pipingColor.withAlpha(0.35f));
        g.drawHorizontalLine(juce::roundToInt(area.getY() + 38.0f * s), area.getX() + 18.0f * s, area.getRight() - 18.0f * s);

        g.setColour(t.pipingColor.withAlpha(0.75f));
        g.drawRoundedRectangle(area, 8.0f * s, 1.5f * s);
    }

    void selectAmpWithFlatControls(int index)
    {
        ampSelector.setSelectedItemIndex(index, juce::sendNotification);
    }

    void applyFlatControlsForModel(int)
    {
        auto setParam = [this](const juce::String& id, float val)
        {
            if (auto* p = apvts.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(val));
        };

        setParam(ParamIDs::ampGain,     5.0f);
        setParam(ParamIDs::ampBass,     5.0f);
        setParam(ParamIDs::ampMid,      5.0f);
        setParam(ParamIDs::ampTreble,   5.0f);
        setParam(ParamIDs::ampPresence, 5.0f);
        setParam(ParamIDs::ampDepth,    5.0f);
        setParam(ParamIDs::ampMaster,   5.0f);
        setParam(ParamIDs::ampExtra1,   5.0f);
        setParam(ParamIDs::ampExtra2,   5.0f);
        setParam(ParamIDs::ampSwitch1,  0.0f);
        setParam(ParamIDs::ampSwitch2,  0.0f);
    }

    void installHoverHelp()
    {
        if (!hoverCallback)
            return;

        auto bindSlider = [this](juce::Slider& s, const juce::String& text)
        {
            auto binder = std::make_unique<HoverHelpBinder>(hoverCallback, text, &s);
            s.addMouseListener(binder.get(), true);
            hoverBinders.push_back(std::move(binder));
        };

        auto bindComp = [this](juce::Component& c, const juce::String& text)
        {
            auto binder = std::make_unique<HoverHelpBinder>(hoverCallback, text, nullptr);
            c.addMouseListener(binder.get(), true);
            hoverBinders.push_back(std::move(binder));
        };

        bindComp(prevAmpBtn,   "Selecciona el amplificador anterior y deja sus controles planos por defecto.");
        bindComp(nextAmpBtn,   "Selecciona el siguiente amplificador y deja sus controles planos por defecto.");
        bindComp(ampSelector,  "Elige entre los 9 amplificadores de guitarra y bajo (tambien con la rueda del raton).");
        bindComp(flatResetBtn, "RESET / FLAT: Devuelve todos los mandos y switches del amplificador actual a posicion neutral (5.0).");
        bindComp(bypassBtn,    "Activa o desactiva la etapa de amplificador manteniendo el resto de la cadena.");

        for (int i = 0; i < 9; ++i)
            bindComp(quickAmpBtns[i], "Acceso directo: Cambia al amplificador " + quickAmpBtns[i].getButtonText() + " con controles planos.");

        bindSlider(gainSlider,   "GAIN: Controla la saturacion y ganancia de entrada del amplificador.");
        bindSlider(bassSlider,   "BASS: Ajusta la respuesta de frecuencias graves del amplificador.");
        bindSlider(midSlider,    "MID: Ajusta el cuerpo y presencia de los medios.");
        bindSlider(trebleSlider, "TREBLE: Ajusta el brillo y definicion en frecuencias agudas.");
        bindSlider(depthSlider,  "DEPTH: Controla la resonancia y empuje grave de la etapa de potencia.");
        bindSlider(masterSlider, "MASTER: Controla el nivel de salida de la etapa de potencia.");
    }

    void updateDynamicHoverBinders(const AmpTheme& t)
    {
        if (!hoverCallback)
            return;

        auto rebindComp = [this](juce::Component& c, const juce::String& text)
        {
            for (auto& b : hoverBinders)
                c.removeMouseListener(b.get());
            auto binder = std::make_unique<HoverHelpBinder>(hoverCallback, text, nullptr);
            c.addMouseListener(binder.get(), true);
            hoverBinders.push_back(std::move(binder));
        };

        auto rebindSlider = [this](juce::Slider& s, const juce::String& text)
        {
            for (auto& b : hoverBinders)
                s.removeMouseListener(b.get());
            auto binder = std::make_unique<HoverHelpBinder>(hoverCallback, text, &s);
            s.addMouseListener(binder.get(), true);
            hoverBinders.push_back(std::move(binder));
        };

        rebindComp(switch1Btn,     t.sw1Name + ": " + t.sw1Help);
        rebindComp(switch2Btn,     t.sw2Name + ": " + t.sw2Help);
        rebindSlider(presenceSlider, t.presName + ": " + t.presHelp);
        rebindSlider(extra1Slider,   t.extra1Name + ": " + t.extra1Help);
        rebindSlider(extra2Slider,   t.extra2Name + ": " + t.extra2Help);
    }

    void parameterChanged(const juce::String&, float) override
    {
        juce::MessageManager::callAsync([this] { refreshAmpStyle(); });
    }

    void refreshAmpStyle()
    {
        const int model = juce::jlimit(0, 8, (int)apvts.getRawParameterValue(ParamIDs::ampModel)->load());
        const AmpTheme t = getThemeForModel(model);
        const juce::Colour safeText = SuiteLookAndFeel::getContrastingTextColour(t.faceplateBg);

        for (int i = 0; i < 9; ++i)
        {
            quickAmpBtns[i].setToggleState(i == model, juce::dontSendNotification);
            quickAmpBtns[i].setColour(juce::TextButton::buttonOnColourId, t.accentColor);
            quickAmpBtns[i].setColour(juce::TextButton::textColourOnId,
                                      SuiteLookAndFeel::getContrastingTextColour(t.accentColor));
        }

        switch1Btn.setButtonText(t.sw1Name);
        switch2Btn.setButtonText(t.sw2Name);
        switch1Btn.setColour(juce::ToggleButton::textColourId, safeText);
        switch2Btn.setColour(juce::ToggleButton::textColourId, safeText);
        switch1Btn.setColour(juce::ToggleButton::tickColourId, t.accentColor);
        switch2Btn.setColour(juce::ToggleButton::tickColourId, t.accentColor);

        presenceLabel.setText(t.presName, juce::dontSendNotification);
        extra1Label.setText(t.extra1Name, juce::dontSendNotification);
        extra2Label.setText(t.extra2Name, juce::dontSendNotification);

        juce::Slider* sliders[9] = {
            &gainSlider, &bassSlider, &midSlider, &trebleSlider,
            &presenceSlider, &depthSlider, &extra1Slider, &extra2Slider, &masterSlider
        };
        juce::Label* labels[9] = {
            &gainLabel, &bassLabel, &midLabel, &trebleLabel,
            &presenceLabel, &depthLabel, &extra1Label, &extra2Label, &masterLabel
        };

        for (int i = 0; i < 9; ++i)
        {
            sliders[i]->setColour(juce::Slider::rotarySliderFillColourId, t.accentColor);
            sliders[i]->setColour(juce::Slider::thumbColourId, t.knobBodyColor);
            sliders[i]->setColour(juce::Slider::textBoxTextColourId, safeText);
            labels[i]->setColour(juce::Label::textColourId, safeText);
        }

        updateDynamicHoverBinders(t);
        repaint();
    }

    juce::AudioProcessorValueTreeState& apvts;
    std::function<void(const juce::String&)> hoverCallback;
    std::vector<std::unique_ptr<HoverHelpBinder>> hoverBinders;
    float preAmpDriveLevel = 0.0f;

    juce::TextButton prevAmpBtn   { "<" };
    juce::TextButton nextAmpBtn   { ">" };
    juce::ComboBox ampSelector;
    FlatResetIconButton flatResetBtn { "FlatReset" };
    juce::ToggleButton bypassBtn  { "AMP BYPASS" };
    juce::TextButton quickAmpBtns[9];

    juce::Slider gainSlider, bassSlider, midSlider, trebleSlider, presenceSlider, depthSlider, extra1Slider, extra2Slider, masterSlider;
    juce::Label gainLabel, bassLabel, midLabel, trebleLabel, presenceLabel, depthLabel, extra1Label, extra2Label, masterLabel;
    juce::ToggleButton switch1Btn { "BRIGHT" }, switch2Btn { "BOOST" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ampModelAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt, switch1Att, switch2Att;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAtt, bassAtt, midAtt, trebleAtt, presenceAtt, depthAtt, extra1Att, extra2Att, masterAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AmpViewComponent)
};
