#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

struct ModelSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

// Lightweight physical-model inspired voices. These are synthesized models,
// not multisamples; each family has its own excitation and harmonic envelope.
class ModelVoice : public juce::SynthesiserVoice
{
public:
    ModelVoice (int instrument, std::atomic<float>* brightness, std::atomic<float>* resonance,
                std::atomic<float>* articulation)
        : type (instrument), bright (brightness), reson (resonance), art (articulation) {}

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<ModelSound*> (s) != nullptr; }

    void startNote (int note, float velocity, juce::SynthesiserSound*, int wheel) override
    {
        sr = getSampleRate(); n = note; level = velocity; age = 0; env = 0; rel = 1; held = true;
        lp = 0; pos = 0; vib = 0; bowNoise = 0; baseFreq = targetFreq = juce::MidiMessage::getMidiNoteInHertz (note);
        std::fill (std::begin (phase), std::end (phase), 0.0);
        pitchWheelMoved (wheel);
        const int mode = articulation();
        if (isString()) initialisePluck (mode);
    }

    void stopNote (float, bool tail) override
    {
        held = false;
        if (! tail) clearCurrentNote();
    }
    void pitchWheelMoved (int w) override { bend = std::pow (2.0, (w - 8192) / 8192.0 * 2.0 / 12.0); }
    void controllerMoved (int cc, int v) override { if (cc == 1) mod = v / 127.0f; }

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! isVoiceActive()) return;
        for (int i = 0; i < num; ++i)
        {
            const float t = (float) (age++ / sr);
            const int mode = articulation();
            float y = 0.0f;
            if (type == 5 || type == 6) y = drum (t);
            else if (type == 3) y = bowed (t, mode);
            else if (type == 8) y = vocal (t, mode);
            else if (type == 7) y = wind (t, mode);
            else y = string (t, mode);

            if (! held)
                rel *= (float) std::exp (-1.0 / (sr * releaseSeconds()));
            y *= rel * level * 0.42f;
            for (int c = 0; c < out.getNumChannels(); ++c)
                out.addSample (c, start + i, y * (c == 0 ? 1.0f : 0.985f));

            if (rel < 0.0008f || ((type == 5 || type == 6) && t > 2.4f)
                || (isString() && t > (type == 1 ? 30.0f : 14.0f)))
            { clearCurrentNote(); break; }
        }
    }

private:
    int articulation() const { return juce::jlimit (0, 3, juce::roundToInt (art->load())); }
    bool isString() const { return type <= 2 || type == 4; }
    float releaseSeconds() const { return type == 3 ? 0.7f : (type == 7 || type == 8 ? 0.12f : 0.45f); }

    void initialisePluck (int mode)
    {
        const int len = juce::jlimit (2, size - 2, (int) (sr / targetFreq));
        std::fill (std::begin (line), std::end (line), 0.0f);
        float previous = 0.0f;
        for (int i = 0; i < len; ++i)
        {
            const float noise = rng.nextFloat() * 2.0f - 1.0f;
            previous = 0.5f * (noise + previous) * (0.35f + 0.65f * bright->load());
            line[i] = previous;
        }
        // Sitar chikari: sharper, shorter excitation; Swarmandal: bright string cascade.
        if (type == 0 && mode == 2)
            for (int i = 0; i < len; ++i) line[i] *= (i % 3 == 0 ? 1.0f : 0.28f);
        if (type == 2)
            for (int i = 0; i < len; ++i) line[i] *= 0.65f + 0.35f * std::sin (i * 0.19f);
        pos = len;
    }

    float string (float t, int mode)
    {
        const float f = (float) (targetFreq * bend);
        if (type == 1 || (type == 0 && mode == 1)) // Tambura / Sitar drone: sustained, softly beating harmonics.
        {
            const float attack = juce::jmin (1.0f, t * 3.0f);
            const float beat = 1.0f + 0.018f * std::sin (6.2831853f * 0.7f * t);
            float y = 0.0f;
            for (int k = 1; k <= 6; ++k)
            {
                const float a = 1.0f / (float) k;
                phase[k] += f * k * beat / sr;
                phase[k] -= std::floor (phase[k]);
                y += a * std::sin ((float) (phase[k] * 6.283185307));
            }
            return attack * y * 0.30f;
        }
        if ((type == 0 || type == 4) && mode == 3) // Meend: glide up into the played pitch.
        {
            const double glide = 1.0 - 0.035 * std::exp (-t * 10.0);
            targetFreq = baseFreq * glide;
        }
        if (type == 4) // Sarod has a bright metallic attack and a quicker decay.
        {
            const float x = pluckSample (f);
            phase[2] += f * 2.01 / sr; phase[2] -= std::floor (phase[2]);
            const float metallic = 0.20f * std::sin ((float) (phase[2] * 6.2831853));
            return std::tanh (x * 1.4f) + metallic * std::exp (-t * 5.0f);
        }
        if (type == 0 && mode == 2) // Chikari strings add a bright octave shimmer.
            return pluckSample (f) + 0.22f * pluckSample (f * 2.0f);
        return pluckSample (f);
    }

    float pluckSample (float f)
    {
        const double len = juce::jlimit (2.0, (double) size - 2.0, sr / juce::jmax (20.0f, f) - 0.5);
        double read = pos - len;
        while (read < 0) read += size;
        const int a = (int) read;
        const float frac = (float) (read - a);
        const float x = line[a % size] * (1.0f - frac) + line[(a + 1) % size] * frac;
        const float damping = 0.48f + 0.49f * bright->load();
        lp = damping * x + (1.0f - damping) * lp;
        float seconds = type == 1 ? 12.0f : type == 2 ? 1.8f : type == 4 ? 2.1f : 4.8f;
        if (type == 0 && articulation() == 2) seconds = 0.75f;
        line[pos % size] = lp * (float) std::pow (0.001, 1.0 / (juce::jmax (20.0f, f) * seconds));
        pos = (pos + 1) % size;
        const float jawari = type == 0 ? 0.75f : type == 1 ? 0.18f : 0.0f;
        return std::tanh (x + jawari * x * std::abs (x) * 2.0f) * (type == 2 ? 0.8f : 1.15f);
    }

    float bowed (float t, int mode)
    {
        // Dilruba: bow friction noise excites a harmonic string; sustain follows the key.
        const float attack = mode == 1 ? 0.025f : 0.16f;
        env = juce::jmin (1.0f, t / attack);
        vib += (4.8f + mod * 3.0f) / sr;
        const float f = (float) (targetFreq * bend * (1.0 + (0.002 + 0.012 * mod) * std::sin (vib * 6.2831853)));
        bowNoise += 0.08f * (rng.nextFloat() * 2.0f - 1.0f - bowNoise);
        float y = 0.0f;
        for (int k = 1; k <= 9; ++k)
        {
            phase[k] += f * k / sr; phase[k] -= std::floor (phase[k]);
            y += std::sin ((float) (phase[k] * 6.2831853)) / (float) std::pow ((double) k, 1.25);
        }
        return env * (0.78f * y + bowNoise * (0.10f + 0.2f * bright->load()));
    }

    float wind (float t, int mode)
    {
        const float attack = type == 7 ? 0.09f : 0.045f;
        env = juce::jmin (1.0f, t / (mode == 1 ? attack * 0.45f : attack));
        vib += (type == 8 ? 5.6 : 4.7) / sr;
        const float depth = (0.0015f + 0.018f * mod + (mode == 3 ? 0.012f : 0.0f))
                            * juce::jlimit (0.0f, 1.0f, (t - 0.18f) * 2.2f);
        const float f = (float) (targetFreq * bend * (1.0 + depth * std::sin (vib * 6.2831853)));
        float y = 0.0f, norm = 0.0f;
        for (int k = 1; k <= 16 && f * k < sr * 0.45f; ++k)
        {
            float a = type == 7 ? (k == 1 ? 1.0f : 0.22f / (k * k))
                                : (0.32f / std::sqrt ((float) k) + std::exp (-std::pow ((f * k - 1700.0f) / 760.0f, 2.0f)));
            if (mode == 2) a *= (k % 2 == 0 ? 0.55f : 1.0f);
            phase[k] += f * k / sr; phase[k] -= std::floor (phase[k]);
            y += a * std::sin ((float) (phase[k] * 6.2831853)); norm += a;
        }
        lp += 0.18f * (rng.nextFloat() * 2.0f - 1.0f - lp);
        const float breath = type == 7 ? 0.16f : 0.035f;
        return env * (y / juce::jmax (1.0f, norm * 0.58f) + breath * lp);
    }

    // Reed source shaped by vowel formants ("o" opening to "a"), with a scoop and a singing vibrato.
    float vocal (float t, int mode)
    {
        env = juce::jmin (1.0f, t / (mode == 1 ? 0.03f : 0.09f));
        vib += (5.4 + 0.3 * std::sin (t * 1.7f)) / sr;
        const float depth = (0.011f + 0.018f * mod + (mode == 3 ? 0.014f : 0.0f)) * juce::jlimit (0.0f, 1.0f, (t - 0.2f) * 2.0f);
        const float scoop = mode == 1 ? 1.0f : 1.0f - 0.045f * std::exp (-t * 16.0f);
        bowNoise += 0.002f * (rng.nextFloat() * 2.0f - 1.0f - bowNoise);
        const float f = (float) (targetFreq * bend) * scoop * (1.0f + depth * (float) std::sin (vib * 6.2831853) + 0.05f * bowNoise);
        const float open = 1.0f - std::exp (-t * 9.0f);
        const float f1 = 450.0f + 300.0f * open, f2 = 850.0f + 350.0f * open;
        auto peak = [] (float x, float centre, float width) { const float d = (x - centre) / width; return 1.0f / (1.0f + d * d); };
        float y = 0.0f, norm = 0.0f;
        for (int k = 1; k < 20 && f * k < sr * 0.45; ++k)
        {
            const float hz = f * k;
            const float a = (0.04f + peak (hz, f1, 110.0f) + 0.8f * peak (hz, f2, 130.0f)
                             + (0.15f + 0.4f * bright->load()) * peak (hz, 2700.0f, 220.0f)) / std::pow ((float) k, 0.45f);
            phase[k] += hz / sr; phase[k] -= std::floor (phase[k]);
            y += a * std::sin ((float) (phase[k] * 6.2831853)); norm += a * a;
        }
        lp += 0.2f * (rng.nextFloat() * 2.0f - 1.0f - lp);
        return env * (0.75f * y / std::sqrt (juce::jmax (0.2f, norm)) + 0.03f * lp);
    }

    float drum (float t)
    {
        const bool tabla = type == 5;
        const bool bass = n < 60;
        const int stroke = n % 4;
        const int mode = articulation();
        const float bendAmount = (mode == 3 && bass) ? (1.0f + 0.08f * std::exp (-t * 10.0f)) : 1.0f;
        const float base = (bass ? (tabla ? 92.0f : 66.0f) : juce::MidiMessage::getMidiNoteInHertz (n)) * bendAmount;
        const float modeDecay = mode == 1 ? 1.65f : mode == 2 ? 0.48f : mode == 3 ? 1.15f : 1.0f;
        const float decay = (stroke == 1 ? 0.075f : stroke == 2 ? 0.62f : stroke == 3 ? 0.20f : 0.34f)
                            * modeDecay * (0.55f + reson->load()) * (bass ? 1.5f : 1.0f);
        const float ratios[5] = { 1.0f, tabla ? 2.72f : 1.48f, 3.01f, 4.13f, 5.37f };
        const float amps[5] = { 1.0f, 0.48f, 0.28f, 0.16f, 0.09f };
        float y = 0.0f;
        for (int k = 0; k < 5; ++k)
        {
            phase[k] += base * ratios[k] * (1.0f + 0.025f * std::exp (-t * 16.0f)) / sr;
            y += amps[k] * std::sin ((float) (phase[k] * 6.2831853)) * std::exp (-t * (1.0f + k * 0.48f) / decay);
        }
        lp += 0.35f * (rng.nextFloat() * 2.0f - 1.0f - lp);
        const float click = lp * std::exp (-t * (tabla ? 115.0f : 75.0f)) * (0.25f + 1.8f * bright->load());
        return (y + click) * (stroke == 1 ? 0.68f : 1.0f);
    }

    static constexpr int size = 8192;
    float line[size] {};
    int type, n = 60, pos = 0;
    std::atomic<float>* bright; std::atomic<float>* reson; std::atomic<float>* art;
    juce::Random rng;
    double sr = 44100.0, baseFreq = 440.0, targetFreq = 440.0, bend = 1.0, vib = 0.0, phase[20] {};
    long age = 0;
    float level = 0.0f, env = 0.0f, rel = 1.0f, lp = 0.0f, mod = 0.0f, bowNoise = 0.0f;
    bool held = false;
};
