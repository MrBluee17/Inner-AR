#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

struct ModelSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

// Synthesised instrument voice (no recordings): plucked strings, drums, bowed and wind.
class ModelVoice : public juce::SynthesiserVoice
{
public:
    ModelVoice (int t, std::atomic<float>* b, std::atomic<float>* r) : type (t), bright (b), reson (r) {}
    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<ModelSound*> (s) != nullptr; }

    void startNote (int note, float vel, juce::SynthesiserSound*, int wheel) override
    {
        sr = getSampleRate(); n = note; level = vel; age = 0; env = 0; rel = 1; held = true;
        lp = 0; pos = 0; vib = 0;
        std::fill (std::begin (phase), std::end (phase), 0.0);
        freq = juce::MidiMessage::getMidiNoteInHertz (note);
        pitchWheelMoved (wheel);
        if (plucked())
        {
            const int len = juce::jlimit (2, size - 2, (int) (sr / freq));
            std::fill (std::begin (line), std::end (line), 0.0f);
            float s = 0;
            const float soft = 0.25f + 0.7f * bright->load() * vel;
            for (int i = 0; i < len; ++i)
            {
                s += soft * (rng.nextFloat() * 2 - 1 - s);
                line[i] = s;
            }
            for (int i = len - 1; i >= len / 7 && len > 7; --i) // pick position
                line[i] -= 0.7f * line[i - len / 7];
            pos = len;
        }
    }
    void stopNote (float, bool tail) override { held = false; if (! tail) clearCurrentNote(); }
    void pitchWheelMoved (int w) override { bend = std::pow (2.0, (w - 8192) / 8192.0 * 2.0 / 12.0); }
    void controllerMoved (int cc, int v) override { if (cc == 1) mod = v / 127.0f; }

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! isVoiceActive()) return;
        for (int i = 0; i < num; ++i)
        {
            const float t = (float) (age++ / sr);
            float y = plucked() ? pluck() : drum() ? hit (t) : blow (t);
            if (! held && ! drum()) rel *= (float) std::exp (-1.0 / (sr * (plucked() ? 0.35 : 0.08)));
            y *= rel * level * 0.35f;
            for (int c = 0; c < out.getNumChannels(); ++c)
                out.addSample (c, start + i, y);
            const bool done = rel < 0.001f || (drum() && t > 2.0f) || (plucked() && t > 12.0f);
            if (done) { clearCurrentNote(); break; }
        }
    }

private:
    bool plucked() const { return type <= 2 || type == 4; }
    bool drum() const { return type == 5 || type == 6; }

    float pluck()
    {
        vib += 5.0 / sr;
        const double f = freq * bend * (1.0 + mod * 0.015 * std::sin (vib * 6.2831853));
        const double len = juce::jlimit (2.0, (double) size - 2, sr / f - 0.5);
        double rd = pos - len;
        while (rd < 0) rd += size;
        const int a = (int) rd;
        const float frac = (float) (rd - a);
        const float x = line[a % size] * (1 - frac) + line[(a + 1) % size] * frac;
        const float damp = 0.5f + 0.45f * bright->load();
        lp = damp * x + (1 - damp) * lp;
        const float seconds = (type == 1 ? 9.0f : type == 4 ? 2.5f : 5.0f) * (0.4f + reson->load());
        line[pos % size] = lp * (float) std::pow (0.001, 1.0 / (f * seconds));
        pos = (pos + 1) % size;
        const float buzz = type == 0 ? 1.4f : type == 1 ? 0.9f : 0.0f; // jawari bridge
        return std::tanh (x + buzz * x * std::abs (x) * 2.0f) * 1.3f;
    }

    float hit (float t)
    {
        const bool low = n < 60;
        const int stroke = n % 3; // open, muted, ringing
        double f = (low ? (type == 6 ? 65.0 : 85.0) : freq) * bend;
        if (low) f *= 1.0 + 0.35 * (1.0 - std::exp (-t * 12.0f));
        const float decay = (stroke == 1 ? 0.09f : stroke == 2 ? 0.7f : 0.35f) * (0.5f + reson->load()) * (low ? 1.5f : 1.0f);
        static const float ratio[4] = { 1.0f, 2.0f, 3.01f, 4.02f };
        static const float amp[4] = { 1.0f, 0.55f, 0.35f, 0.2f };
        float y = 0;
        for (int k = 0; k < 4; ++k)
        {
            phase[k] += f * ratio[k] / sr;
            y += amp[k] * (low && k > 0 ? 0.3f : 1.0f) * std::sin ((float) (phase[k] * 6.283185307)) * std::exp (-t * (1 + k * 0.6f) / decay);
        }
        lp += 0.3f * (rng.nextFloat() * 2 - 1 - lp);
        return y + lp * std::exp (-t * 90.0f) * (0.5f + 2.0f * bright->load());
    }

    float blow (float t)
    {
        const float attack = type == 3 ? 0.12f : type == 7 ? 0.07f : 0.035f;
        env = juce::jmin (1.0f, t / attack);
        vib += (type == 8 ? 6.0 : 5.0) / sr;
        const float depth = (0.004f + 0.02f * mod) * juce::jlimit (0.0f, 1.0f, (t - 0.25f) * 2.0f);
        const double f = freq * bend * (1.0 + depth * std::sin (vib * 6.2831853));
        float y = 0, norm = 0;
        for (int k = 1; k <= 14 && f * k < sr * 0.45; ++k)
        {
            float a = 1.0f / k;
            if (type == 7) a = k == 1 ? 1.0f : 0.3f / (k * k) * 2.0f;
            if (type == 8) a = (float) (0.25 / std::sqrt ((double) k) + std::exp (-std::pow ((f * k - 1600.0) / 700.0, 2.0)));
            if (k > 2) a *= 0.3f + 1.4f * bright->load();
            phase[k] += f * k / sr;
            phase[k] -= std::floor (phase[k]);
            y += a * std::sin ((float) (phase[k] * 6.283185307));
            norm += a;
        }
        lp += 0.25f * (rng.nextFloat() * 2 - 1 - lp);
        const float air = type == 7 ? 0.18f : type == 3 ? 0.04f : 0.05f;
        return env * (y / juce::jmax (1.0f, norm * 0.6f) + air * lp);
    }

    static constexpr int size = 8192;
    float line[size] {};
    int type, n = 60, pos = 0;
    std::atomic<float>* bright;
    std::atomic<float>* reson;
    juce::Random rng;
    double sr = 44100, freq = 440, bend = 1, vib = 0, phase[16] {};
    long age = 0;
    float level = 0, env = 0, rel = 1, lp = 0, mod = 0;
    bool held = false;
};
