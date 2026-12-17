// SPDX-License-Identifier: AGPL-3.0-or-later
// Audio side of VoxBox. Plays clips that the interface has rendered; holds no speech code itself.
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <map>

struct Clip : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Clip>;
    juce::HeapBlock<float> d; int n = 0; double pre = 0, bpm = 120;   // always 48 kHz mono
    static constexpr double rate = 48000.0;
    static Ptr fromInt16 (const void* p, size_t bytes)
    {
        Ptr c = new Clip; c->n = (int) (bytes / 2); c->d.calloc ((size_t) c->n + 4);
        auto* s = static_cast<const char*> (p);
        for (int i = 0; i < c->n; ++i) c->d[i] = (float) (juce::int16) juce::ByteOrder::littleEndianShort (s + i * 2) / 32768.0f;
        return c;
    }
    static Ptr fromBase64 (const juce::String& b)
    {
        juce::MemoryOutputStream o; if (! juce::Base64::convertFromBase64 (o, b)) return {};
        return fromInt16 (o.getData(), o.getDataSize());
    }
    float at (double x) const noexcept
    {
        if (x < 0 || x >= n - 1) return 0;
        const int i = (int) x; const float u = (float) (x - i); return d[i] + (d[i + 1] - d[i]) * u;
    }
};

class Engine
{
public:
    void prepare (double sr) { fs = sr; for (auto& v : voices) v = {}; songPos = -1; }

    // ---- called from the message thread ----
    void setPreview (Clip::Ptr c, bool loop) { juce::ScopedLock l (edit); swap (preview, c); previewLoop = loop; previewPos = 0; previewOn = preview != nullptr; }
    void stopPreview() { previewOn = false; }
    void setSong (Clip::Ptr c) { juce::ScopedLock l (edit); swap (song, c); }
    void setKey (int note, Clip::Ptr c) { if (note < 0 || note > 127) return; juce::ScopedLock l (edit); swap (keys[note], c); }
    void clearKeys() { juce::ScopedLock l (edit); for (auto& k : keys) { Clip::Ptr c; swap (k, c); } }
    void collect() { juce::ScopedLock l (edit); for (int i = trash.size(); --i >= 0;) if (trash.getUnchecked (i)->getReferenceCount() == 1) trash.remove (i); }

    struct Pos { bool playing = false, valid = false; double ppq = 0, bpm = 120; };
    struct Note { double t, d; int n; };
    std::atomic<bool> previewOn { false }, capture { false };
    std::atomic<double> previewFrac { 0 }, hostBpm { 0 }, hostPpq { 0 }; std::atomic<bool> hostPlaying { false }, previewDone { false };

    juce::Array<Note> takeNotes() { juce::Array<Note> o; int a, b, c, d; fifo.prepareToRead (fifo.getNumReady(), a, b, c, d); for (int i = 0; i < b; ++i) o.add (caught[a + i]); for (int i = 0; i < d; ++i) o.add (caught[c + i]); fifo.finishedRead (b + d); return o; }

    // ---- audio thread ----
    void process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, Pos p)
    {
        out.clear();
        hostPlaying = p.playing; if (p.valid) { hostBpm = p.bpm; hostPpq = p.ppq; }
        const juce::ScopedTryLock l (swapLock); if (! l.isLocked()) return;
        const int n = out.getNumSamples(); float* o = out.getWritePointer (0); const double step = Clip::rate / fs;

        // song: follows the host's beat position, so it stays put under loops, jumps and tempo changes
        if (song != nullptr && p.valid && p.playing)
        {
            const double want = p.ppq * 60.0 / song->bpm * Clip::rate + song->pre, ratio = step * p.bpm / song->bpm;
            if (songPos < 0 || std::abs (songPos - want) > Clip::rate * 0.02) { oldPos = songPos; songPos = want; xf = oldPos >= 0 ? 0.0f : 1.0f; }
            const float dx = (float) (1.0 / (0.005 * fs));
            for (int i = 0; i < n; ++i)
            {
                float s = song->at (songPos); songPos += ratio;
                if (xf < 1) { s = s * xf + song->at (oldPos) * (1 - xf); oldPos += ratio; xf += dx; }
                tail = s; o[i] += s;
            }
        }
        else { if (songPos >= 0) songPos = -1; if (std::abs (tail) > 1e-5f) for (int i = 0; i < n; ++i) { tail *= 0.995f; o[i] += tail; } else tail = 0; }

        // MIDI keys, sample-accurate
        int at = 0; for (const auto m : midi) { const int e = juce::jlimit (0, n, m.samplePosition); render (o, at, e, step); at = e; handle (m.getMessage(), p, e); }
        render (o, at, n, step);

        if (previewOn && preview != nullptr)
        {
            for (int i = 0; i < n && previewOn; ++i) { o[i] += preview->at (previewPos); previewPos += step; if (previewPos >= preview->n - 1) { if (previewLoop) previewPos = 0; else { previewOn = false; previewDone = true; } } }
            previewFrac = preview->n > 1 ? previewPos / preview->n : 0;
        }
        for (int c = 1; c < out.getNumChannels(); ++c) out.copyFrom (c, 0, out, 0, 0, n);
    }

    // ---- saved with the project: clips as FLAC, so a song plays back before the window is opened ----
    static void writeClip (juce::OutputStream& o, int id, const Clip& c)
    {
        juce::MemoryBlock mb; { juce::FlacAudioFormat f; auto w = std::unique_ptr<juce::AudioFormatWriter> (f.createWriterFor (new juce::MemoryOutputStream (mb, false), Clip::rate, 1, 16, {}, 5)); if (w == nullptr) return; const float* ch[] = { c.d.get() }; w->writeFromFloatArrays (ch, 1, c.n); }
        o.writeInt (id); o.writeDouble (c.pre); o.writeDouble (c.bpm); o.writeInt ((int) mb.getSize()); o.write (mb.getData(), mb.getSize());
    }
    void save (juce::OutputStream& o) { juce::ScopedLock l (edit); int k = song != nullptr; for (auto& c : keys) k += c != nullptr; o.writeInt (k); if (song != nullptr) writeClip (o, -1, *song); for (int i = 0; i < 128; ++i) if (keys[i] != nullptr) writeClip (o, i, *keys[i]); }
    void load (juce::InputStream& in)
    {
        clearKeys(); setSong ({}); const int k = juce::jlimit (0, 129, in.readInt());
        for (int i = 0; i < k && ! in.isExhausted(); ++i)
        {
            const int id = in.readInt(); const double pre = in.readDouble(), bpm = in.readDouble(); const int sz = in.readInt(); if (sz <= 0 || sz > 100000000) return;
            juce::MemoryBlock mb; if ((int) in.readIntoMemoryBlock (mb, sz) != sz) return;
            juce::FlacAudioFormat f; auto r = std::unique_ptr<juce::AudioFormatReader> (f.createReaderFor (new juce::MemoryInputStream (mb, false), true)); if (r == nullptr) continue;
            juce::AudioBuffer<float> b (1, (int) r->lengthInSamples); r->read (&b, 0, b.getNumSamples(), 0, true, false);
            Clip::Ptr c = new Clip; c->n = b.getNumSamples(); c->d.calloc ((size_t) c->n + 4); std::copy_n (b.getReadPointer (0), c->n, c->d.get()); c->pre = pre; c->bpm = bpm > 1 ? bpm : 120;
            if (id < 0) setSong (c); else setKey (id, c);
        }
    }
    bool hasSong() const { return song != nullptr; }

private:
    struct Voice { Clip::Ptr c; double pos = 0; float g = 0, tg = 0; int note = -1; juce::uint32 age = 0; };
    void swap (Clip::Ptr& slot, Clip::Ptr c) { if (slot != nullptr) trash.add (slot); { const juce::ScopedLock l (swapLock); slot = c; } collect(); }
    void render (float* o, int a, int b, double step)
    {
        const float k = (float) (1.0 - std::exp (-1.0 / (0.012 * fs)));
        for (auto& v : voices) if (v.c != nullptr) { for (int i = a; i < b; ++i) { o[i] += v.c->at (v.pos) * v.g; v.pos += step; v.g += (v.tg - v.g) * k; } if (v.pos >= v.c->n || (v.tg == 0 && v.g < 1e-4f)) v.c = nullptr, v.note = -1; }
    }
    void push (const Note& n) { int a, b, c, d; fifo.prepareToWrite (1, a, b, c, d); if (b) caught[a] = n; else if (d) caught[c] = n; fifo.finishedWrite (b + d); }
    void handle (const juce::MidiMessage& m, const Pos& p, int offset)
    {
        const double beat = p.ppq + offset / fs * p.bpm / 60.0;
        if (m.isNoteOn())
        {
            const int q = m.getNoteNumber(); if (capture && p.playing) held[(size_t) q] = beat;
            if (! capture && keys[q] != nullptr) { Voice* v = nullptr; for (auto& x : voices) if (x.c == nullptr) { v = &x; break; } if (v == nullptr) { v = &voices[0]; for (auto& x : voices) if (x.age < v->age) v = &x; } v->c = keys[q]; v->pos = 0; v->g = v->tg = 0.25f + 0.6f * m.getFloatVelocity(); v->note = q; v->age = ++clock; }
        }
        else if (m.isNoteOff())
        {
            const int q = m.getNoteNumber(); for (auto& v : voices) if (v.note == q) v.tg = 0;
            if (capture && held[(size_t) q] >= 0) { push ({ held[(size_t) q], juce::jmax (0.05, beat - held[(size_t) q]), q }); held[(size_t) q] = -1; }
        }
        else if (capture && p.playing && m.isController() && m.getControllerNumber() == 1) push ({ beat, m.getControllerValue() / 127.0, -1 });   // mod wheel draws the open lane
        else if (m.isAllNotesOff() || m.isAllSoundOff()) for (auto& v : voices) v.tg = 0;
    }
    double fs = 48000; juce::CriticalSection edit, swapLock; Clip::Ptr song, preview, keys[128]; juce::ReferenceCountedArray<Clip> trash;
    bool previewLoop = false; double previewPos = 0, songPos = -1, oldPos = -1; float xf = 1, tail = 0; std::array<Voice, 16> voices; juce::uint32 clock = 0;
    std::array<double, 128> held = [] { std::array<double, 128> a; a.fill (-1); return a; }(); juce::AbstractFifo fifo { 1024 }; Note caught[1024];
};
