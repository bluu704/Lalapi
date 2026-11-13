#include "PianoEngine.h"

namespace mint::piano
{
static inline float smoothstepF (float x) { x = clampf (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
// Per-key level trim (A-weighted loudness roughly even across the keyboard, soft top octave roll-off)
static float keyLoudness (float keyPos)
{
    static const float pts[] = { 1.29f, 1.19f, 1.06f, 1.0f, 1.0f, 1.02f, 1.04f, 1.04f, 1.0f, 1.6f };
    const float x = clampf (keyPos, 0.0f, 1.0f) * 9.0f;
    const int i = std::min (8, (int) x);
    return lerp (pts[i], pts[i + 1], x - (float) i);
}

void PianoVoice::start (int n, float vel, const PianoParams& p, uint32_t seed)
{
    const auto& M = models()[std::max (0, std::min (NumModels - 1, p.model))];
    note = n; active = true; keyDown = true; sustained = false; damped = false;
    fade = 1.0f; fadeCoef = 1.0f; cullCounter = 0;
    rng.seed (seed * 2654435761u + (uint32_t) n * 97u + 1u);

    const float velC = std::pow (clampf (vel, 0.001f, 1.0f), p.velCurve);
    const float hard = clampf (M.hardness * std::pow (2.0f, p.hardness * 1.2f) * (p.softPedal ? 0.6f : 1.0f), 0.08f, 3.0f);
    const float keyPos = clampf ((float) (n - 21) / 87.0f, 0.0f, 1.0f);
    float f0 = midiToHz ((float) n + p.transpose, p.a4);
    const float sx = clampf ((float) (n - 64) / 44.0f, -1.2f, 1.2f);
    f0 *= std::pow (2.0f, (M.stretch * p.stretch * 16.0f * (sx >= 0 ? 1.0f : -1.0f) * sx * sx) / 1200.0f);
    const float T0 = std::exp (lerp (std::log (M.t60Low), std::log (M.t60High), std::pow (keyPos, 0.75f))) * clampf (p.decay, 0.1f, 4.0f);
    const float nyq = std::min (0.45f * sr, 18500.0f);
    const float brightMul = M.bright * std::pow (2.0f, p.tone * 1.3f) * (p.softPedal ? 0.75f : 1.0f);

    nModes = 0;
    double sumSq = 0.0;
    auto addMode = [&] (float f, float amp, float t60, float phase = -1.0f) {
        if (nModes >= MaxModes || f >= nyq || f < 10.0f || amp < 1.0e-7f) return;
        const float w = kTwoPi * f / sr;
        const float r = std::exp (-6.9078f / (std::max (0.01f, t60) * sr));
        // upper partials start with a little phase spread (string dispersion) -> lower crest factor
        const float ph = phase >= 0.0f ? phase : (nModes > 6 ? rng.uni() * 1.6f : 0.0f);
        re[nModes] = amp * std::cos (ph); im[nModes] = amp * std::sin (ph);
        cr[nModes] = r * std::cos (w); ci[nModes] = r * std::sin (w);
        omega[nModes] = w; freq[nModes] = f;
        sumSq += 0.5 * (double) amp * amp;
        ++nModes;
    };

    drive = 0.0f; driveNorm = 1.0f;
    noDamper = false;
    dampTime = M.damp * clampf (p.release, 0.2f, 5.0f);
    float attackMs = 0.3f + 0.5f / hard + 14.0f * std::pow (std::max (0.0f, 1.0f - keyPos / 0.28f), 2.0f);   // lowest octave blooms in   // hammer contact time (fast, felt is slower)

    if (M.type == 0)
    {
        // Spectrum/decay fitted against sampled concert-grand reference notes (A0..C8):
        //  * partial amplitudes ~ k^-s (s ~ 1.25), flatter for hard/loud strikes
        //  * soundboard radiation high-pass (~85 Hz): the lowest fundamentals are barely radiated
        //  * mostly single-stage decay in bass/mid, strong fast "prompt" sound in the treble
        const float B = std::max (M.Bmid * std::pow (2.0f, 0.85f * (float) (n - 60) / 12.0f), M.Bmid * 0.35f);
        const float hv = clampf (hard * std::pow (velC, 0.8f), 0.0f, 1.8f);
        const float sExp = 1.55f - 0.32f * hv - 0.3f * std::pow (std::max (0.0f, 1.0f - keyPos / 0.42f), 1.5f);   // spectral slope; bass strings are rich in upper partials
        const float fc = (1400.0f + 3600.0f * hv) * (0.7f + 0.3f * std::sqrt (f0 / 261.6f)) * brightMul;
        const float slope = 0.35f + 0.35f / std::max (0.3f, hard);
        const float kp15 = std::pow (keyPos, 1.5f);
        const float pr = clampf (lerp (0.32f, 0.985f, std::max (std::pow (keyPos, 1.3f), smoothstepF ((keyPos - 0.55f) / 0.35f))) * M.promptRatio / 0.72f, 0.05f, 0.99f);   // share of the fast first-stage decay
        const int nMax = f0 < 100.0f ? 110 : 80;
        float a1 = -1.0f;
        for (int k = 1; k <= nMax; ++k)
        {
            const float fn = (float) k * f0 * std::sqrt (1.0f + B * (float) (k * k));
            if (fn >= nyq) break;
            const float comb = 0.12f + 0.88f * std::abs (std::sin (kPi * (float) k * M.hammerPos));
            const float lp = std::pow (1.0f + (fn / fc) * (fn / fc), -slope);
            const float air = 1.0f / (1.0f + std::pow (fn / 9000.0f, 4.0f));
            const float fr = 85.0f, f2 = fn * fn;
            const float rad = f2 / std::sqrt ((f2 - fr * fr) * (f2 - fr * fr) + f2 * fr * fr * 2.0f);   // 2nd-order HP, Q~0.7
            // soundboard radiation efficiency rises through the upper mids (gives the 1-4 kHz "core" of a real grand)
            const float bg = std::pow ((1.0f + fn / 300.0f) / (1.0f + fn / 2500.0f), 0.6f) / 1.45f;
            const float a = comb * lp * air * rad * bg / std::pow ((float) k, sExp);
            // initial brilliance (hammer contact) decays quickly
            const float aAtt = comb * std::pow (1.0f + (fn / (fc * 1.6f)) * (fn / (fc * 1.6f)), -slope) * air * rad
                               * bg / std::pow ((float) k, sExp - 0.35f) * (0.35f + 0.45f * velC);
            if (a1 < 0) a1 = a;
            if (a < a1 * 1.0e-4f && aAtt < a1 * 1.0e-4f) continue;
            const float Tn = 1.0f / (1.0f / T0 + M.hfLoss * 2.5e-8f * fn * fn * (k == 1 ? 0.25f : 1.0f));
            const float promptT = Tn * lerp (0.55f, 0.13f, kp15);
            const float phk = k > 6 ? rng.uni() * 1.6f : 0.0f;   // one phase per partial (both unison modes)
            const float d = M.detuneCents * p.detune * (0.4f + 0.6f * rng.uni()) * (0.6f + 0.4f * std::min (1.0f, (float) k / 8.0f))
                            * (0.4f + 0.6f * std::min (1.0f, keyPos / 0.4f)) * (1.0f - 0.6f * keyPos) + 0.1f;
            const float sgn = rng.uni() < 0.5f ? 1.0f : -1.0f;
            if (k <= 28)
            {
                addMode (fn * std::pow (2.0f, sgn * d * 0.5f / 1200.0f), std::max (a, aAtt) * pr, promptT, phk);
                addMode (fn * std::pow (2.0f, -sgn * d * 0.5f / 1200.0f), a * (1.0f - pr), Tn * lerp (1.3f, 2.0f, kp15), phk);
            }
            else
            {
                addMode (fn, a, Tn * 0.6f, phk);
                if (aAtt > a * 1.15f) addMode (fn, aAtt - a, std::min (0.25f, promptT * 0.5f), phk);
            }
        }
        if (n >= 72) addMode (f0 * 1.0009f, 0.012f + 0.012f * keyPos, T0 * 1.8f);   // treble sympathetic halo
        noDamper = n >= 89;
    }
    else if (M.type == 1) // electric tine
    {
        const float T = std::exp (lerp (std::log (7.0f), std::log (1.2f), keyPos)) * clampf (p.decay, 0.1f, 4.0f);
        addMode (f0 * std::pow (2.0f, 0.3f / 1200.0f), 0.55f, T);
        addMode (f0 * std::pow (2.0f, -0.3f / 1200.0f), 0.45f, T * 1.3f);
        addMode (2.0f * f0, (0.10f + 0.25f * velC) * brightMul, T * 0.5f);
        addMode (3.0f * f0, 0.05f * velC * brightMul, T * 0.3f);
        addMode (7.05f * f0, 0.42f * velC * velC * brightMul, 0.35f * (1.0f - 0.5f * keyPos));
        addMode (15.4f * f0, 0.12f * velC * velC * brightMul, 0.12f);
        drive = 0.8f + 6.0f * velC * hard;
        driveNorm = 1.0f / std::max (0.2f, std::tanh (drive * 0.25f) / (drive * 0.25f));
        attackMs = 0.25f;
    }
    else // celesta / metal bars
    {
        const float T = std::exp (lerp (std::log (4.0f), std::log (0.9f), keyPos)) * clampf (p.decay, 0.1f, 4.0f);
        const float ratios[] = { 1.0f, 2.756f, 5.404f, 8.933f };
        const float amps[] = { 1.0f, 0.1f + 0.35f * velC, 0.18f * velC * velC, 0.08f * velC * velC };
        const float decs[] = { 1.0f, 0.25f, 0.12f, 0.06f };
        addMode (f0 * std::pow (2.0f, 0.25f / 1200.0f), 0.5f, T);
        addMode (f0 * std::pow (2.0f, -0.25f / 1200.0f), 0.5f, T * 1.2f);
        for (int k = 1; k < 4; ++k) addMode (f0 * ratios[k], amps[k] * brightMul, T * decs[k]);
        attackMs = 0.3f;
    }

    // loudness: equalise across the keyboard, then apply the velocity dynamics
    const float rms0 = (float) std::sqrt (std::max (1.0e-12, sumSq));
    const float target = 0.105f * keyLoudness (keyPos) * (M.type == 1 ? 1.0f : 1.35f);
    const float dyn = dbToGain (-p.dynamics * (1.0f - velC));
    const float g = target * dyn * M.level / rms0;
    for (int i = 0; i < nModes; ++i) { re[i] *= g; im[i] *= g; }

    attack = 0.0f;
    attackInc = 1.0f / std::max (1.0f, attackMs * 0.001f * sr);

    // hammer knock + key thump
    noiseEnv = p.hammerNoise * M.noise * std::pow (velC, 1.5f) * 0.032f * dyn * (target / 0.105f) * (M.type == 0 ? (0.7f + 3.2f * std::max (0.0f, keyPos - 0.55f)) / std::max (0.6f, M.noise * 1.4f) * 0.84f : 1.0f);
    noiseDecay = std::exp (-1.0f / ((0.003f + 0.004f / hard) * sr));
    noiseBp.reset();
    noiseBp.set (Biquad::BandPass, std::min (0.4f * sr, (M.type == 2 ? 2600.0f : 450.0f) + 1100.0f * hard * velC), 0.7f, 0, sr);
    thumpEnv = p.mechNoise * M.thump * velC * 0.06f * dyn * (target / 0.105f) * (0.9f + 2.4f * keyPos) * 2.0f;
    thumpRise = 0.0f;
    thumpPhase = 0.0f;
    thumpInc = clampf (f0 * 0.5f, 110.0f, 190.0f) / sr;
    thumpDecay = std::exp (-1.0f / (0.03f * sr));
    thumpRiseCoef = 1.0f - std::exp (-1.0f / (0.004f * sr));
    relNoiseEnv = 0.0f;
    relDecay = std::exp (-1.0f / (0.018f * sr));
    relBp.reset();
    relBp.set (Biquad::BandPass, 700.0f, 0.7f, 0, sr);
    mechLevel = p.mechNoise * M.noise * 0.012f;

    // stereo position
    const float pos = clampf ((float) (n - 64) / 40.0f, -1.0f, 1.0f) * p.width * (p.audience ? -1.0f : 1.0f);
    panL = std::cos ((pos + 1.0f) * kPi * 0.25f) * 1.4142f * 0.7071f;
    panR = std::sin ((pos + 1.0f) * kPi * 0.25f) * 1.4142f * 0.7071f;
    lastEnergy = 1.0f;
}

void PianoVoice::applyDamping (float t60Scale)
{
    for (int i = 0; i < nModes; ++i)
    {
        const float Td = std::max (0.01f, dampTime * t60Scale / (1.0f + freq[i] / 1500.0f));
        const float rNew = std::exp (-6.9078f / (Td * sr));
        const float rOld = std::sqrt (cr[i] * cr[i] + ci[i] * ci[i]);
        const float r = std::min (rOld, rNew);
        cr[i] = r * std::cos (omega[i]); ci[i] = r * std::sin (omega[i]);
    }
}

void PianoVoice::releaseKey (const PianoParams&)
{
    keyDown = false;
    if (damped || noDamper) return;
    damped = true;
    applyDamping (1.0f);
    relNoiseEnv = mechLevel;
}

void PianoVoice::fastFade()
{
    fadeCoef = std::exp (-1.0f / (0.035f * sr));
    keyDown = false;
}

void PianoVoice::cull()
{
    float total = 0.0f;
    for (int i = 0; i < nModes;)
    {
        const float e = re[i] * re[i] + im[i] * im[i];
        if (e < 1.0e-12f)
        {
            --nModes;
            re[i] = re[nModes]; im[i] = im[nModes]; cr[i] = cr[nModes]; ci[i] = ci[nModes];
            omega[i] = omega[nModes]; freq[i] = freq[nModes];
        }
        else { total += e; ++i; }
    }
    lastEnergy = total * fade * fade;
    if ((nModes == 0 && noiseEnv < 1.0e-6f && thumpEnv < 1.0e-6f && relNoiseEnv < 1.0e-6f) || fade < 1.0e-4f)
    {
        active = false; note = -1;
    }
}

void PianoVoice::render (float* L, float* R, int n)
{
    if (! active) return;
    const int nm = nModes;
    for (int s = 0; s < n; ++s)
    {
        float sum = 0.0f;
        for (int i = 0; i < nm; ++i)
        {
            const float a = re[i], b = im[i];
            const float nr = a * cr[i] - b * ci[i];
            const float ni = a * ci[i] + b * cr[i];
            re[i] = nr; im[i] = ni;
            sum += ni;
        }
        if (attack < 1.0f) { attack = std::min (1.0f, attack + attackInc); sum *= attack * attack * (3.0f - 2.0f * attack); }

        if (noiseEnv > 1.0e-7f) { sum += noiseBp.process (rng.bi()) * noiseEnv; noiseEnv *= noiseDecay; }
        if (thumpEnv > 1.0e-7f)
        {
            thumpRise += (1.0f - thumpRise) * thumpRiseCoef;
            sum += (std::sin (kTwoPi * thumpPhase) + 0.6f * std::sin (kTwoPi * thumpPhase * 0.47f)) * thumpEnv * thumpRise;   // key/keybed knock
            thumpPhase += thumpInc; if (thumpPhase > 1.0f) thumpPhase -= 1.0f;
            thumpEnv *= thumpDecay;
        }
        if (relNoiseEnv > 1.0e-7f) { sum += relBp.process (rng.bi()) * relNoiseEnv; relNoiseEnv *= relDecay; }

        if (drive > 0.0f) sum = std::tanh (drive * sum + 0.25f * drive * sum * sum) / drive * driveNorm;
        if (fadeCoef < 1.0f) { sum *= fade; fade *= fadeCoef; }
        L[s] += sum * panL;
        R[s] += sum * panR;
    }
    cullCounter += n;
    if (cullCounter >= 256) { cullCounter = 0; cull(); }
    if (fade < 1.0e-4f) { active = false; note = -1; }
    ++age;
}

//==============================================================================
void PianoEngine::prepare (float sampleRate)
{
    sr = sampleRate;
    for (auto& v : voices) v.prepare (sr);
    for (auto& v : svoices) v.prepare (sr);
    sustain = false;
    std::fill (std::begin (keyHeld), std::end (keyHeld), false);
}

void PianoEngine::noteOn (int note, float vel, const PianoParams& pIn)
{
    if (note < 0 || note > 127) return;
    // keep the sounding pitch inside the instrument's range: a large transpose on the lowest keys made
    // 8-15 Hz "notes" (almost pure DC that pushed the output into the limiter); fold them up by octaves
    PianoParams p = pIn;
    while ((float) note + p.transpose < 21.0f) p.transpose += 12.0f;
    while ((float) note + p.transpose > 120.0f) p.transpose -= 12.0f;
    keyHeld[note] = true;
    for (auto& v : voices) if (v.isActive() && v.note == note) v.fastFade();
    for (auto& v : svoices) if (v.isActive() && v.note == note) v.fastFade();
    const auto& M = models()[std::max (0, std::min (NumModels - 1, p.model))];
    if (M.type == 3)
    {
        if (bank == nullptr) return;
        const int layers = M.detuneCents > 0.0f ? 2 : 1;
        for (int l = 0; l < layers; ++l)
        {
            SampledVoice* t = nullptr;
            for (auto& v : svoices) if (! v.isActive()) { t = &v; break; }
            if (t == nullptr) { float best = 1e30f; for (auto& v : svoices) { const float sc = v.energy() * (v.keyDown ? 100.0f : 1.0f); if (sc < best) { best = sc; t = &v; } } }
            const float det = layers == 2 ? (l == 0 ? -0.35f : 0.65f) * M.detuneCents * p.detune : 0.0f;
            t->start (*bank, M.sampleSet, note, vel, p.velCurve, p.dynamics * 0.85f, p.tone, p.hardness, p.decay, p.release, p.width, p.a4, p.transpose,
                      det, M.bright, gainToDb (M.level) - (layers == 2 ? 3.0f : 0.0f), p.softPedal);
            t->age = ++ageCounter;
        }
        return;
    }
    PianoVoice* target = nullptr;
    for (auto& v : voices) if (! v.isActive()) { target = &v; break; }
    if (target == nullptr)
    {
        float best = 1e30f;
        for (auto& v : voices)
        {
            const float score = v.energy() * (v.keyDown ? 100.0f : 1.0f);
            if (score < best) { best = score; target = &v; }
        }
    }
    target->start (note, vel, p, seedCounter++);
    target->age = ++ageCounter;
}

void PianoEngine::noteOff (int note, const PianoParams& p)
{
    if (note < 0 || note > 127) return;
    keyHeld[note] = false;
    for (auto& v : voices)
    {
        if (! v.isActive() || v.note != note || ! v.keyDown) continue;
        if (sustain) { v.keyDown = false; v.sustained = true; }
        else v.releaseKey (p);
    }
    for (auto& v : svoices)
    {
        if (! v.isActive() || v.note != note || ! v.keyDown) continue;
        if (sustain) { v.keyDown = false; v.sustained = true; }
        else v.releaseKey();
    }
}

void PianoEngine::setSustain (bool down, const PianoParams& p)
{
    if (down == sustain) return;
    sustain = down;
    if (! down)
        for (auto& v : voices)
            if (v.isActive() && ! v.keyDown && ! v.damped) { v.sustained = false; v.releaseKey (p); }
    if (! down)
        for (auto& v : svoices)
            if (v.isActive() && ! v.keyDown && ! v.damped) { v.sustained = false; v.releaseKey(); }
}

void PianoEngine::allNotesOff (const PianoParams& p)
{
    sustain = false;
    for (auto& v : voices) if (v.isActive()) v.releaseKey (p);
    for (auto& v : svoices) if (v.isActive()) v.releaseKey();
}

void PianoEngine::render (float* L, float* R, int n)
{
    int count = 0;
    for (auto& v : voices)
        if (v.isActive()) { v.render (L, R, n); ++count; }
    for (auto& v : svoices)
        if (v.isActive()) { v.render (L, R, n); ++count; }
    activeVoices.store (count);
}
} // namespace mint::piano
