// Runs the 48 kHz engine inside a host at any sample rate: host audio is
// resampled to 48 kHz, processed, and resampled back, with a small fixed latency.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <functional>
#include <vector>

class StreamResampler
{
public:
    void prepare (double inputRate, double outputRate);
    void push (const float* x, int n);
    int available() const;           // outputs that can be pulled without starving
    void pull (float* out, int n);
    void reset();
    void prefill (int outputSamples); // zeros at the output rate, sets latency
private:
    double ratio = 1.0;               // input samples per output sample
    juce::WindowedSincInterpolator interp;
    std::vector<float> fifo;
    size_t readPos = 0;
    std::vector<float> zeros;
};

class RateAdapter
{
public:
    using Process = std::function<void (float*, float*, int)>;
    void prepare (double hostRate, int maxBlock);
    void process (float* l, float* r, int n, const Process& engine48k);
    int latencySamples() const { return latency; }
    bool passthrough() const { return direct; }
    void reset();
private:
    bool direct = true;
    double host = 48000.0;
    StreamResampler up[2], down[2];
    std::vector<float> work[2];
    int latency = 0;
};
