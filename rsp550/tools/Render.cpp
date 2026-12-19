// Offline renderer: rsprender <program 1-199> <in.wav|impulse|noise> <out.wav> [seconds]
// Runs audio through the whole emulated unit at 48 kHz. Input WAVs must be
// 16-bit PCM or 32-bit float, mono or stereo, 48 kHz.
#include "../engine/Engine.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>

using namespace rsp;

static bool readWav (const char* path, std::vector<float>& l, std::vector<float>& r)
{
    std::ifstream f (path, std::ios::binary);
    if (! f) return false;
    char id[4]; uint32_t size;
    f.read (id, 4); f.read (reinterpret_cast<char*> (&size), 4); f.read (id, 4);
    uint16_t fmt = 1, ch = 2, bits = 16; uint32_t rate = 48000;
    while (f.read (id, 4) && f.read (reinterpret_cast<char*> (&size), 4))
    {
        if (! std::strncmp (id, "fmt ", 4))
        {
            std::vector<char> b (size); f.read (b.data(), size);
            std::memcpy (&fmt, b.data(), 2); std::memcpy (&ch, b.data() + 2, 2); std::memcpy (&rate, b.data() + 4, 4); std::memcpy (&bits, b.data() + 14, 2);
        }
        else if (! std::strncmp (id, "data", 4))
        {
            const size_t frames = size / (ch * bits / 8);
            l.resize (frames); r.resize (frames);
            for (size_t i = 0; i < frames; ++i)
                for (int c = 0; c < ch; ++c)
                {
                    float v;
                    if (bits == 16) { int16_t s; f.read (reinterpret_cast<char*> (&s), 2); v = s / 32768.0f; }
                    else { f.read (reinterpret_cast<char*> (&v), 4); }
                    if (c == 0) l[i] = v;
                    if (c == 1 || ch == 1) r[i] = v;
                }
            if (rate != 48000) std::fprintf (stderr, "warning: input is %u Hz; it is processed as 48 kHz\n", rate);
            return true;
        }
        else f.seekg (size, std::ios::cur);
    }
    return false;
}

static void writeWav (const char* path, const std::vector<float>& l, const std::vector<float>& r)
{
    std::ofstream f (path, std::ios::binary);
    const uint32_t frames = static_cast<uint32_t> (l.size()), dataSize = frames * 2 * 4, rate = 48000, byteRate = rate * 8;
    const uint16_t fmt = 3, ch = 2, align = 8, bits = 32;
    const uint32_t riff = 36 + dataSize, fmtSize = 16;
    f.write ("RIFF", 4); f.write (reinterpret_cast<const char*> (&riff), 4); f.write ("WAVE", 4);
    f.write ("fmt ", 4); f.write (reinterpret_cast<const char*> (&fmtSize), 4);
    f.write (reinterpret_cast<const char*> (&fmt), 2); f.write (reinterpret_cast<const char*> (&ch), 2);
    f.write (reinterpret_cast<const char*> (&rate), 4); f.write (reinterpret_cast<const char*> (&byteRate), 4);
    f.write (reinterpret_cast<const char*> (&align), 2); f.write (reinterpret_cast<const char*> (&bits), 2);
    f.write ("data", 4); f.write (reinterpret_cast<const char*> (&dataSize), 4);
    for (uint32_t i = 0; i < frames; ++i) { f.write (reinterpret_cast<const char*> (&l[i]), 4); f.write (reinterpret_cast<const char*> (&r[i]), 4); }
}

int main (int argc, char** argv)
{
    if (argc < 4) { std::fprintf (stderr, "usage: rsprender <program 1-199> <in.wav|impulse|noise> <out.wav> [seconds]\n"); return 2; }
    const int prog = std::atoi (argv[1]);
    const double seconds = argc > 4 ? std::atof (argv[4]) : 6.0;
    std::vector<float> l, r;
    if (! std::strcmp (argv[2], "impulse")) { l.assign (static_cast<size_t> (seconds * 48000), 0.0f); r = l; l[0] = r[0] = 0.5f; }
    else if (! std::strcmp (argv[2], "noise"))
    {
        std::mt19937 g (1); std::uniform_real_distribution<float> u (-0.25f, 0.25f);
        l.assign (static_cast<size_t> (seconds * 48000), 0.0f); r = l;
        for (size_t i = 0; i < 24000 && i < l.size(); ++i) { l[i] = u (g); r[i] = u (g); }
    }
    else if (! readWav (argv[2], l, r)) { std::fprintf (stderr, "could not read %s\n", argv[2]); return 1; }
    const size_t tail = static_cast<size_t> (std::max (0.0, seconds * 48000.0 - static_cast<double> (l.size())));
    l.resize (l.size() + tail, 0.0f); r.resize (r.size() + tail, 0.0f);

    Engine e;
    e.selectProgram (prog);
    for (size_t i = 0; i < l.size(); i += 256)
    {
        const int n = static_cast<int> (std::min<size_t> (256, l.size() - i));
        e.process (l.data() + i, r.data() + i, n);
    }
    writeWav (argv[3], l, r);
    std::printf ("Program %d \"%s\" (algorithm %d %s) -> %s\n", prog, e.editBuffer().name.c_str(), e.algorithm().number(), e.algorithm().name().c_str(), argv[3]);
    return 0;
}
