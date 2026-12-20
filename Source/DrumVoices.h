#pragma once
#include <juce_core/juce_core.h>
#include <cmath>
#include <array>

namespace vdr
{
constexpr int numVoices = 10;           // the original ten (pads A01-A10 of the default kit)
/** every sound source a pad can use */
enum Source { srcKick, srcSnare, srcClap, srcRim, srcClosedHat, srcOpenHat, srcLowTom, srcHighTom, srcRide, srcShaker,
              srcCowbell, srcCongaHi, srcCongaLo, srcTambourine, srcCrash, srcClave,
              srcOrgan, srcPiano, srcStrings, srcAcidBass, srcSubBass, srcSample,
              // soulful house (late 90s / 2000s), added after srcSample so saved projects keep their sounds
              srcRhodes, srcSoulPiano, srcGospelOrgan, srcSoulPad, srcVocal, srcSoulBass,
              srcSnap, srcBongoHi, srcBongoLo, srcSoulClap, numSources };
inline const char* sourceName (int v)
{
    static const char* n[] { "KICK", "SNARE", "CLAP", "RIM", "CLOSED HAT", "OPEN HAT", "LOW TOM", "HIGH TOM", "RIDE", "SHAKER",
                             "COWBELL", "CONGA HI", "CONGA LO", "TAMBOURINE", "CRASH", "CLAVE",
                             "ORGAN STAB", "PIANO STAB", "STRINGS", "ACID BASS", "SUB BASS", "SAMPLE",
                             "RHODES", "SOUL PIANO", "GOSPEL ORGAN", "SOUL PAD", "VOCAL AAH", "SOUL BASS",
                             "FINGER SNAP", "BONGO HI", "BONGO LO", "SOUL CLAP" };
    return n[juce::jlimit (0, (int) numSources - 1, v)];
}
inline const char* voiceName (int v) { return sourceName (v); }
/** keys, strings and basses are pitched and hold while the note is held */
inline bool isMelodic (int src) { return (src >= srcOrgan && src <= srcSubBass) || (src >= srcRhodes && src <= srcSoulBass); }
/** the bass sounds play single notes from C2; the rest play chords from C4 */
inline bool isBass (int src) { return src == srcAcidBass || src == srcSubBass || src == srcSoulBass; }
enum Chord { chMin7, chMaj7, chMin9, chDom7, chMinor, chMajor, chSus4, chSingle, chMaj9, chMin11, chDom9, chSix9, numChords };
inline const char* chordName (int c) { static const char* n[] { "m7", "maj7", "m9", "7", "m", "maj", "sus4", "note", "maj9", "m11", "9", "6/9" }; return n[juce::jlimit (0, (int) numChords - 1, c)]; }
inline int chordNotes (int c, int* out)
{
    static const int t[numChords][5] { { 0, 3, 7, 10, -1 }, { 0, 4, 7, 11, -1 }, { 0, 3, 10, 14, 7 }, { 0, 4, 7, 10, -1 }, { 0, 3, 7, -1, -1 }, { 0, 4, 7, -1, -1 }, { 0, 5, 7, -1, -1 }, { 0, -1, -1, -1, -1 },
                                       { 0, 4, 11, 14, 7 }, { 0, 3, 10, 14, 17 }, { 0, 4, 10, 14, 7 }, { 0, 4, 9, 14, 7 } };
    int n = 0; for (int k = 0; k < 5; ++k) if (t[c][k] >= 0) out[n++] = t[c][k];
    return n;
}

/** a decoded sample (from your WAV / AIFF / FLAC / MP3, or from inside a zip) */
struct SampleData
{
    juce::AudioBuffer<float> audio;    // always 2 channels
    double rate = 44100; juce::String name, path;
};
inline int gmNote (int v) { static const int n[] { 36, 38, 39, 37, 42, 46, 45, 50, 51, 70 }; return n[v]; }
inline int voiceForNote (int note)
{
    for (int v = 0; v < numVoices; ++v) if (gmNote (v) == note) return v;
    switch (note) { case 35: return 0; case 40: return 1; case 44: return 4; case 41: case 43: return 6; case 47: case 48: return 7; case 59: case 53: return 8; case 69: case 82: return 9; default: return -1; }
}
enum Kit { K909, K808, KDeep, KSoul };     // KSoul: rounder kick, darker live-feel hats (soulful house kits)

struct OnePole { float z = 0; float lp (float x, float a) { z += a * (x - z); return z; } float hp (float x, float a) { return x - lp (x, a); } };
struct Bp     // state-variable band-pass (TPT)
{
    float ic1 = 0, ic2 = 0;
    float process (float x, float g, float k, int out = 1)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        return out == 1 ? v1 * k : (out == 0 ? v2 : x - k * v1 - v2);
    }
};

/** One drum voice. Parameters are read at trigger time and per block. */
struct Voice
{
    int type = 0; double sr = 48000;
    bool active = false; double t = 0;     // seconds since trigger
    float vel = 1, env = 0, phase = 0, phase2 = 0, clickEnv = 0;
    std::array<float, 6> mph {};           // metallic oscillator phases
    Bp bp1, bp2, bp3; OnePole hp1, hp2, lp1;
    float sideR = 0;                       // stereo difference for samples (0 for synth voices)
    juce::Random rng { 1234 };
    // settings
    float tune = 0, decay = 0.5f, tone = 0.5f; int kit = 0, chord = chMin7;
    std::shared_ptr<const SampleData> sample; double spos = 0;
    /** sampler character for samples: 0 clean, 1 MPC60 (12-bit, 40 kHz), 2 SP-1200 (12-bit, 26.04 kHz, no interpolation), 3 MPC3000 (16-bit, warm) */
    int crunch = 0; float holdL = 0, holdR = 0, holdPh = 1; OnePole crL, crR;
    // keys / strings / bass state
    std::array<float, 40> kph {};          // oscillator phases: 5 notes x 8 partials (or detuned saws)
    float lad[4] {}, gateEnv = 0, relMul = 1; bool held = false, releasing = false;
    float fade = 1.0f; bool fading = false;

    void trigger (float velocity)
    {
        active = true; t = 0; vel = velocity; env = 1; phase = phase2 = 0; clickEnv = 1; mph = {}; kph = {};
        bp1 = {}; bp2 = {}; bp3 = {};
        for (auto& z : lad) z = 0;
        held = true; releasing = false; relMul = 1; gateEnv = 0; spos = 0; fade = 1; fading = false; decayFast = false;
        holdL = holdR = 0; holdPh = 1; crL = {}; crR = {};
    }
    void release() { held = false; }
    /** 3 ms fade-out, used when the pad is hit again while this voice still rings */
    void stopQuickly() { if (active) fading = true; }
    void choke() { if (active) decayFast = true; }
    bool decayFast = false;
    static float midiHz (float n) { return 440.0f * std::pow (2.0f, (n - 69.0f) / 12.0f); }
    /** release envelope for held sounds: 1 while held, then falls with time constant `secs` */
    float gate (float dt, float secs)
    {
        if (! held) relMul *= std::exp (-dt / std::max (0.005f, secs));
        return relMul;
    }

    float noise() { return rng.nextFloat() * 2.0f - 1.0f; }
    static float tri (float ph) { return 4.0f * std::abs (ph - std::floor (ph + 0.5f)) - 1.0f; }
    static float wrap (float& ph, float inc) { ph += inc; ph -= std::floor (ph); return ph; }
    float bpG (float hz) const { return std::tan (juce::MathConstants<float>::pi * std::min (hz, (float) sr * 0.45f) / (float) sr); }
    static constexpr float twoPi = juce::MathConstants<float>::twoPi;

    /** Vintage sampler character: the converter's rate and bit depth, then each machine's output stage. */
    void sampler (float& l, float& r)
    {
        static constexpr float rates[] { 0.0f, 40000.0f, 26040.0f, 44100.0f };
        static constexpr float levels[] { 0.0f, 2048.0f, 2048.0f, 32768.0f };     // 12-bit, 12-bit, 16-bit
        const int c = juce::jlimit (1, 3, crunch);
        holdPh += rates[c] / (float) sr;
        if (holdPh >= 1.0f)
        {
            holdPh -= std::floor (holdPh);
            if (c == 1)
            {   // MPC60: hotter into the converter, then 12-bit -> warm grit on the tails
                holdL = std::round (std::tanh (l * 1.2f) / 1.2f * levels[c]) / levels[c];
                holdR = std::round (std::tanh (r * 1.2f) / 1.2f * levels[c]) / levels[c];
            }
            else { holdL = std::round (l * levels[c]) / levels[c]; holdR = std::round (r * levels[c]) / levels[c]; }
        }
        l = holdL; r = holdR;
        if (c == 1)      { const float a = 1.0f - std::exp (-twoPi * 13000.0f / (float) sr); l = crL.lp (l, a); r = crR.lp (r, a); }      // MPC60 output filter
        else if (c == 3) { const float a = 1.0f - std::exp (-twoPi * 17000.0f / (float) sr);                                                 // MPC3000: rounder, a touch of drive
                           l = crL.lp (std::tanh (l * 1.35f) / 1.35f * 1.05f, a); r = crR.lp (std::tanh (r * 1.35f) / 1.35f * 1.05f, a); }
        // SP-1200 (2): straight out, aliasing and all
    }

    float next()
    {
        sideR = 0;
        if (! active) return 0.0f;
        const float dt = (float) (1.0 / sr);
        const float pitch = std::pow (2.0f, tune / 12.0f);
        float y = 0;
        auto expDecay = [&] (float secs) { return std::exp (-dt / std::max (0.002f, secs)); };
        const float tt = (float) t;
        switch (type)
        {
            case 0:  // kick: sine with pitch sweep + click
            {
                const bool k808 = kit == K808, deep = kit == KDeep, soul = kit == KSoul;
                const float base = (k808 ? 47.0f : deep ? 50.0f : soul ? 49.0f : 54.0f) * pitch;
                const float sweep = k808 ? 2.2f : deep ? 2.8f : soul ? 3.2f : 3.6f;
                const float sweepT = k808 ? 0.045f : soul ? 0.034f : 0.028f;
                const float f = base * (1.0f + (sweep - 1.0f) * std::exp (-tt / sweepT));
                phase += f * dt; phase -= std::floor (phase);
                const float d = (k808 ? 0.12f : deep ? 0.08f : soul ? 0.11f : 0.05f) + decay * (k808 ? 0.8f : deep ? 0.4f : soul ? 0.45f : 0.25f);
                env *= expDecay (d);
                float body = std::sin (juce::MathConstants<float>::twoPi * phase) * env;
                const float drive = soul ? 1.25f + tone * 0.8f : 1.6f + tone;
                if (! k808) body = std::tanh (body * drive) / std::tanh (drive);
                clickEnv *= expDecay (soul ? 0.006f : 0.004f);
                // the soul kick's beater is softer: low-passed instead of high-passed
                const float click = (soul ? lp1.lp (noise(), 0.35f) * 1.6f : hp1.hp (noise(), 0.3f)) * clickEnv * tone * (k808 ? 0.3f : soul ? 0.5f : 0.9f);
                y = body + click;
                if (tt > 0.05f && env < 3.0e-4f) active = false;
                break;
            }
            case 1:  // snare: two tuned bodies + filtered noise
            {
                phase += 185.0f * pitch * dt; phase -= std::floor (phase);
                phase2 += 330.0f * pitch * dt; phase2 -= std::floor (phase2);
                env *= expDecay (0.08f + decay * 0.12f);
                clickEnv *= expDecay (0.06f + decay * 0.25f);
                const float body = (std::sin (juce::MathConstants<float>::twoPi * phase) * 0.6f + std::sin (juce::MathConstants<float>::twoPi * phase2) * 0.4f) * env;
                const float nz = hp1.hp (noise(), 0.2f);
                const float snappy = bp1.process (nz, std::tan (juce::MathConstants<float>::pi * std::min (7000.0f * pitch, (float) sr * 0.45f) / (float) sr), 1.2f) * clickEnv;
                y = body * (1.1f - tone) + snappy * (0.4f + tone * 1.2f);
                if (clickEnv < 1.0e-4f && env < 1.0e-4f) active = false;
                break;
            }
            case 2:  // clap: band-passed noise bursts then a tail
            {
                const float nz = bp1.process (noise(), std::tan (juce::MathConstants<float>::pi * 1150.0f * pitch / (float) sr), 1.0f / (1.5f + tone * 3.0f));
                float e = 0;
                for (int k = 0; k < 3; ++k) { const float tk = tt - k * 0.0105f; if (tk >= 0 && tk < 0.011f) e = std::max (e, std::exp (-tk / 0.0025f)); }
                const float tail = tt >= 0.021f ? std::exp (-(tt - 0.021f) / (0.08f + decay * 0.35f)) : 0.0f;
                e = std::max (e, tail);
                y = nz * e * 2.2f;
                if (tt > 0.05f && tail < 1.0e-4f) active = false;
                break;
            }
            case 3:  // rim shot
            {
                phase += 1700.0f * pitch * dt; phase -= std::floor (phase);
                phase2 += 480.0f * pitch * dt; phase2 -= std::floor (phase2);
                env *= expDecay (0.012f + decay * 0.03f);
                const float x = (tri (phase) * 0.6f + std::sin (juce::MathConstants<float>::twoPi * phase2) * 0.6f + noise() * 0.2f * tone) * env;
                y = hp1.hp (x, 0.08f) * 1.4f;
                if (env < 1.0e-4f) active = false;
                break;
            }
            case 4: case 5: case 8:   // hats and ride: six square oscillators (808 ratios) + noise, high-passed
            {
                static const float ratio[] { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
                const float mult = (type == 8 ? 1.4f : 1.65f) * pitch;
                float m = 0;
                for (int k = 0; k < 6; ++k) { mph[(size_t) k] += ratio[k] * mult * dt; mph[(size_t) k] -= std::floor (mph[(size_t) k]); m += mph[(size_t) k] < 0.5f ? 1.0f : -1.0f; }
                m /= 6.0f;
                const bool soul = kit == KSoul;
                const float nzAmt = kit == K808 ? 0.15f : soul ? 0.82f : 0.55f;
                float x = m * (1.0f - nzAmt) + noise() * nzAmt;
                // the soul hats are darker and open up with how hard you hit, like a played hi-hat
                const float centre = (type == 8 ? 4200.0f : soul ? 7400.0f : 9000.0f) * (soul ? 0.72f + 0.38f * vel : 1.0f);
                x = bp1.process (x, std::tan (juce::MathConstants<float>::pi * std::min (centre * (0.7f + tone * 0.6f), (float) sr * 0.42f) / (float) sr), soul ? 0.95f : 0.8f);
                x = hp2.hp (x, soul ? 0.28f : 0.35f);
                const float d = type == 4 ? (soul ? 0.035f + decay * 0.1f : 0.025f + decay * 0.08f)
                              : type == 5 ? (soul ? 0.12f + decay * 0.5f : 0.08f + decay * 0.4f) : 0.25f + decay * 0.9f;
                env *= expDecay (decayFast ? 0.006f : d);
                y = x * env * (type == 8 ? 1.4f : 2.0f);
                if (env < 3.0e-4f) { active = false; decayFast = false; }
                break;
            }
            case 6: case 7:  // toms
            {
                const float base = (type == 6 ? 95.0f : 165.0f) * pitch;
                const float f = base * (1.0f + 0.35f * std::exp (-tt / 0.06f));
                phase += f * dt; phase -= std::floor (phase);
                env *= expDecay (0.12f + decay * 0.5f);
                clickEnv *= expDecay (0.008f);
                y = std::sin (juce::MathConstants<float>::twoPi * phase) * env + lp1.lp (noise(), 0.3f) * clickEnv * tone * 0.5f;
                if (env < 1.0e-4f) active = false;
                break;
            }
            case 9:  // shaker: high noise with a soft attack
            {
                const float atk = std::min (1.0f, tt / 0.008f);
                env *= expDecay (0.03f + decay * 0.12f);
                float x = hp1.hp (hp2.hp (noise(), 0.6f), 0.6f);
                x = bp1.process (x, std::tan (juce::MathConstants<float>::pi * std::min (8000.0f * pitch, (float) sr * 0.42f) / (float) sr), 1.0f / (0.7f + tone));
                y = x * env * atk * 1.6f;
                if (tt > 0.01f && env < 1.0e-4f) active = false;
                break;
            }
            case srcCowbell:   // 808 cowbell: two square waves through a band-pass, fast drop then a ring
            {
                phase += 540.0f * pitch * dt; phase -= std::floor (phase);
                phase2 += 800.0f * pitch * dt; phase2 -= std::floor (phase2);
                const float x = (phase < 0.5f ? 1.0f : -1.0f) + (phase2 < 0.5f ? 1.0f : -1.0f);
                env *= expDecay (0.06f + decay * 0.35f);
                clickEnv *= expDecay (0.012f);
                const float b = bp1.process (x, std::tan (juce::MathConstants<float>::pi * std::min (2600.0f * (0.7f + tone * 0.6f) * pitch, (float) sr * 0.42f) / (float) sr), 0.9f);
                y = b * (env * 0.55f + clickEnv * 0.45f) * 0.8f;
                if (env < 2.0e-4f) active = false;
                break;
            }
            case srcCongaHi: case srcCongaLo:   // 808 / 727 congas: sine with a little pitch drop and a slap
            {
                const float base = (type == srcCongaHi ? 370.0f : 250.0f) * pitch;
                const float f = base * (1.0f + 0.12f * std::exp (-tt / 0.02f));
                phase += f * dt; phase -= std::floor (phase);
                env *= expDecay (0.1f + decay * 0.35f);
                clickEnv *= expDecay (0.005f);
                y = std::sin (juce::MathConstants<float>::twoPi * phase) * env + hp1.hp (noise(), 0.4f) * clickEnv * (0.2f + tone * 0.5f);
                if (env < 1.0e-4f) active = false;
                break;
            }
            case srcTambourine:   // jingles: a few quick bursts of bright metallic noise
            {
                float e = 0;
                for (int k = 0; k < 4; ++k) { const float tk = tt - k * 0.017f; if (tk >= 0) e += std::exp (-tk / (0.03f + decay * 0.18f)) * (k == 0 ? 1.0f : 0.45f); }
                float x = hp1.hp (hp2.hp (noise(), 0.7f), 0.7f);
                x = bp1.process (x, std::tan (juce::MathConstants<float>::pi * std::min (7500.0f * pitch * (0.8f + tone * 0.4f), (float) sr * 0.42f) / (float) sr), 0.5f) * 0.6f
                  + bp2.process (x, std::tan (juce::MathConstants<float>::pi * std::min (10500.0f * pitch, (float) sr * 0.45f) / (float) sr), 0.6f) * 0.5f;
                y = x * e * 1.6f;
                if (tt > 0.08f && e < 1.0e-4f) active = false;
                break;
            }
            case srcCrash:   // 909-style crash: dense metallic cluster + noise, long tail
            {
                static const float ratio[] { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
                float m = 0;
                for (int k = 0; k < 6; ++k) { mph[(size_t) k] += ratio[k] * 2.3f * pitch * dt; mph[(size_t) k] -= std::floor (mph[(size_t) k]); m += mph[(size_t) k] < 0.5f ? 1.0f : -1.0f; }
                float x = m / 6.0f * 0.5f + noise() * 0.5f;
                x = bp1.process (x, std::tan (juce::MathConstants<float>::pi * std::min (6500.0f * (0.7f + tone * 0.6f), (float) sr * 0.42f) / (float) sr), 0.6f);
                x = hp2.hp (x, 0.25f);
                env *= expDecay (decayFast ? 0.006f : 0.3f + decay * 0.9f);
                clickEnv *= expDecay (0.02f);
                y = x * (env * 1.3f + clickEnv * 0.8f);
                if (env < 2.0e-4f) active = false;
                break;
            }
            case srcClave:   // 808 clave: a short, high wooden ping
            {
                phase += 2500.0f * pitch * dt; phase -= std::floor (phase);
                env *= expDecay (0.018f + decay * 0.04f);
                y = std::sin (juce::MathConstants<float>::twoPi * phase) * env * 0.9f;
                if (env < 1.0e-4f) active = false;
                break;
            }
            case srcOrgan:   // house organ stab (M1-style): 16' + 8' + 4' + 2 2/3' drawbars, a fast 3rd-harmonic "percussion" and key click
            {
                int notes[5]; const int nn = chordNotes (chord, notes);
                const float root = 60.0f + tune;    // C4 + tune
                static const float mult[] { 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f };
                static const float amp[]  { 0.55f, 1.0f, 0.75f, 0.0f, 0.35f, 0.15f };
                const float percEnv = std::exp (-tt / (0.05f + tone * 0.1f));
                float x = 0;
                for (int k = 0; k < nn; ++k)
                {
                    const float f = midiHz (root + (float) notes[k]);
                    for (int h = 0; h < 6; ++h)
                    {
                        float& ph = kph[(size_t) (k * 8 + h)];
                        if (f * mult[h] > (float) sr * 0.45f) continue;
                        ph += f * mult[h] * dt; ph -= std::floor (ph);
                        const float a = h == 3 ? percEnv * (0.6f + tone * 0.8f) : amp[h] * (h >= 4 ? 0.4f + tone : 1.0f);
                        x += std::sin (juce::MathConstants<float>::twoPi * ph) * a;
                    }
                }
                x /= (float) nn * 1.8f;
                clickEnv *= expDecay (0.002f);
                x += hp1.hp (noise(), 0.5f) * clickEnv * 0.12f;
                const float atk = std::min (1.0f, tt / 0.002f);
                env *= expDecay (0.3f + decay * 3.0f);      // organ holds; Decay sets how long a hit rings if not held
                const float g = gate (dt, 0.05f + decay * 0.15f);
                y = x * atk * std::max (env, held ? 0.6f : 0.0f) * g;
                if (g < 1.0e-4f || (env < 1.0e-4f && ! held)) active = false;
                break;
            }
            case srcPiano:   // house piano stab (M1-style): bright partials that die quickly, a hammer thump, slight chorus
            {
                int notes[5]; const int nn = chordNotes (chord, notes);
                const float root = 60.0f + tune;
                float x = 0;
                for (int k = 0; k < nn; ++k)
                {
                    const float f = midiHz (root + (float) notes[k]);
                    for (int h = 0; h < 8; ++h)
                    {
                        float& ph = kph[(size_t) (k * 8 + h)];
                        const float fh = f * (float) (h + 1) * (1.0f + 0.0007f * (float) (h * h)) * (h % 2 ? 1.0015f : 1.0f);   // stiff-string stretch + detune
                        if (fh > (float) sr * 0.45f) continue;
                        ph += fh * dt; ph -= std::floor (ph);
                        const float pd = (0.6f + decay * 2.4f) / (1.0f + (float) h * (1.2f - tone * 0.6f));
                        x += std::sin (juce::MathConstants<float>::twoPi * ph) * std::exp (-tt / pd) / (1.0f + (float) h * 0.55f);
                    }
                }
                x /= (float) nn * 1.3f;
                clickEnv *= expDecay (0.006f);
                x += lp1.lp (noise(), 0.25f) * clickEnv * 0.35f;
                const float g = gate (dt, 0.12f + decay * 0.2f);
                y = x * g * std::min (1.0f, tt / 0.001f);
                if (g < 1.0e-4f || tt > 1.0f + decay * 6.0f) active = false;
                break;
            }
            case srcStrings:   // string machine pad: seven detuned saws per note, slow attack, soft top
            {
                int notes[5]; const int nn = std::min (4, chordNotes (chord, notes));
                const float root = 60.0f + tune;
                static const float det[] { -0.011f, -0.006f, -0.002f, 0.0f, 0.003f, 0.007f, 0.012f };
                float x = 0;
                for (int k = 0; k < nn; ++k)
                {
                    const float f = midiHz (root + (float) notes[k]);
                    for (int d = 0; d < 7; ++d)
                    {
                        float& ph = kph[(size_t) (k * 8 + d)];
                        ph += f * (1.0f + det[d]) * dt; ph -= std::floor (ph);
                        x += 2.0f * ph - 1.0f;
                    }
                }
                x /= (float) nn * 5.0f;
                const float a = 1.0f - std::exp (-tt / (0.06f + decay * 0.25f));
                x = lp1.lp (x, 0.08f + tone * 0.35f);
                x = hp1.hp (x, 0.01f);
                env *= expDecay (1.5f + decay * 6.0f);
                const float g = gate (dt, 0.25f + decay * 0.8f);
                y = x * a * std::max (env, held ? 0.7f : 0.0f) * g * 1.6f;
                if (g < 1.0e-4f || (env < 1.0e-4f && ! held)) active = false;
                break;
            }
            case srcAcidBass:   // 303-style: saw into a squelchy 4-pole low-pass, envelope on the cutoff
            {
                const float f = midiHz (36.0f + tune);           // C2 + tune
                phase += f * dt; phase -= std::floor (phase);
                const float saw = 2.0f * phase - 1.0f;
                const float fEnv = std::exp (-tt / (0.05f + decay * 0.4f));
                const float cutoff = std::min ((float) sr * 0.4f, 120.0f + (200.0f + tone * 2800.0f) * (0.25f + fEnv * vel));
                const float gC = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * cutoff / (float) sr);
                const float res = 3.2f;
                float in = std::tanh (saw - res * lad[3]);
                for (auto& z : lad) { z += gC * (in - z); in = z; }
                env *= expDecay (0.15f + decay * 0.9f);
                const float g = gate (dt, 0.02f);
                y = std::tanh (lad[3] * 2.2f) * std::max (env, held ? 0.5f : 0.0f) * g * 0.9f;
                if (g < 1.0e-4f || (env < 1.0e-4f && ! held)) active = false;
                break;
            }
            case srcSubBass:   // 808 sub: sine with a little drop, gently driven
            {
                const float f = midiHz (36.0f + tune) * (1.0f + 0.25f * std::exp (-tt / 0.012f));
                phase += f * dt; phase -= std::floor (phase);
                env *= expDecay (0.25f + decay * 1.8f);
                const float g = gate (dt, 0.04f);
                const float x = std::sin (juce::MathConstants<float>::twoPi * phase);
                y = std::tanh (x * (1.0f + tone * 2.0f)) / std::tanh (1.0f + tone * 2.0f) * env * g * std::min (1.0f, tt / 0.002f);
                if (g < 1.0e-4f || env < 1.0e-4f) active = false;
                break;
            }
            case srcSample:   // your sample: resampled for the tune, Decay shortens it, Tone is a low-pass
            {
                if (sample == nullptr || sample->audio.getNumSamples() == 0) { active = false; break; }
                const int len = sample->audio.getNumSamples();
                const double ratio = sample->rate / sr * std::pow (2.0, tune / 12.0);
                const int i0 = (int) spos; const float fr = (float) (spos - i0);
                if (i0 + 1 >= len) { active = false; break; }
                const float* L = sample->audio.getReadPointer (0); const float* R = sample->audio.getReadPointer (1);
                float l, r;
                if (crunch == 2) { l = L[i0]; r = R[i0]; }      // SP-1200: drop-sample pitching, no interpolation
                else { l = L[i0] + (L[i0 + 1] - L[i0]) * fr; r = R[i0] + (R[i0 + 1] - R[i0]) * fr; }
                spos += ratio;
                if (crunch > 0) sampler (l, r);
                // Decay < 100% fades the sample out early; held pads stop on release when Decay is low
                const float maxT = decay >= 0.99f ? 1.0e9f : 0.02f + decay * decay * 4.0f;
                const float e = tt < maxT ? 1.0f : std::exp (-(tt - maxT) / 0.03f);
                const float a = tone >= 0.99f ? 1.0f : 0.02f + tone * tone * 0.98f;
                const float m = (l + r) * 0.5f;
                y = lp1.lp (m, a) * e;
                sideR = (r - l) * 0.5f * e;      // keep the stereo width
                if (e < 1.0e-4f) active = false;
                break;
            }
            // ------------------------------------------------------------------ soulful house
            case srcRhodes:   // electric piano: FM tine (1:1) with a bell partial, bark when hit hard, stereo tremolo
            {
                int notes[5]; const int nn = chordNotes (chord, notes);
                const float root = 60.0f + tune;
                const float bodyT = 0.9f + decay * 4.0f;
                const float idx = (0.5f + tone * 2.0f) * (0.4f + 0.6f * vel) * std::exp (-tt / 0.2f) + 0.2f + tone * 0.25f;
                const float bellE = std::exp (-tt / (0.02f + tone * 0.04f)) * (0.12f + 0.3f * vel * (0.4f + tone));
                float x = 0;
                for (int k = 0; k < nn; ++k)
                {
                    const float n = root + (float) notes[k], f = midiHz (n);
                    float* ph = &kph[(size_t) (k * 8)];
                    wrap (ph[1], f * dt); wrap (ph[0], f * dt);
                    const float body = std::sin (twoPi * ph[0] + std::sin (twoPi * ph[1]) * idx);
                    float bell = 0;
                    if (f * 7.0f < (float) sr * 0.45f) bell = std::sin (twoPi * wrap (ph[2], f * 7.0f * dt)) * bellE;
                    const float nd = bodyT * std::pow (2.0f, -(n - 60.0f) / 24.0f);     // higher notes die sooner
                    x += (body + bell) * std::exp (-tt / nd);
                }
                x /= (float) nn * 1.15f;
                const float bark = 1.0f + tone * vel;
                x = std::tanh (x * bark) / std::tanh (bark);
                wrap (phase2, 4.6f * dt);
                const float g = gate (dt, 0.12f + decay * 0.25f);
                y = x * g * std::min (1.0f, tt / 0.002f) * 0.95f;
                sideR = y * std::sin (twoPi * phase2) * 0.35f;
                if (g < 1.0e-4f || tt > 0.5f + bodyT * 6.0f) active = false;
                break;
            }
            case srcSoulPiano:   // warm acoustic piano chords: stretched partials, two-stage decay, string beating, hammer
            {
                int notes[5]; const int nn = chordNotes (chord, notes);
                const float root = 60.0f + tune;
                float x = 0;
                for (int k = 0; k < nn; ++k)
                {
                    const float f = midiHz (root + (float) notes[k]);
                    for (int h = 0; h < 8; ++h)
                    {
                        const float fh = f * (float) (h + 1) * (1.0f + 0.0004f * (float) (h * h));
                        if (fh > (float) sr * 0.45f) continue;
                        const float ph = wrap (kph[(size_t) (k * 8 + h)], fh * dt);
                        const float bright = h < 2 ? 1.0f : (0.35f + tone * 0.6f) * (0.5f + 0.5f * vel);
                        const float pd = (1.4f + decay * 5.0f) / (1.0f + (float) h * 0.55f);
                        const float e = 0.55f * std::exp (-tt / (pd * 0.18f)) + 0.45f * std::exp (-tt / pd);
                        const float beat = 1.0f + 0.12f * std::sin (twoPi * (0.6f + 0.35f * (float) h) * tt);
                        x += std::sin (twoPi * ph) * e * beat * bright / (1.0f + (float) h * 0.75f);
                    }
                }
                x /= (float) nn * 1.25f;
                clickEnv *= expDecay (0.007f);
                x += lp1.lp (noise(), 0.18f) * clickEnv * (0.15f + 0.3f * vel);
                const float g = gate (dt, 0.18f + decay * 0.3f);
                y = x * g * std::min (1.0f, tt / 0.0015f);
                if (g < 1.0e-4f || tt > 2.0f + decay * 10.0f) active = false;
                break;
            }
            case srcGospelOrgan:   // tonewheel organ (gospel registration), 3rd-harmonic percussion, key click, Leslie
            {
                int notes[5]; const int nn = chordNotes (chord, notes);
                const float root = 60.0f + tune;
                static const float mult[] { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f };
                static const float amp[]  { 1.0f, 0.95f, 0.75f, 0.7f, 0.45f, 0.5f, 0.22f, 0.3f };
                wrap (phase2, 6.4f * dt);                           // Leslie on fast
                const float lfo = std::sin (twoPi * phase2), vib = 1.0f + 0.0022f * lfo;
                const float percEnv = std::exp (-tt / 0.12f);
                float x = 0;
                for (int k = 0; k < nn; ++k)
                {
                    const float f = midiHz (root + (float) notes[k]);
                    for (int h = 0; h < 8; ++h)
                    {
                        if (f * mult[h] > (float) sr * 0.45f) continue;
                        const float ph = wrap (kph[(size_t) (k * 8 + h)], f * mult[h] * vib * dt);
                        float a = amp[h] * (h >= 4 ? 0.35f + tone * 0.9f : 1.0f);
                        if (h == 4) a += percEnv * 0.8f;
                        x += std::sin (twoPi * ph) * a;
                    }
                }
                x /= (float) nn * 2.6f;
                clickEnv *= expDecay (0.003f);
                x += hp1.hp (noise(), 0.5f) * clickEnv * 0.14f;
                x = std::tanh (x * 1.8f) / std::tanh (1.8f);
                env *= expDecay (0.4f + decay * 3.0f);
                const float g = gate (dt, 0.06f + decay * 0.15f);
                y = x * (0.85f + 0.15f * lfo) * std::min (1.0f, tt / 0.003f) * std::max (env, held ? 0.7f : 0.0f) * g * 0.95f;
                sideR = y * 0.45f * std::cos (twoPi * phase2);
                if (g < 1.0e-4f || (env < 1.0e-4f && ! held)) active = false;
                break;
            }
            case srcSoulPad:   // poly synth pad: two detuned saws + a slowly moving pulse + sub, warm filter, chorus
            {
                int notes[5]; const int nn = std::min (4, chordNotes (chord, notes));
                const float root = 60.0f + tune;
                const float pw = 0.5f + 0.32f * std::sin (twoPi * 0.55f * tt);
                float x = 0;
                for (int k = 0; k < nn; ++k)
                {
                    const float f = midiHz (root + (float) notes[k]);
                    float* ph = &kph[(size_t) (k * 8)];
                    const float s1 = 2.0f * wrap (ph[0], f * 0.996f * dt) - 1.0f;
                    const float s2 = 2.0f * wrap (ph[1], f * 1.0045f * dt) - 1.0f;
                    const float pu = (wrap (ph[2], f * dt) < pw ? 1.0f : -1.0f) - (2.0f * pw - 1.0f);   // minus its DC, which moves with the pulse width
                    const float sub = std::sin (twoPi * wrap (ph[3], f * 0.5f * dt));
                    x += (s1 + s2) * 0.5f + pu * 0.4f + sub * 0.25f;
                }
                x /= (float) nn * 1.7f;
                const float opening = 1.0f - std::exp (-tt / 0.8f);
                const float cutoff = std::min ((float) sr * 0.4f, 350.0f + (500.0f + tone * 3200.0f) * (0.55f + 0.45f * opening));
                const float gC = 1.0f - std::exp (-twoPi * cutoff / (float) sr);
                lad[0] += gC * (x - lad[0]); lad[1] += gC * (lad[0] - lad[1]);
                const float a = 1.0f - std::exp (-tt / (0.12f + decay * 0.5f));
                env *= expDecay (3.0f + decay * 8.0f);
                const float g = gate (dt, 0.4f + decay * 1.2f);
                wrap (phase2, 0.45f * dt);
                y = hp1.hp (lad[1], 0.002f) * a * std::max (env, held ? 0.75f : 0.0f) * g * 1.5f;
                sideR = y * 0.3f * std::sin (twoPi * phase2);
                if (g < 1.0e-4f || (env < 1.0e-4f && ! held)) active = false;
                break;
            }
            case srcVocal:   // "aah" choir pad: glottal pulses through three formants (Tone goes from "ooh" to "aah"), delayed vibrato
            {
                int notes[5]; const int nn = std::min (4, chordNotes (chord, notes));
                const float root = 60.0f + tune;
                const float vibDepth = 0.0045f * std::min (1.0f, tt / 0.45f);
                float x = 0;
                for (int k = 0; k < nn; ++k)
                {
                    const float f = midiHz (root + (float) notes[k]) * (1.0f + vibDepth * std::sin (twoPi * (5.2f + 0.3f * (float) k) * tt + (float) k));
                    const float ph = wrap (kph[(size_t) (k * 8)], f * dt);
                    const float pulse = ph < 0.42f ? std::pow (std::sin (juce::MathConstants<float>::pi * ph / 0.42f), 2.0f) : 0.0f;
                    x += pulse - 0.21f;
                }
                x = x / (float) nn + noise() * 0.035f;
                const float F1 = 430.0f + tone * 370.0f, F2 = 880.0f + tone * 330.0f, F3 = 2650.0f;
                const float v = bp1.process (x, bpG (F1), 90.0f / F1) * 1.0f + bp2.process (x, bpG (F2), 120.0f / F2) * 0.75f + bp3.process (x, bpG (F3), 170.0f / F3) * 0.4f;
                const float a = 1.0f - std::exp (-tt / (0.06f + decay * 0.3f));
                env *= expDecay (2.0f + decay * 8.0f);
                const float g = gate (dt, 0.2f + decay * 0.6f);
                wrap (phase2, 0.3f * dt);
                y = v * a * std::max (env, held ? 0.8f : 0.0f) * g * 2.6f;
                sideR = y * 0.2f * std::sin (twoPi * phase2);
                if (g < 1.0e-4f || (env < 1.0e-4f && ! held)) active = false;
                break;
            }
            case srcSoulBass:   // round finger / synth bass: saw + square into a gentle 4-pole low-pass with a pluck
            {
                const float f = midiHz (36.0f + tune);
                const float ph = wrap (phase, f * dt);
                const float osc = (2.0f * ph - 1.0f) * 0.55f + (ph < 0.5f ? 0.45f : -0.45f);
                const float fEnv = std::exp (-tt / (0.07f + decay * 0.3f));
                const float cutoff = std::min ((float) sr * 0.4f, 160.0f + (260.0f + tone * 1500.0f) * (0.3f + 0.7f * fEnv * vel));
                const float gC = 1.0f - std::exp (-twoPi * cutoff / (float) sr);
                float in = osc - 0.7f * lad[3];
                for (auto& z : lad) { z += gC * (in - z); in = z; }
                env *= expDecay (0.6f + decay * 2.5f);
                const float g = gate (dt, 0.03f);
                y = std::tanh (lad[3] * 2.6f) * std::max (env, held ? 0.55f : 0.0f) * g * std::min (1.0f, tt / 0.003f) * 1.15f;
                if (g < 1.0e-4f || (env < 1.0e-4f && ! held)) active = false;
                break;
            }
            case srcSnap:   // finger snap: a tight, bright burst with a skin "pop" under it
            {
                const float e = tt < 0.0015f ? tt / 0.0015f : std::exp (-(tt - 0.0015f) / (0.016f + decay * 0.05f));
                const float nz = noise();
                const float x = bp1.process (nz, bpG (2400.0f * pitch * (0.8f + tone * 0.4f)), 0.32f) + bp2.process (nz, bpG (1150.0f * pitch), 0.5f) * 0.35f;
                clickEnv *= expDecay (0.0009f);
                y = (x * e + hp1.hp (noise(), 0.5f) * clickEnv * 0.4f) * 2.4f;
                if (tt > 0.01f && e < 1.0e-4f) active = false;
                break;
            }
            case srcBongoHi: case srcBongoLo:   // bongos: short tuned skin with a second mode and a slap
            {
                const float base = (type == srcBongoHi ? 540.0f : 395.0f) * pitch;
                const float f = base * (1.0f + 0.18f * std::exp (-tt / 0.012f));
                wrap (phase, f * dt); wrap (phase2, f * 1.52f * dt);
                env *= expDecay (0.03f + decay * 0.1f);
                clickEnv *= expDecay (0.005f);
                const float mode2 = std::exp (-tt / 0.018f);
                const float slap = bp1.process (noise(), bpG (3200.0f * (0.8f + tone * 0.4f)), 0.6f) * clickEnv * (0.3f + tone * 0.7f);
                y = (std::sin (twoPi * phase) + std::sin (twoPi * phase2) * mode2 * 0.35f) * env * 0.72f + slap * 1.2f;
                if (env < 1.0e-4f) active = false;
                break;
            }
            case srcSoulClap:   // 2000s layered clap: four hand claps, a snare body under it and a short room
            {
                static const float at[] { 0.0f, 0.0085f, 0.0185f, 0.0275f };
                float e = 0;
                for (int k = 0; k < 4; ++k) { const float tk = tt - at[k]; if (tk >= 0 && tk < 0.013f) e = std::max (e, std::exp (-tk / 0.003f) * (k == 3 ? 1.0f : 0.8f)); }
                const float tail = tt >= 0.03f ? std::exp (-(tt - 0.03f) / (0.05f + decay * 0.2f)) : 0.0f;
                const float nz = noise();
                const float clap = bp1.process (nz, bpG (1300.0f * pitch * (0.8f + tone * 0.4f)), 0.45f);
                const float room = bp2.process (nz, bpG (2500.0f * pitch), 0.9f);
                wrap (phase, 200.0f * pitch * dt);
                env *= expDecay (0.05f + decay * 0.05f);
                y = clap * std::max (e, tail * 0.55f) * 2.0f + room * tail * 0.3f + std::sin (twoPi * phase) * env * 0.3f;
                if (tt > 0.04f && tail < 1.0e-4f && env < 1.0e-4f) active = false;
                break;
            }
            default: break;
        }
        t += dt;
        if (fading) { fade -= dt / 0.003f; if (fade <= 0.0f) { active = false; fade = 0.0f; } y *= std::max (0.0f, fade); sideR *= std::max (0.0f, fade); }
        return y * vel;
    }
};
} // namespace vdr
