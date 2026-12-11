#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterIDs.h"
#include "../DSP/GraphicEqEngine.h"
#include "CustomLookAndFeel.h"

class GraphicEqViewComponent : public juce::Component,
                               private juce::AudioProcessorValueTreeState::Listener
{
public:
    std::function<void()> onAutoMatchRequested;

    explicit GraphicEqViewComponent(juce::AudioProcessorValueTreeState& state,
                                    std::function<void(const juce::String&)> onHover = nullptr)
        : apvts(state), hoverCallback(std::move(onHover))
    {
        apvts.addParameterListener(ParamIDs::eqEnabled, this);
        apvts.addParameterListener(ParamIDs::eqHpfFreq, this);
        apvts.addParameterListener(ParamIDs::eqLpfFreq, this);

        const juce::String* ids[9] = {
            &ParamIDs::eqBand0, &ParamIDs::eqBand1, &ParamIDs::eqBand2,
            &ParamIDs::eqBand3, &ParamIDs::eqBand4, &ParamIDs::eqBand5,
            &ParamIDs::eqBand6, &ParamIDs::eqBand7, &ParamIDs::eqBand8
        };
        const juce::String* fIds[9] = {
            &ParamIDs::eqFreq0, &ParamIDs::eqFreq1, &ParamIDs::eqFreq2,
            &ParamIDs::eqFreq3, &ParamIDs::eqFreq4, &ParamIDs::eqFreq5,
            &ParamIDs::eqFreq6, &ParamIDs::eqFreq7, &ParamIDs::eqFreq8
        };
        for (int i = 0; i < 9; ++i)
        {
            apvts.addParameterListener(*ids[i], this);
            apvts.addParameterListener(*fIds[i], this);
        }

        hpfSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        hpfSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        hpfSlider.setScrollWheelEnabled(true);
        hpfSlider.setTextValueSuffix(" Hz");
        hpfSlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffa855f7));
        hpfSlider.setColour(juce::Slider::thumbColourId, juce::Colour(0xffcbd5e1));
        hpfSlider.onValueChange = [this] { updateHeaderReadouts(); repaint(); };
        addAndMakeVisible(hpfSlider);

        hpfHeaderLabel.setJustificationType(juce::Justification::centred);
        hpfHeaderLabel.setColour(juce::Label::textColourId, juce::Colour(0xff1e293b));
        addAndMakeVisible(hpfHeaderLabel);

        lpfSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        lpfSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        lpfSlider.setScrollWheelEnabled(true);
        lpfSlider.setTextValueSuffix(" Hz");
        lpfSlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffa855f7));
        lpfSlider.setColour(juce::Slider::thumbColourId, juce::Colour(0xffcbd5e1));
        lpfSlider.onValueChange = [this] { updateHeaderReadouts(); repaint(); };
        addAndMakeVisible(lpfSlider);

        lpfHeaderLabel.setJustificationType(juce::Justification::centred);
        lpfHeaderLabel.setColour(juce::Label::textColourId, juce::Colour(0xff1e293b));
        addAndMakeVisible(lpfHeaderLabel);

        powerBtn.setButtonText("POWER");
        powerBtn.setClickingTogglesState(true);
        powerBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
        powerBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffa855f7));
        powerBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffcbd5e1));
        powerBtn.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        addAndMakeVisible(powerBtn);

        autoMatchBtn.setButtonText("AUTO-MATCH");
        autoMatchBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff0284c7));
        autoMatchBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        autoMatchBtn.onClick = [this]
        {
            if (onAutoMatchRequested)
                onAutoMatchRequested();
        };
        addAndMakeVisible(autoMatchBtn);

        flatBtn.setButtonText("FLAT");
        flatBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
        flatBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        flatBtn.onClick = [this]
        {
            const juce::String* bandIds[9] = {
                &ParamIDs::eqBand0, &ParamIDs::eqBand1, &ParamIDs::eqBand2,
                &ParamIDs::eqBand3, &ParamIDs::eqBand4, &ParamIDs::eqBand5,
                &ParamIDs::eqBand6, &ParamIDs::eqBand7, &ParamIDs::eqBand8
            };
            const juce::String* freqIds[9] = {
                &ParamIDs::eqFreq0, &ParamIDs::eqFreq1, &ParamIDs::eqFreq2,
                &ParamIDs::eqFreq3, &ParamIDs::eqFreq4, &ParamIDs::eqFreq5,
                &ParamIDs::eqFreq6, &ParamIDs::eqFreq7, &ParamIDs::eqFreq8
            };
            for (int i = 0; i < 9; ++i)
            {
                if (auto* p = apvts.getParameter(*bandIds[i]))
                    p->setValueNotifyingHost(p->convertTo0to1(0.0f));
                if (auto* fp = apvts.getParameter(*freqIds[i]))
                    fp->setValueNotifyingHost(fp->convertTo0to1(GraphicEqEngine::defaultBandFreqs[i]));
            }
            if (auto* hp = apvts.getParameter(ParamIDs::eqHpfFreq))
                hp->setValueNotifyingHost(hp->convertTo0to1(20.0f));
            if (auto* lp = apvts.getParameter(ParamIDs::eqLpfFreq))
                lp->setValueNotifyingHost(lp->convertTo0to1(20000.0f));
        };
        addAndMakeVisible(flatBtn);

        for (int i = 0; i < 9; ++i)
        {
            bandSliders[i].setSliderStyle(juce::Slider::LinearVertical);
            bandSliders[i].setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            bandSliders[i].setScrollWheelEnabled(true);
            bandSliders[i].setDoubleClickReturnValue(true, 0.0);
            bandSliders[i].setTextValueSuffix(" dB");
            bandSliders[i].setColour(juce::Slider::thumbColourId, juce::Colour(0xffa855f7));
            bandSliders[i].onValueChange = [this] { updateHeaderReadouts(); repaint(); };
            addAndMakeVisible(bandSliders[i]);

            dbLabels[i].setText("0.0 dB", juce::dontSendNotification);
            dbLabels[i].setJustificationType(juce::Justification::centred);
            dbLabels[i].setColour(juce::Label::textColourId, juce::Colour(0xff1e293b));
            addAndMakeVisible(dbLabels[i]);

            freqLabels[i].setJustificationType(juce::Justification::centred);
            freqLabels[i].setColour(juce::Label::textColourId, juce::Colour(0xff0f172a));
            addAndMakeVisible(freqLabels[i]);

            bandAtt[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, *ids[i], bandSliders[i]);
        }

        hpfAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::eqHpfFreq, hpfSlider);
        lpfAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::eqLpfFreq, lpfSlider);
        powerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::eqEnabled, powerBtn);

        updateHeaderReadouts();
        installHoverHelp();
    }

    ~GraphicEqViewComponent() override
    {
        apvts.removeParameterListener(ParamIDs::eqEnabled, this);
        apvts.removeParameterListener(ParamIDs::eqHpfFreq, this);
        apvts.removeParameterListener(ParamIDs::eqLpfFreq, this);
        const juce::String* ids[9] = {
            &ParamIDs::eqBand0, &ParamIDs::eqBand1, &ParamIDs::eqBand2,
            &ParamIDs::eqBand3, &ParamIDs::eqBand4, &ParamIDs::eqBand5,
            &ParamIDs::eqBand6, &ParamIDs::eqBand7, &ParamIDs::eqBand8
        };
        const juce::String* fIds[9] = {
            &ParamIDs::eqFreq0, &ParamIDs::eqFreq1, &ParamIDs::eqFreq2,
            &ParamIDs::eqFreq3, &ParamIDs::eqFreq4, &ParamIDs::eqFreq5,
            &ParamIDs::eqFreq6, &ParamIDs::eqFreq7, &ParamIDs::eqFreq8
        };
        for (int i = 0; i < 9; ++i)
        {
            apvts.removeParameterListener(*ids[i], this);
            apvts.removeParameterListener(*fIds[i], this);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        draggedNode = hitTestGraphNode(e.position);
        if (draggedNode >= 0)
            repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (draggedNode < 0)
            return;

        auto plot = getPlotRect();
        if (plot.isEmpty())
            return;

        const float normY = juce::jlimit(0.0f, 1.0f, (e.position.y - plot.getY()) / plot.getHeight());
        const float newDb = juce::roundToInt((12.0f - normY * 24.0f) * 10.0f) / 10.0f;

        const float minLog = std::log10(20.0f);
        const float maxLog = std::log10(20000.0f);
        const float normX = juce::jlimit(0.0f, 1.0f, (e.position.x - plot.getX()) / plot.getWidth());
        const float rawFreq = std::pow(10.0f, minLog + normX * (maxLog - minLog));

        const juce::String* bandIds[9] = {
            &ParamIDs::eqBand0, &ParamIDs::eqBand1, &ParamIDs::eqBand2,
            &ParamIDs::eqBand3, &ParamIDs::eqBand4, &ParamIDs::eqBand5,
            &ParamIDs::eqBand6, &ParamIDs::eqBand7, &ParamIDs::eqBand8
        };
        const juce::String* freqIds[9] = {
            &ParamIDs::eqFreq0, &ParamIDs::eqFreq1, &ParamIDs::eqFreq2,
            &ParamIDs::eqFreq3, &ParamIDs::eqFreq4, &ParamIDs::eqFreq5,
            &ParamIDs::eqFreq6, &ParamIDs::eqFreq7, &ParamIDs::eqFreq8
        };

        if (auto* gp = apvts.getParameter(*bandIds[draggedNode]))
            gp->setValueNotifyingHost(gp->convertTo0to1(juce::jlimit(-12.0f, 12.0f, newDb)));

        float currentFreq = apvts.getRawParameterValue(*freqIds[draggedNode])->load();
        if (!e.mods.isShiftDown())
        {
            if (auto* fp = apvts.getParameter(*freqIds[draggedNode]))
            {
                fp->setValueNotifyingHost(fp->convertTo0to1(rawFreq));
                currentFreq = apvts.getRawParameterValue(*freqIds[draggedNode])->load();
            }
        }

        updateHeaderReadouts();
        if (hoverCallback)
        {
            hoverCallback("Banda " + juce::String(draggedNode + 1) + ": "
                + formatFreq(currentFreq) + "  |  "
                + (newDb > 0.05f ? "+" : "") + juce::String(newDb, 1) + " dB  (Shift+arrastrar bloquea Hz)");
        }
        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (draggedNode >= 0)
        {
            draggedNode = -1;
            repaint();
        }
    }

    void paint(juce::Graphics& g) override
    {
        const float w = (float)getWidth();
        const float s = w / 1060.0f;
        const bool isOn = powerBtn.getToggleState();

        auto chassis = getChassisRect();
        g.setColour(juce::Colours::black.withAlpha(0.68f));
        g.fillRoundedRectangle(chassis.translated(0.0f, 6.0f * s), 12.0f * s);

        juce::ColourGradient metalGrad(juce::Colour(0xffe2e0d8), chassis.getX(), chassis.getY(),
                                       juce::Colour(0xffbab6ac), chassis.getX(), chassis.getBottom(), false);
        metalGrad.addColour(0.5, juce::Colour(0xffd2cfc6));
        g.setGradientFill(metalGrad);
        g.fillRoundedRectangle(chassis, 12.0f * s);

        g.saveState();
        juce::Path clip;
        clip.addRoundedRectangle(chassis, 12.0f * s);
        g.reduceClipRegion(clip);
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        for (float y = chassis.getY() + 2.0f; y < chassis.getBottom(); y += 3.0f)
            g.drawHorizontalLine((int)y, chassis.getX(), chassis.getRight());
        g.restoreState();

        g.setColour(juce::Colours::white.withAlpha(0.65f));
        g.drawRoundedRectangle(chassis.reduced(1.0f), 12.0f * s, 1.5f * s);

        const float scrOff = 11.0f * s;
        const float scrR = 3.5f * s;
        SuiteLookAndFeel::drawScrew(g, chassis.getX() + scrOff,     chassis.getY() + scrOff,     scrR);
        SuiteLookAndFeel::drawScrew(g, chassis.getRight() - scrOff, chassis.getY() + scrOff,     scrR);
        SuiteLookAndFeel::drawScrew(g, chassis.getX() + scrOff,     chassis.getBottom() - scrOff, scrR);
        SuiteLookAndFeel::drawScrew(g, chassis.getRight() - scrOff, chassis.getBottom() - scrOff, scrR);

        const float ledCx = lpfSlider.getBounds().toFloat().getCentreX();
        const float ledCy = powerBtn.getBounds().toFloat().getCentreY();
        SuiteLookAndFeel::drawHardwareLed(g, ledCx, ledCy, 5.5f * s, isOn, juce::Colour(0xffa855f7));

        if (!isOn)
        {
            g.setColour(juce::Colours::black.withAlpha(0.24f));
            g.fillRoundedRectangle(chassis, 12.0f * s);
        }

        drawResponseGraph(g, getGraphRect(), isOn, s);
    }

    void resized() override
    {
        const float s = (float)getWidth() / 1060.0f;
        auto S = [s](float v) { return juce::roundToInt(v * s); };

        auto chassis = getChassisRect().toNearestInt();
        auto inner = chassis.reduced(S(24.0f), S(14.0f));

        auto leftCol = inner.removeFromLeft(S(142.0f));
        hpfHeaderLabel.setFont(juce::FontOptions(juce::jlimit(9.5f, 15.0f, 11.5f * s), juce::Font::bold));
        hpfHeaderLabel.setBounds(leftCol.removeFromTop(S(20.0f)));
        hpfSlider.setBounds(leftCol.removeFromTop(S(92.0f)).withSizeKeepingCentre(S(82.0f), S(82.0f)));
        leftCol.removeFromTop(S(8.0f));
        powerBtn.setBounds(leftCol.removeFromTop(S(26.0f)).reduced(S(18.0f), 0));

        auto rightCol = inner.removeFromRight(S(142.0f));
        lpfHeaderLabel.setFont(juce::FontOptions(juce::jlimit(9.5f, 15.0f, 11.5f * s), juce::Font::bold));
        lpfHeaderLabel.setBounds(rightCol.removeFromTop(S(20.0f)));
        lpfSlider.setBounds(rightCol.removeFromTop(S(92.0f)).withSizeKeepingCentre(S(82.0f), S(82.0f)));
        rightCol.removeFromTop(S(8.0f));
        auto btnsRow = rightCol.removeFromTop(S(26.0f));
        flatBtn.setBounds(btnsRow.removeFromLeft(btnsRow.getWidth() / 2).reduced(S(4.0f), 0));
        autoMatchBtn.setBounds(btnsRow.reduced(S(4.0f), 0));

        auto fadersArea = inner.reduced(S(12.0f), 0);
        const int colW = fadersArea.getWidth() / 9;
        const float dbFont = juce::jlimit(8.5f, 14.0f, 10.5f * s);
        const float fqFont = juce::jlimit(9.0f, 15.0f, 11.0f * s);

        for (int i = 0; i < 9; ++i)
        {
            auto col = fadersArea.removeFromLeft(colW);
            dbLabels[i].setFont(juce::FontOptions(dbFont, juce::Font::bold));
            dbLabels[i].setBounds(col.removeFromTop(S(20.0f)));

            freqLabels[i].setFont(juce::FontOptions(fqFont, juce::Font::bold));
            freqLabels[i].setBounds(col.removeFromBottom(S(22.0f)));

            bandSliders[i].setBounds(col.reduced(S(4.0f), S(2.0f)));
        }
    }

private:
    static juce::String formatFreq(float hz)
    {
        if (hz >= 1000.0f)
            return juce::String(hz / 1000.0f, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".") + " kHz";
        return juce::String(juce::roundToInt(hz)) + " Hz";
    }

    juce::Rectangle<float> getChassisRect() const
    {
        const float w = (float)getWidth();
        const float h = (float)getHeight();
        const float s = w / 1060.0f;
        return juce::Rectangle<float>(44.0f * s, 14.0f * s, w - 88.0f * s, h * 0.56f);
    }

    juce::Rectangle<float> getGraphRect() const
    {
        const float w = (float)getWidth();
        const float h = (float)getHeight();
        const float s = w / 1060.0f;
        const float top = getChassisRect().getBottom() + 14.0f * s;
        return juce::Rectangle<float>(44.0f * s, top, w - 88.0f * s, h - top - 10.0f * s);
    }

    juce::Rectangle<float> getPlotRect() const
    {
        const float s = (float)getWidth() / 1060.0f;
        return getGraphRect().withTrimmedLeft(44.0f * s).withTrimmedRight(24.0f * s)
                             .withTrimmedTop(18.0f * s).withTrimmedBottom(24.0f * s);
    }

    int hitTestGraphNode(juce::Point<float> pt) const
    {
        const float s = (float)getWidth() / 1060.0f;
        auto plot = getPlotRect();
        if (!plot.expanded(12.0f * s).contains(pt))
            return -1;

        const float minLog = std::log10(20.0f);
        const float maxLog = std::log10(20000.0f);
        const juce::String* freqIds[9] = {
            &ParamIDs::eqFreq0, &ParamIDs::eqFreq1, &ParamIDs::eqFreq2,
            &ParamIDs::eqFreq3, &ParamIDs::eqFreq4, &ParamIDs::eqFreq5,
            &ParamIDs::eqFreq6, &ParamIDs::eqFreq7, &ParamIDs::eqFreq8
        };

        int bestIdx = -1;
        float bestDist = 18.0f * s;
        for (int b = 0; b < 9; ++b)
        {
            const float f0 = apvts.getRawParameterValue(*freqIds[b])->load();
            const float normX = (std::log10(f0) - minLog) / (maxLog - minLog);
            const float db = (float)bandSliders[b].getValue();
            const float normY = (12.0f - db) / 24.0f;
            const float px = plot.getX() + normX * plot.getWidth();
            const float py = plot.getY() + normY * plot.getHeight();
            const float dist = pt.getDistanceFrom({ px, py });
            if (dist < bestDist)
            {
                bestDist = dist;
                bestIdx = b;
            }
        }
        return bestIdx;
    }

    void updateHeaderReadouts()
    {
        const float hpf = (float)hpfSlider.getValue();
        const bool hpfActive = (hpf > 21.0f);
        hpfSlider.setColour(juce::Slider::rotarySliderFillColourId,
                            hpfActive ? juce::Colour(0xffa855f7) : juce::Colour(0xff64748b));
        hpfHeaderLabel.setText(hpfActive ? ("HPF: " + formatFreq(hpf)) : "HPF: OFF", juce::dontSendNotification);

        const float lpf = (float)lpfSlider.getValue();
        const bool lpfActive = (lpf < 19900.0f);
        lpfSlider.setColour(juce::Slider::rotarySliderFillColourId,
                            lpfActive ? juce::Colour(0xffa855f7) : juce::Colour(0xff64748b));
        lpfHeaderLabel.setText(lpfActive ? ("LPF: " + formatFreq(lpf)) : "LPF: OFF", juce::dontSendNotification);

        const juce::String* freqIds[9] = {
            &ParamIDs::eqFreq0, &ParamIDs::eqFreq1, &ParamIDs::eqFreq2,
            &ParamIDs::eqFreq3, &ParamIDs::eqFreq4, &ParamIDs::eqFreq5,
            &ParamIDs::eqFreq6, &ParamIDs::eqFreq7, &ParamIDs::eqFreq8
        };

        for (int i = 0; i < 9; ++i)
        {
            float val = (float)bandSliders[i].getValue();
            if (std::abs(val) < 0.04f) val = 0.0f;
            juce::String prefix = (val > 0.04f) ? "+" : "";
            dbLabels[i].setText(prefix + juce::String(val, 1) + " dB", juce::dontSendNotification);

            const float f0 = apvts.getRawParameterValue(*freqIds[i])->load();
            freqLabels[i].setText(formatFreq(f0), juce::dontSendNotification);
        }
    }

    void drawResponseGraph(juce::Graphics& g, juce::Rectangle<float> box, bool isOn, float s)
    {
        juce::ColourGradient bg(juce::Colour(0xff0b0f19).withAlpha(0.92f), box.getX(), box.getY(),
                                juce::Colour(0xff131a29).withAlpha(0.95f), box.getX(), box.getBottom(), false);
        g.setGradientFill(bg);
        g.fillRoundedRectangle(box, 12.0f * s);
        g.setColour(juce::Colours::white.withAlpha(0.22f));
        g.drawRoundedRectangle(box, 12.0f * s, 1.2f * s);

        const float padL = 44.0f * s;
        auto plot = getPlotRect();

        const float dbLevels[5] = { 12.0f, 6.0f, 0.0f, -6.0f, -12.0f };
        g.setFont(juce::FontOptions(juce::jlimit(8.5f, 13.0f, 10.0f * s), juce::Font::bold));
        for (int i = 0; i < 5; ++i)
        {
            const float normY = (12.0f - dbLevels[i]) / 24.0f;
            const float y = plot.getY() + normY * plot.getHeight();
            const bool isZero = (i == 2);
            g.setColour(isZero ? juce::Colours::white.withAlpha(0.28f) : juce::Colours::white.withAlpha(0.08f));
            g.drawHorizontalLine((int)y, plot.getX(), plot.getRight());

            g.setColour(juce::Colour(0xff94a3b8));
            juce::String lbl = (dbLevels[i] > 0 ? "+" : "") + juce::String((int)dbLevels[i]) + " dB";
            g.drawText(lbl, juce::Rectangle<float>(box.getX() + 4.0f * s, y - 8.0f * s, padL - 8.0f * s, 16.0f * s).toNearestInt(),
                       juce::Justification::centredRight);
        }

        const float refFreqs[9] = { 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 16000.0f };
        const char* refNames[9] = { "50", "100", "250", "500", "1k", "2k", "5k", "10k", "16k" };
        const float minLog = std::log10(20.0f);
        const float maxLog = std::log10(20000.0f);

        for (int i = 0; i < 9; ++i)
        {
            const float normX = (std::log10(refFreqs[i]) - minLog) / (maxLog - minLog);
            const float x = plot.getX() + normX * plot.getWidth();
            g.setColour(juce::Colours::white.withAlpha(0.07f));
            g.drawVerticalLine((int)x, plot.getY(), plot.getBottom());

            g.setColour(juce::Colour(0xff94a3b8));
            g.drawText(refNames[i], juce::Rectangle<float>(x - 18.0f * s, plot.getBottom() + 3.0f * s, 36.0f * s, 16.0f * s).toNearestInt(),
                       juce::Justification::centred);
        }

        const juce::String* freqIds[9] = {
            &ParamIDs::eqFreq0, &ParamIDs::eqFreq1, &ParamIDs::eqFreq2,
            &ParamIDs::eqFreq3, &ParamIDs::eqFreq4, &ParamIDs::eqFreq5,
            &ParamIDs::eqFreq6, &ParamIDs::eqFreq7, &ParamIDs::eqFreq8
        };

        GraphicEqEngine::Params eqP;
        eqP.enabled = isOn;
        eqP.hpfHz = (float)hpfSlider.getValue();
        eqP.lpfHz = (float)lpfSlider.getValue();
        for (int b = 0; b < 9; ++b)
        {
            eqP.gainsDb[(size_t)b] = (float)bandSliders[b].getValue();
            eqP.freqsHz[(size_t)b] = apvts.getRawParameterValue(*freqIds[b])->load();
        }

        juce::Path curvePath;
        juce::Path areaPath;
        const float zeroY = plot.getCentreY();
        const int numSteps = 160;

        for (int i = 0; i <= numSteps; ++i)
        {
            const float normX = (float)i / (float)numSteps;
            const float freq = std::pow(10.0f, minLog + normX * (maxLog - minLog));
            const float db = GraphicEqEngine::computeMagnitudeDb(freq, eqP);
            const float clampedDb = juce::jlimit(-14.0f, 13.5f, db);
            const float normY = (12.0f - clampedDb) / 24.0f;

            const float px = plot.getX() + normX * plot.getWidth();
            const float py = juce::jlimit(plot.getY(), plot.getBottom(), plot.getY() + normY * plot.getHeight());

            if (i == 0)
            {
                curvePath.startNewSubPath(px, py);
                areaPath.startNewSubPath(px, zeroY);
                areaPath.lineTo(px, py);
            }
            else
            {
                curvePath.lineTo(px, py);
                areaPath.lineTo(px, py);
            }
        }

        areaPath.lineTo(plot.getRight(), zeroY);
        areaPath.closeSubPath();

        const juce::Colour curveCol = isOn ? juce::Colour(0xffc084fc) : juce::Colour(0xff64748b);
        juce::ColourGradient fillGrad(curveCol.withAlpha(0.32f), plot.getCentreX(), plot.getY(),
                                      curveCol.withAlpha(0.05f), plot.getCentreX(), plot.getBottom(), false);
        g.setGradientFill(fillGrad);
        g.fillPath(areaPath);

        g.setColour(curveCol);
        g.strokePath(curvePath, juce::PathStrokeType(2.2f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        for (int b = 0; b < 9; ++b)
        {
            const float f0 = eqP.freqsHz[(size_t)b];
            const float normX = (std::log10(f0) - minLog) / (maxLog - minLog);
            const float db = GraphicEqEngine::computeMagnitudeDb(f0, eqP);
            const float normY = (12.0f - juce::jlimit(-14.0f, 13.5f, db)) / 24.0f;
            const float px = plot.getX() + normX * plot.getWidth();
            const float py = juce::jlimit(plot.getY(), plot.getBottom(), plot.getY() + normY * plot.getHeight());
            const bool isDragged = (b == draggedNode);

            g.setColour(isDragged ? juce::Colour(0xff38bdf8).withAlpha(0.55f) : curveCol.withAlpha(0.38f));
            g.fillEllipse(px - (isDragged ? 8.5f : 6.5f) * s, py - (isDragged ? 8.5f : 6.5f) * s,
                          (isDragged ? 17.0f : 13.0f) * s, (isDragged ? 17.0f : 13.0f) * s);
            g.setColour(juce::Colours::white);
            g.fillEllipse(px - 3.2f * s, py - 3.2f * s, 6.4f * s, 6.4f * s);
        }
    }

    void parameterChanged(const juce::String&, float) override
    {
        juce::MessageManager::callAsync([this]
        {
            updateHeaderReadouts();
            repaint();
        });
    }

    void installHoverHelp()
    {
        if (!hoverCallback)
            return;

        auto bindSlider = [this](juce::Slider& s, const juce::String& desc)
        {
            auto b = std::make_unique<HoverHelpBinder>(hoverCallback, desc, &s);
            s.addMouseListener(b.get(), true);
            hoverBinders.push_back(std::move(b));
        };

        auto bindComp = [this](juce::Component& c, const juce::String& desc)
        {
            auto b = std::make_unique<HoverHelpBinder>(hoverCallback, desc, nullptr);
            c.addMouseListener(b.get(), true);
            hoverBinders.push_back(std::move(b));
        };

        bindSlider(hpfSlider,  "HPF (High-Pass Filter): Recorta frecuencias subgraves por debajo del punto elegido.");
        bindSlider(lpfSlider,  "LPF (Low-Pass Filter): Suaviza agudos extremos y fizz por encima de la frecuencia elegida.");
        bindComp(powerBtn,     "POWER: Activa o desactiva el modulo de ecualizador grafico de 9 bandas.");
        bindComp(autoMatchBtn, "AUTO-MATCH: Calcula y aplica una curva equilibrada de guitarra en mezcla a partir del audio actual.");
        bindComp(flatBtn,      "FLAT: Devuelve todas las bandas a 0.0 dB y sus frecuencias por defecto.");

        for (int i = 0; i < 9; ++i)
            bindSlider(bandSliders[i], "Banda EQ " + juce::String(i + 1) + ": Arrastra el fader o mueve el nodo en la curva (arriba/abajo dB, izquierda/derecha Hz).");
    }

    juce::AudioProcessorValueTreeState& apvts;
    std::function<void(const juce::String&)> hoverCallback;
    std::vector<std::unique_ptr<HoverHelpBinder>> hoverBinders;
    int draggedNode = -1;

    juce::Slider hpfSlider, lpfSlider;
    juce::Label hpfHeaderLabel, lpfHeaderLabel;
    juce::TextButton powerBtn, autoMatchBtn, flatBtn;

    juce::Slider bandSliders[9];
    juce::Label dbLabels[9];
    juce::Label freqLabels[9];

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> hpfAtt, lpfAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bandAtt[9];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GraphicEqViewComponent)
};
