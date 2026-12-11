#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterIDs.h"
#include "../DSP/DualIRLoader.h"
#include "CustomLookAndFeel.h"

class CabIRViewComponent : public juce::Component,
                           private juce::AudioProcessorValueTreeState::Listener
{
public:
    CabIRViewComponent(juce::AudioProcessorValueTreeState& state,
                       std::function<void(const juce::String&)> onHover = nullptr)
        : apvts(state), hoverCallback(std::move(onHover))
    {
        apvts.addParameterListener(ParamIDs::irBypass, this);
        apvts.addParameterListener(ParamIDs::irAEnabled, this);
        apvts.addParameterListener(ParamIDs::irBEnabled, this);
        apvts.addParameterListener(ParamIDs::irASolo, this);
        apvts.addParameterListener(ParamIDs::irBSolo, this);

        addAndMakeVisible(chooseFolderBtn);
        addAndMakeVisible(rescanBtn);
        addAndMakeVisible(bypassIrBtn);
        addAndMakeVisible(matchLevelBtn);
        addAndMakeVisible(copyAtoBBtn);
        addAndMakeVisible(swapABBtn);
        addAndMakeVisible(categoryCombo);
        addAndMakeVisible(searchBox);
        addAndMakeVisible(clearSearchBtn);
        addAndMakeVisible(folderPathLabel);

        bypassIrBtn.setButtonText("BYPASS IR");
        bypassIrBtn.setClickingTogglesState(true);
        bypassIrBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
        bypassIrBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffef4444));
        bypassIrBtn.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        bypassIrAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::irBypass, bypassIrBtn);

        matchLevelBtn.setButtonText("COMPENSAR A/B");
        matchLevelBtn.onClick = [this] { compensateABLevels(); };

        copyAtoBBtn.setButtonText("A -> B");
        copyAtoBBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
        copyAtoBBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
        copyAtoBBtn.onClick = [this] { copySlotAToB(); };

        swapABBtn.setButtonText("A <-> B");
        swapABBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
        swapABBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
        swapABBtn.onClick = [this] { swapSlotsAB(); };

        categoryCombo.setScrollWheelEnabled(true);
        categoryCombo.onChange = [this] { applySearchFilter(); };

        searchBox.setTextToShowWhenEmpty("Buscar IR por nombre, micro o pantalla...", juce::Colour(0xff94a3b8));
        searchBox.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff0d121d));
        searchBox.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xff38bdf8).withAlpha(0.45f));
        searchBox.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colour(0xff38bdf8));
        searchBox.setColour(juce::TextEditor::textColourId, juce::Colours::white);
        searchBox.onTextChange = [this]
        {
            if (searchBox.getText().trim().isNotEmpty() && categoryCombo.getSelectedId() > 1)
                categoryCombo.setSelectedId(1, juce::dontSendNotification);
            applySearchFilter();
        };

        clearSearchBtn.setButtonText("X");
        clearSearchBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
        clearSearchBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
        clearSearchBtn.onClick = [this]
        {
            searchBox.clear();
            applySearchFilter();
        };

        folderPathLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe2e8f0));
        folderPathLabel.setJustificationType(juce::Justification::centredLeft);

        chooseFolderBtn.onClick = [this] { if (onChooseFolder) onChooseFolder(); };
        rescanBtn.onClick       = [this] { if (onRescanFolder) onRescanFolder(); };

        setupSlot(0);
        setupSlot(1);
        installHoverHelp();
    }

    ~CabIRViewComponent() override
    {
        apvts.removeParameterListener(ParamIDs::irBypass, this);
        apvts.removeParameterListener(ParamIDs::irAEnabled, this);
        apvts.removeParameterListener(ParamIDs::irBEnabled, this);
        apvts.removeParameterListener(ParamIDs::irASolo, this);
        apvts.removeParameterListener(ParamIDs::irBSolo, this);
    }

    std::function<void()> onChooseFolder;
    std::function<void()> onRescanFolder;
    std::function<void(int slotIndex, const juce::File& file)> onIRFileChosen;
    std::function<void()> onSlotsSwapped;

    void updateFromProcessor(const juce::File& folder,
                             const juce::Array<juce::File>& files,
                             const juce::String& currentNameA,
                             const juce::String& currentNameB,
                             const DualIRLoader::IRSlotInfo& infoA,
                             const DualIRLoader::IRSlotInfo& infoB)
    {
        rootFolder = folder;
        folderPathLabel.setText("Carpeta: " + folder.getFullPathName(), juce::dontSendNotification);
        allFiles = files;

        slots[0].fallbackName = currentNameA;
        slots[1].fallbackName = currentNameB;
        slots[0].info = infoA;
        slots[1].info = infoB;

        rebuildCategoryCombo();
        applySearchFilter();
        syncCompensateButtonVisual();
        repaint();
    }

    void updateSlotInfo(int slotIndex, const DualIRLoader::IRSlotInfo& info, const juce::String& name)
    {
        if (slotIndex < 0 || slotIndex > 1)
            return;
        slots[slotIndex].info = info;
        slots[slotIndex].fallbackName = name;
        const int id = slots[slotIndex].combo.getSelectedId();
        if (id <= 1)
            slots[slotIndex].combo.setTextWhenNothingSelected(name);
        syncCompensateButtonVisual();
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const float w = (float)getWidth();
        const float s = w / 1060.0f;

        auto mainFrame = getLocalBounds().reduced(juce::roundToInt(18.0f * s), juce::roundToInt(8.0f * s)).toFloat();
        juce::ColourGradient frameGrad(juce::Colour(0xff0d121d).withAlpha(0.84f), mainFrame.getX(), mainFrame.getY(),
                                       juce::Colour(0xff131b2b).withAlpha(0.90f), mainFrame.getX(), mainFrame.getBottom(), false);
        g.setGradientFill(frameGrad);
        g.fillRoundedRectangle(mainFrame, 14.0f * s);
        g.setColour(juce::Colours::white.withAlpha(0.24f));
        g.drawRoundedRectangle(mainFrame, 14.0f * s, 1.2f * s);

        drawSlotCard(g, 0, s);
        drawSlotCard(g, 1, s);
    }

    void resized() override
    {
        const float s = (float)getWidth() / 1060.0f;
        auto S = [s](float v) { return juce::roundToInt(v * s); };

        auto area = getLocalBounds().reduced(S(32.0f), S(18.0f));

        auto topBar = area.removeFromTop(S(32.0f));
        chooseFolderBtn.setBounds(topBar.removeFromLeft(S(98.0f)));
        topBar.removeFromLeft(S(4.0f));
        rescanBtn.setBounds(topBar.removeFromLeft(S(76.0f)));
        topBar.removeFromLeft(S(5.0f));
        bypassIrBtn.setBounds(topBar.removeFromLeft(S(88.0f)));
        topBar.removeFromLeft(S(5.0f));
        matchLevelBtn.setBounds(topBar.removeFromLeft(S(116.0f)));
        topBar.removeFromLeft(S(4.0f));
        copyAtoBBtn.setBounds(topBar.removeFromLeft(S(54.0f)));
        topBar.removeFromLeft(S(4.0f));
        swapABBtn.setBounds(topBar.removeFromLeft(S(62.0f)));
        topBar.removeFromLeft(S(6.0f));

        clearSearchBtn.setBounds(topBar.removeFromRight(S(24.0f)));
        topBar.removeFromRight(S(3.0f));
        searchBox.setFont(juce::FontOptions(juce::jlimit(10.0f, 16.0f, 12.0f * s)));
        searchBox.setBounds(topBar.removeFromRight(S(142.0f)));
        topBar.removeFromRight(S(5.0f));
        categoryCombo.setBounds(topBar.removeFromRight(S(124.0f)));
        topBar.removeFromRight(S(6.0f));

        folderPathLabel.setFont(juce::FontOptions(juce::jlimit(8.5f, 13.5f, 10.0f * s)));
        folderPathLabel.setBounds(topBar);

        area.removeFromTop(S(14.0f));

        const int gap = S(20.0f);
        const int cardW = (area.getWidth() - gap) / 2;

        slots[0].cardBounds = area.removeFromLeft(cardW);
        area.removeFromLeft(gap);
        slots[1].cardBounds = area.removeFromLeft(cardW);

        const float lblFont = juce::jlimit(8.5f, 15.0f, 10.5f * s);

        for (int i = 0; i < 2; ++i)
        {
            auto& sl = slots[i];
            auto inner = sl.cardBounds.reduced(S(16.0f), S(14.0f));

            auto hdr = inner.removeFromTop(S(28.0f));
            sl.activeBtn.setBounds(hdr.removeFromLeft(S(82.0f)));
            sl.soloBtn.setBounds(hdr.removeFromLeft(S(32.0f)).reduced(0, S(2.0f)));

            auto nav = hdr.removeFromRight(S(68.0f));
            sl.prevBtn.setBounds(nav.removeFromLeft(S(31.0f)));
            nav.removeFromLeft(S(6.0f));
            sl.nextBtn.setBounds(nav);

            inner.removeFromTop(S(8.0f));
            sl.combo.setBounds(inner.removeFromTop(S(30.0f)));
            inner.removeFromTop(S(10.0f));

            sl.visualizerBounds = inner.removeFromTop(S(112.0f));
            inner.removeFromTop(S(12.0f));

            auto knobRow = inner.removeFromTop(S(102.0f));
            const int colW = knobRow.getWidth() / 5;

            auto placeKnob = [&](juce::Slider& slider, juce::Label& label)
            {
                auto col = knobRow.removeFromLeft(colW).reduced(S(2.0f), 0);
                slider.setBounds(col.removeFromTop(S(82.0f)));
                label.setFont(juce::FontOptions(lblFont, juce::Font::bold));
                label.setBounds(col.removeFromTop(S(18.0f)));
            };

            placeKnob(sl.levelSlider, sl.levelLabel);
            placeKnob(sl.panSlider,   sl.panLabel);
            placeKnob(sl.hpfSlider,   sl.hpfLabel);
            placeKnob(sl.lpfSlider,   sl.lpfLabel);
            placeKnob(sl.alignSlider, sl.alignLabel);

            inner.removeFromTop(S(8.0f));
            auto ftr = inner.removeFromTop(S(26.0f));
            sl.phaseBtn.setBounds(ftr.removeFromLeft(S(175.0f)));
        }
    }

private:
    juce::String formatIRDisplayName(const juce::File& f) const
    {
        auto base = f.getFileNameWithoutExtension();
        auto parentName = f.getParentDirectory().getFileName();
        if (parentName.isNotEmpty() && parentName != "UserIRs" && parentName != "FactoryIRs" && parentName != rootFolder.getFileName())
            return parentName + " / " + base;
        return base;
    }

    struct SlotUI
    {
        juce::ToggleButton activeBtn;
        juce::TextButton soloBtn { "S" };
        juce::TextButton prevBtn { "<" };
        juce::TextButton nextBtn { ">" };
        juce::ComboBox combo;
        juce::ToggleButton phaseBtn { "Invertir Fase (180)" };

        juce::Slider levelSlider, panSlider, hpfSlider, lpfSlider, alignSlider;
        juce::Label levelLabel, panLabel, hpfLabel, lpfLabel, alignLabel;

        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> activeAtt, soloAtt, phaseAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAtt, panAtt, hpfAtt, lpfAtt, alignAtt;

        juce::String fallbackName { "Sin IR" };
        DualIRLoader::IRSlotInfo info;
        juce::Rectangle<int> cardBounds;
        juce::Rectangle<int> visualizerBounds;
    };

    void syncCompensateButtonVisual()
    {
        const bool bothLoaded = slots[0].info.loaded && slots[1].info.loaded;
        const float diffDb = bothLoaded ? std::abs(slots[0].info.perceivedGainDb - slots[1].info.perceivedGainDb) : 0.0f;
        const bool hasDiff = bothLoaded && (diffDb > 0.35f);

        if (hasDiff)
        {
            matchLevelBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff0284c7));
            matchLevelBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        }
        else
        {
            matchLevelBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff272c38).withAlpha(0.85f));
            matchLevelBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff94a3b8));
        }
        matchLevelBtn.repaint();
    }

    void copySlotAToB()
    {
        auto copyFloat = [this](const juce::String& srcId, const juce::String& dstId)
        {
            if (auto* dst = apvts.getParameter(dstId))
            {
                const float val = apvts.getRawParameterValue(srcId)->load();
                dst->setValueNotifyingHost(dst->convertTo0to1(val));
            }
        };
        auto copyBool = [this](const juce::String& srcId, const juce::String& dstId)
        {
            if (auto* dst = apvts.getParameter(dstId))
            {
                const bool on = apvts.getRawParameterValue(srcId)->load() > 0.5f;
                dst->setValueNotifyingHost(on ? 1.0f : 0.0f);
            }
        };

        copyFloat(ParamIDs::irALevel,   ParamIDs::irBLevel);
        copyFloat(ParamIDs::irAPan,     ParamIDs::irBPan);
        copyFloat(ParamIDs::irAHpf,     ParamIDs::irBHpf);
        copyFloat(ParamIDs::irALpf,     ParamIDs::irBLpf);
        copyFloat(ParamIDs::irAAlignMs, ParamIDs::irBAlignMs);
        copyBool(ParamIDs::irAPhase,    ParamIDs::irBPhase);

        if (hoverCallback)
            hoverCallback("A -> B: Ajustes de nivel, filtros, alineacion y fase copiados de IR A a IR B.");
    }

    void swapSlotsAB()
    {
        auto swapFloat = [this](const juce::String& idA, const juce::String& idB)
        {
            auto* pA = apvts.getParameter(idA);
            auto* pB = apvts.getParameter(idB);
            if (pA && pB)
            {
                const float vA = apvts.getRawParameterValue(idA)->load();
                const float vB = apvts.getRawParameterValue(idB)->load();
                pA->setValueNotifyingHost(pA->convertTo0to1(vB));
                pB->setValueNotifyingHost(pB->convertTo0to1(vA));
            }
        };
        auto swapBool = [this](const juce::String& idA, const juce::String& idB)
        {
            auto* pA = apvts.getParameter(idA);
            auto* pB = apvts.getParameter(idB);
            if (pA && pB)
            {
                const bool bA = apvts.getRawParameterValue(idA)->load() > 0.5f;
                const bool bB = apvts.getRawParameterValue(idB)->load() > 0.5f;
                pA->setValueNotifyingHost(bB ? 1.0f : 0.0f);
                pB->setValueNotifyingHost(bA ? 1.0f : 0.0f);
            }
        };

        swapFloat(ParamIDs::irALevel,   ParamIDs::irBLevel);
        swapFloat(ParamIDs::irAPan,     ParamIDs::irBPan);
        swapFloat(ParamIDs::irAHpf,     ParamIDs::irBHpf);
        swapFloat(ParamIDs::irALpf,     ParamIDs::irBLpf);
        swapFloat(ParamIDs::irAAlignMs, ParamIDs::irBAlignMs);
        swapBool(ParamIDs::irAPhase,    ParamIDs::irBPhase);

        std::swap(slots[0].info, slots[1].info);
        std::swap(slots[0].fallbackName, slots[1].fallbackName);
        if (onSlotsSwapped)
            onSlotsSwapped();
        syncCompensateButtonVisual();
        repaint();
        if (hoverCallback)
            hoverCallback("A <-> B: Intercambiados los IRs y ajustes entre IR A e IR B.");
    }

    void rebuildCategoryCombo()
    {
        const auto prevCat = categoryCombo.getText();
        juce::StringArray cats;
        for (const auto& f : allFiles)
        {
            const auto pName = f.getParentDirectory().getFileName();
            if (pName.isNotEmpty() && pName != "FactoryIRs" && pName != rootFolder.getFileName() && !cats.contains(pName))
                cats.add(pName);
        }
        cats.sort(true);

        categoryCombo.clear(juce::dontSendNotification);
        categoryCombo.addItem("Todos los estilos", 1);
        int id = 2;
        int matchId = 1;
        for (const auto& c : cats)
        {
            categoryCombo.addItem(c, id);
            if (c == prevCat)
                matchId = id;
            ++id;
        }
        categoryCombo.setSelectedId(matchId, juce::dontSendNotification);
    }

    void compensateABLevels()
    {
        if (!slots[0].info.loaded || !slots[1].info.loaded)
        {
            if (hoverCallback)
                hoverCallback("COMPENSAR A/B: Carga dos IRs (A y B) para igualar su volumen aparente.");
            return;
        }

        const float diffDb = juce::jlimit(-12.0f, 12.0f, slots[0].info.perceivedGainDb - slots[1].info.perceivedGainDb);
        if (auto* pB = apvts.getParameter(ParamIDs::irBLevel))
            pB->setValueNotifyingHost(pB->convertTo0to1(diffDb));

        if (hoverCallback)
            hoverCallback("COMPENSAR A/B aplicado: ajuste de " + juce::String(diffDb, 1) + " dB en IR B para igualar loudness.");
    }

    void setupSlot(int idx)
    {
        auto& sl = slots[idx];
        const bool isA = (idx == 0);

        sl.activeBtn.setButtonText(isA ? "IR A" : "IR B");
        sl.activeBtn.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
        sl.activeBtn.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff38bdf8));
        addAndMakeVisible(sl.activeBtn);

        sl.soloBtn.setClickingTogglesState(true);
        sl.soloBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
        sl.soloBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xfff59e0b));
        sl.soloBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffcbd5e1));
        sl.soloBtn.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff0f172a));
        addAndMakeVisible(sl.soloBtn);

        addAndMakeVisible(sl.prevBtn);
        addAndMakeVisible(sl.nextBtn);
        sl.prevBtn.onClick = [this, idx] { stepSelection(idx, -1); };
        sl.nextBtn.onClick = [this, idx] { stepSelection(idx, +1); };

        sl.combo.setScrollWheelEnabled(true);
        sl.combo.onChange = [this, idx]
        {
            const int id = slots[idx].combo.getSelectedId();
            if (id <= 1)
            {
                if (onIRFileChosen)
                    onIRFileChosen(idx, juce::File());
            }
            else if ((id - 2) < filteredFiles.size())
            {
                if (onIRFileChosen)
                    onIRFileChosen(idx, filteredFiles.getReference(id - 2));
            }
        };
        addAndMakeVisible(sl.combo);

        sl.phaseBtn.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
        sl.phaseBtn.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff38bdf8));
        addAndMakeVisible(sl.phaseBtn);

        auto cfgKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& txt, const juce::String& suffix)
        {
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.setScrollWheelEnabled(true);
            s.setTextValueSuffix(suffix);
            s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff38bdf8));
            s.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
            addAndMakeVisible(s);

            l.setText(txt, juce::dontSendNotification);
            l.setJustificationType(juce::Justification::centred);
            l.setColour(juce::Label::textColourId, juce::Colour(0xffe2e8f0));
            addAndMakeVisible(l);
        };

        cfgKnob(sl.levelSlider, sl.levelLabel, "LEVEL", " dB");
        cfgKnob(sl.panSlider,   sl.panLabel,   "PAN",   "");
        cfgKnob(sl.hpfSlider,   sl.hpfLabel,   "HPF",   " Hz");
        cfgKnob(sl.lpfSlider,   sl.lpfLabel,   "LPF",   " Hz");
        cfgKnob(sl.alignSlider, sl.alignLabel, "ALIGN", " ms");

        sl.levelSlider.setDoubleClickReturnValue(true, 0.0);
        sl.panSlider.setDoubleClickReturnValue(true, 0.0);
        sl.hpfSlider.setDoubleClickReturnValue(true, 20.0);
        sl.lpfSlider.setDoubleClickReturnValue(true, 20000.0);
        sl.alignSlider.setDoubleClickReturnValue(true, 0.0);
        sl.levelSlider.onValueChange = [this] { repaint(); };
        sl.alignSlider.onValueChange = [this] { repaint(); };

        sl.activeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, isA ? ParamIDs::irAEnabled : ParamIDs::irBEnabled, sl.activeBtn);
        sl.soloAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, isA ? ParamIDs::irASolo    : ParamIDs::irBSolo,    sl.soloBtn);
        sl.phaseAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, isA ? ParamIDs::irAPhase   : ParamIDs::irBPhase,   sl.phaseBtn);

        sl.levelAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, isA ? ParamIDs::irALevel   : ParamIDs::irBLevel,   sl.levelSlider);
        sl.panAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, isA ? ParamIDs::irAPan     : ParamIDs::irBPan,     sl.panSlider);
        sl.hpfAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, isA ? ParamIDs::irAHpf     : ParamIDs::irBHpf,     sl.hpfSlider);
        sl.lpfAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, isA ? ParamIDs::irALpf     : ParamIDs::irBLpf,     sl.lpfSlider);
        sl.alignAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, isA ? ParamIDs::irAAlignMs : ParamIDs::irBAlignMs, sl.alignSlider);
    }

    void applySearchFilter()
    {
        const auto q = searchBox.getText().trim().toLowerCase();
        const int catId = categoryCombo.getSelectedId();
        const auto selectedCat = catId >= 2 ? categoryCombo.getText() : juce::String();
        filteredFiles.clear();

        for (const auto& f : allFiles)
        {
            const auto pName = f.getParentDirectory().getFileName();
            if (selectedCat.isNotEmpty() && !pName.equalsIgnoreCase(selectedCat))
                continue;
            const auto label = formatIRDisplayName(f).toLowerCase();
            const auto fullLower = f.getFullPathName().toLowerCase();
            if (q.isEmpty() || label.contains(q) || fullLower.contains(q))
                filteredFiles.add(f);
        }

        rebuildCombo(0);
        rebuildCombo(1);
    }

    void rebuildCombo(int idx)
    {
        auto& sl = slots[idx];
        const auto prevSelection = sl.combo.getSelectedId() > 1 ? sl.combo.getText() : sl.fallbackName;

        sl.combo.clear(juce::dontSendNotification);
        sl.combo.addItem(idx == 0 ? "Sin IR (A)" : "Sin IR (B)", 1);

        int id = 2;
        int matchId = 1;
        for (const auto& f : filteredFiles)
        {
            const auto name = formatIRDisplayName(f);
            sl.combo.addItem(name, id);
            if (name == prevSelection || f.getFileNameWithoutExtension() == sl.fallbackName)
                matchId = id;
            ++id;
        }

        sl.combo.setSelectedId(matchId, juce::dontSendNotification);
        sl.combo.setTextWhenNothingSelected(sl.fallbackName);
    }

    void stepSelection(int idx, int delta)
    {
        auto& cb = slots[idx].combo;
        const int count = cb.getNumItems();
        if (count <= 1)
            return;

        int next = cb.getSelectedItemIndex() + delta;
        if (next < 1) next = count - 1;
        if (next >= count) next = 1;

        cb.setSelectedItemIndex(next, juce::sendNotificationSync);
    }

    void drawSlotCard(juce::Graphics& g, int idx, float s)
    {
        const auto& sl = slots[idx];
        const auto box = sl.cardBounds.toFloat();
        const bool isBypassed = apvts.getRawParameterValue(ParamIDs::irBypass)->load() > 0.5f;
        const bool isOn = !isBypassed && sl.activeBtn.getToggleState();
        const bool isSolo = !isBypassed && sl.soloBtn.getToggleState();

        juce::ColourGradient cardGrad(juce::Colour(0xff182133), box.getX(), box.getY(),
                                      juce::Colour(0xff101624), box.getX(), box.getBottom(), false);
        g.setGradientFill(cardGrad);
        g.fillRoundedRectangle(box, 12.0f * s);

        juce::Colour borderCol = isSolo ? juce::Colour(0xfff59e0b)
                                        : (isOn ? juce::Colour(0xff38bdf8).withAlpha(0.75f)
                                                : juce::Colours::white.withAlpha(0.18f));
        g.setColour(borderCol);
        g.drawRoundedRectangle(box, 12.0f * s, (isOn || isSolo) ? 1.6f * s : 1.0f * s);

        if (isOn || isSolo)
        {
            g.setColour(isSolo ? juce::Colour(0xfff59e0b) : juce::Colour(0xff38bdf8));
            g.fillRoundedRectangle(box.getX() + 18.0f * s, box.getY(), box.getWidth() - 36.0f * s, 2.6f * s, 1.2f * s);
        }

        drawFrequencyResponse(g, sl, isBypassed, s);

        juce::String meta = "Sin archivo cargado";
        if (sl.info.loaded)
        {
            const double lvlVal = sl.levelSlider.getValue();
            const double alnVal = sl.alignSlider.getValue();
            const juce::String lvlStr = (lvlVal >= 0.0 ? "+" : "") + juce::String(lvlVal, 1) + "dB";
            const juce::String alnStr = juce::String(alnVal, 1) + "ms";
            meta = lvlStr + "  |  " + alnStr + "  |  "
                 + juce::String(sl.info.fileSampleRate / 1000.0, 1) + " kHz  |  "
                 + juce::String(sl.info.numChannels) + " ch";
        }

        g.setColour(juce::Colour(0xff94a3b8));
        g.setFont(juce::FontOptions(juce::jlimit(9.5f, 15.0f, 11.2f * s)));
        g.drawText(meta,
                   sl.cardBounds.getX() + juce::roundToInt(16.0f * s),
                   sl.cardBounds.getBottom() - juce::roundToInt(34.0f * s),
                   sl.cardBounds.getWidth() - juce::roundToInt(32.0f * s),
                   juce::roundToInt(20.0f * s),
                   juce::Justification::centredRight);
    }

    void drawFrequencyResponse(juce::Graphics& g, const SlotUI& sl, bool isBypassed, float s)
    {
        const auto box = sl.visualizerBounds.toFloat();

        g.setColour(juce::Colour(0xff090d16));
        g.fillRoundedRectangle(box, 8.0f * s);
        g.setColour(juce::Colours::white.withAlpha(0.16f));
        g.drawRoundedRectangle(box, 8.0f * s, 1.0f);

        g.setColour(juce::Colours::white.withAlpha(0.06f));
        for (int i = 1; i <= 3; ++i)
        {
            const float y = box.getY() + box.getHeight() * (i / 4.0f);
            g.drawHorizontalLine((int)y, box.getX() + 6.0f, box.getRight() - 6.0f);
        }
        for (int i = 1; i <= 5; ++i)
        {
            const float x = box.getX() + box.getWidth() * (i / 6.0f);
            g.drawVerticalLine((int)x, box.getY() + 6.0f, box.getBottom() - 6.0f);
        }

        if (!sl.info.loaded || sl.info.freqCurve.empty())
        {
            g.setColour(juce::Colour(0xff94a3b8));
            g.setFont(juce::FontOptions(juce::jlimit(10.0f, 16.0f, 12.0f * s)));
            g.drawText("Respuesta en frecuencia del IR", box.toNearestInt(), juce::Justification::centred);
            return;
        }

        juce::Path strokePath;
        juce::Path fillPath;

        const float padX = 10.0f * s;
        const float padY = 12.0f * s;
        const float w = box.getWidth() - padX * 2.0f;
        const float h = box.getHeight() - padY * 2.0f;
        const int n = (int)sl.info.freqCurve.size();

        for (int i = 0; i < n; ++i)
        {
            const float prevV = sl.info.freqCurve[(size_t)juce::jmax(0, i - 1)];
            const float curV  = sl.info.freqCurve[(size_t)i];
            const float nextV = sl.info.freqCurve[(size_t)juce::jmin(n - 1, i + 1)];
            const float smoothV = 0.25f * prevV + 0.50f * curV + 0.25f * nextV;
            const float x = box.getX() + padX + (w * i / (float)(n - 1));
            const float y = box.getBottom() - padY - (h * smoothV);

            if (i == 0)
            {
                strokePath.startNewSubPath(x, y);
                fillPath.startNewSubPath(x, box.getBottom() - padY);
                fillPath.lineTo(x, y);
            }
            else
            {
                strokePath.lineTo(x, y);
                fillPath.lineTo(x, y);
            }
        }

        fillPath.lineTo(box.getRight() - padX, box.getBottom() - padY);
        fillPath.closeSubPath();

        const juce::Colour accent = isBypassed ? juce::Colour(0xff64748b)
                                  : (sl.soloBtn.getToggleState() ? juce::Colour(0xfff59e0b) : juce::Colour(0xff38bdf8));
        juce::ColourGradient fillGrad(accent.withAlpha(0.32f), box.getX(), box.getY(),
                                      accent.withAlpha(0.02f), box.getX(), box.getBottom(), false);
        g.setGradientFill(fillGrad);
        g.fillPath(fillPath);

        g.setColour(accent);
        g.strokePath(strokePath, juce::PathStrokeType(2.0f * s));

        g.setColour(juce::Colours::white.withAlpha(0.86f));
        g.setFont(juce::FontOptions(juce::jlimit(9.0f, 13.5f, 10.5f * s), juce::Font::bold));
        g.drawText(sl.fallbackName + (isBypassed ? " [BYPASSED]" : ""),
                   box.reduced(8.0f * s, 4.0f * s).removeFromTop(16.0f * s).toNearestInt(),
                   juce::Justification::centredLeft);

        const float hpfHz = (float)sl.hpfSlider.getValue();
        const float lpfHz = (float)sl.lpfSlider.getValue();
        const float minLog = std::log10(20.0f);
        const float maxLog = std::log10(20000.0f);

        juce::Path filterPath;
        const int steps = 80;
        for (int i = 0; i <= steps; ++i)
        {
            const float normX = (float)i / (float)steps;
            const float freq = std::pow(10.0f, minLog + normX * (maxLog - minLog));
            float mag = 1.0f;
            if (hpfHz > 21.0f)
            {
                float r = hpfHz / freq;
                mag *= 1.0f / std::sqrt(1.0f + r * r * r * r);
            }
            if (lpfHz < 19900.0f)
            {
                float r = freq / lpfHz;
                mag *= 1.0f / std::sqrt(1.0f + r * r * r * r);
            }

            const float fx = box.getX() + padX + w * normX;
            const float fy = box.getBottom() - padY - h * (0.12f + 0.78f * mag);
            if (i == 0)
                filterPath.startNewSubPath(fx, fy);
            else
                filterPath.lineTo(fx, fy);
        }

        g.setColour(juce::Colour(0xfffbbf24).withAlpha(0.82f));
        g.strokePath(filterPath, juce::PathStrokeType(1.5f * s));
    }

    void parameterChanged(const juce::String& paramID, float newValue) override
    {
        if (newValue > 0.5f && (paramID == ParamIDs::irASolo || paramID == ParamIDs::irBSolo))
        {
            const juce::String otherId = (paramID == ParamIDs::irASolo) ? ParamIDs::irBSolo : ParamIDs::irASolo;
            if (auto* otherParam = apvts.getParameter(otherId))
                if (otherParam->getValue() > 0.5f)
                    otherParam->setValueNotifyingHost(0.0f);
        }
        juce::MessageManager::callAsync([this] { repaint(); });
    }

    void installHoverHelp()
    {
        if (!hoverCallback)
            return;

        auto bindComp = [this](juce::Component& c, const juce::String& desc)
        {
            auto b = std::make_unique<HoverHelpBinder>(hoverCallback, desc, nullptr);
            c.addMouseListener(b.get(), true);
            hoverBinders.push_back(std::move(b));
        };

        auto bindSlider = [this](juce::Slider& s, const juce::String& desc)
        {
            auto b = std::make_unique<HoverHelpBinder>(hoverCallback, desc, &s);
            s.addMouseListener(b.get(), true);
            hoverBinders.push_back(std::move(b));
        };

        bindComp(chooseFolderBtn, "Carpeta IRs: Elige la carpeta con tus archivos de respuesta a impulso (.wav).");
        bindComp(rescanBtn,       "Actualizar: Vuelve a escanear las IRs de fabrica y tu carpeta de usuario.");
        bindComp(bypassIrBtn,     "BYPASS IR: Desactiva toda la simulacion de cabina/altavoz para escuchar la salida directa.");
        bindComp(matchLevelBtn,   "COMPENSAR A/B: Iguala el volumen aparente de IR B respecto a IR A (resaltado cuando hay diferencia).");
        bindComp(copyAtoBBtn,     "A -> B: Copia los ajustes de nivel, filtros, alineacion y fase de IR A hacia IR B.");
        bindComp(swapABBtn,       "A <-> B: Intercambia los IRs cargados y los ajustes entre IR A e IR B.");
        bindComp(categoryCombo,   "Estilo / Carpeta: Filtra los IRs por carpeta o familia (Bogren, Fender, Marshall, Mesa, Vox, Bajo...).");
        bindComp(searchBox,       "Buscador IR: Filtra al instante tus archivos .wav por nombre, microfono o pantalla.");

        for (int i = 0; i < 2; ++i)
        {
            const juce::String tag = (i == 0) ? "IR A" : "IR B";
            bindComp(slots[i].activeBtn,   tag + ": Activa o desactiva este cargador de impulso.");
            bindComp(slots[i].soloBtn,     tag + " Solo (S): Escucha unicamente este IR para comparar tonos rapidamente.");
            bindComp(slots[i].prevBtn,     tag + " Anterior (<): Carga el impulso anterior de la lista.");
            bindComp(slots[i].nextBtn,     tag + " Siguiente (>): Carga el siguiente impulso de la lista.");
            bindComp(slots[i].combo,       tag + ": Selecciona el archivo .wav de pantalla (de fabrica o de usuario).");
            bindSlider(slots[i].levelSlider, tag + " LEVEL: Ajusta el volumen de salida de este impulso en dB.");
            bindSlider(slots[i].panSlider,   tag + " PAN: Posiciona este impulso en el panorama estereo.");
            bindSlider(slots[i].hpfSlider,   tag + " HPF: Filtro pasa-altos para limpiar subgraves embarrados.");
            bindSlider(slots[i].lpfSlider,   tag + " LPF: Filtro pasa-bajos para domar agudos asperos o fizz.");
            bindSlider(slots[i].alignSlider, tag + " ALIGN: Micro-retardo (0-20 ms) para alinear fase entre ambos micros.");
            bindComp(slots[i].phaseBtn,    tag + " Invertir Fase (180): Invierte la polaridad 180 grados.");
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    std::function<void(const juce::String&)> hoverCallback;
    std::vector<std::unique_ptr<HoverHelpBinder>> hoverBinders;

    juce::TextButton chooseFolderBtn { "Carpeta IRs..." };
    juce::TextButton rescanBtn       { "Actualizar" };
    juce::ToggleButton bypassIrBtn   { "BYPASS IR" };
    juce::TextButton matchLevelBtn   { "COMPENSAR A/B" };
    juce::TextButton copyAtoBBtn     { "A -> B" };
    juce::TextButton swapABBtn       { "A <-> B" };
    juce::ComboBox categoryCombo;
    juce::TextEditor searchBox;
    juce::TextButton clearSearchBtn { "X" };
    juce::Label folderPathLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassIrAtt;

    juce::File rootFolder;
    juce::Array<juce::File> allFiles;
    juce::Array<juce::File> filteredFiles;

    SlotUI slots[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CabIRViewComponent)
};
