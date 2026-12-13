#pragma once

#include "Common.h"

//==============================================================================
/**
    Métronome d'Insomnia, placé en toute fin de chaîne master (après le vumètre,
    donc jamais compté dans les niveaux ni dans les exports).

    Il clique au temps, à la croche, en triolet ou à la double croche. Le pré-compte
    avant l'enregistrement reste géré par le moteur (clic au temps).
*/
class MetronomePlugin : public te::Plugin
{
public:
    explicit MetronomePlugin (te::PluginCreationInfo info) : te::Plugin (info)
    {
        enabled.referTo (state, "insEnabled", nullptr, false);
        gainDb.referTo (state, "insGainDb", nullptr, -6.0f);
        subdivision.referTo (state, "insSubdivision", nullptr, 1);
        accent.referTo (state, "insAccent", nullptr, true);
        recordingOnly.referTo (state, "insRecordingOnly", nullptr, false);
        syncToAudioThread();
    }

    ~MetronomePlugin() override { notifyListenersOfDeletion(); }

    static const char* getPluginName()  { return "Metronome"; }
    static inline const char* xmlTypeName = "insomniaMetronome";

    juce::String getName() const override              { return tr ("Métronome"); }
    juce::String getPluginType() override              { return xmlTypeName; }
    juce::String getShortName (int) override           { return "Click"; }
    juce::String getSelectableDescription() override   { return tr ("Métronome"); }
    BusLayout getBusses() const override               { return BusLayout::singleStereoInOut(); }
    int getNumOutputChannelsGivenInputs (int n) override { return juce::jmax (2, n); }
    bool producesAudioWhenNoAudioInput() override      { return true; }
    bool canBeAddedToClip() override                   { return false; }
    bool canBeAddedToRack() override                   { return false; }

    //==============================================================================
    // Réglages (thread message) : appeler syncToAudioThread() après modification
    juce::CachedValue<bool> enabled, accent, recordingOnly;
    juce::CachedValue<float> gainDb;
    juce::CachedValue<int> subdivision;   // 1 = noire, 2 = croche, 3 = triolet, 4 = double croche

    void syncToAudioThread()
    {
        aEnabled = enabled.get();
        aAccent = accent.get();
        aRecordingOnly = recordingOnly.get();
        aGain = juce::Decibels::decibelsToGain (juce::jlimit (-40.0f, 6.0f, gainDb.get()));
        aSubdivision = juce::jlimit (1, 4, subdivision.get());

        // Le pré-compte du moteur suit le même volume
        edit.setClickTrackVolume (juce::jlimit (0.2f, 1.0f, aGain.load()));
    }

    //==============================================================================
    void initialise (const te::PluginInitialisationInfo& info) override
    {
        sampleRate = info.sampleRate;
        voice = {};
    }

    void deinitialise() override {}

    void applyToBuffer (const te::PluginRenderContext& rc) override
    {
        if (rc.destBuffer == nullptr || rc.bufferNumSamples <= 0)
            return;

        renderVoice (rc);

        if (! aEnabled || ! rc.isPlaying || rc.isRendering || sampleRate <= 0.0)
            return;

        auto& transport = edit.getTransport();

        if (aRecordingOnly && ! transport.isRecording())
            return;

        // Pendant le pré-compte, c'est le moteur qui clique
        auto clickRange = edit.getClickTrackRange();
        if (! clickRange.isEmpty() && rc.editTime.getStart() < clickRange.getEnd())
            return;

        const auto& seq = edit.tempoSequence.getInternalSequence();
        const double sub = (double) aSubdivision.load();
        const double b0 = seq.toBeats (rc.editTime.getStart()).inBeats() * sub;
        const double b1 = seq.toBeats (rc.editTime.getEnd()).inBeats() * sub;

        for (double tick = std::ceil (b0); tick < b1; tick += 1.0)
        {
            const auto t = seq.toTime (te::BeatPosition::fromBeats (tick / sub));
            const double prop = (t - rc.editTime.getStart()).inSeconds() / juce::jmax (1.0e-9, rc.editTime.getLength().inSeconds());
            const int offset = juce::jlimit (0, rc.bufferNumSamples - 1, (int) std::floor (prop * rc.bufferNumSamples));

            const bool onBeat = std::fmod (tick, sub) < 0.001;
            bool onBar = false;

            if (onBeat)
            {
                te::tempo::Sequence::Position pos (seq);
                pos.set (t + te::TimeDuration::fromSeconds (0.0005));
                onBar = pos.getBarsBeats().getWholeBeats() == 0;
            }

            voice.frequency = (aAccent && onBar) ? 1760.0 : (onBeat ? 1175.0 : 880.0);
            voice.level = aGain * ((aAccent && onBar) ? 1.0f : (onBeat ? 0.7f : 0.4f));
            voice.phase = 0.0;
            voice.samplesLeft = (int) (sampleRate * 0.03);
            voice.length = voice.samplesLeft;
            renderVoice (rc, offset);
        }
    }

private:
    struct Voice
    {
        double frequency = 1000.0, phase = 0.0;
        float level = 0.0f;
        int samplesLeft = 0, length = 1;
    };

    Voice voice;
    double sampleRate = 0.0;
    std::atomic<bool> aEnabled { false }, aAccent { true }, aRecordingOnly { false };
    std::atomic<float> aGain { 0.5f };
    std::atomic<int> aSubdivision { 1 };

    /** Joue le « bip » en cours (sinus avec décroissance rapide) à partir de 'from'. */
    void renderVoice (const te::PluginRenderContext& rc, int from = 0)
    {
        if (voice.samplesLeft <= 0)
            return;

        auto& buf = *rc.destBuffer;
        const double inc = juce::MathConstants<double>::twoPi * voice.frequency / sampleRate;

        for (int i = from; i < rc.bufferNumSamples && voice.samplesLeft > 0; ++i, --voice.samplesLeft)
        {
            const float env = (float) voice.samplesLeft / (float) voice.length;
            const float s = (float) std::sin (voice.phase) * voice.level * env * env;
            voice.phase += inc;

            for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                buf.addSample (ch, rc.bufferStartSample + i, s);
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MetronomePlugin)
};

namespace Helpers
{
    inline MetronomePlugin* getMetronome (te::Edit& edit)
    {
        return edit.getMasterPluginList().findFirstPluginOfType<MetronomePlugin>();
    }
}
