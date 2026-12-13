#include "MainComponent.h"

//==============================================================================
/** Les prises vont dans le sous-dossier Audio du projet. */
struct InsomniaEngineBehaviour : public te::EngineBehaviour
{
    juce::String getDefaultAudioRecordingFilePattern() override { return "%projectdir%/Audio/%track%_Prise_%take%"; }
};

//==============================================================================
class InsomniaApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "Insomnia"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
        engine = std::make_unique<te::Engine> ("Insomnia", std::make_unique<InsomniaUIBehaviour>(),
                                               std::make_unique<InsomniaEngineBehaviour>());
        engine->getPluginManager().createBuiltInType<MetronomePlugin>();
        engine->getPluginManager().createBuiltInType<PitchTrackerPlugin>();

        // Thème clair par défaut, sombre si choisi la dernière fois
        Theme::setDark (engine->getPropertyStorage().getPropertiesFile().getBoolValue ("darkTheme", false));
        lookAndFeel.applyTheme();
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        mainWindow = std::make_unique<MainWindow> (*this, *engine, lookAndFeel);
        mainWindow->content->openFiles (getCommandLineParameterArray());
    }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        if (mainWindow != nullptr)
        {
            mainWindow->toFront (true);
            mainWindow->content->openFiles (juce::StringArray::fromTokens (commandLine, true));
        }
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        engine = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override
    {
        if (mainWindow != nullptr && ! mainWindow->content->confirmDiscardChanges())
            return;

        quit();
    }

private:
    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow (InsomniaApplication& a, te::Engine& e, InsomniaLookAndFeel& lnf)
            : DocumentWindow ("Insomnia", Theme::bg, DocumentWindow::allButtons), app (a)
        {
            setUsingNativeTitleBar (true);
            content = new MainComponent (e, lnf);
            setContentOwned (content, true);
            addKeyListener (content);

            setResizable (true, false);
            setResizeLimits (1100, 700, 10000, 10000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        ~MainWindow() override { removeKeyListener (content); }

        void closeButtonPressed() override { app.systemRequestedQuit(); }

        MainComponent* content = nullptr;

    private:
        InsomniaApplication& app;
    };

    InsomniaLookAndFeel lookAndFeel;
    std::unique_ptr<te::Engine> engine;
    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (InsomniaApplication)
