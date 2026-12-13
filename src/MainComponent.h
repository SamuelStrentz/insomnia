#pragma once

#include "ArrangeView.h"
#include "MixerView.h"
#include "MidiEditor.h"
#include "TransportBar.h"
#include "TopBar.h"
#include "SplashOverlay.h"
#include "Analysis.h"

//==============================================================================
class MainComponent : public juce::Component,
                      public juce::KeyListener,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    MainComponent (te::Engine&, InsomniaLookAndFeel&);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyPressed (const juce::KeyPress& k, juce::Component*) override { return keyPressed (k); }

    /** Fichiers passés au lancement : un .tracktionedit est ouvert, des fichiers audio sont importés. */
    void openFiles (const juce::StringArray& paths);

    /** Demande s'il faut enregistrer avant de fermer. Renvoie false si l'utilisateur annule. */
    bool confirmDiscardChanges();

private:
    te::Engine& engine;
    InsomniaLookAndFeel& lookAndFeel;
    te::SelectionManager selection { engine };
    std::unique_ptr<te::Edit> edit;
    std::unique_ptr<Session> session;

    TopBar toolbar;
    TransportBar transportBar;
    std::unique_ptr<ArrangeView> arrangeView;
    std::unique_ptr<MixerView> mixerView;
    std::unique_ptr<SplashOverlay> splash;
    juce::TooltipWindow tooltips { nullptr, 500 };   // fenêtre de bulles au-dessus de tout

    // Séparation arrangement / table de mixage (l'arrangement garde au moins la moitié)
    juce::StretchableLayoutManager layout;
    struct ResizerBar : public juce::StretchableLayoutResizerBar
    {
        using StretchableLayoutResizerBar::StretchableLayoutResizerBar;

        void paint (juce::Graphics& g) override
        {
            g.fillAll (Theme::bg);
            g.setColour (isMouseOverOrDragging() ? Theme::accent : Theme::border);
            g.fillRoundedRectangle (getLocalBounds().toFloat().withSizeKeepingCentre (40.0f, 3.0f), 1.5f);
        }
    };
    ResizerBar resizerBar { &layout, 1, false };
    bool mixerVisible = true;

    juce::String statusText;
    int autosaveCounter = 0;

    // Projet pas encore sauvegardé : il vit dans un dossier temporaire
    bool untitled = true;
    juce::File tempSessionDir;

    // Projet
    void newProject();
    void openProject();
    void loadEdit (const juce::File&);
    void closeEdit();
    void showMeasures();
    void runAnalysis();
    std::unique_ptr<MeasuresWindow> measuresWindow;
    void save();
    void saveAs();
    void exportWav (bool selectionOnly);
    void showExportMenu();
    bool askProjectName (juce::String& name);
    void relocateMedia (const juce::File& newDir);
    juce::File getAutosaveFile() const;
    juce::File getProjectDir() const;

    // Projets récents (menu clic droit du bouton Ouvrir + barre des tâches Windows)
    juce::StringArray getRecentProjects();
    void addToRecent (const juce::File&);
    void showRecentMenu();
    void autosave();
    juce::String projectName() const;

    // Pistes / clips
    void importAudio();
    void deleteSelection();
    void splitAtCursor();
    void duplicateSelectedTrack();
    void groupSelectedTrack();
    void humanize();
    te::AudioTrack* getTargetTrack();

    // Réglages et affichage
    void showAudioSettings();
    void showPluginScanner();
    void setupInputs();
    void setMixerVisible (bool);
    void toggleTheme();
    void setSnap (bool);

    void updateTitle();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    static juce::File getProjectsRoot();
    static juce::File getTempRoot();
    void ensureProjectFolders();
    void ensureMetronome();
    juce::PropertiesFile& getSettings();
};
