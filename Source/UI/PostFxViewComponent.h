#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterIDs.h"
#include "CustomLookAndFeel.h"

class PostFxViewComponent : public juce::Component,
                            private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit PostFxViewComponent(juce::AudioProcessorValueTreeState& state,
                                 std::function<void(const juce::String&)> onHover = nullptr)
        : apvts(state), hoverCallback(std::move(onHover))
    {
        const juce::String ids[] = {
            ParamIDs::delayEnabled, ParamIDs::reverbEnabled, ParamIDs::chorusEnabled,
            ParamIDs::delaySync, ParamIDs::postFxBypass
        };
        for (const auto& id : ids)
            apvts.addParameterListener(id, this);

        auto setupKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& name,
                                juce::Colour accent, juce::Colour knobBody, juce::Colour textCol)
        {
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.setScrollWheelEnabled(true);
            s.setColour(juce::Slider::rotarySliderFillColourId, accent);
            s.setColour(juce::Slider::thumbColourId, knobBody);
            s.setColour(juce::Slider::textBoxTextColourId, textCol);
            addAndMakeVisible(s);

            l.setText(name, juce::dontSendNotification);
            l.setJustificationType(juce::Justification::centred);
            l.setColour(juce::Label::textColourId, textCol);
            addAndMakeVisible(l);
        };

        // 1. DELAY
        delayModeCombo.addItemList({ "Tape Echo", "Digital", "Analog BBD" }, 1);
        delayModeCombo.setScrollWheelEnabled(true);
        addAndMakeVisible(delayModeCombo);

        delaySyncBtn.setButtonText("BPM SYNC");
        delaySyncBtn.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
        addAndMakeVisible(delaySyncBtn);

        delayPingPongBtn.setButtonText("PING-PONG");
        delayPingPongBtn.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
        addAndMakeVisible(delayPingPongBtn);

        delaySyncDivCombo.addItemList({ "1/16", "1/8D", "1/8", "1/4D", "1/4", "1/2" }, 1);
        delaySyncDivCombo.setScrollWheelEnabled(true);
        addAndMakeVisible(delaySyncDivCombo);

        const juce::Colour dlyAccent(0xff34d399);
        const juce::Colour dlyKnob(0xff131c1a);
        setupKnob(delayTimeSlider, delayTimeLabel, "TIME (ms)", dlyAccent, dlyKnob, juce::Colours::white);
        delayTimeSlider.setTextValueSuffix(" ms");
        setupKnob(delayFbkSlider,  delayFbkLabel,  "FEEDBACK",  dlyAccent, dlyKnob, juce::Colours::white);
        delayFbkSlider.setTextValueSuffix("%");
        setupKnob(delayToneSlider, delayToneLabel, "TONE",      dlyAccent, dlyKnob, juce::Colours::white);
        setupKnob(delayModSlider,  delayModLabel,  "TAPE MOD",  dlyAccent, dlyKnob, juce::Colours::white);
        setupKnob(delayDuckSlider, delayDuckLabel, "DUCKING",   dlyAccent, dlyKnob, juce::Colours::white);
        delayDuckSlider.setTextValueSuffix("%");
        setupKnob(delayMixSlider,  delayMixLabel,  "MIX",       dlyAccent, dlyKnob, juce::Colours::white);
        delayMixSlider.setTextValueSuffix("%");

        // 2. REVERB
        reverbTypeCombo.addItemList({ "Plate", "Hall", "Room", "Ambient" }, 1);
        reverbTypeCombo.setScrollWheelEnabled(true);
        addAndMakeVisible(reverbTypeCombo);

        const juce::Colour revAccent(0xffc084fc);
        const juce::Colour revKnob(0xff1b1528);
        setupKnob(revDecaySlider,   revDecayLabel,   "DECAY",     revAccent, revKnob, juce::Colours::white);
        setupKnob(revPreSlider,     revPreLabel,     "PRE-DELAY", revAccent, revKnob, juce::Colours::white);
        revPreSlider.setTextValueSuffix(" ms");
        setupKnob(revDampSlider,    revDampLabel,    "TONE",      revAccent, revKnob, juce::Colours::white);
        setupKnob(revModSlider,     revModLabel,     "MOD",       revAccent, revKnob, juce::Colours::white);
        setupKnob(revShimmerSlider, revShimmerLabel, "SHIMMER",   revAccent, revKnob, juce::Colours::white);
        revShimmerSlider.setTextValueSuffix("%");
        setupKnob(revMixSlider,     revMixLabel,     "MIX",       revAccent, revKnob, juce::Colours::white);
        revMixSlider.setTextValueSuffix("%");

        // 3. CHORUS
        chorusModeCombo.addItemList({ "CE-2 Classic", "Dimension I", "Dimension II", "Tri-Chorus" }, 1);
        chorusModeCombo.setScrollWheelEnabled(true);
        addAndMakeVisible(chorusModeCombo);

        const juce::Colour choAccent(0xff38bdf8);
        const juce::Colour choKnob(0xff0f1e2e);
        setupKnob(choRateSlider,  choRateLabel,  "RATE",  choAccent, choKnob, juce::Colours::white);
        choRateSlider.setTextValueSuffix(" Hz");
        setupKnob(choDepthSlider, choDepthLabel, "DEPTH", choAccent, choKnob, juce::Colours::white);
        setupKnob(choToneSlider,  choToneLabel,  "TONE",  choAccent, choKnob, juce::Colours::white);
        setupKnob(choWidthSlider, choWidthLabel, "WIDTH", choAccent, choKnob, juce::Colours::white);
        choWidthSlider.setTextValueSuffix("%");
        setupKnob(choMixSlider,   choMixLabel,   "MIX",   choAccent, choKnob, juce::Colours::white);
        choMixSlider.setTextValueSuffix("%");

        // Attachments
        delayModeAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::delayMode, delayModeCombo);
        delaySyncAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::delaySync, delaySyncBtn);
        delayPingPongAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::delayPingPong, delayPingPongBtn);
        delaySyncDivAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::delaySyncDiv, delaySyncDivCombo);
        delayTimeAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::delayTimeMs, delayTimeSlider);
        delayFbkAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::delayFeedback, delayFbkSlider);
        delayToneAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::delayTone, delayToneSlider);
        delayModAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::delayMod, delayModSlider);
        delayDuckAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::delayDucking, delayDuckSlider);
        delayMixAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::delayMix, delayMixSlider);

        revTypeAtt       = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::reverbType, reverbTypeCombo);
        revDecayAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::reverbDecay, revDecaySlider);
        revPreAtt        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::reverbPreDelay, revPreSlider);
        revDampAtt       = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::reverbDamping, revDampSlider);
        revModAtt        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::reverbMod, revModSlider);
        revShimmerAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::reverbShimmer, revShimmerSlider);
        revMixAtt        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::reverbMix, revMixSlider);

        choModeAtt       = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::chorusMode, chorusModeCombo);
        choRateAtt       = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::chorusRate, choRateSlider);
        choDepthAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::chorusDepth, choDepthSlider);
        choToneAtt       = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::chorusTone, choToneSlider);
        choWidthAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::chorusWidth, choWidthSlider);
        choMixAtt        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::chorusMix, choMixSlider);

        updateDelaySyncVisibility();
        installHoverHelp();
    }

    ~PostFxViewComponent() override
    {
        const juce::String ids[] = {
            ParamIDs::delayEnabled, ParamIDs::reverbEnabled, ParamIDs::chorusEnabled,
            ParamIDs::delaySync, ParamIDs::postFxBypass
        };
        for (const auto& id : ids)
            apvts.removeParameterListener(id, this);
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        int hit = hitTestFootswitch(e.position);
        if (hit != hoveredFootswitch)
        {
            hoveredFootswitch = hit;
            if (hoverCallback)
            {
                const char* msgs[3] = {
                    "FOOTSWITCH DELAY: Haz clic aqui para activar o desactivar el Tape / Digital Delay.",
                    "FOOTSWITCH REVERB: Haz clic aqui para activar o desactivar la Reverb de estudio.",
                    "FOOTSWITCH CHORUS: Haz clic aqui para activar o desactivar el Chorus estereo."
                };
                hoverCallback(hit >= 0 ? juce::String(msgs[hit]) : juce::String());
            }
            repaint();
        }
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoveredFootswitch != -1)
        {
            hoveredFootswitch = -1;
            if (hoverCallback)
                hoverCallback({});
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        int hit = hitTestFootswitch(e.position);
        if (hit >= 0)
        {
            const juce::String paramIds[3] = {
                ParamIDs::delayEnabled, ParamIDs::reverbEnabled, ParamIDs::chorusEnabled
            };

            if (auto* p = apvts.getParameter(paramIds[hit]))
            {
                const bool currentlyOn = apvts.getRawParameterValue(paramIds[hit])->load() > 0.5f;
                p->setValueNotifyingHost(currentlyOn ? 0.0f : 1.0f);
                repaint();
            }
        }
    }

    void paint(juce::Graphics& g) override
    {
        const float w = (float)getWidth();
        const float h = (float)getHeight();
        const float s = w / 1060.0f;
        const bool moduleBypassed = apvts.getRawParameterValue(ParamIDs::postFxBypass)->load() > 0.5f;

        const float boardTop = h * 0.12f;
        const float boardBot = h * 0.88f;
        auto boardRect = juce::Rectangle<float>(44.0f * s, boardTop, w - 88.0f * s, boardBot - boardTop);
        g.setColour(juce::Colour(0xff080b12).withAlpha(0.36f));
        g.fillRoundedRectangle(boardRect, 14.0f * s);
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.drawRoundedRectangle(boardRect, 14.0f * s, 1.0f * s);

        g.setColour(juce::Colour(0xff0f172a).withAlpha(0.65f));
        g.fillRect(50.0f * s, h * 0.27f, w - 100.0f * s, 11.0f * s);
        g.fillRect(50.0f * s, h * 0.71f, w - 100.0f * s, 11.0f * s);

        const bool onStates[3] = {
            !moduleBypassed && apvts.getRawParameterValue(ParamIDs::delayEnabled)->load() > 0.5f,
            !moduleBypassed && apvts.getRawParameterValue(ParamIDs::reverbEnabled)->load() > 0.5f,
            !moduleBypassed && apvts.getRawParameterValue(ParamIDs::chorusEnabled)->load() > 0.5f
        };

        struct PedalVisual
        {
            juce::String title;
            juce::String subtitle;
            juce::Colour bodyTop;
            juce::Colour bodyBot;
            juce::Colour borderCol;
            juce::Colour titleCol;
            juce::Colour ledCol;
        };

        const PedalVisual styles[3] = {
            { "TAPE ECHO", "SPACE DELAY", juce::Colour(0xff134e4a), juce::Colour(0xff092726),
              juce::Colour(0xff34d399), juce::Colours::white, juce::Colour(0xff34d399) },
            { "STUDIO REVERB", "LEXICON HALL & PLATE", juce::Colour(0xff4c1d95), juce::Colour(0xff230e48),
              juce::Colour(0xffc084fc), juce::Colours::white, juce::Colour(0xffc084fc) },
            { "ENSEMBLE CHORUS", "CE-2 / DIMENSION", juce::Colour(0xff0369a1), juce::Colour(0xff0c2d48),
              juce::Colour(0xff38bdf8), juce::Colours::white, juce::Colour(0xff38bdf8) }
        };

        for (int i = 0; i < 3; ++i)
        {
            auto box = getPedalRect(i).toFloat();
            drawStompbox(g, box, styles[i], onStates[i], hoveredFootswitch == i, s);

            if (i < 2)
            {
                auto nextBox = getPedalRect(i + 1).toFloat();
                float yCable = box.getCentreY();
                g.setColour(juce::Colours::black.withAlpha(0.82f));
                g.fillRect(box.getRight() - 2.0f, yCable - 4.0f * s, (nextBox.getX() - box.getRight()) + 4.0f, 8.0f * s);
                g.setColour(juce::Colour(0xffcbd5e1));
                g.fillRect(box.getRight(), yCable - 7.0f * s, 5.0f * s, 14.0f * s);
                g.fillRect(nextBox.getX() - 5.0f * s, yCable - 7.0f * s, 5.0f * s, 14.0f * s);
            }
        }
    }

    void resized() override
    {
        const float s = (float)getWidth() / 1060.0f;
        const float labelFont = juce::jlimit(8.5f, 15.0f, 10.2f * s);

        const int targetPostKnob = juce::roundToInt(60.0f * s);
        auto cfgKnobLayout = [&](juce::Slider& sl, juce::Label& lb, juce::Rectangle<int> slot)
        {
            auto box = slot.withSizeKeepingCentre(juce::jmin(slot.getWidth(), targetPostKnob + juce::roundToInt(8.0f * s)),
                                                  juce::jmin(slot.getHeight(), targetPostKnob + juce::roundToInt(16.0f * s)));
            lb.setFont(juce::FontOptions(labelFont, juce::Font::bold));
            lb.setBounds(box.removeFromTop(juce::roundToInt(13.0f * s)));
            const int side = juce::jmin(targetPostKnob,
                                        juce::jmin(box.getWidth() - juce::roundToInt(2.0f * s),
                                                   box.getHeight() - juce::roundToInt(1.0f * s)));
            sl.setBounds(box.withSizeKeepingCentre(juce::jmax(30, side), juce::jmax(30, side)));
        };

        // PEDAL 0: DELAY
        {
            auto b = getPedalRect(0);
            auto inner = b.reduced(juce::roundToInt(14.0f * s), juce::roundToInt(10.0f * s));
            inner.removeFromTop(juce::roundToInt(46.0f * s));
            inner.removeFromBottom(juce::roundToInt(74.0f * s));

            auto topBar = inner.removeFromTop(juce::roundToInt(24.0f * s));
            delayModeCombo.setBounds(topBar.removeFromLeft(juce::roundToInt(topBar.getWidth() * 0.54f)));
            topBar.removeFromLeft(juce::roundToInt(6.0f * s));
            delaySyncBtn.setBounds(topBar);

            inner.removeFromTop(juce::roundToInt(4.0f * s));
            delayPingPongBtn.setBounds(inner.removeFromBottom(juce::roundToInt(22.0f * s)).withSizeKeepingCentre(juce::roundToInt(120.0f * s), juce::roundToInt(20.0f * s)));

            const int rowH = inner.getHeight() / 2;
            auto row1 = inner.removeFromTop(rowH);
            int colW = row1.getWidth() / 3;
            auto slot0 = row1.removeFromLeft(colW).reduced(2);
            cfgKnobLayout(delayTimeSlider, delayTimeLabel, slot0);
            delaySyncDivCombo.setBounds(slot0.withTrimmedTop(juce::roundToInt(16.0f * s)).withSizeKeepingCentre(slot0.getWidth() - 4, juce::roundToInt(22.0f * s)));

            cfgKnobLayout(delayFbkSlider, delayFbkLabel, row1.removeFromLeft(colW).reduced(2));
            cfgKnobLayout(delayMixSlider, delayMixLabel, row1.reduced(2));

            auto row2 = inner;
            int colW2 = row2.getWidth() / 3;
            cfgKnobLayout(delayToneSlider, delayToneLabel, row2.removeFromLeft(colW2).reduced(2));
            cfgKnobLayout(delayModSlider,  delayModLabel,  row2.removeFromLeft(colW2).reduced(2));
            cfgKnobLayout(delayDuckSlider, delayDuckLabel, row2.reduced(2));
        }

        // PEDAL 1: REVERB
        {
            auto b = getPedalRect(1);
            auto inner = b.reduced(juce::roundToInt(14.0f * s), juce::roundToInt(10.0f * s));
            inner.removeFromTop(juce::roundToInt(46.0f * s));
            inner.removeFromBottom(juce::roundToInt(74.0f * s));

            auto topBar = inner.removeFromTop(juce::roundToInt(24.0f * s));
            reverbTypeCombo.setBounds(topBar.withSizeKeepingCentre(juce::roundToInt(156.0f * s), juce::roundToInt(24.0f * s)));

            inner.removeFromTop(juce::roundToInt(6.0f * s));

            const int rowH = inner.getHeight() / 2;
            auto row1 = inner.removeFromTop(rowH);
            int colW = row1.getWidth() / 3;
            cfgKnobLayout(revDecaySlider, revDecayLabel, row1.removeFromLeft(colW).reduced(2));
            cfgKnobLayout(revPreSlider,   revPreLabel,   row1.removeFromLeft(colW).reduced(2));
            cfgKnobLayout(revMixSlider,   revMixLabel,   row1.reduced(2));

            auto row2 = inner;
            cfgKnobLayout(revDampSlider,    revDampLabel,    row2.removeFromLeft(colW).reduced(2));
            cfgKnobLayout(revModSlider,     revModLabel,     row2.removeFromLeft(colW).reduced(2));
            cfgKnobLayout(revShimmerSlider, revShimmerLabel, row2.reduced(2));
        }

        // PEDAL 2: CHORUS
        {
            auto b = getPedalRect(2);
            auto inner = b.reduced(juce::roundToInt(14.0f * s), juce::roundToInt(10.0f * s));
            inner.removeFromTop(juce::roundToInt(46.0f * s));
            inner.removeFromBottom(juce::roundToInt(74.0f * s));

            auto topBar = inner.removeFromTop(juce::roundToInt(24.0f * s));
            chorusModeCombo.setBounds(topBar.withSizeKeepingCentre(juce::roundToInt(164.0f * s), juce::roundToInt(24.0f * s)));

            inner.removeFromTop(juce::roundToInt(6.0f * s));

            const int rowH = inner.getHeight() / 2;
            auto row1 = inner.removeFromTop(rowH);
            int colW = row1.getWidth() / 3;
            cfgKnobLayout(choRateSlider,  choRateLabel,  row1.removeFromLeft(colW).reduced(2));
            cfgKnobLayout(choDepthSlider, choDepthLabel, row1.removeFromLeft(colW).reduced(2));
            cfgKnobLayout(choMixSlider,   choMixLabel,   row1.reduced(2));

            auto row2 = inner;
            int halfW = row2.getWidth() / 2;
            cfgKnobLayout(choToneSlider,  choToneLabel,  row2.removeFromLeft(halfW).reduced(4));
            cfgKnobLayout(choWidthSlider, choWidthLabel, row2.reduced(4));
        }
    }

private:
    juce::Rectangle<int> getPedalRect(int index) const
    {
        const float w = (float)getWidth();
        const float h = (float)getHeight();
        const float marginX = w * 0.064f;
        const float gap = w * 0.026f;
        const float pedalW = (w - marginX * 2.0f - gap * 2.0f) / 3.0f;
        const float pedalY = h * 0.095f;
        const float pedalH = h * 0.81f; // Chasis mas compacto y proporcionado

        return juce::Rectangle<float>(marginX + index * (pedalW + gap), pedalY, pedalW, pedalH).toNearestInt();
    }

    juce::Rectangle<float> getFootswitchHitRect(int index) const
    {
        const float s = (float)getWidth() / 1060.0f;
        auto box = getPedalRect(index).toFloat();
        auto footArea = box.reduced(12.0f * s, 6.0f * s).removeFromBottom(74.0f * s);
        const float swR = 15.0f * s;
        const float swCy = footArea.getY() + 38.0f * s;
        const float swCx = footArea.getCentreX();
        return juce::Rectangle<float>(swCx - swR * 1.35f, swCy - swR * 1.35f, swR * 2.7f, swR * 2.7f);
    }

    int hitTestFootswitch(juce::Point<float> pt) const
    {
        for (int i = 0; i < 3; ++i)
            if (getFootswitchHitRect(i).contains(pt))
                return i;
        return -1;
    }

    template <typename StyleT>
    static void drawStompbox(juce::Graphics& g, juce::Rectangle<float> box, const StyleT& st, bool isOn, bool isHovered, float s)
    {
        const float corner = 14.0f * s;

        g.setColour(juce::Colours::black.withAlpha(0.72f));
        g.fillRoundedRectangle(box.translated(4.0f * s, 8.0f * s), corner);

        juce::ColourGradient grad(st.bodyTop, box.getX(), box.getY(),
                                  st.bodyBot, box.getX(), box.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(box, corner);

        g.setColour(st.borderCol.withAlpha(isOn ? 0.95f : 0.30f));
        g.drawRoundedRectangle(box.reduced(1.0f), corner, 1.6f * s);

        if (!isOn)
        {
            g.setColour(juce::Colours::black.withAlpha(0.28f));
            g.fillRoundedRectangle(box.reduced(2.0f), corner);
        }

        const float scrOff = 8.5f * s;
        const float scrR = 3.0f * s;
        SuiteLookAndFeel::drawScrew(g, box.getX() + scrOff,     box.getY() + scrOff,     scrR);
        SuiteLookAndFeel::drawScrew(g, box.getRight() - scrOff, box.getY() + scrOff,     scrR);
        SuiteLookAndFeel::drawScrew(g, box.getX() + scrOff,     box.getBottom() - scrOff, scrR);
        SuiteLookAndFeel::drawScrew(g, box.getRight() - scrOff, box.getBottom() - scrOff, scrR);

        // Titulo moderno estilizado para el chasis del pedal
        auto header = box.reduced(12.0f * s, 8.0f * s).removeFromTop(38.0f * s);
        g.setColour(st.titleCol);
        g.setFont(juce::FontOptions("Segoe UI", juce::jlimit(14.0f, 24.0f, 18.0f * s), juce::Font::bold | juce::Font::italic));
        g.drawText(st.title, header.removeFromTop(22.0f * s).toNearestInt(), juce::Justification::centred);

        g.setColour(st.titleCol.withAlpha(0.72f));
        g.setFont(juce::FontOptions(juce::jlimit(8.0f, 12.5f, 9.2f * s), juce::Font::bold));
        g.drawText(st.subtitle, header.toNearestInt(), juce::Justification::centred);

        // LED mas alto y separado del boton
        auto footArea = box.reduced(12.0f * s, 6.0f * s).removeFromBottom(74.0f * s);
        SuiteLookAndFeel::drawHardwareLed(g, footArea.getCentreX(), footArea.getY() + 8.0f * s, 4.5f * s, isOn, st.ledCol);

        const float swR = 13.0f * s;
        const float swCy = footArea.getY() + 38.0f * s;
        const float swCx = footArea.getCentreX();

        if (isHovered)
        {
            g.setColour(juce::Colours::white.withAlpha(0.28f));
            g.fillEllipse(swCx - swR * 1.45f, swCy - swR * 1.45f, swR * 2.9f, swR * 2.9f);
        }

        g.setColour(juce::Colour(0xff94a3b8));
        g.fillEllipse(swCx - swR * 1.25f, swCy - swR * 1.25f, swR * 2.5f, swR * 2.5f);
        g.setColour(juce::Colour(0xff334155));
        g.drawEllipse(swCx - swR * 1.25f, swCy - swR * 1.25f, swR * 2.5f, swR * 2.5f, 1.2f * s);

        const float pressOffset = isOn ? (0.6f * s) : (1.5f * s);
        juce::ColourGradient swGrad(isOn ? juce::Colours::white : juce::Colour(0xffe2e8f0),
                                    swCx - swR * 0.4f, swCy - swR * 0.4f + pressOffset,
                                    juce::Colour(0xff64748b), swCx + swR * 0.7f, swCy + swR * 0.7f + pressOffset, false);
        g.setGradientFill(swGrad);
        g.fillEllipse(swCx - swR, swCy - swR + pressOffset, swR * 2.0f, swR * 2.0f);

        g.setColour(isOn ? st.ledCol.brighter(0.35f) : st.titleCol.withAlpha(0.65f));
        g.setFont(juce::FontOptions(juce::jlimit(8.0f, 12.0f, 9.0f * s), juce::Font::bold));
        g.drawText(isOn ? "ON" : "BYPASS", footArea.removeFromBottom(14.0f * s).toNearestInt(), juce::Justification::centred);
    }

    void updateDelaySyncVisibility()
    {
        const bool isSync = apvts.getRawParameterValue(ParamIDs::delaySync)->load() > 0.5f;
        delayTimeSlider.setVisible(!isSync);
        delaySyncDivCombo.setVisible(isSync);
        delayTimeLabel.setText(isSync ? "SUBDIV" : "TIME (ms)", juce::dontSendNotification);
    }

    void parameterChanged(const juce::String& paramID, float) override
    {
        juce::MessageManager::callAsync([this, paramID]
        {
            if (paramID == ParamIDs::delaySync)
                updateDelaySyncVisibility();
            repaint();
        });
    }

    void installHoverHelp()
    {
        if (!hoverCallback)
            return;

        auto bindSlider = [this](juce::Slider& s, const juce::String& text)
        {
            auto b = std::make_unique<HoverHelpBinder>(hoverCallback, text, &s);
            s.addMouseListener(b.get(), true);
            hoverBinders.push_back(std::move(b));
        };

        auto bindComp = [this](juce::Component& c, const juce::String& text)
        {
            auto b = std::make_unique<HoverHelpBinder>(hoverCallback, text, nullptr);
            c.addMouseListener(b.get(), true);
            hoverBinders.push_back(std::move(b));
        };

        bindComp(delayModeCombo,    "DELAY MODE: Elige entre Tape Echo, Digital o Analog BBD.");
        bindComp(delaySyncBtn,      "BPM SYNC: Sincroniza el tiempo del delay al tempo del host.");
        bindComp(delayPingPongBtn,  "PING-PONG: Alterna repeticiones entre canales L y R.");
        bindSlider(delayTimeSlider, "TIME (ms): Tiempo de retardo en milisegundos.");
        bindComp(delaySyncDivCombo, "SUBDIV: Figura ritmica sincronizada al BPM.");
        bindSlider(delayFbkSlider,  "FEEDBACK: Cantidad de repeticiones del eco.");
        bindSlider(delayToneSlider, "DELAY TONE: Filtra el brillo de las repeticiones.");
        bindSlider(delayModSlider,  "TAPE MOD: Modulacion organica estilo cinta.");
        bindSlider(delayDuckSlider, "DUCKING: Atenua el delay mientras tocas para mantener claridad.");
        bindSlider(delayMixSlider,  "DELAY MIX: Mezcla de repeticiones con la senal directa.");

        bindComp(reverbTypeCombo,    "REVERB TYPE: Plate, Hall, Room o Ambient.");
        bindSlider(revDecaySlider,   "DECAY: Duracion de la cola de reverberacion.");
        bindSlider(revPreSlider,     "PRE-DELAY: Retardo inicial antes de la cola (ms).");
        bindSlider(revDampSlider,    "REVERB TONE: Brillo o calidez de la cola.");
        bindSlider(revModSlider,     "REVERB MOD: Modulacion interna estilo Lexicon.");
        bindSlider(revShimmerSlider, "SHIMMER: Anade armonico de octava aguda en la cola.");
        bindSlider(revMixSlider,     "REVERB MIX: Nivel de mezcla de la reverberacion.");

        bindComp(chorusModeCombo,   "CHORUS MODE: CE-2 Classic, Dimension I/II o Tri-Chorus.");
        bindSlider(choRateSlider,   "CHORUS RATE: Velocidad de oscilacion en Hz.");
        bindSlider(choDepthSlider,  "CHORUS DEPTH: Profundidad de modulacion.");
        bindSlider(choToneSlider,   "CHORUS TONE: Brillo analógico estilo BBD.");
        bindSlider(choWidthSlider,  "CHORUS WIDTH: Amplitud estéreo lateral del chorus.");
        bindSlider(choMixSlider,    "CHORUS MIX: Mezcla del chorus.");
    }

    juce::AudioProcessorValueTreeState& apvts;
    std::function<void(const juce::String&)> hoverCallback;
    std::vector<std::unique_ptr<HoverHelpBinder>> hoverBinders;
    int hoveredFootswitch = -1;

    juce::ComboBox delayModeCombo, delaySyncDivCombo;
    juce::ToggleButton delaySyncBtn, delayPingPongBtn;
    juce::Slider delayTimeSlider, delayFbkSlider, delayToneSlider, delayModSlider, delayDuckSlider, delayMixSlider;
    juce::Label delayTimeLabel, delayFbkLabel, delayToneLabel, delayModLabel, delayDuckLabel, delayMixLabel;

    juce::ComboBox reverbTypeCombo;
    juce::Slider revDecaySlider, revPreSlider, revDampSlider, revModSlider, revShimmerSlider, revMixSlider;
    juce::Label revDecayLabel, revPreLabel, revDampLabel, revModLabel, revShimmerLabel, revMixLabel;

    juce::ComboBox chorusModeCombo;
    juce::Slider choRateSlider, choDepthSlider, choToneSlider, choWidthSlider, choMixSlider;
    juce::Label choRateLabel, choDepthLabel, choToneLabel, choWidthLabel, choMixLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> delayModeAtt, delaySyncDivAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> delaySyncAtt, delayPingPongAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> delayTimeAtt, delayFbkAtt, delayToneAtt, delayModAtt, delayDuckAtt, delayMixAtt;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> revTypeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> revDecayAtt, revPreAtt, revDampAtt, revModAtt, revShimmerAtt, revMixAtt;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> choModeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> choRateAtt, choDepthAtt, choToneAtt, choWidthAtt, choMixAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PostFxViewComponent)
};
