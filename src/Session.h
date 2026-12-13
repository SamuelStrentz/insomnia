#pragma once

#include "Common.h"

//==============================================================================
/**
    État partagé de l'interface pour le projet ouvert :
    - curseur d'édition (là où on a cliqué) : Stop y ramène la lecture, comme dans Reaper ;
    - magnétisme sur les temps de la mesure.
*/
class Session : public juce::ChangeBroadcaster
{
public:
    Session (te::Edit& e, te::SelectionManager& sm, bool snap)
        : edit (e), selection (sm), snapToBeats (snap) {}

    te::Edit& edit;
    te::SelectionManager& selection;

    te::TimePosition getCursor() const { return cursor; }
    bool isPaused() const              { return paused; }

    //==============================================================================
    bool snapToBeats = true;
    std::function<void (bool)> onSnapChanged;

    void setSnap (bool b)
    {
        snapToBeats = b;
        if (onSnapChanged) onSnapChanged (b);
        sendChangeMessage();
    }

    /** Arrondit au temps le plus proche si le magnétisme est actif (Alt = ignorer). */
    te::TimePosition snap (te::TimePosition t, bool bypass = false) const
    {
        if (! snapToBeats || bypass)
            return t;

        auto& ts = edit.tempoSequence;
        return ts.toTime (te::BeatPosition::fromBeats (std::round (ts.toBeats (t).inBeats())));
    }

    //==============================================================================
    /** Clic dans la grille : place le curseur (et la lecture si elle tourne). */
    void setCursor (te::TimePosition t)
    {
        cursor = juce::jmax (te::TimePosition(), t);
        paused = false;
        edit.getTransport().setPosition (cursor);
        sendChangeMessage();
    }

    void play()
    {
        auto& t = edit.getTransport();

        if (! t.isPlaying())
        {
            if (! paused)
                t.setPosition (cursor);

            paused = false;
            t.play (false);
        }

        sendChangeMessage();
    }

    /** Stop : la lecture revient au curseur. */
    void stop()
    {
        auto& t = edit.getTransport();
        t.stop (false, false);
        t.setPosition (cursor);
        paused = false;
        sendChangeMessage();
    }

    /** Pause : la lecture reste où elle est ; Play repart de là. */
    void pause()
    {
        auto& t = edit.getTransport();

        if (t.isPlaying())
        {
            t.stop (false, false);
            paused = true;
        }
        else if (paused)
        {
            play();
            return;
        }

        sendChangeMessage();
    }

    void togglePlay()
    {
        if (edit.getTransport().isPlaying()) stop();
        else                                 play();
    }

    void toggleRecord()
    {
        auto& t = edit.getTransport();

        if (t.isRecording())
        {
            stop();
            return;
        }

        if (! t.isPlaying() && ! paused)
            t.setPosition (cursor);

        paused = false;
        t.record (false);
        sendChangeMessage();
    }

    void goToStart()
    {
        setCursor (te::TimePosition());
    }

    //==============================================================================
    // Sélection temporelle (mesures) : sert à l'export partiel, à la boucle, à l'humanisation
    te::TimeRange getTimeSelection() const  { return timeSelection; }
    bool hasTimeSelection() const           { return timeSelection.getLength() > te::TimeDuration::fromSeconds (0.001); }

    void setTimeSelection (te::TimeRange r)
    {
        timeSelection = r;

        if (hasTimeSelection())
            edit.getTransport().setLoopRange (r);   // la boucle suit la sélection, comme dans Reaper

        sendChangeMessage();
    }

    void clearTimeSelection()
    {
        timeSelection = {};
        sendChangeMessage();
    }

    juce::String describeSelection() const
    {
        if (! hasTimeSelection())
            return {};

        auto& ts = edit.tempoSequence;
        auto a = ts.toBarsAndBeats (timeSelection.getStart());
        auto b = ts.toBarsAndBeats (timeSelection.getEnd() - te::TimeDuration::fromSeconds (0.0001));
        return "mesures " + juce::String (a.bars + 1) + "-" + juce::String (b.bars + 1);
    }

private:
    te::TimePosition cursor;
    te::TimeRange timeSelection;
    bool paused = false;
};

/** Session du projet ouvert (pour les fenêtres de plugins qui veulent la barre de transport). */
inline Session* currentSession = nullptr;

/** Raccourcis de l'écran principal, utilisables depuis les fenêtres d'effets et de plugins. */
inline std::function<bool (const juce::KeyPress&)> globalKeyHandler;
