#include "Editor.h"
#include "Presets.h"

namespace {

const juce::Colour kPanel { 0xff1d1f22 };
const juce::Colour kInk { 0xffe8e4da };
const juce::Colour kDim { 0xff8d8a83 };

// Section colours by block, in the spirit of colour-coded 1970s synth panels.
juce::Colour colourFor (const juce::String& group)
{
    const auto g = group.toLowerCase();
    if (g.contains ("eq") || g.contains ("equal")) return juce::Colour (0xff4f8a8b);
    if (g.contains ("gate") || g.contains ("expand") || g.contains ("edge")) return juce::Colour (0xff8b6f4f);
    if (g.contains ("early") || g == "er") return juce::Colour (0xff7a6aa8);
    if (g.contains ("reverb") || g.contains ("hall") || g.contains ("room") || g.contains ("plate") || g.contains ("ambience")) return juce::Colour (0xff3e6fb0);
    if (g.contains ("delay") || g.contains ("tap") || g.contains ("echo")) return juce::Colour (0xffc28a2c);
    if (g.contains ("chorus") || g.contains ("ensemble") || g.contains ("flang") || g.contains ("phas")) return juce::Colour (0xff4f9e5a);
    if (g.contains ("pitch")) return juce::Colour (0xffb5524a);
    if (g.contains ("rotary") || g.contains ("enhanc")) return juce::Colour (0xffa0559a);
    if (g.contains ("vocod") || g.contains ("band")) return juce::Colour (0xff9aa83c);
    if (g.contains ("level") || g.contains ("out") || g.contains ("mix")) return juce::Colour (0xff7d7d7d);
    return juce::Colour (0xff5f7f9f);
}

juce::String padded (int n) { return juce::String (n).paddedLeft ('0', 3); }
constexpr int kBypassItem = 1000;

} // namespace

// ============================================================ LookAndFeel
FaderLookAndFeel::FaderLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff121315));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a3c40));
    setColour (juce::ComboBox::textColourId, kInk);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff17181a));
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0d0f0d));
    setColour (juce::TextEditor::textColourId, juce::Colour (0xff9fe870));
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff3a3c40));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2c2e31));
    setColour (juce::TextButton::textColourOffId, kInk);
    setColour (juce::Label::textColourId, kInk);
}

void FaderLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                         juce::Slider::SliderStyle style, juce::Slider& s)
{
    const auto accent = s.findColour (juce::Slider::thumbColourId);
    if (style == juce::Slider::LinearVertical)
    {
        const float cx = static_cast<float> (x) + static_cast<float> (w) * 0.5f;
        // slot
        g.setColour (juce::Colour (0xff050506));
        g.fillRoundedRectangle (cx - 2.5f, static_cast<float> (y), 5.0f, static_cast<float> (h), 2.0f);
        // scale ticks
        g.setColour (kDim.withAlpha (0.5f));
        for (int i = 0; i <= 10; ++i)
        {
            const float ty = static_cast<float> (y) + static_cast<float> (h) * static_cast<float> (i) / 10.0f;
            const float len = (i % 5 == 0) ? 9.0f : 5.0f;
            g.drawLine (cx - 8.0f - len, ty, cx - 8.0f, ty, 1.0f);
            g.drawLine (cx + 8.0f, ty, cx + 8.0f + len, ty, 1.0f);
        }
        // cap
        const juce::Rectangle<float> cap (cx - 11.0f, pos - 8.0f, 22.0f, 16.0f);
        g.setColour (juce::Colour (0xff0a0a0a).withAlpha (0.6f));
        g.fillRoundedRectangle (cap.translated (0, 2), 2.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9d6cf), cap.getX(), cap.getY(),
                                                 juce::Colour (0xff8f8c86), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 2.5f);
        g.setColour (accent);
        g.fillRect (cap.getX() + 2.0f, pos - 1.5f, cap.getWidth() - 4.0f, 3.0f);
        return;
    }
    // small horizontal range sliders
    const float cy = static_cast<float> (y) + static_cast<float> (h) * 0.5f;
    g.setColour (juce::Colour (0xff050506));
    g.fillRoundedRectangle (static_cast<float> (x), cy - 2.0f, static_cast<float> (w), 4.0f, 2.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (pos - 4.0f, cy - 6.0f, 8.0f, 12.0f, 2.0f);
}

void FaderLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (3.0f);
    const bool on = b.getToggleState();
    const auto accent = b.findColour (juce::ToggleButton::tickColourId);
    g.setColour (juce::Colour (0xff0b0b0c));
    g.fillRoundedRectangle (r, 3.0f);
    auto rocker = on ? r.removeFromTop (r.getHeight() * 0.55f) : r.removeFromBottom (r.getHeight() * 0.55f);
    g.setColour (on ? accent : juce::Colour (0xff3b3d41));
    g.fillRoundedRectangle (rocker.reduced (1.5f), 2.5f);
    if (highlighted) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (b.getLocalBounds().toFloat().reduced (3.0f), 3.0f); }
    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (on ? juce::Colours::black : kInk);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (b.getButtonText(), rocker, juce::Justification::centred);
    }
}

void FaderLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const auto c = r.getCentre();
    g.setColour (juce::Colour (0xff0b0b0c));
    g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
    g.setColour (juce::Colour (0xff3b3d41));
    g.fillEllipse (c.x - rad + 3, c.y - rad + 3, rad * 2 - 6, rad * 2 - 6);
    const float a = start + pos * (end - start);
    g.setColour (kInk);
    g.drawLine (c.x, c.y, c.x + std::sin (a) * (rad - 5), c.y - std::cos (a) * (rad - 5), 2.5f);
}

// ============================================================ ParamStrip
ParamStrip::ParamStrip (RSP550Processor& p, int index, const rsp::ParamDef& d, int v, juce::Colour c)
    : proc (p), idx (index), def (d), accent (c), last (v)
{
    name.setText (juce::String (def.label), juce::dontSendNotification);
    name.setJustificationType (juce::Justification::centred);
    name.setFont (juce::FontOptions (10.5f));
    name.setMinimumHorizontalScale (0.6f);
    name.setTooltip (juce::String (def.label));
    addAndMakeVisible (name);

    value.setJustificationType (juce::Justification::centred);
    value.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    value.setColour (juce::Label::textColourId, juce::Colour (0xff9fe870));
    value.setColour (juce::Label::backgroundColourId, juce::Colour (0xff0d0f0d));
    value.setMinimumHorizontalScale (0.5f);
    addAndMakeVisible (value);

    if (def.isSwitch && def.max - def.min == 1)
    {
        toggle.setColour (juce::ToggleButton::tickColourId, accent);
        toggle.setToggleState (v != def.min, juce::dontSendNotification);
        toggle.onClick = [this] { setFromUser (toggle.getToggleState() ? def.max : def.min); };
        addAndMakeVisible (toggle);
    }
    else
    {
        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        fader.setRange (def.min, def.max, 1.0);
        fader.setValue (v, juce::dontSendNotification);
        fader.setDoubleClickReturnValue (true, def.def);
        fader.setVelocityBasedMode (false);
        fader.setColour (juce::Slider::thumbColourId, accent);
        fader.setMouseDragSensitivity (juce::jmax (120, (def.max - def.min) * 2));
        fader.onValueChange = [this] { setFromUser (juce::roundToInt (fader.getValue())); };
        fader.setPopupDisplayEnabled (false, false, nullptr);
        addAndMakeVisible (fader);
    }
    value.setText (text (v), juce::dontSendNotification);
}

juce::String ParamStrip::text (int v) const
{
    if (def.isChoice())
    {
        const int i = v - def.min;
        if (i >= 0 && i < static_cast<int> (def.choices.size())) return juce::String (def.choices[static_cast<size_t> (i)]);
    }
    return proc.formatValue (idx, v);
}

void ParamStrip::setFromUser (int v)
{
    if (v == last) return;
    last = v;
    proc.setParam (idx, v);
    value.setText (text (v), juce::dontSendNotification);
}

void ParamStrip::refresh (int v)
{
    if (v == last) return;
    last = v;
    if (toggle.isVisible()) toggle.setToggleState (v != def.min, juce::dontSendNotification);
    else if (! fader.isMouseButtonDown()) fader.setValue (v, juce::dontSendNotification);
    value.setText (text (v), juce::dontSendNotification);
}

void ParamStrip::paint (juce::Graphics&) {}

void ParamStrip::resized()
{
    auto r = getLocalBounds().reduced (2, 0);
    name.setBounds (r.removeFromBottom (28));
    value.setBounds (r.removeFromBottom (18).reduced (1, 1));
    r.removeFromBottom (4);
    if (toggle.isVisible()) toggle.setBounds (r.withSizeKeepingCentre (34, 54));
    else fader.setBounds (r.reduced (0, 4));
}

// ============================================================ SectionPanel
void SectionPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    g.setColour (juce::Colour (0xff26282b));
    g.fillRoundedRectangle (r, 5.0f);
    auto bar = r.removeFromTop (22.0f);
    g.setColour (colour);
    g.fillRoundedRectangle (bar, 5.0f);
    g.fillRect (bar.withTrimmedTop (10.0f));
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText (title.toUpperCase(), bar.reduced (8.0f, 0.0f), juce::Justification::centredLeft);
}

void SectionPanel::resized()
{
    auto r = getLocalBounds().reduced (6, 6);
    r.removeFromTop (24);
    for (auto& s : strips) s->setBounds (r.removeFromLeft (ParamStrip::kWidth));
}

// ============================================================ PerformanceStrip
PerformanceStrip::PerformanceStrip (RSP550Processor& p, int s) : proc (p), slot (s)
{
    title.setText ("PERF " + juce::String (slot + 1), juce::dontSendNotification);
    title.setJustificationType (juce::Justification::centred);
    title.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    addAndMakeVisible (title);

    fader.setSliderStyle (juce::Slider::LinearVertical);
    fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    fader.setColour (juce::Slider::thumbColourId, juce::Colour (0xffe0b040));
    addAndMakeVisible (fader);
    attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "ctl" + juce::String (slot + 1), fader);

    source.addItemList ({ "Off", "Control SW", "Pitch Bend", "Aftertouch", "Note No.", "Velocity", "MIDI CC" }, 1);
    source.setTooltip ("Control Assign source (as on the unit). The fader always drives the target too.");
    for (int c = 0; c <= 120; ++c)
        if (c <= 31 || c >= 64) cc.addItem ("CC " + juce::String (c), c + 1);
    target.setTooltip ("Parameter this control moves");
    for (auto* cb : { &source, &cc, &target })
    {
        cb->onChange = [this] { push(); };
        addAndMakeVisible (*cb);
    }
    for (auto* sl : { &lo, &hi })
    {
        sl->setSliderStyle (juce::Slider::LinearHorizontal);
        sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 34, 16);
        sl->setColour (juce::Slider::thumbColourId, juce::Colour (0xffe0b040));
        sl->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        sl->onValueChange = [this] { push(); };
        addAndMakeVisible (*sl);
    }
    lo.setTooltip ("Value at fader bottom (above Max reverses)");
    hi.setTooltip ("Value at fader top");
    reload();
}

void PerformanceStrip::reload()
{
    const juce::ScopedValueSetter<bool> guard (loading, true);
    const auto prog = proc.editBuffer();
    const auto params = proc.currentParams();
    const auto& ca = prog.controls[static_cast<size_t> (slot)];

    target.clear (juce::dontSendNotification);
    target.addItem ("(none)", 1);
    for (size_t i = 0; i < params.size(); ++i)
        target.addItem (juce::String (params[i].def.group) + ": " + juce::String (params[i].def.label), static_cast<int> (i) + 2);
    target.addItem ("Bypass", kBypassItem);

    source.setSelectedId (static_cast<int> (ca.source) + 1, juce::dontSendNotification);
    cc.setSelectedId (ca.cc + 1, juce::dontSendNotification);
    cc.setEnabled (ca.source == rsp::CtlSource::CC);
    target.setSelectedId (ca.target == rsp::ControlAssign::kTargetBypass ? kBypassItem
                          : ca.target >= 0 && ca.target < static_cast<int> (params.size()) ? ca.target + 2 : 1, juce::dontSendNotification);

    if (ca.target >= 0 && ca.target < static_cast<int> (params.size()))
    {
        const auto& d = params[static_cast<size_t> (ca.target)].def;
        for (auto* sl : { &lo, &hi }) { sl->setRange (d.min, juce::jmax (d.min + 1, d.max), 1.0); sl->setEnabled (true); }
        lo.setValue (ca.min, juce::dontSendNotification);
        hi.setValue (ca.max, juce::dontSendNotification);
    }
    else
        for (auto* sl : { &lo, &hi }) { sl->setRange (0, 1, 1.0); sl->setEnabled (false); }
}

void PerformanceStrip::push()
{
    if (loading) return;
    const auto params = proc.currentParams();
    auto ca = proc.editBuffer().controls[static_cast<size_t> (slot)];
    ca.source = static_cast<rsp::CtlSource> (juce::jmax (0, source.getSelectedId() - 1));
    ca.cc = juce::jmax (0, cc.getSelectedId() - 1);
    const int newTarget = target.getSelectedId() == kBypassItem ? rsp::ControlAssign::kTargetBypass : target.getSelectedId() - 2;
    if (newTarget != ca.target)
    {
        ca.target = newTarget;
        if (newTarget >= 0 && newTarget < static_cast<int> (params.size()))
        {
            ca.min = params[static_cast<size_t> (newTarget)].def.min;
            ca.max = params[static_cast<size_t> (newTarget)].def.max;
        }
    }
    else if (ca.target >= 0)
    {
        ca.min = juce::roundToInt (lo.getValue());
        ca.max = juce::roundToInt (hi.getValue());
    }
    proc.setControlAssign (slot, ca);
    reload();
}

void PerformanceStrip::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff26282b));
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (3.0f), 5.0f);
}

void PerformanceStrip::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    title.setBounds (r.removeFromTop (18));
    auto left = r.removeFromLeft (44);
    fader.setBounds (left);
    r.removeFromLeft (6);
    const int row = 24;
    source.setBounds (r.removeFromTop (row)); r.removeFromTop (4);
    cc.setBounds (r.removeFromTop (row)); r.removeFromTop (4);
    target.setBounds (r.removeFromTop (row)); r.removeFromTop (6);
    lo.setBounds (r.removeFromTop (20)); r.removeFromTop (2);
    hi.setBounds (r.removeFromTop (20));
}

// ============================================================ Editor
RSP550Editor::RSP550Editor (RSP550Processor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&laf);

    fillProgramBox();
    programBox.onChange = [this] { if (programBox.getSelectedId() > 0) proc.selectProgram (programBox.getSelectedId()); };
    addAndMakeVisible (programBox);

    for (int n = 161; n <= 199; ++n)
        algorithmBox.addItem (padded (n) + "  " + juce::String (rsp::presets::romName (n)), n);
    algorithmBox.setTooltip ("Algorithm: changes the whole effect structure (parameters reset to defaults)");
    algorithmBox.onChange = [this] { const int a = algorithmBox.getSelectedId(); if (a > 0 && a != proc.currentAlgorithm()) proc.setAlgorithm (a); };
    addAndMakeVisible (algorithmBox);

    nameEdit.setInputRestrictions (16);
    nameEdit.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 15.0f, juce::Font::plain));
    nameEdit.setTooltip ("Program name (16 characters, like the unit's LCD)");
    nameEdit.onTextChange = [this] { proc.renameProgram (nameEdit.getText()); };
    addAndMakeVisible (nameEdit);

    for (int n = 1; n <= 160; ++n) storeTarget.addItem ("to " + padded (n), n);
    storeTarget.setTooltip ("User memory slot to store into (161-199 are ROM)");
    addAndMakeVisible (storeTarget);
    storeButton.onClick = [this] { if (storeTarget.getSelectedId() > 0) proc.storeProgram (storeTarget.getSelectedId()); };
    addAndMakeVisible (storeButton);
    sysexButton.setTooltip ("Load or save .syx files, and exchange programs with a real RSP-550 over MIDI");
    sysexButton.onClick = [this] { showSysexMenu(); };
    addAndMakeVisible (sysexButton);
    statusLine.setFont (juce::FontOptions (11.0f));
    statusLine.setColour (juce::Label::textColourId, kDim);
    addAndMakeVisible (statusLine);

    bypassButton.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xffd04a3a));
    addAndMakeVisible (bypassButton);
    bypassAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassButton);
    bypassModeBox.addItemList ({ "Circuit Bypass", "DSP Through", "Output Mute" }, 1);
    bypassModeBox.setSelectedId (static_cast<int> (proc.bypassMode()) + 1, juce::dontSendNotification);
    bypassModeBox.onChange = [this] { proc.setBypassMode (static_cast<rsp::BypassMode> (bypassModeBox.getSelectedId() - 1)); };
    addAndMakeVisible (bypassModeBox);

    inputKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    inputKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (inputKnob);
    inputAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "input", inputKnob);
    inputLabel.setText ("INPUT", juce::dontSendNotification);
    inputLabel.setJustificationType (juce::Justification::centred);
    inputLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    addAndMakeVisible (inputLabel);

    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, true);
    addAndMakeVisible (viewport);

    for (int i = 0; i < 4; ++i)
    {
        perf[static_cast<size_t> (i)] = std::make_unique<PerformanceStrip> (proc, i);
        addAndMakeVisible (*perf[static_cast<size_t> (i)]);
    }

    proc.onProgramChanged = [safe = juce::Component::SafePointer<RSP550Editor> (this)]
    {
        if (safe != nullptr) safe->rebuild();
    };

    setResizable (true, true);
    setResizeLimits (900, 560, 3000, 1400);
    setSize (1240, 720);
    rebuild();
    startTimerHz (30);
}

RSP550Editor::~RSP550Editor()
{
    proc.onProgramChanged = nullptr;
    setLookAndFeel (nullptr);
}

void RSP550Editor::showSysexMenu()
{
    juce::PopupMenu m, dev;
    m.addItem (1, "Load .syx file...");
    m.addItem (2, "Save all programs as .syx...");
    m.addItem (3, "Save current program as .syx...");
    m.addSeparator();
    m.addItem (4, "Request all programs from the unit (MIDI out)");
    m.addItem (5, "Send current program to the unit (MIDI out)");
    for (int d = 0; d < 16; ++d) dev.addItem (100 + d, "Device ID " + juce::String (d + 1), true, proc.deviceId == d);
    m.addSubMenu ("Unit's Device ID", dev);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sysexButton), [this] (int r)
    {
        if (r >= 100) { proc.deviceId = r - 100; return; }
        if (r == 4) { proc.requestDumpFromUnit(); return; }
        if (r == 5) { proc.sendEditBufferToUnit(); return; }
        if (r < 1 || r > 3) return;
        const bool load = r == 1;
        chooser = std::make_unique<juce::FileChooser> (load ? "Load RSP-550 SysEx" : "Save RSP-550 SysEx",
                                                       juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                           .getChildFile (r == 3 ? juce::String (proc.editBuffer().name).trim() + ".syx" : "RSP-550 bank.syx"),
                                                       "*.syx");
        const int chooserFlags = juce::FileBrowserComponent::canSelectFiles
                          | (load ? juce::FileBrowserComponent::openMode : juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting);
        chooser->launchAsync (chooserFlags, [this, r] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            if (r == 1) proc.importSyx (f);
            else
            {
                const bool ok = r == 2 ? proc.exportBank (f) : proc.exportEditBuffer (f);
                proc.sysexStatus = ok ? "Saved " + f.getFileName() : "Could not write " + f.getFileName();
            }
        });
    });
}

void RSP550Editor::fillProgramBox()
{
    programBox.clear (juce::dontSendNotification);
    for (int n = 1; n <= rsp::Engine::kPrograms; ++n)
    {
        if (n == 1) programBox.addSectionHeading ("User memory (1-160)");
        if (n == 161) programBox.addSectionHeading ("ROM algorithms (161-199)");
        programBox.addItem (padded (n) + "  " + proc.programName (n), n);
    }
}

void RSP550Editor::rebuild()
{
    const int prog = proc.getCurrentProgram() + 1;
    fillProgramBox();
    programBox.setSelectedId (prog, juce::dontSendNotification);
    algorithmBox.setSelectedId (proc.currentAlgorithm(), juce::dontSendNotification);
    nameEdit.setText (juce::String (proc.editBuffer().name), juce::dontSendNotification);
    storeTarget.setSelectedId (prog <= 160 ? prog : 1, juce::dontSendNotification);

    sections.clear();
    const auto params = proc.currentParams();
    std::vector<juce::String> order;
    for (const auto& pv : params)
        if (std::find (order.begin(), order.end(), juce::String (pv.def.group)) == order.end())
            order.push_back (juce::String (pv.def.group));

    for (const auto& gname : order)
    {
        auto sec = std::make_unique<SectionPanel> (gname, colourFor (gname));
        for (size_t i = 0; i < params.size(); ++i)
            if (juce::String (params[i].def.group) == gname)
            {
                auto strip = std::make_unique<ParamStrip> (proc, static_cast<int> (i), params[i].def, params[i].value, colourFor (gname));
                sec->addAndMakeVisible (*strip);
                sec->strips.push_back (std::move (strip));
            }
        content.addAndMakeVisible (*sec);
        sections.push_back (std::move (sec));
    }
    for (auto& p : perf) if (p) p->reload();
    resized();
}

void RSP550Editor::paint (juce::Graphics& g)
{
    g.fillAll (kPanel);
    auto top = getLocalBounds().removeFromTop (64).toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2d31), 0, 0, juce::Colour (0xff1a1b1e), 0, top.getBottom(), false));
    g.fillRect (top);
    g.setColour (kInk);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("RSP-550", top.removeFromLeft (130.0f).reduced (14.0f, 0.0f), juce::Justification::centredLeft);

    // L/R meters
    auto m = meterArea.toFloat();
    const float bw = (m.getWidth() - 4.0f) * 0.5f;
    for (int ch = 0; ch < 2; ++ch)
    {
        auto bar = juce::Rectangle<float> (m.getX() + static_cast<float> (ch) * (bw + 4.0f), m.getY(), bw, m.getHeight());
        g.setColour (juce::Colour (0xff0b0b0c));
        g.fillRect (bar);
        const float lvl = ch == 0 ? meterL : meterR;
        const float db = juce::Decibels::gainToDecibels (lvl, -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        auto fill = bar.withTrimmedTop (bar.getHeight() * (1.0f - frac));
        g.setColour (db > -1.0f ? juce::Colour (0xffe0473a) : db > -12.0f ? juce::Colour (0xffe0b040) : juce::Colour (0xff6fcf5a));
        g.fillRect (fill);
    }
    g.setColour (kDim);
    g.setFont (juce::FontOptions (9.0f));
    g.drawText ("L R", meterArea.translated (0, meterArea.getHeight()).withHeight (10), juce::Justification::centred);
}

void RSP550Editor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (64).reduced (8, 10);
    top.removeFromLeft (122);
    meterArea = top.removeFromRight (26).withTrimmedBottom (10);
    top.removeFromRight (6);
    auto knob = top.removeFromRight (52);
    inputLabel.setBounds (knob.removeFromBottom (12));
    inputKnob.setBounds (knob);
    top.removeFromRight (8);
    bypassModeBox.setBounds (top.removeFromRight (130).withSizeKeepingCentre (130, 26));
    top.removeFromRight (4);
    bypassButton.setBounds (top.removeFromRight (78));
    top.removeFromRight (12);
    sysexButton.setBounds (top.removeFromRight (64).withSizeKeepingCentre (64, 28));
    top.removeFromRight (4);
    storeButton.setBounds (top.removeFromRight (64).withSizeKeepingCentre (64, 28));
    top.removeFromRight (4);
    storeTarget.setBounds (top.removeFromRight (84).withSizeKeepingCentre (84, 26));
    top.removeFromRight (10);
    programBox.setBounds (top.removeFromLeft (juce::jmin (240, top.getWidth() / 3)).withSizeKeepingCentre (juce::jmin (240, top.getWidth() / 3), 28));
    top.removeFromLeft (6);
    nameEdit.setBounds (top.removeFromLeft (juce::jmin (170, top.getWidth() / 2)).withSizeKeepingCentre (juce::jmin (170, top.getWidth() / 2), 28));
    top.removeFromLeft (6);
    algorithmBox.setBounds (top.withSizeKeepingCentre (top.getWidth(), 28));

    auto bottom = r.removeFromBottom (170).reduced (6, 4);
    statusLine.setBounds (r.removeFromBottom (16).reduced (10, 0));
    const int pw = bottom.getWidth() / 4;
    for (auto& p : perf) if (p) p->setBounds (bottom.removeFromLeft (pw));

    viewport.setBounds (r.reduced (4, 4));
    // Sections flow left to right in signal order and wrap into rows that share the height.
    const int sb = viewport.getScrollBarThickness();
    const int avail = juce::jmax (300, viewport.getWidth() - sb - 2);
    std::vector<int> rowOf;
    int x = 0, rows = sections.empty() ? 0 : 1, maxW = 0;
    for (auto& s : sections)
    {
        const int w = s->preferredWidth();
        if (x > 0 && x + w > avail) { x = 0; ++rows; }
        rowOf.push_back (rows - 1);
        x += w;
        maxW = juce::jmax (maxW, x);
    }
    const int rowH = juce::jmax (250, (viewport.getHeight() - sb - 2) / juce::jmax (1, rows));
    x = 0;
    for (size_t i = 0; i < sections.size(); ++i)
    {
        if (i > 0 && rowOf[i] != rowOf[i - 1]) x = 0;
        sections[i]->setBounds (x, rowOf[i] * rowH, sections[i]->preferredWidth(), rowH);
        x += sections[i]->preferredWidth();
    }
    content.setSize (juce::jmax (maxW, avail), juce::jmax (rows * rowH, viewport.getHeight() - sb - 2));
}

void RSP550Editor::timerCallback()
{
    float l = 0, r = 0;
    proc.meters (l, r);
    meterL = juce::jmax (l, meterL * 0.85f);
    meterR = juce::jmax (r, meterR * 0.85f);
    repaint (meterArea.expanded (2, 12));
    if (statusLine.getText() != proc.sysexStatus) statusLine.setText (proc.sysexStatus, juce::dontSendNotification);

    // Pick up changes from MIDI control, automation or Control Assign (~10 Hz).
    if (++refreshTick % 3 != 0) return;
    const auto params = proc.currentParams();
    for (auto& s : sections)
        for (auto& st : s->strips)
            if (st->index() < static_cast<int> (params.size()))
                st->refresh (params[static_cast<size_t> (st->index())].value);
}
