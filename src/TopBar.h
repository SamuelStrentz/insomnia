#pragma once

#include "Widgets.h"

//==============================================================================
// Bandeau d'outils du haut : projet, édition, options d'affichage
//==============================================================================
class TopBar : public juce::Component
{
public:
    TopBar()
    {
        for (auto* b : { &newButton, &openButton, &saveButton, &exportButton, &snapButton, &measuresButton,
                         &mixerButton, &themeButton, &pluginsButton, &settingsButton })
            addAndMakeVisible (b);

        newButton.onClick      = [this] { if (onNew) onNew(); };
        openButton.onClick     = [this] { if (onOpen) onOpen(); };
        saveButton.onClick     = [this] { if (onSave) onSave(); };
        exportButton.onClick   = [this] { if (onExport) onExport(); };
        mixerButton.onClick    = [this] { if (onToggleMixer) onToggleMixer(); };
        themeButton.onClick    = [this] { if (onToggleTheme) onToggleTheme(); };
        pluginsButton.onClick  = [this] { if (onScanPlugins) onScanPlugins(); };
        settingsButton.onClick = [this] { if (onAudioSettings) onAudioSettings(); };

        snapButton.onClick = [this] { if (onSnapChanged) onSnapChanged (! snapButton.getToggleState()); };
        measuresButton.onClick = [this] { if (onMeasures) onMeasures(); };
        openButton.onRightClick = [this] { if (onOpenRecent) onOpenRecent(); };
    }

    std::function<void()> onMeasures, onNew, onOpen, onOpenRecent, onSave, onExport, onToggleMixer, onToggleTheme, onScanPlugins, onAudioSettings;
    std::function<void (bool)> onSnapChanged;

    /** Le bouton d'export est le point d'ancrage du menu « tout / sélection ». */
    juce::Component& getExportButton() { return exportButton; }

    void setSnap (bool b)         { snapButton.setToggleState (b, juce::dontSendNotification); }
    void setMixerVisible (bool b) { mixerButton.setToggleState (b, juce::dontSendNotification); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panel);
        g.setColour (Theme::border);
        g.fillRect (getLocalBounds().removeFromBottom (1));

        Logo::draw (g, logoArea.toFloat().removeFromLeft ((float) logoArea.getHeight()).reduced (2.0f), 1.0f, 0.6f);
        g.setColour (Theme::text);
        g.setFont (Theme::font (17.0f, true));
        auto textArea = logoArea.withTrimmedLeft (logoArea.getHeight() + 8);
        g.drawText ("Insomnia", textArea, juce::Justification::centredLeft);

        // Numéro de version (le même que dans le CHANGELOG)
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (11.0f, false));
        g.drawText (juce::JUCEApplication::getInstance() != nullptr ? juce::JUCEApplication::getInstance()->getApplicationVersion() : juce::String(),
                    textArea.withTrimmedLeft (78), juce::Justification::centredLeft);

        g.setColour (Theme::border);
        for (auto x : separators)
            g.fillRect (x, 12, 1, getHeight() - 24);
    }

    void resized() override
    {
        separators.clear();
        auto r = getLocalBounds().reduced (12, 7);
        const int b = r.getHeight();
        auto place = [&] (juce::Component& c, int w) { c.setBounds (r.removeFromLeft (w)); r.removeFromLeft (4); };
        auto sep = [&] { r.removeFromLeft (8); separators.add (r.getX()); r.removeFromLeft (12); };

        logoArea = r.removeFromLeft (164);
        sep();
        place (newButton, b); place (openButton, b); place (saveButton, b); place (exportButton, b);
        sep();
        place (snapButton, b);
        sep();
        place (measuresButton, b);

        settingsButton.setBounds (r.removeFromRight (b));
        r.removeFromRight (4);
        pluginsButton.setBounds (r.removeFromRight (b));
        r.removeFromRight (4);
        themeButton.setBounds (r.removeFromRight (b));
        r.removeFromRight (4);
        mixerButton.setBounds (r.removeFromRight (b));
    }

    void lookAndFeelChanged() override { repaint(); }

private:
    IconButton newButton      { "Nouveau projet (Ctrl+N)", IconButton::Icon::file },
               openButton     { tr ("Ouvrir un projet (Ctrl+O) · clic droit : projets récents"), IconButton::Icon::folder },
               saveButton     { "Sauvegarder (Ctrl+S)", IconButton::Icon::save },
               exportButton   { "Exporter en WAV (Ctrl+E)", IconButton::Icon::exportFile },
               snapButton     { tr ("Caler sur les temps (G) · Alt pendant un glisser pour ignorer"), IconButton::Icon::magnet },
               measuresButton { tr ("Mesures du mix : volume, crêtes, dynamique, spectre (sur la sélection ou tout le projet)"), IconButton::Icon::meter },
               mixerButton    { "Table de mixage (Ctrl+M)", IconButton::Icon::mixer },
               themeButton    { tr ("Thème clair / sombre"), IconButton::Icon::themeToggle },
               pluginsButton  { "Scanner les plugins VST3", IconButton::Icon::plug },
               settingsButton { tr ("Réglages audio"), IconButton::Icon::settings };

    juce::Rectangle<int> logoArea;
    juce::Array<int> separators;
};
