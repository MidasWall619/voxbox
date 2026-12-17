// SPDX-License-Identifier: AGPL-3.0-or-later
// A tiny DAW stand-in: loads the built VST3, opens its window, plays the transport, records the output,
// then saves, reloads without a window and records again.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>
#if JUCE_LINUX
extern "C" { struct _XDisplay; int (*XSetErrorHandler (int (*)(_XDisplay*, void*))) (_XDisplay*, void*); }// (int (*)(_XDisplay*, void*)); }   // a bare X server lacks some window-manager atoms
#endif
using namespace juce;
struct PH : AudioPlayHead { double ppq = 0, bpm = 120; bool on = true; Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setIsPlaying (on); p.setPpqPosition (ppq); p.setBpm (bpm); p.setTimeInSamples ((int64) (ppq * 60 / bpm * 48000)); p.setTimeSignature (AudioPlayHead::TimeSignature { 4, 4 }); return p; } };
static AudioBuffer<float> roll (AudioPluginInstance& p, PH& h, double beats, bool pump) { const int B = 480; const int n = (int) (beats * 60 / h.bpm * 100); AudioBuffer<float> o (1, n * B), b (2, B); h.ppq = 0; for (int k = 0; k < n; ++k) { MidiBuffer m; b.clear(); p.processBlock (b, m); o.copyFrom (0, k * B, b, 0, 0, B); h.ppq += B / 48000.0 * h.bpm / 60; if (pump && k % 4 == 0) MessageManager::getInstance()->runDispatchLoopUntil (40); } return o; }
static void wav (const AudioBuffer<float>& b, const char* f) { File q (f); q.deleteFile(); WavAudioFormat w; std::unique_ptr<AudioFormatWriter> o (w.createWriterFor (q.createOutputStream().release(), 48000, 1, 16, {}, 0)); o->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
static std::unique_ptr<AudioPluginInstance> load (const String& path) { VST3PluginFormat f; OwnedArray<PluginDescription> d; f.findAllTypesForFile (d, path); String e; if (d.isEmpty()) { std::cout << "FAIL  no plug-in found\n"; return {}; } std::cout << "found " << d[0]->name << ", instrument=" << d[0]->isInstrument << "\n"; return f.createInstanceFromDescription (*d[0], 48000, 480, e); }
int main (int, char** a)
{
    ScopedJuceInitialiser_GUI g;
   #if JUCE_LINUX
    XSetErrorHandler ([] (_XDisplay*, void*) { return 0; });
   #endif
    auto* mm = MessageManager::getInstance(); PH h; MemoryBlock st;
    {
        auto p = load (a[1]); if (! p) return 1; p->setPlayHead (&h); p->prepareToPlay (48000, 480);
        DocumentWindow w ("Host", Colours::black, 0); w.setUsingNativeTitleBar (false); w.setTitleBarHeight (0); auto* ed = p->createEditorIfNeeded(); w.setContentNonOwned (ed, true); w.setTopLeftPosition (0, 0); w.setVisible (true); mm->runDispatchLoopUntil (SystemStats::getEnvironmentVariable ("VOX_WAIT", "9000").getIntValue());
        h.on = false; { AudioBuffer<float> b (2, 480); MidiBuffer m; p->processBlock (b, m); } h.on = true;
        std::system ("(xdotool mousemove 780 64 sleep 0.5 mousemove 781 65 sleep 0.2 click 1) &"); mm->runDispatchLoopUntil (6000); std::system ("xwd -root -silent > /tmp/h1.xwd");
        // tempo reaches the page, which re-renders the song at 120
        roll (*p, h, 2, true); mm->runDispatchLoopUntil (3000); auto o = roll (*p, h, 24, false); wav (o, "/tmp/h_open.wav"); std::cout << "window open: peak " << o.getMagnitude (0, o.getNumSamples()) << "\n"; p->getStateInformation (st); std::cout << "project data " << st.getSize() / 1024 << " KB\n";
        w.clearContentComponent(); delete ed; mm->runDispatchLoopUntil (500);
    }
    auto p = load (a[1]); p->setPlayHead (&h); p->prepareToPlay (48000, 480); p->setStateInformation (st.getData(), (int) st.getSize()); auto o = roll (*p, h, 24, false); wav (o, "/tmp/h_closed.wav"); std::cout << "window never opened: peak " << o.getMagnitude (0, o.getNumSamples()) << "\n"; return 0;
}
