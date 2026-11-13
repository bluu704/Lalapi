// Mintleaf Audio - UTAU voicebank loader (oto.ini, Shift-JIS, wav) with pitch-mark analysis
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "../common/dsp/DspCore.h"
#include <map>
#include <string>

#if JUCE_WINDOWS
extern "C" __declspec(dllimport) int __stdcall MultiByteToWideChar (unsigned int, unsigned long, const char*, int, wchar_t*, int);
#else
 #include <iconv.h>
#endif

namespace mint::utau
{
struct Sample
{
    juce::String alias;
    std::shared_ptr<const std::vector<float>> buf; // mono source audio (whole file, shared between aliases)
    float sr = 44100.0f;
    int start = 0, consEnd = 0, end = 0;
    float preutterMs = 0, overlapMs = 0;
    std::vector<int> marks;           // analysis pitch marks
    std::vector<float> periods;       // local period at each mark (samples)
    std::vector<uint8_t> voiced;      // 1 = voiced
    float gain = 1.0f;                // loudness normalisation
    float medianF0 = 0.0f;
    int loopStart = 0, loopEnd = 0;   // stable vowel region for sustain
    int playStart = 0;                // first audible sample (leading silence skipped)

    int nearestMark (float pos) const
    {
        if (marks.empty()) return -1;
        auto it = std::lower_bound (marks.begin(), marks.end(), (int) pos);
        int i = (int) (it - marks.begin());
        if (i >= (int) marks.size()) return (int) marks.size() - 1;
        if (i > 0 && std::abs ((float) marks[(size_t) i - 1] - pos) < std::abs ((float) marks[(size_t) i] - pos)) --i;
        return i;
    }
};

class Voicebank
{
public:
    juce::String name, author;
    juce::File folder;
    std::vector<Sample> samples;
    std::map<std::string, int> byAlias;

    // Find a sample for a hiragana syllable (or romaji fallback)
    const Sample* find (const std::string& kana, const std::string& romaji) const
    {
        for (const auto& key : { kana, "- " + kana, "* " + kana, romaji, "- " + romaji })
        {
            auto it = byAlias.find (key);
            if (it != byAlias.end()) return &samples[(size_t) it->second];
        }
        // VCV banks: any alias ending with " <kana>"
        for (auto& [alias, idx] : byAlias)
            if (alias.size() > kana.size() + 1 && alias.compare (alias.size() - kana.size(), kana.size(), kana) == 0
                && alias[alias.size() - kana.size() - 1] == ' ')
                return &samples[(size_t) idx];
        return nullptr;
    }

    static juce::String decodeText (const juce::MemoryBlock& mb)
    {
        const char* d = static_cast<const char*> (mb.getData());
        const int n = (int) mb.getSize();
        if (n >= 3 && (unsigned char) d[0] == 0xEF && (unsigned char) d[1] == 0xBB && (unsigned char) d[2] == 0xBF)
            return juce::String::fromUTF8 (d + 3, n - 3);
        if (juce::CharPointer_UTF8::isValidString (d, n)) return juce::String::fromUTF8 (d, n);
        return fromShiftJis (d, n);
    }

    static juce::String fromShiftJis (const char* d, int n)
    {
       #if JUCE_WINDOWS
        const int wlen = MultiByteToWideChar (932, 0, d, n, nullptr, 0);
        if (wlen <= 0) return juce::String::fromUTF8 (d, n);
        std::vector<wchar_t> w ((size_t) wlen + 1, 0);
        MultiByteToWideChar (932, 0, d, n, w.data(), wlen);
        return juce::String (w.data(), (size_t) wlen);
       #else
        iconv_t cd = iconv_open ("UTF-8", "CP932");
        if (cd == (iconv_t) -1) return juce::String::fromUTF8 (d, n);
        std::vector<char> out ((size_t) n * 4 + 16);
        char* in = const_cast<char*> (d); size_t inLeft = (size_t) n;
        char* op = out.data(); size_t outLeft = out.size();
        iconv (cd, &in, &inLeft, &op, &outLeft);
        iconv_close (cd);
        return juce::String::fromUTF8 (out.data(), (int) (out.size() - outLeft));
       #endif
    }

    // Loads a voicebank folder. 'progress' (0..1) may be updated from the loading thread.
    static std::shared_ptr<Voicebank> load (const juce::File& dir, juce::String& error, std::atomic<float>* progress = nullptr,
                                            const std::function<bool()>& shouldExit = {})
    {
        auto vb = std::make_shared<Voicebank>();
        vb->folder = dir;
        vb->name = dir.getFileName();
        if (! dir.isDirectory()) { error = "Folder not found."; return nullptr; }

        auto charTxt = dir.getChildFile ("character.txt");
        if (charTxt.existsAsFile())
        {
            juce::MemoryBlock mb; charTxt.loadFileAsData (mb);
            for (auto& line : juce::StringArray::fromLines (decodeText (mb)))
            {
                if (line.startsWithIgnoreCase ("name=")) vb->name = line.fromFirstOccurrenceOf ("=", false, false).trim();
                if (line.startsWithIgnoreCase ("author=")) vb->author = line.fromFirstOccurrenceOf ("=", false, false).trim();
            }
        }

        juce::Array<juce::File> otos;
        if (dir.getChildFile ("oto.ini").existsAsFile()) otos.add (dir.getChildFile ("oto.ini"));
        for (auto& sub : dir.findChildFiles (juce::File::findDirectories, false))
        {
            if (sub.getChildFile ("oto.ini").existsAsFile()) otos.add (sub.getChildFile ("oto.ini"));
            for (auto& sub2 : sub.findChildFiles (juce::File::findDirectories, false))
                if (sub2.getChildFile ("oto.ini").existsAsFile()) otos.add (sub2.getChildFile ("oto.ini"));
        }
        if (otos.isEmpty()) { error = "No oto.ini found in this folder (choose the folder that contains oto.ini)."; return nullptr; }

        struct Line { juce::File wav; juce::String alias; float off, cons, cut, pre, ovl; };
        std::vector<Line> lines;
        for (auto& oto : otos)
        {
            juce::MemoryBlock mb; oto.loadFileAsData (mb);
            for (auto& raw : juce::StringArray::fromLines (decodeText (mb)))
            {
                const auto line = raw.trim();
                if (! line.contains ("=")) continue;
                const auto file = line.upToFirstOccurrenceOf ("=", false, false).trim();
                auto fields = juce::StringArray::fromTokens (line.fromFirstOccurrenceOf ("=", false, false), ",", "");
                while (fields.size() < 6) fields.add ("0");
                juce::String alias = fields[0].trim();
                if (alias.isEmpty()) alias = file.upToLastOccurrenceOf (".", false, false);
                auto wav = oto.getParentDirectory().getChildFile (file);
                if (! wav.existsAsFile()) continue;
                lines.push_back ({ wav, alias, (float) fields[1].getDoubleValue(), (float) fields[2].getDoubleValue(),
                                   (float) fields[3].getDoubleValue(), (float) fields[4].getDoubleValue(), (float) fields[5].getDoubleValue() });
            }
        }
        if (lines.empty()) { error = "oto.ini found, but none of its .wav files exist."; return nullptr; }

        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::map<juce::String, std::shared_ptr<std::pair<std::shared_ptr<const std::vector<float>>, float>>> cache;
        size_t done = 0;
        for (auto& l : lines)
        {
            if (shouldExit && shouldExit()) return nullptr;
            if (progress) progress->store ((float) ++done / (float) lines.size());
            // skip duplicate aliases (first wins)
            const std::string key = l.alias.toStdString();
            if (vb->byAlias.count (key)) continue;

            auto& entry = cache[l.wav.getFullPathName()];
            if (! entry)
            {
                std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (l.wav));
                if (! r) continue;
                const int len = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 30));
                juce::AudioBuffer<float> b ((int) r->numChannels, len);
                r->read (&b, 0, len, 0, true, true);
                std::vector<float> mono ((size_t) len, 0.0f);
                for (int c = 0; c < b.getNumChannels(); ++c)
                    for (int i = 0; i < len; ++i) mono[(size_t) i] += b.getSample (c, i) / (float) b.getNumChannels();
                entry = std::make_shared<std::pair<std::shared_ptr<const std::vector<float>>, float>> (std::make_shared<const std::vector<float>> (std::move (mono)), (float) r->sampleRate);
            }
            Sample s;
            s.alias = l.alias;
            s.buf = entry->first;
            s.sr = entry->second;
            const int len = (int) s.buf->size();
            const float ms = s.sr * 0.001f;
            s.start = juce::jlimit (0, len - 1, (int) (l.off * ms));
            s.consEnd = juce::jlimit (s.start, len - 1, s.start + (int) (l.cons * ms));
            s.end = l.cut < 0 ? s.start + (int) (-l.cut * ms) : len - (int) (l.cut * ms);
            s.end = juce::jlimit (s.consEnd + 1, len, s.end);
            s.preutterMs = l.pre; s.overlapMs = l.ovl;
            if (s.end - s.start < (int) (0.03f * s.sr)) continue;
            analyse (s);
            vb->byAlias[key] = (int) vb->samples.size();
            vb->samples.push_back (std::move (s));
        }
        if (vb->samples.empty()) { error = "Could not read any samples from this voicebank."; return nullptr; }
        return vb;
    }

private:
    // F0 tracking (decimated YIN) + pitch mark placement + loudness
    static void analyse (Sample& s)
    {
        const float sr = s.sr;
        const auto& data = *s.buf;
        const int len = (int) data.size();
        // low-passed copy for analysis
        std::vector<float> lp ((size_t) len);
        Biquad f1, f2; f1.set (Biquad::LowPass, 1000.0f, 0.707f, 0, sr); f2.set (Biquad::LowPass, 1000.0f, 0.707f, 0, sr);
        for (int i = 0; i < len; ++i) lp[(size_t) i] = f2.process (f1.process (data[(size_t) i]));

        const int dec = std::max (1, (int) std::lround (sr / 11025.0f));
        const float srd = sr / (float) dec;
        const int win = (int) (srd * 0.025f), maxLag = (int) (srd / 70.0f), minLag = std::max (2, (int) (srd / 1100.0f));
        const int hop = (int) (sr * 0.005f);
        const int a0 = std::max (0, s.start - (int) (0.02f * sr));
        const int a1 = std::min (len, s.end + (int) (0.02f * sr));
        std::vector<float> f0Track; std::vector<int> f0Pos;
        std::vector<float> frame ((size_t) (win + maxLag + 2)), diff ((size_t) maxLag + 2);
        for (int c = a0; c < a1; c += hop)
        {
            const int need = (win + maxLag) * dec;
            const int from = c - need / 2;
            float energy = 0;
            for (int i = 0; i < win + maxLag; ++i)
            {
                const int idx = from + i * dec;
                const float v = (idx >= 0 && idx < len) ? lp[(size_t) idx] : 0.0f;
                frame[(size_t) i] = v;
                if (i < win) energy += v * v;
            }
            float f0 = 0;
            if (energy > 1.0e-6f * (float) win)
            {
                float running = 0; int best = -1;
                diff[0] = 1;
                for (int tau = 1; tau <= maxLag; ++tau)
                {
                    float d = 0;
                    for (int j = 0; j < win; ++j) { const float v = frame[(size_t) j] - frame[(size_t) (j + tau)]; d += v * v; }
                    running += d;
                    diff[(size_t) tau] = running > 0 ? d * (float) tau / running : 1.0f;
                }
                for (int tau = minLag; tau < maxLag; ++tau)
                    if (diff[(size_t) tau] < 0.2f)
                    {
                        while (tau + 1 < maxLag && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                        best = tau; break;
                    }
                if (best > 0)
                {
                    // octave check: a clearly deeper dip near twice the lag means we found half the period
                    if (best * 2 + 2 <= maxLag)
                    {
                        int b2 = best * 2;
                        for (int k = best * 2 - 2; k <= best * 2 + 2; ++k) if (diff[(size_t) k] < diff[(size_t) b2]) b2 = k;
                        if (diff[(size_t) b2] < diff[(size_t) best] - 0.04f) best = b2;
                    }
                    float t = (float) best;
                    if (best > 1 && best < maxLag)
                    {
                        const float d0 = diff[(size_t) best - 1], d1 = diff[(size_t) best], d2 = diff[(size_t) best + 1];
                        const float den = d0 - 2 * d1 + d2;
                        if (std::abs (den) > 1e-9f) t += 0.5f * (d0 - d2) / den;
                    }
                    f0 = srd / t;
                }
            }
            f0Track.push_back (f0); f0Pos.push_back (c);
        }
        // median filter (3) to remove spikes
        std::vector<float> f0s = f0Track;
        for (size_t i = 1; i + 1 < f0Track.size(); ++i)
        {
            float a = f0Track[i - 1], b = f0Track[i], cc = f0Track[i + 1];
            f0s[i] = std::max (std::min (a, b), std::min (std::max (a, b), cc));
        }
        // correct octave jumps against the median of the voiced frames
        {
            std::vector<float> v; for (float x : f0s) if (x > 0) v.push_back (x);
            if (! v.empty())
            {
                std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
                const float med = v[v.size() / 2];
                for (auto& x : f0s)
                {
                    if (x <= 0) continue;
                    const float r = x / med;
                    if (r > 1.8f && r < 2.2f) x *= 0.5f;
                    else if (r > 0.45f && r < 0.55f) x *= 2.0f;
                }
            }
        }
        auto f0At = [&] (int pos) {
            if (f0Pos.empty()) return 0.0f;
            int i = juce::jlimit (0, (int) f0Pos.size() - 1, (pos - a0) / hop);
            return f0s[(size_t) i];
        };
        std::vector<float> voicedF0;
        for (float v : f0s) if (v > 0) voicedF0.push_back (v);
        if (! voicedF0.empty()) { std::nth_element (voicedF0.begin(), voicedF0.begin() + (long) voicedF0.size() / 2, voicedF0.end()); s.medianF0 = voicedF0[voicedF0.size() / 2]; }

        // pitch marks
        s.marks.clear(); s.periods.clear(); s.voiced.clear();
        const float unvoicedP = 0.005f * sr;
        int pos = a0;
        while (pos < a1)
        {
            const float f = f0At (pos);
            if (f > 0)
            {
                const float T = sr / f;
                // snap to the local positive peak of the low-passed signal
                const int lo = std::max (0, pos - (int) (T * 0.3f)), hi = std::min (len - 1, pos + (int) (T * 0.3f));
                int best = pos; float bv = -1e9f;
                for (int i = lo; i <= hi; ++i) if (lp[(size_t) i] > bv) { bv = lp[(size_t) i]; best = i; }
                if (! s.marks.empty() && best <= s.marks.back() + (int) (T * 0.5f)) best = s.marks.back() + (int) T;
                s.marks.push_back (best); s.periods.push_back (T); s.voiced.push_back (1);
                pos = best + (int) T;
            }
            else
            {
                s.marks.push_back (pos); s.periods.push_back (unvoicedP); s.voiced.push_back (0);
                pos += (int) unvoicedP;
            }
        }

        // loudness of the vowel region
        double acc = 0; int cnt = 0;
        for (int i = s.consEnd; i < s.end; ++i) { acc += (double) data[(size_t) i] * data[(size_t) i]; ++cnt; }
        const float rms = cnt > 0 ? (float) std::sqrt (acc / cnt) : 0.0f;
        s.gain = rms > 1.0e-5f ? clampf (0.12f / rms, 0.05f, 30.0f) : 1.0f;

        // skip leading silence after the oto offset (reduces real-time latency)
        {
            float peak = 0; for (int i = s.consEnd; i < s.end; ++i) peak = std::max (peak, std::abs (data[(size_t) i]));
            const float thr = peak * 0.03f;
            s.playStart = s.start;
            for (int i = s.start; i < s.consEnd; ++i) if (std::abs (data[(size_t) i]) > thr) { s.playStart = std::max (s.start, i - (int) (0.004f * sr)); break; }
        }

        // stable region for sustain looping
        const int vlen = s.end - s.consEnd;
        s.loopStart = s.consEnd + (int) (vlen * 0.25f);
        s.loopEnd = s.end - (int) (vlen * 0.15f);
        if (s.loopEnd - s.loopStart < (int) (0.03f * sr)) { s.loopStart = s.consEnd; s.loopEnd = s.end; }
    }
};
} // namespace mint::utau
