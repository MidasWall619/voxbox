#include "Resampler.h"

void StreamResampler::prepare (double inputRate, double outputRate)
{
    ratio = inputRate / outputRate;
    reset();
}

void StreamResampler::reset()
{
    interp.reset();
    fifo.clear();
    readPos = 0;
}

void StreamResampler::prefill (int outputSamples)
{
    const int n = static_cast<int> (std::ceil (outputSamples * ratio)) + 16;
    fifo.insert (fifo.end(), static_cast<size_t> (n), 0.0f);
}

void StreamResampler::push (const float* x, int n)
{
    // Drop consumed samples once in a while to keep the buffer small.
    if (readPos > 8192) { fifo.erase (fifo.begin(), fifo.begin() + static_cast<std::ptrdiff_t> (readPos)); readPos = 0; }
    fifo.insert (fifo.end(), x, x + n);
}

int StreamResampler::available() const
{
    const double left = static_cast<double> (fifo.size() - readPos) - 8.0; // keep a margin for the interpolator's read-ahead
    return left <= 0 ? 0 : static_cast<int> (std::floor (left / ratio));
}

void StreamResampler::pull (float* out, int n)
{
    const int avail = available();
    const int m = std::min (n, avail);
    if (m > 0)
    {
        const int used = interp.process (ratio, fifo.data() + readPos, out, m);
        readPos += static_cast<size_t> (used);
    }
    for (int i = m; i < n; ++i) out[i] = 0.0f; // starved: silence (only at start-up)
}

void RateAdapter::prepare (double hostRate, int maxBlock)
{
    host = hostRate;
    direct = std::abs (hostRate - 48000.0) < 0.5;
    const int max48 = static_cast<int> (std::ceil (maxBlock * 48000.0 / hostRate)) + 64;
    for (int c = 0; c < 2; ++c)
    {
        work[c].assign (static_cast<size_t> (max48), 0.0f);
        up[c].prepare (hostRate, 48000.0);
        down[c].prepare (48000.0, hostRate);
    }
    if (! direct)
    {
        // Enough buffered 48 kHz audio to cover block-to-block jitter.
        const int pre = 64;
        for (auto& d : down) d.prefill (static_cast<int> (std::ceil (pre * hostRate / 48000.0)));
        latency = static_cast<int> (std::ceil (pre * hostRate / 48000.0)) + 32; // + interpolator delays
    }
    else latency = 0;
}

void RateAdapter::reset() { prepare (host, static_cast<int> (work[0].size())); }

void RateAdapter::process (float* l, float* r, int n, const Process& engine48k)
{
    if (direct) { engine48k (l, r, n); return; }
    up[0].push (l, n); up[1].push (r, n);
    const int m = std::min ({ up[0].available(), up[1].available(), static_cast<int> (work[0].size()) });
    if (m > 0)
    {
        up[0].pull (work[0].data(), m); up[1].pull (work[1].data(), m);
        engine48k (work[0].data(), work[1].data(), m);
        down[0].push (work[0].data(), m); down[1].push (work[1].data(), m);
    }
    down[0].pull (l, n); down[1].pull (r, n);
}
