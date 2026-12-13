#pragma once

#include "Widgets.h"
#include "Session.h"
#include "Metronome.h"

//==============================================================================
// Barre de transport (sous la grille) : lecture, compteur, tempo, signature
//==============================================================================
class TransportBar : public juce::Component,
                     private juce::Timer,
                     private juce::ChangeListener
{
public:
    TransportBar();
    ~TransportBar() override;

    void setSession (Session*);

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    Session* session = nullptr;
    te::Edit* edit = nullptr;

    IconButton toStartButton { tr ("Retour au début (Début)"), IconButton::Icon::toStart },
               stopButton    { tr ("Stop : revient au curseur"), IconButton::Icon::stop },
               pauseButton   { tr ("Pause (Ctrl+Espace)"), IconButton::Icon::pause },
               playButton    { tr ("Lecture / Stop (Espace)"), IconButton::Icon::play },
               recordButton  { tr ("Enregistrer (R)"), IconButton::Icon::record },
               loopButton    { tr ("Boucle (L)"), IconButton::Icon::loop },
               clickButton   { tr ("Métronome (C) · clic droit : réglages"), IconButton::Icon::metronome };

    juce::Label timeLabel, beatsLabel, bpmLabel, bpmCaption, sigLabel, sigCaption;
    juce::TextButton tapButton { "Tap" };
    juce::Array<double> tapTimes;
    juce::Rectangle<int> counterArea, bpmArea, sigArea;

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void mouseDown (const juce::MouseEvent&) override;
    void updateButtons();
    void showSignatureMenu();

public:
    /** Tap tempo : chaque appel est un « tap » ; le tempo suit la moyenne des derniers intervalles. */
    void tap();

private:
    void showMetronomeMenu();
    void setSignature (const juce::String&);
};
