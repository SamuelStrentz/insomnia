#pragma once

#include "Widgets.h"
#include "PitchTracker.h"
#include "Session.h"

//==============================================================================
// Éditeur générique pour les effets intégrés (qui n'ont pas d'interface propre)
//==============================================================================
class GenericPluginEditor : public te::Plugin::EditorComponent, private juce::Timer
{
public:
    explicit GenericPluginEditor (te::Plugin& p) : plugin (p)
    {
        for (auto* param : plugin.getAutomatableParameters())
        {
            auto* row = rows.add (new Row (*param));
            content.addAndMakeVisible (row->slider);
            content.addAndMakeVisible (row->name);
        }

        // Beaucoup de réglages (synthé) : on fait défiler
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);

        const int contentH = juce::jmax (60, rows.size() * 34 + 20);
        content.setSize (400, contentH);
        setSize (420, juce::jmin (620, contentH));
        startTimerHz (15);
    }

    bool allowWindowResizing() override                              { return false; }
    juce::ComponentBoundsConstrainer* getBoundsConstrainer() override { return nullptr; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panel);

        if (rows.isEmpty())
        {
            g.setColour (Theme::textDim);
            g.drawText (tr ("Aucun réglage"), getLocalBounds(), juce::Justification::centred);
        }
    }

    void resized() override
    {
        viewport.setBounds (getLocalBounds());
        content.setSize (viewport.getMaximumVisibleWidth(), content.getHeight());

        auto r = content.getLocalBounds().reduced (10);

        for (auto* row : rows)
        {
            auto line = r.removeFromTop (30);
            row->name.setBounds (line.removeFromLeft (130));
            row->slider.setBounds (line);
            r.removeFromTop (4);
        }
    }

private:
    struct Row
    {
        explicit Row (te::AutomatableParameter& p) : param (p)
        {
            name.setText (p.getParameterName(), juce::dontSendNotification);
            name.setFont (Theme::font (13.0f));
            name.setColour (juce::Label::textColourId, Theme::textDim);

            auto range = p.getValueRange();
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
            slider.setRange (range.getStart(), range.getEnd(), 0.0);
            slider.setValue (p.getCurrentValue(), juce::dontSendNotification);

            if (auto d = p.getDefaultValue())
                slider.setDoubleClickReturnValue (true, *d);

            slider.textFromValueFunction = [&p] (double v) { return p.valueToString ((float) v); };
            slider.onValueChange = [this] { param.setParameter ((float) slider.getValue(), juce::sendNotification); };
            slider.updateText();
        }

        te::AutomatableParameter& param;
        juce::Slider slider;
        juce::Label name;
    };

    te::Plugin& plugin;
    juce::Viewport viewport;
    juce::Component content;
    juce::OwnedArray<Row> rows;

    void timerCallback() override
    {
        for (auto* row : rows)
            if (! row->slider.isMouseButtonDown())
                row->slider.setValue (row->param.getCurrentValue(), juce::dontSendNotification);
    }
};

//==============================================================================
// Interface d'un plugin VST3
//==============================================================================
struct ExternalPluginEditor : public te::Plugin::EditorComponent
{
    explicit ExternalPluginEditor (te::ExternalPlugin& p) : plugin (p)
    {
        if (auto* pi = plugin.getAudioPluginInstance())
        {
            editor.reset (pi->createEditorAndMakeActive());

            if (editor == nullptr)
                editor = std::make_unique<juce::GenericAudioProcessorEditor> (*pi);

            addAndMakeVisible (*editor);
        }

        resizeToFitEditor();
    }

    bool allowWindowResizing() override                               { return false; }
    juce::ComponentBoundsConstrainer* getBoundsConstrainer() override { return editor != nullptr ? editor->getConstrainer() : nullptr; }

    void resized() override
    {
        if (editor != nullptr)
            editor->setBounds (getLocalBounds());
    }

    void childBoundsChanged (juce::Component* c) override
    {
        if (c == editor.get())
        {
            plugin.edit.pluginChanged (plugin);
            resizeToFitEditor();
        }
    }

    void resizeToFitEditor()
    {
        setSize (juce::jmax (8, editor != nullptr ? editor->getWidth() : 0),
                 juce::jmax (8, editor != nullptr ? editor->getHeight() : 0));
    }

    te::ExternalPlugin& plugin;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
};

//==============================================================================
class PluginWindow : public juce::DocumentWindow
{
public:
    explicit PluginWindow (te::Plugin& p)
        : DocumentWindow (p.getName(), Theme::panel, DocumentWindow::closeButton, true),
          plugin (p)
    {
        setUsingNativeTitleBar (true);

        if (auto* ext = dynamic_cast<te::ExternalPlugin*> (&plugin))
            editor = std::make_unique<ExternalPluginEditor> (*ext);
        else if (auto* pitch = dynamic_cast<PitchTrackerPlugin*> (&plugin))
            editor = std::make_unique<PitchTrackerEditor> (*pitch);
        else
            editor = std::make_unique<GenericPluginEditor> (plugin);

        setContentNonOwned (editor.get(), true);
        setResizable (editor->allowWindowResizing(), false);

        if (auto* c = editor->getBoundsConstrainer())
            setResizeLimits (c->getMinimumWidth(), c->getMinimumHeight(), 4000, 3000);
        setTopLeftPosition (plugin.windowState->choosePositionForPluginWindow());
        updateStoredBounds = true;
    }

    /** Espace, R, etc. : les raccourcis de l'écran principal marchent aussi ici. */
    bool keyPressed (const juce::KeyPress& k) override
    {
        return globalKeyHandler != nullptr && globalKeyHandler (k);
    }

    ~PluginWindow() override
    {
        updateStoredBounds = false;
        plugin.edit.flushPluginStateIfNeeded (plugin);
        clearContentComponent();
    }

    static std::unique_ptr<juce::Component> create (te::Plugin& plugin)
    {
        if (auto* ext = dynamic_cast<te::ExternalPlugin*> (&plugin))
            if (ext->getAudioPluginInstance() == nullptr)
                return {};

        auto w = std::make_unique<PluginWindow> (plugin);
        w->setVisible (true);
        w->toFront (true);
        return w;
    }

private:
    te::Plugin& plugin;
    std::unique_ptr<te::Plugin::EditorComponent> editor;
    bool updateStoredBounds = false;

    void closeButtonPressed() override { plugin.windowState->closeWindowExplicitly(); }

    void moved() override
    {
        if (updateStoredBounds)
        {
            plugin.windowState->lastWindowBounds = getBounds();
            plugin.edit.pluginChanged (plugin);
        }
    }
};

//==============================================================================
// Comportement UI fourni au moteur : fenêtres de plugins + barre de progression d'export
//==============================================================================
class InsomniaUIBehaviour : public te::UIBehaviour
{
public:
    std::unique_ptr<juce::Component> createPluginWindow (te::PluginWindowState& pws) override
    {
        if (auto* ws = dynamic_cast<te::Plugin::WindowState*> (&pws))
            return PluginWindow::create (ws->plugin);

        return {};
    }

    void runTaskWithProgressBar (te::ThreadPoolJobWithProgress& task) override
    {
        struct Runner : public juce::ThreadWithProgressWindow
        {
            explicit Runner (te::ThreadPoolJobWithProgress& t)
                : ThreadWithProgressWindow (t.getJobName().isNotEmpty() ? t.getJobName() : juce::String ("Export en cours..."),
                                            true, false), job (t) {}

            void run() override
            {
                while (! threadShouldExit())
                {
                    setProgress (job.getCurrentTaskProgress());

                    if (job.runJob() == juce::ThreadPoolJob::jobHasFinished)
                        break;
                }
            }

            te::ThreadPoolJobWithProgress& job;
        };

        Runner (task).runThread();
    }
};

//==============================================================================
// Outils communs aux chaînes d'effets (pistes, groupes, master)
//==============================================================================
namespace PluginMenus
{
    /** Effets visibles par l'utilisateur (hors volume, vumètre, envois et retours de bus). */
    inline te::Plugin::Array getUserPlugins (te::PluginList& list)
    {
        te::Plugin::Array result;

        for (auto* p : list)
            if (dynamic_cast<te::VolumeAndPanPlugin*> (p) == nullptr
                && dynamic_cast<te::LevelMeterPlugin*> (p) == nullptr
                && dynamic_cast<te::AuxSendPlugin*> (p) == nullptr
                && dynamic_cast<te::AuxReturnPlugin*> (p) == nullptr
                && p->getPluginType() != "insomniaMetronome")
                result.add (p);

        return result;
    }

    /** Index d'insertion : juste avant le volume (effets pré-fader). */
    inline int preFaderIndex (te::PluginList& list)
    {
        if (auto* vol = list.findFirstPluginOfType<te::VolumeAndPanPlugin>())
            return list.indexOf (vol);

        return -1;
    }
}
