// Usage:
//   harness shot <out.png> [presetIndex]
//   harness render <out.wav> <script> [inputWav] [presetIndex]
//      script: "note,start,len,vel;..." (seconds) or "melody" for a built-in phrase
//   harness presets <outdir>   (renders each factory preset, prints levels)
#include <juce_audio_utils/juce_audio_utils.h>
#include "common/MintProcessor.h"
#ifdef MINT_HARNESS_UTAU
 #include "utau/UtauPlugin.h"
#endif
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

struct Note { int key; double start, len; float vel; int kind = 0; int cc = 0; };   // kind: 0 note, 1 CC (key=value), 2 pitch bend (vel=-1..1)

static std::vector<Note> parseScript (const juce::String& s)
{
    std::vector<Note> v;
    if (s == "melody")
    {
        const int seq[] = { 76,74,72,74,76,76,76,0, 79,79,81,79,76,74,72,74, 72,74,76,77,79,81,83,84 };
        double t = 0.1; const double step = 0.2;
        for (int k : seq) { if (k) v.push_back ({ k, t, step * 0.9, 0.8f }); t += step; }
        return v;
    }
    if (s == "idol")
    {
        // cute idol phrase: legato "la" line then staccato "pi" line, 160 bpm eighths
        const double e = 60.0 / 160.0 / 2.0;
        const int la[] = { 72, 74, 76, 79, 76, 74, 72, 74, 76, 76, 79, 81, 79, 76, 74, 76 };
        const int pi[] = { 84, 81, 79, 81, 84, 86, 84, 81, 79, 76, 79, 81, 79, 76, 74, 72 };
        double t = 0.1;
        for (int k : la) { v.push_back ({ k - 5, t, e * 0.98, 0.8f }); t += e; }
        t += e;
        for (int k : pi) { v.push_back ({ k - 5, t, e * 0.55, 0.85f }); t += e; }
        v.push_back ({ 67, t, e * 4, 0.8f });
        return v;
    }
    if (s == "piano")
    {
        // chords + melody + low notes + sustain test
        const int ch[3][4] = { { 48, 55, 64, 67 }, { 45, 52, 60, 64 }, { 41, 48, 57, 65 } };
        double t = 0.1;
        for (auto& c : ch) { for (int k : c) v.push_back ({ k, t, 0.9, 0.6f }); t += 1.0; }
        const int mel[] = { 72, 74, 76, 79, 84, 88, 91, 96, 100, 105 };
        for (int k : mel) { v.push_back ({ k, t, 0.25, 0.85f }); t += 0.22; }
        v.push_back ({ 21, t, 2.0, 0.9f }); v.push_back ({ 33, t, 2.0, 0.9f }); t += 2.2;
        for (int i = 0; i < 6; ++i) v.push_back ({ 60, t + i * 0.15, 0.1, 0.2f + i * 0.15f });
        return v;
    }
    for (auto& tok : juce::StringArray::fromTokens (s, ";", ""))
    {
        auto f = juce::StringArray::fromTokens (tok, ",", "");
        if (f[0] == "cc" && f.size() >= 4) { Note n { f[3].getIntValue(), f[1].getDoubleValue(), 0.0, 0.0f }; n.kind = 1; n.cc = f[2].getIntValue(); v.push_back (n); continue; }
        if (f[0] == "pb" && f.size() >= 3) { Note n { 0, f[1].getDoubleValue(), 0.0, (float) f[2].getDoubleValue() }; n.kind = 2; v.push_back (n); continue; }
        if (f.size() >= 3) v.push_back ({ f[0].getIntValue(), f[1].getDoubleValue(), f[2].getDoubleValue(), f.size() > 3 ? (float) f[3].getDoubleValue() : 0.8f });
    }
    return v;
}

static void selectPreset (mint::MintProcessor& p, int idx)
{
    if (idx >= 0) p.presets->loadEntry (idx);
    // overrides: MINT_PARAMS="id=value,id=value" (real values), MINT_LYRICS="..."
    if (auto* ov = std::getenv ("MINT_PARAMS"))
        for (auto& kv : juce::StringArray::fromTokens (ov, ",", ""))
            if (auto* prm = p.apvts.getParameter (kv.upToFirstOccurrenceOf ("=", false, false)))
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) kv.fromFirstOccurrenceOf ("=", false, false).getDoubleValue()));
    if (auto* ly = std::getenv ("MINT_LYRICS"))
        p.apvts.state.setProperty ("lyrics", juce::String (juce::CharPointer_UTF8 (ly)), nullptr);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::StringArray args; for (int i = 1; i < argc; ++i) args.add (argv[i]);
    if (args.size() < 2) { std::puts ("usage: shot|render|presets ..."); return 1; }
    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    auto* mp = dynamic_cast<mint::MintProcessor*> (proc.get());
    const double sr = std::getenv ("MINT_SR") ? std::atof (std::getenv ("MINT_SR")) : 48000.0; const int bs = std::getenv ("MINT_BS") ? std::atoi (std::getenv ("MINT_BS")) : 256;
    proc->setPlayConfigDetails (proc->getTotalNumInputChannels(), 2, sr, bs);
    proc->prepareToPlay (sr, bs);
    if (auto* vbPath = std::getenv ("MINT_VOICEBANK"))
    {
        mp->apvts.state.setProperty ("voicebank", juce::String (vbPath), nullptr);
        mp->stateRestored();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (4000);
        std::printf ("voicebank requested: %s\n", vbPath);
       #ifdef MINT_HARNESS_UTAU
        if (auto vb = static_cast<UtauProcessor*> (mp)->voicebank())
            for (auto& smp : vb->samples)
                if (std::getenv ("MINT_VBDEBUG"))
                {
                    int nv = 0; for (auto v : smp.voiced) nv += v;
                    std::printf ("%s f0 %.1f marks %d voiced %d gain %.2f range %d-%d-%d loop %d-%d\n", smp.alias.toRawUTF8(), smp.medianF0,
                                 (int) smp.marks.size(), nv, smp.gain, smp.start, smp.consEnd, smp.end, smp.loopStart, smp.loopEnd);
                }
       #endif
    }

    if (args[0] == "list")
    {
        const auto& en = mp->presets->getEntries();
        for (int i = 0; i < en.size(); ++i) std::printf ("%d %s\n", i, en[i].name.toRawUTF8());
        return 0;
    }
    if (args[0] == "shot")
    {
        if (args.size() > 2) selectPreset (*mp, args[2].getIntValue());
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        for (int i = 0; i < 10; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (args[1]));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("wrote %s (%dx%d)\n", args[1].toRawUTF8(), img.getWidth(), img.getHeight());
        ed.reset();
        return 0;
    }

    auto renderOne = [&] (const juce::File& outFile, const std::vector<Note>& notes, const juce::File& inputWav, double extra) {
        std::unique_ptr<juce::AudioFormatReader> reader;
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        if (inputWav.existsAsFile()) reader.reset (fm.createReaderFor (inputWav));
        double endT = 0; for (auto& n : notes) endT = std::max (endT, n.start + n.len);
        if (reader) endT = std::max (endT, (double) reader->lengthInSamples / reader->sampleRate);
        const int total = (int) ((endT + extra) * sr);
        juce::AudioBuffer<float> out (2, total);
        const bool monoBus = std::getenv ("MINT_MONO") != nullptr;   // host gives a 1-channel buffer (mono track)
        juce::AudioBuffer<float> buf (monoBus ? 1 : std::max (2, proc->getTotalNumInputChannels()), bs);
        juce::AudioBuffer<float> inBuf;
        if (reader) { inBuf.setSize (2, (int) reader->lengthInSamples + bs); inBuf.clear(); reader->read (&inBuf, 0, (int) reader->lengthInSamples, 0, true, true); }
        double cpu = 0;
        for (int pos = 0; pos < total; pos += bs)
        {
            const int n = std::min (bs, total - pos);
            buf.setSize (buf.getNumChannels(), n, false, false, true);
            buf.clear();
            if (reader && pos < inBuf.getNumSamples() - n)
                for (int c = 0; c < buf.getNumChannels(); ++c) buf.copyFrom (c, 0, inBuf, c, pos, n);
            juce::MidiBuffer midi;
            for (auto& nt : notes)
            {
                const int s0 = (int) (nt.start * sr), s1 = (int) ((nt.start + nt.len) * sr);
                if (nt.kind == 1) { if (s0 >= pos && s0 < pos + n) midi.addEvent (juce::MidiMessage::controllerEvent (1, nt.cc, nt.key), s0 - pos); continue; }
                if (nt.kind == 2) { if (s0 >= pos && s0 < pos + n) midi.addEvent (juce::MidiMessage::pitchWheel (1, juce::jlimit (0, 16383, (int) (8192 + nt.vel * 8191))), s0 - pos); continue; }
                if (s0 >= pos && s0 < pos + n) midi.addEvent (juce::MidiMessage::noteOn (1, nt.key, nt.vel), s0 - pos);
                if (s1 >= pos && s1 < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, nt.key), s1 - pos);
            }
            const auto t0 = juce::Time::getHighResolutionTicks();
            proc->processBlock (buf, midi);
            cpu += juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, std::min (c, buf.getNumChannels() - 1), 0, n);
        }
        int nans = 0; for (int c = 0; c < 2; ++c) { auto* d = out.getReadPointer (c); for (int i = 0; i < total; ++i) if (! std::isfinite (d[i])) ++nans; }
        float rms = out.getRMSLevel (0, 0, total), peak = out.getMagnitude (0, total);
        std::printf ("%-40s peak %6.1f dB  rms %6.1f dB  nan %d  cpu %.1f%%\n", outFile.getFileName().toRawUTF8(),
                     juce::Decibels::gainToDecibels (peak), juce::Decibels::gainToDecibels (rms), nans, 100.0 * cpu / ((double) total / sr));
        outFile.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (outFile), sr, 2, 24, {}, 0));
        if (w) w->writeFromAudioSampleBuffer (out, 0, total);
    };

    auto cwd = juce::File::getCurrentWorkingDirectory();
    if (args[0] == "stress")
    {
        // randomised robustness test: odd block sizes, random MIDI / CCs / bends, parameter automation,
        // state save/restore, preset changes, re-prepare at other sample rates, hostile input audio
        juce::Random rng (args[1].getLargeIntValue());
        const double seconds = args.size() > 2 ? args[2].getDoubleValue() : 20.0;
        double csr = sr; int maxBs = bs;
        auto& params = proc->getParameters();
        const int inCh = proc->getTotalNumInputChannels();
        juce::AudioBuffer<float> buf (std::max (2, inCh), 4096);
        int64_t nans = 0, huge = 0, total = 0; float peak = 0; double dc = 0; int nPreset = 0, nState = 0, nPrep = 0, nLyr = 0;
        double t = 0, nextUi = 0, nextParam = 0, nextState = 2, nextPreset = 3, nextPrep = 7, nextLyr = 1.5;
        float ph = 0; int inMode = 0;
        const char* lyr[] = { "", "la la pi", "아리랑 아리랑", "ありがとう", "the quick brown fox jumps", "😀😀 ??? --- ...", "a", "ㅋㅋㅋ ㅎㅎ 똠방각하 읽 값 닭", "xyzzy qwrtp bcd", "- - - -", "スーパー ッ ー ン" };
        std::vector<int> held;
        std::vector<float> dumpL, dumpR;
        const auto entries = mp->presets->getEntries().size();
        while (t < seconds)
        {
            const int n = 1 + rng.nextInt (rng.nextInt (8) == 0 ? 8 : maxBs);
            buf.setSize (buf.getNumChannels(), n, false, false, true);
            buf.clear();
            if (inCh > 0)
            {
                if (rng.nextInt (400) == 0) inMode = rng.nextInt (6);
                for (int i = 0; i < n; ++i)
                {
                    float v = 0;
                    ph += (80.0f + 900.0f * (float) std::fmod (t * 0.3, 1.0)) / (float) csr; if (ph > 1) ph -= 1;
                    switch (inMode)
                    {
                        case 1: v = 0.3f * std::sin (6.2831853f * ph) * (float) (std::fmod (t, 0.5) < 0.3); break;
                        case 2: v = rng.nextFloat() * 2 - 1; break;                 // full-scale noise
                        case 3: v = ph < 0.5f ? 1.0f : -1.0f; break;                  // clipped square
                        case 4: v = 0.7f; break;                                      // DC
                        case 5: v = 1e-30f; break;                                    // denormal-ish
                        default: break;
                    }
                    for (int c = 0; c < inCh; ++c) buf.setSample (c, i, v);
                }
            }
            juce::MidiBuffer midi;
            const int nev = rng.nextInt (rng.nextInt (20) == 0 ? 12 : 2);
            for (int e = 0; e < nev; ++e)
            {
                const int pos = rng.nextInt (n);
                const int r = rng.nextInt (100);
                if (r < 45) { const int k = rng.nextInt (10) == 0 ? rng.nextInt (128) : 36 + rng.nextInt (60); midi.addEvent (juce::MidiMessage::noteOn (1, k, (juce::uint8) rng.nextInt (128)), pos); held.push_back (k); }
                else if (r < 80 && ! held.empty()) { const int idx = rng.nextInt ((int) held.size()); midi.addEvent (juce::MidiMessage::noteOff (1, held[(size_t) idx]), pos); held.erase (held.begin() + idx); }
                else if (r < 86) midi.addEvent (juce::MidiMessage::pitchWheel (1, rng.nextInt (16384)), pos);
                else if (r < 91) midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, rng.nextInt (128)), pos);
                else if (r < 95) midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, rng.nextBool() ? 127 : 0), pos);
                else if (r < 97) { midi.addEvent (juce::MidiMessage::allNotesOff (1), pos); held.clear(); }
                else if (r < 98) midi.addEvent (juce::MidiMessage::allSoundOff (1), pos);
                else midi.addEvent (juce::MidiMessage::noteOff (1, rng.nextInt (128)), pos);   // stray note-off
            }
            if (t >= nextParam)
            {
                nextParam = t + 0.02 + rng.nextDouble() * 0.2;
                for (int k = 0; k < 1 + rng.nextInt (4); ++k)
                    if (auto* prm = params[rng.nextInt (params.size())])
                        if (! prm->getName (64).containsIgnoreCase ("bypass") && ! [&] {
                                if (auto* sk = std::getenv ("MINT_STRESS_SKIP"))
                                    for (auto& w : juce::StringArray::fromTokens (sk, ",", "")) if (prm->getName (64).containsIgnoreCase (w)) return true;
                                return false; }())
                        {
                            prm->setValueNotifyingHost (rng.nextFloat());
                            if (std::getenv ("MINT_STRESS_LOG")) std::fprintf (stderr, "%.2f P %s = %s\n", t, prm->getName (64).toRawUTF8(), prm->getCurrentValueAsText().toRawUTF8());
                        }
            }
            if (t >= nextState)
            {
                nextState = t + 1.0 + rng.nextDouble() * 2; ++nState;
                juce::MemoryBlock mb; proc->getStateInformation (mb); proc->setStateInformation (mb.getData(), (int) mb.getSize());
            }
            if (t >= nextPreset && entries > 0)
            {
                nextPreset = t + 1.5 + rng.nextDouble() * 3; ++nPreset;
                { const int pi = rng.nextInt (entries); mp->presets->loadEntry (pi);
                  if (std::getenv ("MINT_STRESS_LOG")) std::fprintf (stderr, "%.2f PRESET %d\n", t, pi); }
            }
            if (t >= nextLyr)
            {
                nextLyr = t + 2 + rng.nextDouble() * 3; ++nLyr;
                mp->apvts.state.setProperty ("lyrics", juce::String (juce::CharPointer_UTF8 (lyr[rng.nextInt (11)])), nullptr);
            }
            if (t >= nextPrep)
            {
                nextPrep = t + 4 + rng.nextDouble() * 4; ++nPrep;
                const double rates[] = { 44100, 48000, 88200, 96000, 192000, 22050 };
                csr = rates[rng.nextInt (6)]; maxBs = 1 << (rng.nextInt (12) + 1);
                if (std::getenv ("MINT_STRESS_LOG")) std::fprintf (stderr, "%.2f PREPARE %.0f %d\n", t, csr, maxBs);
                proc->releaseResources();
                proc->setPlayConfigDetails (inCh, 2, csr, maxBs);
                proc->prepareToPlay (csr, maxBs);
                buf.setSize (buf.getNumChannels(), std::max (4096, maxBs));
                held.clear();
            }
            proc->processBlock (buf, midi);
            if (t >= nextUi) { nextUi = t + 0.05; juce::MessageManager::getInstance()->runDispatchLoopUntil (1); }
            for (int c = 0; c < 2; ++c)
            {
                auto* d = buf.getReadPointer (c);
                for (int i = 0; i < n; ++i)
                {
                    if (! std::isfinite (d[i])) { ++nans; continue; }
                    const float a = std::abs (d[i]); peak = std::max (peak, a); if (a > 4.0f) ++huge; dc += d[i];
                }
            }
            if (std::getenv ("MINT_STRESS_WAV")) for (int i = 0; i < n; ++i) { dumpL.push_back (buf.getSample (0, i)); dumpR.push_back (buf.getSample (1, i)); }
            total += n; t += n / csr;
        }
        if (auto* dw = std::getenv ("MINT_STRESS_WAV"))
        {
            juce::AudioBuffer<float> ob (2, (int) dumpL.size());
            for (int i = 0; i < ob.getNumSamples(); ++i) { ob.setSample (0, i, dumpL[(size_t) i]); ob.setSample (1, i, dumpR[(size_t) i]); }
            juce::File of (cwd.getChildFile (dw)); of.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (of), 48000, 2, 32, {}, 0));
            if (w) w->writeFromAudioSampleBuffer (ob, 0, ob.getNumSamples());
        }
        std::printf ("stress seed %s: %.0fs  nan/inf %lld  >+12dBFS %lld  peak %.1f dB  dc %.4f  presets %d  states %d  reprepare %d  lyrics %d\n",
                     args[1].toRawUTF8(), seconds, (long long) nans, (long long) huge, juce::Decibels::gainToDecibels (peak), dc / (2.0 * (double) total), nPreset, nState, nPrep, nLyr);
        proc->releaseResources();
        return nans > 0 ? 2 : 0;
    }
    if (args[0] == "paramjump")
    {
        // for every parameter: hold a note, jump the parameter (0 -> 1 -> 0) mid-note and measure the click
        auto& params = proc->getParameters();
        const int inCh = proc->getTotalNumInputChannels();
        const int key = args.size() > 1 ? args[1].getIntValue() : 62;
        for (int pi = 0; pi < params.size(); ++pi)
        {
            auto* prm = params[pi];
            const auto name = prm->getName (64);
            if (name.containsIgnoreCase ("bypass")) continue;
            for (int dir = 0; dir < 2; ++dir)
            {
                mp->presets->loadEntry (0);
                selectPreset (*mp, -1);
                prm->setValueNotifyingHost (dir == 0 ? 0.0f : 1.0f);
                proc->reset();
                juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
                const int total = (int) (0.9 * sr);
                std::vector<float> out ((size_t) total);
                juce::AudioBuffer<float> b (std::max (2, inCh), bs);
                float ph = 0;
                for (int pos = 0; pos < total; pos += bs)
                {
                    const int n = std::min (bs, total - pos);
                    b.setSize (b.getNumChannels(), n, false, false, true); b.clear();
                    for (int c = 0; c < inCh; ++c) for (int i = 0; i < n; ++i) { ph += 196.0f / (float) sr; if (ph > 1) ph -= 1; b.setSample (c, i, 0.25f * std::sin (6.2831853f * ph)); }
                    juce::MidiBuffer m;
                    if (pos == 0) m.addEvent (juce::MidiMessage::noteOn (1, key, 0.8f), 0);
                    if (pos <= (int) (0.5 * sr) && (int) (0.5 * sr) < pos + n) prm->setValueNotifyingHost (dir == 0 ? 1.0f : 0.0f);
                    proc->processBlock (b, m);
                    for (int i = 0; i < n; ++i) out[(size_t) (pos + i)] = b.getSample (0, i);
                }
                // click metric: max |2nd difference| right after the jump vs. its typical value before the jump
                auto d2 = [&] (int i) { return std::abs (out[(size_t) i + 1] - 2 * out[(size_t) i] + out[(size_t) i - 1]); };
                double before = 0; int cnt = 0;
                for (int i = (int) (0.35 * sr); i < (int) (0.49 * sr); ++i) { before += d2 (i) * d2 (i); ++cnt; }
                before = std::sqrt (before / std::max (1, cnt)) + 1e-7;
                float worst = 0;
                const int j0 = (int) (0.5 * sr) - bs, j1 = std::min (total - 2, (int) (0.5 * sr) + bs + (int) (0.01 * sr));
                for (int i = j0; i < j1; ++i) worst = std::max (worst, d2 (i));
                double after = 0; cnt = 0;
                for (int i = (int) (0.6 * sr); i < (int) (0.85 * sr); ++i) { after += d2 (i) * d2 (i); ++cnt; }
                after = std::sqrt (after / std::max (1, cnt)) + 1e-7;
                const double ratio = worst / std::max (before, after);
                if (ratio > 6.0 && worst > 0.003)
                    std::printf ("%-28s %s  jump-click x%.1f  (|d2| %.4f, typical %.4f)\n", name.toRawUTF8(), dir == 0 ? "0->1" : "1->0", ratio, worst, std::max (before, after));
            }
        }
        std::puts ("paramjump done");
        return 0;
    }
    if (args[0] == "uistress")
    {
        juce::Random rng (7);
        auto& params = proc->getParameters();
        for (int round = 0; round < 6; ++round)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
            for (int i = 0; i < 40; ++i)
            {
                for (int k = 0; k < 5; ++k) params[rng.nextInt (params.size())]->setValueNotifyingHost (rng.nextFloat());
                if (i % 10 == 0) mp->presets->loadEntry (rng.nextInt (mp->presets->getEntries().size()));
                juce::AudioBuffer<float> b (std::max (2, proc->getTotalNumInputChannels()), 256); b.clear(); juce::MidiBuffer m;
                m.addEvent (juce::MidiMessage::noteOn (1, 48 + rng.nextInt (30), 0.8f), 0);
                proc->processBlock (b, m);
                juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
                if (i % 13 == 0) ed->setSize (ed->getWidth() + rng.nextInt (200) - 100, ed->getHeight() + rng.nextInt (200) - 100);
                (void) ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            }
            ed.reset();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        }
        std::puts ("uistress ok");
        return 0;
    }
    if (args[0] == "render")
    {
        const auto notes = parseScript (args.size() > 2 ? args[2] : "melody");
        const juce::File in = args.size() > 3 && args[3] != "-" ? cwd.getChildFile (args[3]) : juce::File();
        selectPreset (*mp, args.size() > 4 ? args[4].getIntValue() : -1);
        proc->reset();
        renderOne (cwd.getChildFile (args[1]), notes, in, 2.0);
    }
    else if (args[0] == "presets")
    {
        auto dir = cwd.getChildFile (args[1]); dir.createDirectory();
        const auto notes = parseScript (args.size() > 2 ? args[2] : "melody");
        const juce::File in = args.size() > 3 ? cwd.getChildFile (args[3]) : juce::File();
        const auto& entries = mp->presets->getEntries();
        for (int i = 0; i < entries.size(); ++i)
        {
            if (! entries[i].factory) continue;
            mp->presets->loadEntry (i);
            proc->prepareToPlay (sr, bs);
            renderOne (dir.getChildFile (juce::String (i).paddedLeft ('0', 2) + "_" + juce::File::createLegalFileName (entries[i].name) + ".wav"), notes, in, 1.5);
        }
    }
    proc->releaseResources();
    return 0;
}
