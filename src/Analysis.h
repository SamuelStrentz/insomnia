#pragma once

#include "Common.h"
#include "Session.h"

//==============================================================================
/** Mesures d'une piste (ou du master), tirées de l'analyse de Tracktion. */
struct TrackMeasures
{
    juce::String name;
    juce::Colour colour;
    bool isMaster = false;
    bool valid = false;
    juce::String error;

    float lufs = -100.0f, maxShortTerm = -100.0f, truePeak = -100.0f, peak = -100.0f,
          plr = 0.0f, lra = 0.0f, noiseFloor = -100.0f, correlation = 1.0f;
    bool hasLufs = false, hasPlr = false, hasLra = false, hasStereo = false;
    juce::int64 clipped = 0;
    int lowPct = 0, midPct = 0, highPct = 0;

    static constexpr int numBands = 8;
    float bandDb[numBands] {};   // niveau moyen par bande (sub → air)

    juce::var raw;               // résultat complet, gardé pour le futur assistant
};

/** Analyse le projet : rend chaque piste audio puis le master, et les mesure. */
namespace Analysis
{
    inline const char* bandNames[TrackMeasures::numBands] = { "Sub", "Graves", "Bas-méd.", "Médiums",
                                                               "Haut-méd.", "Présence", "Aigus", "Air" };
    inline const char* bandRanges[TrackMeasures::numBands] = { "20-60 Hz", "60-150 Hz", "150-400 Hz", "400 Hz-1 kHz",
                                                                "1-2,5 kHz", "2,5-5 kHz", "5-10 kHz", "10-20 kHz" };

    /** Rend une piste (ou tout le mix si track == nullptr) dans un fichier temporaire. */
    juce::File renderForAnalysis (te::Edit&, te::Track* track, te::TimeRange, const juce::File& dest);

    /** Lit le fichier et remplit les mesures (à appeler hors du thread de l'interface). */
    void measureFile (te::Engine&, const juce::File&, TrackMeasures&);

    /** Repères en français, calculés par des règles simples (pas d'IA). */
    juce::StringArray observations (const std::vector<TrackMeasures>&);
}

//==============================================================================
class MeasuresView : public juce::Component, public juce::SettableTooltipClient
{
public:
    MeasuresView();

    void setResults (std::vector<TrackMeasures>, juce::String rangeText);
    void setBusy (const juce::String& message);
    std::function<void()> onRefresh;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Body : public juce::Component, public juce::TooltipClient
    {
        MeasuresView& owner;
        explicit Body (MeasuresView& o) : owner (o) {}
        void paint (juce::Graphics&) override;
        juce::String getTooltip() override;
        int heightNeeded() const;
    };

    std::vector<TrackMeasures> results;
    juce::StringArray notes;
    juce::String rangeText, busyText;
    juce::TextButton refreshButton { juce::String::fromUTF8 ("Relancer l'analyse") };
    juce::Viewport viewport;
    Body body { *this };

    friend struct Body;
};

//==============================================================================
class MeasuresWindow : public juce::DocumentWindow
{
public:
    MeasuresWindow();
    void closeButtonPressed() override { setVisible (false); }
    bool keyPressed (const juce::KeyPress& k) override { return globalKeyHandler != nullptr && globalKeyHandler (k); }
    MeasuresView& getView() { return view; }

private:
    MeasuresView view;
};
