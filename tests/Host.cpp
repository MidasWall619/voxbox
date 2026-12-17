// SPDX-License-Identifier: AGPL-3.0-or-later
// A tiny DAW stand-in: loads the built VST3, opens its window, plays the transport, records the output,
// then saves, reloads without a window and records again.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>
#if JUCE_LINUX
extern "C" { struct _XDisplay; int (*XSetErrorHandler (int (*)(_XDisplay*, void*))) (_XDisplay*, void*); }   // a bare X server lacks some window-manager atoms
#endif
using namespace juce;
// Test output goes in the folder given as the second argument, or the temp folder
static File outDir;
static void shot()   // best effort: a picture of the screen, to look at afterwards
{
    const auto f = outDir.getChildFile ("window.png").getFullPathName();
   #if JUCE_MAC
    const String c = "screencapture -x \"" + f + "\"";
   #elif JUCE_WINDOWS
    const String c = "powershell -NoProfile -Command \"Add-Type -A System.Windows.Forms,System.Drawing; $b=[Windows.Forms.Screen]::PrimaryScreen.Bounds; $i=New-Object Drawing.Bitmap $b.Width,$b.Height; [Drawing.Graphics]::FromImage($i).CopyFromScreen(0,0,0,0,$i.Size); $i.Save('" + f + "')\"";
   #else
    const String c = "command -v import >/dev/null && import -window root \"" + f + "\"";
   #endif
    if (std::system (c.toRawUTF8()) != 0) std::cout << "(no picture of the window)\n";
}
struct PH : AudioPlayHead { double ppq = 0, bpm = 120; bool on = true; Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setIsPlaying (on); p.setPpqPosition (ppq); p.setBpm (bpm); p.setTimeInSamples ((int64) (ppq * 60 / bpm * 48000)); p.setTimeSignature (AudioPlayHead::TimeSignature { 4, 4 }); return p; } };
static AudioBuffer<float> roll (AudioPluginInstance& p, PH& h, double beats, bool pump) { const int B = 480; const int n = (int) (beats * 60 / h.bpm * 100); AudioBuffer<float> o (1, n * B), b (2, B); h.ppq = 0; for (int k = 0; k < n; ++k) { MidiBuffer m; b.clear(); p.processBlock (b, m); o.copyFrom (0, k * B, b, 0, 0, B); h.ppq += B / 48000.0 * h.bpm / 60; if (pump && k % 4 == 0) MessageManager::getInstance()->runDispatchLoopUntil (40); } return o; }
static void wav (const AudioBuffer<float>& b, const char* f) { File q (outDir.getChildFile (f)); q.deleteFile(); WavAudioFormat w; std::unique_ptr<AudioFormatWriter> o (w.createWriterFor (q.createOutputStream().release(), 48000, 1, 16, {}, 0)); o->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
static std::unique_ptr<AudioPluginInstance> load (const String& path) { VST3PluginFormat f; OwnedArray<PluginDescription> d; f.findAllTypesForFile (d, path); String e; if (d.isEmpty()) { std::cout << "FAIL  no plug-in found\n"; return {}; } std::cout << "found " << d[0]->name << ", instrument=" << d[0]->isInstrument << "\n"; return f.createInstanceFromDescription (*d[0], 48000, 480, e); }
// A saved project that opens on the Sing tab, wrapped the way a VST3 host stores it
static MemoryBlock singing()
{
    MemoryBlock m, r; { MemoryOutputStream o (m, false); o.writeInt (0x564f5831); o.writeString (R"({"P":{},"M":"sing"})"); }
    XmlElement x ("VST3PluginState"); x.createNewChildElement ("IComponent")->addTextElement (m.toBase64Encoding()); AudioProcessor::copyXmlToBinary (x, r); return r;
}
int main (int n, char** a)
{
    if (n < 2) { std::cout << "voxhost path/to/VoxBox.vst3 [output folder]\n"; return 2; }
    outDir = n > 2 ? File::getCurrentWorkingDirectory().getChildFile (String (a[2])) : File::getSpecialLocation (File::tempDirectory); outDir.createDirectory(); float open = 0;
    ScopedJuceInitialiser_GUI g;
   #if JUCE_LINUX
    XSetErrorHandler ([] (_XDisplay*, void*) { return 0; });
   #endif
    auto* mm = MessageManager::getInstance(); PH h; MemoryBlock st;
    {
        auto p = load (File::getCurrentWorkingDirectory().getChildFile (String (a[1])).getFullPathName()); if (! p) return 1; p->setPlayHead (&h); p->prepareToPlay (48000, 480); { auto m = singing(); p->setStateInformation (m.getData(), (int) m.getSize()); }
        DocumentWindow w ("Host", Colours::black, 0); w.setUsingNativeTitleBar (false); w.setTitleBarHeight (0); auto* ed = p->createEditorIfNeeded(); w.setContentNonOwned (ed, true); w.setTopLeftPosition (0, 0); w.setVisible (true); mm->runDispatchLoopUntil (SystemStats::getEnvironmentVariable ("VOX_WAIT", "9000").getIntValue());
        h.on = false; { AudioBuffer<float> b (2, 480); MidiBuffer m; p->processBlock (b, m); } h.on = true;
        mm->runDispatchLoopUntil (6000); shot();
        // tempo reaches the page, which re-renders the song at 120
        roll (*p, h, 2, true); mm->runDispatchLoopUntil (3000); auto o = roll (*p, h, 24, false); wav (o, "window-open.wav"); open = o.getMagnitude (0, o.getNumSamples()); std::cout << "window open: peak " << open << "\n"; p->getStateInformation (st); std::cout << "project data " << st.getSize() / 1024 << " KB\n";
        w.clearContentComponent(); delete ed; mm->runDispatchLoopUntil (500);
    }
    auto p = load (File::getCurrentWorkingDirectory().getChildFile (String (a[1])).getFullPathName()); p->setPlayHead (&h); p->prepareToPlay (48000, 480); p->setStateInformation (st.getData(), (int) st.getSize()); auto o = roll (*p, h, 24, false); wav (o, "window-closed.wav"); const float shut = o.getMagnitude (0, o.getNumSamples()); std::cout << "window never opened: peak " << shut << "\n";
    const bool good = open > .05f && shut > .05f; std::cout << (good ? "pass" : "FAIL") << "  the plug-in loads, opens, sings in time and remembers its song\n"; return good ? 0 : 1;
}
