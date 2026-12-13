#pragma once

#include "Session.h"

//==============================================================================
/**
    Suivi de justesse (topline) : un plugin de piste qui laisse passer le son,
    détecte la hauteur de la voix (algorithme YIN) et trace la courbe sur un
    piano roll, en direct pendant la lecture / l'enregistrement, ou en analysant
    les prises déjà enregistrées de la piste.

    Pour le suivi en direct pendant qu'on chante, l'écoute de l'entrée (casque)
    doit être active sur la piste : sinon le micro ne traverse pas les effets.
*/
class PitchTrackerPlugin : public te::Plugin, private juce::Timer
{
public:
    explicit PitchTrackerPlugin (te::PluginCreationInfo);
    ~PitchTrackerPlugin() override;

    static const char* getPluginName()  { return "PitchTracker"; }
    static inline const char* xmlTypeName = "insomniaPitchTracker";

    juce::String getName() const override              { return tr ("Suivi de justesse"); }
    juce::String getPluginType() override              { return xmlTypeName; }
    juce::String getShortName (int) override           { return "Pitch"; }
    juce::String getSelectableDescription() override   { return getName(); }
    bool canBeAddedToClip() override                   { return false; }
    bool canBeAddedToRack() override                   { return false; }
    bool needsConstantBufferSize() override            { return false; }
    BusLayout getBusses() const override               { return BusLayout::singleStereoInOut(); }

    void initialise (const te::PluginInitialisationInfo&) override;
    void deinitialise() override {}
    void applyToBuffer (const te::PluginRenderContext&) override;

    //==============================================================================
    struct Point
    {
        double time = 0.0;    // secondes, temps du projet
        float midi = 0.0f;    // hauteur MIDI fractionnaire (69 = La 440)
        float level = 0.0f;   // niveau (dB)
    };

    /** Courbe détectée, rangée par tranches de 10 ms (thread message uniquement). */
    const std::map<juce::int64, Point>& getPoints() const { return points; }
    void clearPoints() { points.clear(); ++version; }

    /** Dernière hauteur détectée en direct (même à l'arrêt) ; midi < 0 si silence. */
    float getLiveMidi() const       { return liveMidi; }
    float getLiveLevel() const      { return liveLevel; }
    int getVersion() const          { return version; }
    bool isAnalysing() const        { return analysing; }

    /** Analyse hors ligne des prises audio de la piste (thread de fond). */
    void analyseRecordedClips();

    //==============================================================================
    /** YIN sur un bloc mono ; renvoie la fréquence (Hz) ou 0 si non voisé. */
    static float detectPitch (const float* x, int n, double sampleRate, float& clarity);

private:
    struct Sample { float value; double time; };

    // Audio → thread message
    juce::AbstractFifo fifo { 1 << 16 };
    std::vector<Sample> fifoData = std::vector<Sample> ((size_t) (1 << 16));
    double sampleRate = 44100.0;
    int decimation = 4;
    float decimAccum = 0.0f;
    int decimCount = 0;

    // Analyse (thread message)
    static constexpr int windowSize = 1024, hopSize = 256;
    std::vector<float> window = std::vector<float> ((size_t) windowSize, 0.0f);
    std::vector<double> windowTimes = std::vector<double> ((size_t) windowSize, -1.0);
    int sinceLastHop = 0;

    std::map<juce::int64, Point> points;
    float liveMidi = -1.0f, liveLevel = -100.0f;
    int version = 0;
    std::atomic<bool> analysing { false };

    double decimatedRate() const { return sampleRate / decimation; }
    void timerCallback() override;
    void analyseWindow();
    void addPoint (const Point&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchTrackerPlugin)
};

//==============================================================================
/** Fenêtre du suivi de justesse : clavier, courbe, note en direct. */
class PitchTrackerEditor : public te::Plugin::EditorComponent, private juce::Timer, private juce::ScrollBar::Listener
{
public:
    explicit PitchTrackerEditor (PitchTrackerPlugin&);
    ~PitchTrackerEditor() override;

    bool allowWindowResizing() override                               { return true; }
    juce::ComponentBoundsConstrainer* getBoundsConstrainer() override { return &constrainer; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    PitchTrackerPlugin& plugin;
    juce::ComponentBoundsConstrainer constrainer;

    juce::TextButton analyseButton { "Analyser les prises" }, clearButton { "Effacer la courbe" };
    juce::ToggleButton followButton { "Suivre la lecture" };
    juce::ScrollBar hScroll { false }, vScroll { true };
    std::unique_ptr<juce::Component> transport;

    static constexpr int topHeight = 70, keyWidth = 70, rulerHeight = 24, scrollSize = 12;
    int noteHeight = 12, scrollY = 0;
    double pxPerSecond = 120.0, scrollSeconds = 0.0;
    int lastVersion = -1;

    juce::Rectangle<int> canvasArea() const;
    float timeToX (double t) const   { return (float) canvasArea().getX() + (float) ((t - scrollSeconds) * pxPerSecond); }
    double xToTime (float x) const   { return scrollSeconds + (x - (float) canvasArea().getX()) / pxPerSecond; }
    float midiToY (float m) const    { return (float) canvasArea().getY() + (127.5f - m) * (float) noteHeight - (float) scrollY; }

    void paintKeyboard (juce::Graphics&, juce::Rectangle<int>);
    void paintCanvas (juce::Graphics&, juce::Rectangle<int>);
    void paintRuler (juce::Graphics&, juce::Rectangle<int>);
    void paintLiveReadout (juce::Graphics&, juce::Rectangle<int>);

    void updateScrollBars();
    void scrollBarMoved (juce::ScrollBar*, double) override;
    void timerCallback() override;
};
