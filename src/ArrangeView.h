#pragma once

#include "TrackHeader.h"
#include "Session.h"

class ArrangeView;

//==============================================================================
// Zoom / défilement horizontal partagés par la règle, les pistes et la tête de lecture
//==============================================================================
struct ViewState
{
    double pixelsPerSecond = 60.0;
    double scrollSeconds   = 0.0;    // temps au bord gauche

    float timeToX (te::TimePosition t) const         { return (float) ((t.inSeconds() - scrollSeconds) * pixelsPerSecond); }
    float durationToWidth (te::TimeDuration d) const { return (float) (d.inSeconds() * pixelsPerSecond); }

    te::TimePosition xToTime (float x) const
    {
        return te::TimePosition::fromSeconds (juce::jmax (0.0, x / pixelsPerSecond + scrollSeconds));
    }
};

//==============================================================================
// Règle temporelle : clic = placer le curseur, glisser = définir la boucle
//==============================================================================
class Ruler : public juce::Component
{
public:
    explicit Ruler (ArrangeView& o) : owner (o) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    ArrangeView& owner;
    te::TimePosition dragStart, dragStartRaw;
};

//==============================================================================
// Un clip audio dans une piste
//==============================================================================
class ClipView : public juce::Component
{
public:
    ClipView (ArrangeView&, te::Clip&);

    te::Clip& getClip() { return *clip; }

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    enum class DragMode { none, move, trimStart, trimEnd, fadeIn, fadeOut };

    ArrangeView& owner;
    te::Clip::Ptr clip;
    std::unique_ptr<te::SmartThumbnail> thumbnail;

    DragMode dragMode = DragMode::none;
    te::ClipPosition posAtMouseDown;
    te::TimeDuration fadeAtMouseDown;

    // Ctrl + glisser un bord : étirement (time-stretch) de l'élément de prise
    bool stretching = false;
    te::TimeRange stretchTarget;
    void applyStretch();

    DragMode modeForPosition (juce::Point<int>) const;
    void showContextMenu();
};

//==============================================================================
// Courbe d'automation du volume (sous les clips de la piste)
//==============================================================================
class AutomationLane : public juce::Component
{
public:
    AutomationLane (ArrangeView&, te::AudioTrack&);

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverPoint = -1; repaint(); }

private:
    ArrangeView& owner;
    te::AudioTrack::Ptr track;
    int dragPoint = -1, hoverPoint = -1;

    te::AutomatableParameter* getParam() const;
    float valueToY (float v) const;
    float yToValue (float y) const;
    int pointAt (juce::Point<float>) const;
};

//==============================================================================
// Couloir de piste : clips (+ automation), accepte les fichiers glissés
//==============================================================================
class TrackLane : public juce::Component,
                  public juce::FileDragAndDropTarget,
                  private juce::ValueTree::Listener,
                  private juce::AsyncUpdater
{
public:
    TrackLane (ArrangeView&, te::AudioTrack&);
    ~TrackLane() override;

    te::AudioTrack& getTrack() { return *track; }

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHighlight = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override            { dropHighlight = false; repaint(); }
    void filesDropped (const juce::StringArray&, int x, int y) override;

    void updateClipBounds();

private:
    ArrangeView& owner;
    te::AudioTrack::Ptr track;
    juce::OwnedArray<ClipView> clips;
    std::unique_ptr<AutomationLane> automation;
    bool dropHighlight = false, needsRebuild = true;

    int clipAreaHeight() const { return Theme::trackHeight; }
    void rebuildClips();
    void handleAsyncUpdate() override;

    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override;
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override;
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
};

//==============================================================================
// Couloir de la piste master (grille seule)
//==============================================================================
class MasterLane : public juce::Component
{
public:
    explicit MasterLane (ArrangeView& o) : owner (o) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    ArrangeView& owner;
};

//==============================================================================
// Couloir d'un groupe : silhouettes des clips de ses pistes
//==============================================================================
class GroupLane : public juce::Component
{
public:
    GroupLane (ArrangeView& o, te::FolderTrack& f) : owner (o), group (&f) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    ArrangeView& owner;
    te::FolderTrack::Ptr group;
};

//==============================================================================
// Conteneur vertical (master + en-têtes + couloirs), placé dans un Viewport
//==============================================================================
class TracksContainer : public juce::Component
{
public:
    explicit TracksContainer (ArrangeView& o) : owner (o) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    int tracksBottom = 0;

private:
    ArrangeView& owner;
};

//==============================================================================
// Vue d'arrangement complète
//==============================================================================
class ArrangeView : public juce::Component,
                    private juce::ValueTree::Listener,
                    private juce::AsyncUpdater,
                    private juce::Timer,
                    private juce::ScrollBar::Listener,
                    private juce::ChangeListener
{
public:
    explicit ArrangeView (Session&);
    ~ArrangeView() override;

    Session& session;
    te::Edit& edit;
    te::SelectionManager& selection;
    ViewState view;

    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void lookAndFeelChanged() override { repaintLanes(); }

    void viewChanged();
    void zoom (double factor, float anchorX);
    void zoomToFit();
    void zoomOnPlayhead (double factor);

    te::AudioTrack* trackAtScreenY (int screenY);

    te::TimePosition snap (te::TimePosition t, bool bypass = false) const { return session.snap (t, bypass); }

    void insertAudioFile (te::AudioTrack&, const juce::File&, te::TimePosition);
    void addTrack();

    void drawGrid (juce::Graphics&, juce::Rectangle<int> area, bool inRuler) const;

    /** Clic / glisser dans le vide d'un couloir : curseur ou sélection de mesures. */
    void backgroundMouseDown (const juce::MouseEvent&, te::Track* trackToSelect);
    void backgroundMouseDrag (const juce::MouseEvent&);
    void backgroundMouseUp (const juce::MouseEvent&);
    void showSelectionMenu();

    /** Appelé par le menu de sélection (implémenté par MainComponent). */
    std::function<void()> onExportSelection, onHumanize;

    /** Raccourcis tapés dans une fenêtre flottante (éditeur MIDI) : renvoyés à la fenêtre principale. */
    std::function<bool (const juce::KeyPress&)> keyForwarder;
    void setGhost (juce::Rectangle<int> r) { if (r != ghost) { ghost = r; repaint(); } }
    void repaintLanes();

private:
    struct WheelViewport : public juce::Viewport
    {
        std::function<bool (const juce::MouseEvent&, const juce::MouseWheelDetails&)> interceptWheel;

        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            if (! (interceptWheel && interceptWheel (e, w)))
                juce::Viewport::mouseWheelMove (e, w);
        }
    };

    Ruler ruler { *this };
    WheelViewport viewport;
    TracksContainer container { *this };
    juce::ScrollBar hScroll { false };

    MasterHeader masterHeader { edit, selection };
    MasterLane masterLane { *this };

    struct Row
    {
        te::Track::Ptr track;
        std::unique_ptr<juce::Component> header, lane;
    };
    std::vector<Row> rows;
    juce::Array<TrackLane*> lanes;      // couloirs de pistes audio seulement

    te::TimePosition dragAnchor, dragAnchorRaw;
    bool draggingSelection = false;

    juce::Rectangle<int> ghost;
    float lastPlayheadX = -1.0f;
    bool wasRecording = false, needsRebuild = false;

    void rebuildTracks();
    void layoutTracks();
    void updateScrollBar();
    juce::Rectangle<int> getLaneArea() const;
    void renameNewTakes();

    void handleAsyncUpdate() override;
    void timerCallback() override;
    void scrollBarMoved (juce::ScrollBar*, double) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    te::TimePosition lastCursor;

    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override;
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override;
    void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override;
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;

    friend class TrackLane;
};
