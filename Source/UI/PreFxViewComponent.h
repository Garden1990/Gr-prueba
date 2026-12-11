#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterIDs.h"
#include "CustomLookAndFeel.h"
#include <cmath>

class PreFxViewComponent : public juce::Component,
                           private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit PreFxViewComponent(juce::AudioProcessorValueTreeState& state,
                                std::function<void(const juce::String&)> onHover = nullptr)
        : apvts(state), hoverCallback(std::move(onHover))
    {
        const juce::String ids[] = {
            ParamIDs::gateEnabled, ParamIDs::compEnabled, ParamIDs::tsEnabled,
            ParamIDs::precEnabled, ParamIDs::klonEnabled, ParamIDs::preFxBypass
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

        // 1. NOISE GATE
        setupKnob(gateThreshSlider, gateThreshLabel, "THRESH", juce::Colour(0xff38bdf8), juce::Colour(0xff232730), juce::Colours::white);
        gateThreshSlider.setTextValueSuffix(" dB");
        setupKnob(gateRelSlider,    gateRelLabel,    "DECAY",  juce::Colour(0xff38bdf8), juce::Colour(0xff232730), juce::Colours::white);
        gateRelSlider.setTextValueSuffix(" ms");

        // 2. COMPRESSOR
        compSnappyBtn.setButtonText("SNAPPY");
        compSnappyBtn.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
        addAndMakeVisible(compSnappyBtn);
        setupKnob(compAmtSlider, compAmtLabel, "SUSTAIN", juce::Colours::white, juce::Colour(0xff1e2024), juce::Colours::white);
        setupKnob(compLvlSlider, compLvlLabel, "OUTPUT",  juce::Colours::white, juce::Colour(0xff1e2024), juce::Colours::white);
        setupKnob(compAttSlider, compAttLabel, "ATT",     juce::Colours::white, juce::Colour(0xff1e2024), juce::Colours::white);
        compAttSlider.setTextValueSuffix(" ms");
        setupKnob(compRelSlider, compRelLabel, "REL",     juce::Colours::white, juce::Colour(0xff1e2024), juce::Colours::white);
        compRelSlider.setTextValueSuffix(" ms");
        setupKnob(compMixSlider, compMixLabel, "MIX",     juce::Colours::white, juce::Colour(0xff1e2024), juce::Colours::white);
        compMixSlider.setTextValueSuffix("%");

        // 3. CLASSIC TS
        setupKnob(tsDriveSlider, tsDriveLabel, "DRIVE", juce::Colour(0xffbef264), juce::Colour(0xff1a1d1a), juce::Colours::white);
        setupKnob(tsToneSlider,  tsToneLabel,  "TONE",  juce::Colour(0xffbef264), juce::Colour(0xff1a1d1a), juce::Colours::white);
        setupKnob(tsLevelSlider, tsLevelLabel, "LEVEL", juce::Colour(0xffbef264), juce::Colour(0xff1a1d1a), juce::Colours::white);

        // 4. PRECISION DRIVE (+ ATTACK knob de 6 pasos)
        setupKnob(precDriveSlider,  precDriveLabel,  "DRIVE",  juce::Colour(0xff38bdf8), juce::Colour(0xff171a21), juce::Colours::white);
        setupKnob(precBrightSlider, precBrightLabel, "BRIGHT", juce::Colour(0xff38bdf8), juce::Colour(0xff171a21), juce::Colours::white);
        setupKnob(precVolSlider,    precVolLabel,    "VOLUME", juce::Colour(0xff38bdf8), juce::Colour(0xff171a21), juce::Colours::white);
        setupKnob(precMidSlider,    precMidLabel,    "MID",    juce::Colour(0xff38bdf8), juce::Colour(0xff171a21), juce::Colours::white);

        setupKnob(precAttackKnob,   precAttackLabel, "ATTACK", juce::Colour(0xff38bdf8), juce::Colour(0xff171a21), juce::Colour(0xff7dd3fc));
        precAttackKnob.getProperties().set("discreteSteps", 6);
        precAttackKnob.textFromValueFunction = [](double val)
        {
            static const char* modes[6] = { "1 Full", "2 Tight", "3 Mid", "4 Djent", "5 Razor", "6 Blade" };
            int idx = juce::jlimit(0, 5, juce::roundToInt(val));
            return juce::String(modes[idx]);
        };

        // 5. KLON CENTAUR
        const juce::Colour klonText(0xff29140e);
        const juce::Colour klonKnob(0xff4a161b);
        const juce::Colour klonAccent(0xff7f1d1d);
        setupKnob(klonGainSlider,   klonGainLabel,   "GAIN",   klonAccent, klonKnob, klonText);
        setupKnob(klonTrebleSlider, klonTrebleLabel, "TREBLE", klonAccent, klonKnob, klonText);
        setupKnob(klonOutputSlider, klonOutputLabel, "OUTPUT", klonAccent, klonKnob, klonText);
        setupKnob(klonBassSlider,   klonBassLabel,   "BASS",   klonAccent, klonKnob, klonText);

        // Attachments
        gateThreshAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::gateThreshold, gateThreshSlider);
        gateRelAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::gateRelease, gateRelSlider);

        compSnappyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::compSnappy, compSnappyBtn);
        compAmtAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::compAmount, compAmtSlider);
        compLvlAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::compLevel, compLvlSlider);
        compAttAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::compAttack, compAttSlider);
        compRelAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::compRelease, compRelSlider);
        compMixAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::compMix, compMixSlider);

        tsDriveAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::tsDrive, tsDriveSlider);
        tsToneAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::tsTone, tsToneSlider);
        tsLevelAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::tsLevel, tsLevelSlider);

        precDriveAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::precDrive, precDriveSlider);
        precBrightAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::precBright, precBrightSlider);
        precVolAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::precVolume, precVolSlider);
        precAttackAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::precAttack, precAttackKnob);
        precMidAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::precMid, precMidSlider);

        klonGainAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::klonGain, klonGainSlider);
        klonTrebleAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::klonTreble, klonTrebleSlider);
        klonOutputAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::klonOutput, klonOutputSlider);
        klonBassAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::klonBass, klonBassSlider);

        installHoverHelp();
    }

    void setGainReductionDb(float grDb)
    {
        const float clamped = juce::jlimit(-24.0f, 0.0f, grDb);
        if (std::abs(clamped - compGainReductionDb) > 0.1f)
        {
            compGainReductionDb = clamped;
            auto b = getPedalRect(1);
            repaint(b.getX() - 4, b.getY() - 4, b.getWidth() + 8, b.getHeight() + 8);
        }
    }

    ~PreFxViewComponent() override
    {
        const juce::String ids[] = {
            ParamIDs::gateEnabled, ParamIDs::compEnabled, ParamIDs::tsEnabled,
            ParamIDs::precEnabled, ParamIDs::klonEnabled, ParamIDs::preFxBypass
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
                const char* msgs[5] = {
                    "FOOTSWITCH NOISE GATE: Haz clic aqui para activar o desactivar la puerta de ruido.",
                    "FOOTSWITCH DYNA COMP: Haz clic aqui para activar o desactivar el compresor.",
                    "FOOTSWITCH CLASSIC TS: Haz clic aqui para activar o desactivar el overdrive verde.",
                    "FOOTSWITCH PRECISION DRIVE: Haz clic aqui para activar o desactivar el Precision Drive.",
                    "FOOTSWITCH CENTAUR: Haz clic aqui para activar o desactivar el Klon Centaur."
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
            const juce::String paramIds[5] = {
                ParamIDs::gateEnabled, ParamIDs::compEnabled, ParamIDs::tsEnabled,
                ParamIDs::precEnabled, ParamIDs::klonEnabled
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
        const bool moduleBypassed = apvts.getRawParameterValue(ParamIDs::preFxBypass)->load() > 0.5f;

        const float boardTop = h * 0.13f;
        const float boardBot = h * 0.87f;
        auto boardRect = juce::Rectangle<float>(22.0f * s, boardTop, w - 44.0f * s, boardBot - boardTop);
        g.setColour(juce::Colour(0xff080b12).withAlpha(0.36f));
        g.fillRoundedRectangle(boardRect, 14.0f * s);
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.drawRoundedRectangle(boardRect, 14.0f * s, 1.0f * s);

        g.setColour(juce::Colour(0xff0f172a).withAlpha(0.65f));
        g.fillRect(28.0f * s, h * 0.28f, w - 56.0f * s, 10.0f * s);
        g.fillRect(28.0f * s, h * 0.70f, w - 56.0f * s, 10.0f * s);

        const bool onStates[5] = {
            !moduleBypassed && apvts.getRawParameterValue(ParamIDs::gateEnabled)->load() > 0.5f,
            !moduleBypassed && apvts.getRawParameterValue(ParamIDs::compEnabled)->load() > 0.5f,
            !moduleBypassed && apvts.getRawParameterValue(ParamIDs::tsEnabled)->load() > 0.5f,
            !moduleBypassed && apvts.getRawParameterValue(ParamIDs::precEnabled)->load() > 0.5f,
            !moduleBypassed && apvts.getRawParameterValue(ParamIDs::klonEnabled)->load() > 0.5f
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

        const PedalVisual styles[5] = {
            { "NOISE GATE", "SMART SILENCER", juce::Colour(0xff232730), juce::Colour(0xff13151a),
              juce::Colour(0xff38bdf8), juce::Colours::white, juce::Colour(0xff38bdf8) },
            { "DYNA COMP", "COMPRESSOR", juce::Colour(0xffdc2626), juce::Colour(0xff991b1b),
              juce::Colour(0xfffca5a5), juce::Colours::white, juce::Colour(0xffef4444) },
            { "CLASSIC TS", "TUBE DRIVE", juce::Colour(0xff16a34a), juce::Colour(0xff14532d),
              juce::Colour(0xff86efac), juce::Colours::white, juce::Colour(0xff22c55e) },
            { "PRECISION", "MODERN DRIVE", juce::Colour(0xff181c24), juce::Colour(0xff0d1015),
              juce::Colour(0xff38bdf8), juce::Colours::white, juce::Colour(0xff38bdf8) },
            { "CENTAUR", "GOLD OVERDRIVE", juce::Colour(0xffe6c775), juce::Colour(0xffb58d3d),
              juce::Colour(0xfffef08a), juce::Colour(0xff29140e), juce::Colour(0xffef4444) }
        };

        for (int i = 0; i < 5; ++i)
        {
            auto box = getPedalRect(i).toFloat();
            drawStompbox(g, box, styles[i], onStates[i], hoveredFootswitch == i, s);

            if (i == 1)
                drawCompressorGrMeter(g, box, onStates[1], s);

            if (i < 4)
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

        const int targetKnobSide = juce::roundToInt(56.0f * s);
        auto cfgKnobLayout = [&](juce::Slider& sl, juce::Label& lb, juce::Rectangle<int> slot)
        {
            auto box = slot.withSizeKeepingCentre(juce::jmin(slot.getWidth(), targetKnobSide + juce::roundToInt(8.0f * s)),
                                                  juce::jmin(slot.getHeight(), targetKnobSide + juce::roundToInt(16.0f * s)));
            lb.setFont(juce::FontOptions(labelFont, juce::Font::bold));
            lb.setBounds(box.removeFromTop(juce::roundToInt(13.0f * s)));
            const int side = juce::jmin(targetKnobSide,
                                        juce::jmin(box.getWidth() - juce::roundToInt(2.0f * s),
                                                   box.getHeight() - juce::roundToInt(1.0f * s)));
            sl.setBounds(box.withSizeKeepingCentre(juce::jmax(28, side), juce::jmax(28, side)));
        };

        // PEDAL 0: NOISE GATE (2 knobs grandes bien centrados verticalmente)
        {
            auto b = getPedalRect(0);
            auto inner = b.reduced(juce::roundToInt(10.0f * s), juce::roundToInt(10.0f * s));
            inner.removeFromTop(juce::roundToInt(48.0f * s));
            inner.removeFromBottom(juce::roundToInt(74.0f * s));

            auto row = inner.withSizeKeepingCentre(inner.getWidth(), juce::roundToInt(108.0f * s));
            int halfW = row.getWidth() / 2;
            cfgKnobLayout(gateThreshSlider, gateThreshLabel, row.removeFromLeft(halfW).reduced(2));
            cfgKnobLayout(gateRelSlider,    gateRelLabel,    row.reduced(2));
        }

        // PEDAL 1: DYNA COMP (3 filas compactas debajo de la barra LED GR superior)
        {
            auto b = getPedalRect(1);
            auto inner = b.reduced(juce::roundToInt(8.0f * s), juce::roundToInt(8.0f * s));
            inner.removeFromTop(juce::roundToInt(58.0f * s));
            inner.removeFromBottom(juce::roundToInt(72.0f * s));

            const int rowH = inner.getHeight() / 3;
            auto row1 = inner.removeFromTop(rowH);
            int halfW = row1.getWidth() / 2;
            cfgKnobLayout(compAmtSlider, compAmtLabel, row1.removeFromLeft(halfW).reduced(1));
            cfgKnobLayout(compLvlSlider, compLvlLabel, row1.reduced(1));

            auto row2 = inner.removeFromTop(rowH);
            cfgKnobLayout(compAttSlider, compAttLabel, row2.removeFromLeft(halfW).reduced(1));
            cfgKnobLayout(compRelSlider, compRelLabel, row2.reduced(1));

            auto row3 = inner;
            cfgKnobLayout(compMixSlider, compMixLabel, row3.removeFromLeft(halfW).reduced(1));
            compSnappyBtn.setBounds(row3.reduced(3, juce::roundToInt(18.0f * s)));
        }

        // PEDAL 2: CLASSIC TS (2 filas amplias)
        {
            auto b = getPedalRect(2);
            auto inner = b.reduced(juce::roundToInt(10.0f * s), juce::roundToInt(10.0f * s));
            inner.removeFromTop(juce::roundToInt(48.0f * s));
            inner.removeFromBottom(juce::roundToInt(74.0f * s));

            const int rowH = inner.getHeight() / 2;
            auto topRow = inner.removeFromTop(rowH);
            int halfW = topRow.getWidth() / 2;
            cfgKnobLayout(tsDriveSlider, tsDriveLabel, topRow.removeFromLeft(halfW).reduced(2));
            cfgKnobLayout(tsLevelSlider, tsLevelLabel, topRow.reduced(2));

            auto midRow = inner;
            cfgKnobLayout(tsToneSlider, tsToneLabel, midRow.withSizeKeepingCentre(halfW, midRow.getHeight()).reduced(2));
        }

        // PEDAL 3: PRECISION DRIVE (2 filas de 2 + knob rotatorio de 6 pasos ATTACK)
        {
            auto b = getPedalRect(3);
            auto inner = b.reduced(juce::roundToInt(10.0f * s), juce::roundToInt(10.0f * s));
            inner.removeFromTop(juce::roundToInt(46.0f * s));
            inner.removeFromBottom(juce::roundToInt(72.0f * s));

            const int rowH = inner.getHeight() / 3;
            auto topRow = inner.removeFromTop(rowH);
            int halfW = topRow.getWidth() / 2;
            cfgKnobLayout(precDriveSlider, precDriveLabel, topRow.removeFromLeft(halfW).reduced(2));
            cfgKnobLayout(precVolSlider,   precVolLabel,   topRow.reduced(2));

            auto midRow = inner.removeFromTop(rowH);
            cfgKnobLayout(precBrightSlider, precBrightLabel, midRow.removeFromLeft(halfW).reduced(2));
            cfgKnobLayout(precMidSlider,    precMidLabel,    midRow.reduced(2));

            auto botRow = inner;
            cfgKnobLayout(precAttackKnob, precAttackLabel, botRow.withSizeKeepingCentre(halfW + juce::roundToInt(10.0f * s), botRow.getHeight()).reduced(1));
        }

        // PEDAL 4: CENTAUR (2 filas bien repartidas)
        {
            auto b = getPedalRect(4);
            auto inner = b.reduced(juce::roundToInt(10.0f * s), juce::roundToInt(10.0f * s));
            inner.removeFromTop(juce::roundToInt(48.0f * s));
            inner.removeFromBottom(juce::roundToInt(74.0f * s));

            const int rowH = inner.getHeight() / 2;
            auto topRow = inner.removeFromTop(rowH);
            int halfW = topRow.getWidth() / 2;
            cfgKnobLayout(klonGainSlider,   klonGainLabel,   topRow.removeFromLeft(halfW).reduced(2));
            cfgKnobLayout(klonOutputSlider, klonOutputLabel, topRow.reduced(2));

            auto midRow = inner;
            cfgKnobLayout(klonTrebleSlider, klonTrebleLabel, midRow.removeFromLeft(halfW).reduced(2));
            cfgKnobLayout(klonBassSlider,   klonBassLabel,   midRow.reduced(2));
        }
    }

private:
    juce::Rectangle<int> getPedalRect(int index) const
    {
        const float w = (float)getWidth();
        const float h = (float)getHeight();
        const float marginX = w * 0.032f;
        const float gap = w * 0.016f;
        const float pedalW = (w - marginX * 2.0f - gap * 4.0f) / 5.0f;
        const float pedalY = h * 0.10f;
        const float pedalH = h * 0.80f; // Chasis mas proporcionado respecto a los knobs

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
        for (int i = 0; i < 5; ++i)
            if (getFootswitchHitRect(i).contains(pt))
                return i;
        return -1;
    }

    void drawCompressorGrMeter(juce::Graphics& g, juce::Rectangle<float> box, bool isCompOn, float s) const
    {
        auto strip = juce::Rectangle<float>(box.getX() + 14.0f * s, box.getY() + 45.0f * s,
                                          box.getWidth() - 28.0f * s, 10.5f * s);
        g.setColour(juce::Colour(0xff090c14).withAlpha(0.90f));
        g.fillRoundedRectangle(strip, 3.0f * s);
        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawRoundedRectangle(strip, 3.0f * s, 1.0f);

        const int numSegs = 12;
        const float pad = 2.0f * s;
        const float gap = 1.5f * s;
        const float segW = (strip.getWidth() - pad * 2.0f - gap * (numSegs - 1)) / (float)numSegs;
        const float segH = strip.getHeight() - pad * 2.0f;

        const float grAbs = isCompOn ? juce::jlimit(0.0f, 18.0f, -compGainReductionDb) : 0.0f;
        const int litCount = (int)std::ceil((grAbs / 18.0f) * numSegs);

        for (int i = 0; i < numSegs; ++i)
        {
            const int segIdxFromRight = numSegs - 1 - i;
            const bool lit = (segIdxFromRight < litCount) && (grAbs > 0.15f);
            const float sx = strip.getX() + pad + i * (segW + gap);
            const float sy = strip.getY() + pad;

            juce::Colour col = (segIdxFromRight >= 8) ? juce::Colour(0xfff59e0b) : juce::Colour(0xff38bdf8);
            g.setColour(lit ? col : juce::Colour(0xff1e2430).withAlpha(0.75f));
            g.fillRoundedRectangle(sx, sy, segW, segH, 1.5f * s);
        }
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
        auto header = box.reduced(10.0f * s, 8.0f * s).removeFromTop(38.0f * s);
        g.setColour(st.titleCol);
        g.setFont(juce::FontOptions("Segoe UI", juce::jlimit(13.5f, 23.0f, 17.0f * s), juce::Font::bold | juce::Font::italic));
        g.drawText(st.title, header.removeFromTop(22.0f * s).toNearestInt(), juce::Justification::centred);

        g.setColour(st.titleCol.withAlpha(0.72f));
        g.setFont(juce::FontOptions(juce::jlimit(8.0f, 12.5f, 9.2f * s), juce::Font::bold));
        g.drawText(st.subtitle, header.toNearestInt(), juce::Justification::centred);

        // Zona de footswitch con LED mas alto y separado del boton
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

    void parameterChanged(const juce::String&, float) override
    {
        juce::MessageManager::callAsync([this] { repaint(); });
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

        bindSlider(gateThreshSlider, "GATE THRESH: Nivel en dB por debajo del cual se silencia el ruido de fondo.");
        bindSlider(gateRelSlider,    "GATE DECAY: Velocidad con la que se cierra la puerta al dejar de tocar.");

        bindSlider(compAmtSlider,    "SUSTAIN: Controla la cantidad de compresion y sustain.");
        bindSlider(compLvlSlider,    "OUTPUT: Ajusta el nivel de salida del compresor.");
        bindSlider(compAttSlider,    "ATTACK: Tiempo de respuesta inicial del compresor (ms).");
        bindSlider(compRelSlider,    "RELEASE: Tiempo de recuperacion de ganancia del compresor (ms).");
        bindSlider(compMixSlider,    "MIX: Mezcla paralela entre senal seca y comprimida (0-100%).");
        bindComp(compSnappyBtn,      "SNAPPY: Fuerza ataque rapido percusivo.");

        bindSlider(tsDriveSlider,    "TS DRIVE: Cantidad de saturacion del overdrive.");
        bindSlider(tsToneSlider,     "TS TONE: Control de brillo y presencia en agudos del pedal.");
        bindSlider(tsLevelSlider,    "TS LEVEL: Volumen de salida para saturar la entrada del amplificador.");

        bindSlider(precDriveSlider,  "PRECISION DRIVE: Cantidad de ganancia del pedal.");
        bindSlider(precBrightSlider, "PRECISION BRIGHT: Ajusta la claridad y el filo en frecuencias altas.");
        bindSlider(precVolSlider,    "PRECISION VOLUME: Nivel de empuje hacia el amplificador.");
        bindSlider(precMidSlider,    "PRECISION MID: Realza o recorta los medios del Precision Drive.");
        bindSlider(precAttackKnob,   "ATTACK (1-6): Selector rotatorio de 6 modos de recorte de graves.");

        bindSlider(klonGainSlider,   "KLON GAIN: Mezcla progresivamente la senal saturada con la senal limpia.");
        bindSlider(klonTrebleSlider, "KLON TREBLE: Realza o suaviza los agudos sin perder cuerpo.");
        bindSlider(klonOutputSlider, "KLON OUTPUT: Nivel de salida hacia el amplificador.");
        bindSlider(klonBassSlider,   "KLON BASS: Ajusta el cuerpo grave del Klon Centaur.");
    }

    juce::AudioProcessorValueTreeState& apvts;
    float compGainReductionDb = 0.0f;
    std::function<void(const juce::String&)> hoverCallback;
    std::vector<std::unique_ptr<HoverHelpBinder>> hoverBinders;
    int hoveredFootswitch = -1;

    juce::Slider gateThreshSlider, gateRelSlider;
    juce::Label gateThreshLabel, gateRelLabel;

    juce::ToggleButton compSnappyBtn;
    juce::Slider compAmtSlider, compLvlSlider, compAttSlider, compRelSlider, compMixSlider;
    juce::Label compAmtLabel, compLvlLabel, compAttLabel, compRelLabel, compMixLabel;

    juce::Slider tsDriveSlider, tsToneSlider, tsLevelSlider;
    juce::Label tsDriveLabel, tsToneLabel, tsLevelLabel;

    juce::Slider precDriveSlider, precBrightSlider, precVolSlider, precMidSlider, precAttackKnob;
    juce::Label precDriveLabel, precBrightLabel, precVolLabel, precMidLabel, precAttackLabel;

    juce::Slider klonGainSlider, klonTrebleSlider, klonOutputSlider, klonBassSlider;
    juce::Label klonGainLabel, klonTrebleLabel, klonOutputLabel, klonBassLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> compSnappyAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gateThreshAtt, gateRelAtt, compAmtAtt, compLvlAtt, compAttAtt, compRelAtt, compMixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tsDriveAtt, tsToneAtt, tsLevelAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> precDriveAtt, precBrightAtt, precVolAtt, precMidAtt, precAttackAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> klonGainAtt, klonTrebleAtt, klonOutputAtt, klonBassAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PreFxViewComponent)
};
