#pragma once
// SmoothHalf - engine half-time (varispeed / tape-style), tanpa dependensi JUCE.
//
// Cara kerja:
//  * Input direkam terus-menerus ke circular buffer.
//  * "Playhead" baca bergerak dengan kecepatan `rate` (1.0 = normal, 0.5 = half-time,
//    pitch turun 1 oktaf). Karena membaca lebih lambat dari menulis, playhead
//    makin tertinggal (lag).
//  * Kecepatan tidak pernah lompat: target di-smooth di domain log2 (per oktaf)
//    memakai dua one-pole berurutan, jadi transisi ke/dari half-time mulus ala tape.
//  * Di batas window (sync ke tempo host, atau timer bebas) lag dikembalikan ke 0
//    lewat crossfade dua playhead, jadi ritme tetap nempel ke beat tanpa klik.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

class HalfTimeEngine
{
public:
    struct Params
    {
        bool  engaged  = false;
        float speed    = 0.5f;    // 0.25 .. 1.0
        float glideMs  = 250.f;   // lama transisi normal <-> half
        float xfadeMs  = 20.f;    // lama crossfade saat reset
        float mix      = 1.f;     // 0..1
        float outputDb = 0.f;
    };

    struct Timing
    {
        bool   hostSync          = false;
        double ppqStart          = 0.0;     // posisi ppq di awal block
        double ppqPerSample      = 0.0;
        double windowBeats       = 2.0;
        double freeCycleSamples  = 24000.0; // dipakai saat tidak sync
    };

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::max (1, numChannels);
        int len = 1;
        const int need = (int) (sr * 14.0) + 16;
        while (len < need) len <<= 1;
        mask = len - 1;
        maxLag = sr * 12.0;
        buf.assign ((size_t) channels, std::vector<float> ((size_t) len, 0.f));
        reset();
    }

    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f);
        w = 0; lagA = lagB = 0.0; fading = false; fadePos = 0.0;
        s1 = s2 = 0.0; haveIdx = false; lastIdx = 0; freeCounter = 0.0;
        mixS = -1.0; gainS = -1.0;
    }

    void process (float* const* ch, int numCh, int n, const Params& p, const Timing& t)
    {
        numCh = std::min (numCh, channels);
        const double glideSamples = std::max (1.0, (double) p.glideMs * 0.001 * sr);
        const double c  = 1.0 - std::exp (-4.74 / glideSamples);       // 2 pole ~95% dalam glide
        const double cm = 1.0 - std::exp (-1.0 / (0.02 * sr));           // smoothing mix/gain 20ms
        const double xfLen = std::max (16.0, (double) p.xfadeMs * 0.001 * sr);
        const double fadeInc = 1.0 / xfLen;
        const double tgt = p.engaged ? std::log2 (std::clamp ((double) p.speed, 0.25, 1.0)) : 0.0;
        const double mixT  = std::clamp ((double) p.mix, 0.0, 1.0);
        const double gainT = std::pow (10.0, (double) p.outputDb / 20.0);
        if (mixS < 0.0)  { mixS = mixT; gainS = gainT; }

        for (int i = 0; i < n; ++i)
        {
            // --- kecepatan (smooth, domain log2) ---
            s1 += c * (tgt - s1);
            s2 += c * (s1 - s2);
            double slope = 1.0 - std::exp2 (s2);                // lag bertambah per sample
            if (! p.engaged && s2 > -2.0e-4) slope = 0.0;       // sudah balik normal
            const bool atNormal = (slope == 0.0);

            mixS  += cm * (mixT  - mixS);
            gainS += cm * (gainT - gainS);

            // --- deteksi batas window ---
            bool boundary = false;
            if (t.hostSync && t.windowBeats > 0.0)
            {
                const double ppq = t.ppqStart + (double) i * t.ppqPerSample;
                const auto idx = (int64_t) std::floor (ppq / t.windowBeats);
                if (haveIdx && idx != lastIdx) boundary = true;
                lastIdx = idx; haveIdx = true; freeCounter = 0.0;
            }
            else
            {
                haveIdx = false;
                if (++freeCounter >= std::max (64.0, t.freeCycleSamples)) { freeCounter = 0.0; boundary = true; }
            }

            // --- reset lag (crossfade ke playhead baru di lag 0) ---
            const bool settle   = (! p.engaged && atNormal);
            const bool overflow = lagA > maxLag;
            if (overflow && fading) { lagA = lagB; fading = false; }
            if (! fading && lagA > 0.5 && (boundary || settle || overflow))
            {
                fading = true; fadePos = 0.0; lagB = 0.0;
            }

            double ga = 1.0, gb = 0.0;
            if (fading)
            {
                const double a = 1.5707963267948966 * fadePos;
                ga = std::cos (a); gb = std::sin (a);
            }

            // --- audio ---
            for (int k = 0; k < numCh; ++k)
            {
                auto* b = buf[(size_t) k].data();
                b[w & mask] = ch[k][i];

                float wet = readHermite (b, lagA);
                if (fading) wet = (float) (ga * wet + gb * readHermite (b, lagB));
                const float dry = b[(w - 2) & mask];                  // dry sejajar fasa dgn wet (2 sample)
                ch[k][i] = (float) (((double) dry * (1.0 - mixS) + (double) wet * mixS) * gainS);
            }

            w = (w + 1) & mask;
            lagA += slope;
            if (fading)
            {
                lagB += slope;
                fadePos += fadeInc;
                if (fadePos >= 1.0) { lagA = lagB; fading = false; fadePos = 0.0; }
            }
        }
    }

private:
    // lag = jarak (sample) di belakang sample terbaru, minimum internal 2 sample
    inline float readHermite (const float* b, double lag) const
    {
        const double d = lag + 2.0;
        const int di = (int) d;
        const float t = (float) (1.0 - (d - (double) di));
        const int base = w - di - 1;
        const float y0 = b[(base - 1) & mask], y1 = b[base & mask];
        const float y2 = b[(base + 1) & mask], y3 = b[(base + 2) & mask];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    std::vector<std::vector<float>> buf;
    double sr = 44100.0, maxLag = 0.0;
    int channels = 2, mask = 0, w = 0;
    double lagA = 0.0, lagB = 0.0, fadePos = 0.0;
    bool fading = false;
    double s1 = 0.0, s2 = 0.0, mixS = -1.0, gainS = -1.0;
    bool haveIdx = false; int64_t lastIdx = 0; double freeCounter = 0.0;
};
