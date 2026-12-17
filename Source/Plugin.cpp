// SPDX-License-Identifier: AGPL-3.0-or-later
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <BinaryData.h>
#include "Engine.h"

class VoxProcessor : public juce::AudioProcessor
{
public:
    VoxProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}
    void prepareToPlay (double sr, int) override { engine.prepare (sr); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { const auto o = l.getMainOutputChannelSet(); return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono(); }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override
    {
        juce::ScopedNoDenormals nd; Engine::Pos p;
        if (! isStandalone()) if (auto* h = getPlayHead()) if (auto q = h->getPosition()) { p.playing = q->getIsPlaying(); if (auto v = q->getPpqPosition()) { p.ppq = *v; p.valid = true; } if (auto v = q->getBpm()) p.bpm = *v; }
        engine.process (b, m, p); m.clear();
    }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "VoxBox"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& mb) override { juce::MemoryOutputStream o (mb, false); o.writeInt (0x564f5831); o.writeString (ui); engine.save (o); }
    void setStateInformation (const void* d, int n) override { juce::MemoryInputStream in (d, (size_t) n, false); if (in.readInt() != 0x564f5831) return; ui = in.readString(); engine.load (in); }
    static bool isStandalone() { return juce::PluginHostType::getPluginLoadedAs() == wrapperType_Standalone; }

    Engine engine; juce::String ui;
};

// Grab this strip and drop it on a track: exports the last thing you heard as a WAV
struct DragStrip : juce::Component
{
    std::function<juce::File()> make; bool busy = false;
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff1a1513)); g.setColour (juce::Colour (0xffffd21f)); auto r = getLocalBounds().reduced (10, 5); g.fillRoundedRectangle (r.removeFromLeft (230).toFloat(), 5);
        g.setColour (juce::Colour (0xff241600)); g.setFont (juce::FontOptions (14.0f, juce::Font::bold)); g.drawText ("Drag this onto a track", 10, 0, 230, getHeight(), juce::Justification::centred);
        g.setColour (juce::Colour (0xffb8ece2)); g.setFont (juce::FontOptions (14.0f)); g.drawText ("Sing follows the play head and tempo of your project.", 256, 0, getWidth() - 266, getHeight(), juce::Justification::centredLeft);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! busy && e.getDistanceFromDragStart() > 6) { const auto f = make(); if (f.existsAsFile()) { busy = true; juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { busy = false; }); } } }
    void mouseUp (const juce::MouseEvent&) override { busy = false; }
    juce::MouseCursor getMouseCursor() override { return juce::MouseCursor::DraggingHandCursor; }
};

// Set VOXBOX_LOG to a file name to record what the window is doing, for bug reports. Off otherwise.
static void note (const juce::String& m) { static const juce::String f = juce::SystemStats::getEnvironmentVariable ("VOXBOX_LOG", {}); if (f.isNotEmpty()) juce::File (f).appendText (juce::String (juce::Time::getMillisecondCounter() % 1000000) + "  " + m + "\n"); }
static bool noting() { return juce::SystemStats::getEnvironmentVariable ("VOXBOX_LOG", {}).isNotEmpty(); }

struct VoxWeb : juce::WebBrowserComponent
{
    using WebBrowserComponent::WebBrowserComponent;
    void pageFinishedLoading (const juce::String& u) override { note ("page loaded " + u); }
    bool pageLoadHadNetworkError (const juce::String& e) override { note ("page error " + e); return true; }
};

class VoxEditor : public juce::AudioProcessorEditor, juce::Timer
{
    using WB = juce::WebBrowserComponent; using Args = const juce::Array<juce::var>&; using Done = WB::NativeFunctionCompletion;
public:
    explicit VoxEditor (VoxProcessor& p) : AudioProcessorEditor (p), proc (p), web (options())
    {
        addAndMakeVisible (web); strip.make = [this] { return tempWav(); }; addChildComponent (strip); strip.setVisible (! VoxProcessor::isStandalone());
        setResizable (true, true); setResizeLimits (420, 480, 2400, 1800); setSize (1180, 900); note ("web view supported: " + juce::String ((int) WB::areOptionsSupported (options())));
        web.goToURL (WB::getResourceProviderRoot()); startTimerHz (30);
       #if JUCE_WINDOWS
        if (! WB::areOptionsSupported (options())) { missing.setText ("VoxBox needs Microsoft's free WebView2 Runtime to show its window.\nInstall it from Microsoft, then open VoxBox again.", juce::dontSendNotification); missing.setJustificationType (juce::Justification::centred); missing.setColour (juce::Label::backgroundColourId, juce::Colour (0xfff2552c)); addAndMakeVisible (missing); resized(); }
       #endif
    }
    ~VoxEditor() override { stopTimer(); proc.engine.stopPreview(); proc.engine.capture = false; }
    void resized() override { auto r = getLocalBounds(); if (strip.isVisible()) strip.setBounds (r.removeFromBottom (36)); web.setBounds (r); missing.setBounds (r); }

private:
    WB::Options options()
    {
        auto& e = proc.engine;
        auto o = WB::Options{};
        if (noting()) o = o.withUserScript ("addEventListener('error',e=>__JUCE__.backend.emitEvent('vbLog','script error '+(e.message||e.target?.src||e.type)),true);addEventListener('unhandledrejection',e=>__JUCE__.backend.emitEvent('vbLog','rejected '+e.reason));")
                         .withEventListener ("vbLog", [] (juce::var v) { note (v.toString()); });
        return o
            .withBackend (WB::Options::Backend::webview2)
            .withWinWebView2Options (WB::Options::WinWebView2{}.withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("VoxBoxWebView")).withBackgroundColour (juce::Colour (0xfff2552c)))
            .withKeepPageLoadedWhenBrowserIsHidden()
            .withNativeIntegrationEnabled()
            .withResourceProvider ([] (const juce::String& url) { return resource (url); })
            .withNativeFunction ("vbInit", [this] (Args, Done d) { auto* o = new juce::DynamicObject; o->setProperty ("plugin", ! VoxProcessor::isStandalone()); o->setProperty ("state", proc.ui); d (juce::var (o)); settle = 14; note ("page asked to start"); })
            .withNativeFunction ("vbState", [this] (Args a, Done d) { if (a.size()) { proc.ui = a[0].toString(); proc.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged (true)); } d ({}); })
            .withNativeFunction ("vbPlay", [this, &e] (Args a, Done d) { if (a.size() > 1) { last = Clip::fromBase64 (a[0].toString()); e.previewDone = false; e.setPreview (last, (bool) a[1]); } d ({}); })
            .withNativeFunction ("vbStop", [&e] (Args, Done d) { e.stopPreview(); d ({}); })
            .withNativeFunction ("vbSong", [this, &e] (Args a, Done d) { if (a.size() > 2) if (auto c = Clip::fromBase64 (a[0].toString())) { c->pre = (double) a[1]; c->bpm = juce::jmax (1.0, (double) a[2]); e.setSong (c); last = c; note ("song received, " + juce::String (c->n) + " samples"); } d ({}); })
            .withNativeFunction ("vbKeysClear", [&e] (Args, Done d) { e.clearKeys(); d ({}); })
            .withNativeFunction ("vbKey", [&e] (Args a, Done d) { if (a.size() > 1) e.setKey ((int) a[0], Clip::fromBase64 (a[1].toString())); d ({}); })
            .withNativeFunction ("vbCapture", [&e] (Args a, Done d) { e.capture = a.size() && (bool) a[0]; d ({}); })
            .withNativeFunction ("vbSaveText", [this] (Args a, Done d) { if (a.size() > 1) saveText (a[0].toString(), a[1].toString()); d ({}); })
            .withNativeFunction ("vbSave", [this] (Args a, Done d) { if (a.size() > 1) save (a[0].toString(), Clip::fromBase64 (a[1].toString())); d ({}); });
    }
    static std::optional<WB::Resource> resource (const juce::String& url)
    {
        const auto name = url == "/" || url.isEmpty() ? juce::String ("index.html") : url.fromFirstOccurrenceOf ("/", false, false).upToFirstOccurrenceOf ("?", false, false);
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i) if (name == BinaryData::originalFilenames[i])
        {
            int n = 0; auto* p = BinaryData::getNamedResource (BinaryData::namedResourceList[i], n); auto* b = reinterpret_cast<const std::byte*> (p);
            const auto x = name.fromLastOccurrenceOf (".", false, false); const juce::String mime = x == "html" ? "text/html" : x == "css" ? "text/css" : x == "woff2" ? "font/woff2" : x == "csv" ? "text/csv" : "application/octet-stream";
            return WB::Resource { std::vector<std::byte> (b, b + n), mime };
        }
        return {};
    }
    static bool writeWav (const juce::File& f, const Clip& c)
    {
        f.deleteFile(); auto s = f.createOutputStream(); if (s == nullptr) return false; juce::WavAudioFormat w; auto o = std::unique_ptr<juce::AudioFormatWriter> (w.createWriterFor (s.get(), Clip::rate, 1, 24, {}, 0)); if (o == nullptr) return false; s.release();
        const int skip = juce::jlimit (0, c.n, (int) c.pre); const float* ch[] = { c.d.get() + skip }; return o->writeFromFloatArrays (ch, 1, c.n - skip);
    }
    juce::File tempWav() { if (last == nullptr) return {}; const auto f = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("VoxBox").getChildFile ("VoxBox " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S") + ".wav"); f.getParentDirectory().createDirectory(); return writeWav (f, *last) ? f : juce::File(); }
    void save (const juce::String& name, Clip::Ptr c)
    {
        if (c == nullptr) return; chooser = std::make_unique<juce::FileChooser> ("Save WAV", juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (juce::File::createLegalFileName (name) + ".wav"), "*.wav");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [c] (const juce::FileChooser& f) { const auto r = f.getResult(); if (r != juce::File()) writeWav (r.withFileExtension ("wav"), *c); });
    }
    void saveText (const juce::String& name, const juce::String& text)
    {
        chooser = std::make_unique<juce::FileChooser> ("Save song", juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (juce::File::createLegalFileName (name)), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [text] (const juce::FileChooser& f) { const auto r = f.getResult(); if (r != juce::File()) r.replaceWithText (text); });
    }
    void timerCallback() override
    {
        if (noting() && ++ticks % 90 == 0) web.evaluateJavascript ("JSON.stringify([document.readyState,location.href,innerWidth,innerHeight,document.visibilityState,document.getElementById('status')?.textContent])",
            [] (WB::EvaluationResult r) { if (auto* v = r.getResult()) note ("page says " + v->toString()); else if (auto* e = r.getError()) note ("page cannot answer: " + e->message); });
       #if JUCE_LINUX   // the embedded page can keep a stale position until it is resized once
        if (settle > 0) { --settle; if (settle == 4) web.setBounds (web.getBounds().withTrimmedBottom (2)); if (settle == 0) resized(); }
       #endif

        auto& e = proc.engine; const bool done = e.previewDone.exchange (false);
        if (e.previewOn || done) { auto* o = new juce::DynamicObject; o->setProperty ("f", juce::jlimit (0.0, 1.0, e.previewFrac.load())); o->setProperty ("done", done); web.emitEventIfBrowserIsVisible ("vbPos", juce::var (o)); }
        if (! VoxProcessor::isStandalone())
        {
            const auto notes = e.takeNotes(); const double bpm = e.hostBpm, ppq = e.hostPpq; const bool pl = e.hostPlaying;
            if (notes.size() || std::abs (bpm - sentBpm) > .001 || pl || wasPlaying) { juce::Array<juce::var> a; for (auto& n : notes) { auto* q = new juce::DynamicObject; q->setProperty ("t", n.t); q->setProperty ("d", n.d); q->setProperty ("n", n.n); a.add (juce::var (q)); } auto* o = new juce::DynamicObject; o->setProperty ("bpm", bpm); o->setProperty ("ppq", ppq); o->setProperty ("playing", pl); o->setProperty ("notes", a); web.emitEventIfBrowserIsVisible ("vbHost", juce::var (o)); sentBpm = bpm; wasPlaying = pl; }
        }
    }
    VoxProcessor& proc; int settle = 0; Clip::Ptr last; double sentBpm = 0; bool wasPlaying = false; std::unique_ptr<juce::FileChooser> chooser; VoxWeb web; DragStrip strip; int ticks = 0; juce::Label missing;
};

juce::AudioProcessorEditor* VoxProcessor::createEditor() { return new VoxEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoxProcessor(); }
