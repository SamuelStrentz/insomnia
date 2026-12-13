#pragma once

#include "FxPanel.h"
#include "Session.h"
#include "TransportBar.h"

//==============================================================================
/**
    Éditeur MIDI façon Reaper : clavier vertical à gauche, grille de notes,
    règle en haut, vélocités en bas.

    - clic court dans le vide (gauche ou droit) : place le curseur ;
    - clic maintenu ou glissé dans le vide : crée une double croche ; sans relâcher,
      glisser à droite l'allonge et glisser en haut / en bas change la note ;
    - glisser une note : la déplace (temps + hauteur), son bord droit : la longueur ;
    - clic droit maintenu sur une note + haut/bas : vélocité de la sélection ;
    - clic droit glissé dans le vide : lasso ; clic droit simple sur une note ou Suppr : supprime ;
    - Ctrl+A / C / X / V / D : tout sélectionner, copier, couper, coller au curseur, dupliquer ;
    - Q : quantifier, H : humaniser ; molette : zoom, Ctrl+molette : défilement vertical.
*/
class MidiEditor : public juce::Component,
                   private juce::Timer,
                   private juce::ValueTree::Listener,
                   private juce::ScrollBar::Listener
{
public:
    MidiEditor (Session&, te::MidiClip&);
    ~MidiEditor() override;

    te::MidiClip& getClip() { return *clip; }

    /** Touches non gérées ici (Espace, Ctrl+S…) : renvoyées à la fenêtre principale. */
    std::function<bool (const juce::KeyPress&)> forwardKey;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void lookAndFeelChanged() override { repaint(); }

    //==============================================================================
    // Géométrie partagée par les sous-composants
    static constexpr int keyWidth = 70, rulerHeight = 24, toolbarHeight = 44, velocityHeight = 84, scrollSize = 12;
    int noteHeight = 14;
    double pxPerBeat = 80.0, scrollBeat = 0.0;
    int scrollY = 0;

    float beatToX (double editBeat) const  { return (float) ((editBeat - scrollBeat) * pxPerBeat); }
    double xToBeat (float x) const         { return scrollBeat + x / pxPerBeat; }
    int pitchToY (int pitch) const         { return (127 - pitch) * noteHeight - scrollY; }
    int yToPitch (int y) const             { return juce::jlimit (0, 127, 127 - (y + scrollY) / noteHeight); }

    double noteStartEditBeat (const te::MidiNote&) const;
    double noteEndEditBeat (const te::MidiNote&) const;
    te::BeatPosition editBeatToContent (double editBeat) const;
    double clipStartEditBeat() const;
    double clipEndEditBeat() const;

    double gridBeats() const;
    double snapBeat (double editBeat, bool bypass) const;

    te::MidiList& notes() const { return clip->getSequence(); }
    juce::UndoManager& um() const { return clip->edit.getUndoManager(); }

    bool isSelected (const te::MidiNote& n) const { return selection.contains (n.state); }
    void select (te::MidiNote&, bool addToSelection);
    void clearSelection()                          { selection.clear(); repaintAll(); }
    juce::Array<te::MidiNote*> getSelectedOrAll() const;

    void addNote (int pitch, double editBeat, double lengthBeats);
    void deleteSelected();
    void copySelection();
    void paste (bool afterSelection = false);
    void quantize();
    void humanize();
    void ensureClipCovers (double editBeat);
    void audition (int pitch, int velocity = 100);

    void repaintAll();

    Session& session;
    te::MidiClip::Ptr clip;
    juce::Array<juce::ValueTree> selection;

private:
    struct Keys;  struct Grid;  struct Ruler;  struct Velocity;
    std::unique_ptr<Keys> keys;
    std::unique_ptr<Grid> grid;
    std::unique_ptr<Ruler> ruler;
    std::unique_ptr<Velocity> velocity;

    juce::ComboBox gridBox;
    IconButton snapButton { tr ("Caler sur la grille (Alt pour ignorer)"), IconButton::Icon::magnet };
    juce::Slider velocitySlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::TextButton quantizeButton { "Quantifier (Q)" }, humanizeButton { "Humaniser (H)" };
    juce::Label velocityLabel;
    juce::ScrollBar hScroll { false }, vScroll { true };
    TransportBar transport;
    float lastPlayheadX = -1.0f;

    void updateScrollBars();
    void scrollBarMoved (juce::ScrollBar*, double) override;
    void timerCallback() override;
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override       { repaintAll(); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { repaintAll(); }
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override { repaintAll(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiEditor)
};

//==============================================================================
class MidiEditorWindow : public juce::DocumentWindow
{
public:
    MidiEditorWindow (Session& s, te::MidiClip& c, std::function<bool (const juce::KeyPress&)> forward)
        : DocumentWindow (tr ("Éditeur MIDI - ") + c.getName(), Theme::panel,
                          DocumentWindow::closeButton | DocumentWindow::maximiseButton, true)
    {
        setUsingNativeTitleBar (true);
        setAlwaysOnTop (true);   // reste visible au-dessus d'Insomnia, même en sortant du plein écran
        auto* ed = new MidiEditor (s, c);
        ed->forwardKey = std::move (forward);
        setContentOwned (ed, true);
        setResizable (true, false);
        setResizeLimits (600, 360, 4000, 3000);
        centreWithSize (1100, 700);
    }

    te::MidiClip& getClip() { return static_cast<MidiEditor*> (getContentComponent())->getClip(); }
    void closeButtonPressed() override { FloatingWindows::get().close (this); }

    /** Ouvre l'éditeur du clip (ou ramène sa fenêtre devant). */
    static void open (Session& s, te::MidiClip& c, std::function<bool (const juce::KeyPress&)> forward)
    {
        auto* existing = FloatingWindows::get().find ([&c] (juce::DocumentWindow& w)
        {
            auto* me = dynamic_cast<MidiEditorWindow*> (&w);
            return me != nullptr && &me->getClip() == &c;
        });

        if (existing != nullptr)
        {
            existing->toFront (true);
            return;
        }

        auto* w = new MidiEditorWindow (s, c, std::move (forward));
        FloatingWindows::get().add (w);
        w->setVisible (true);
        w->toFront (true);
        w->getContentComponent()->grabKeyboardFocus();
    }
};
