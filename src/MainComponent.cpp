#include "MainComponent.h"
#include "JumpList.h"

MainComponent::MainComponent (te::Engine& e, InsomniaLookAndFeel& lnf) : engine (e), lookAndFeel (lnf)
{
    globalKeyHandler = [this] (const juce::KeyPress& k) { return keyPressed (k); };
    addAndMakeVisible (toolbar);
    addAndMakeVisible (transportBar);
    addAndMakeVisible (resizerBar);

    toolbar.onNew           = [this] { newProject(); };
    toolbar.onOpen          = [this] { openProject(); };
    toolbar.onOpenRecent    = [this] { showRecentMenu(); };
    toolbar.onSave          = [this] { save(); };
    toolbar.onExport        = [this] { showExportMenu(); };
    toolbar.onMeasures      = [this] { showMeasures(); };
    toolbar.onAudioSettings = [this] { showAudioSettings(); };
    toolbar.onScanPlugins   = [this] { showPluginScanner(); };
    toolbar.onToggleMixer   = [this] { setMixerVisible (! mixerVisible); };
    toolbar.onToggleTheme   = [this] { toggleTheme(); };
    toolbar.onSnapChanged   = [this] (bool b) { setSnap (b); };

    toolbar.setSnap (getSettings().getBoolValue ("snapToBeats", true));
    mixerVisible = getSettings().getBoolValue ("mixerVisible", true);
    toolbar.setMixerVisible (mixerVisible);

    // Haut (arrangement + transport) : au moins la moitié ; mixeur : 170 px mini
    layout.setItemLayout (0, -0.5, -1.0, -0.64);
    layout.setItemLayout (1, 6, 6, 6);
    layout.setItemLayout (2, 170, -0.5, -0.36);

    engine.getDeviceManager().addChangeListener (this);

    // Toujours un projet vierge à l'ouverture ; on nettoie les sessions temporaires orphelines
    getTempRoot().deleteRecursively();
    JumpList::update (getRecentProjects());
    newProject();

    splash = std::make_unique<SplashOverlay>();
    splash->onFinished = [this] { splash = nullptr; };
    addAndMakeVisible (*splash);

    setSize (1440, 900);
    startTimerHz (2);
}

MainComponent::~MainComponent()
{
    globalKeyHandler = nullptr;
    engine.getDeviceManager().removeChangeListener (this);
    closeEdit();
}

juce::PropertiesFile& MainComponent::getSettings()
{
    return engine.getPropertyStorage().getPropertiesFile();
}

juce::File MainComponent::getProjectsRoot()
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Insomnia").getChildFile ("Projets");
    f.createDirectory();
    return f;
}

juce::File MainComponent::getTempRoot()
{
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Insomnia-sessions");
}

juce::File MainComponent::getProjectDir() const
{
    return edit != nullptr ? edit->editFileRetriever().getParentDirectory() : juce::File();
}

/** Projets/<Nom>/ : <Nom>.tracktionedit, Audio/ (prises et fichiers importés), Renders/ (exports). */
void MainComponent::ensureProjectFolders()
{
    auto dir = getProjectDir();
    dir.getChildFile ("Audio").createDirectory();
    dir.getChildFile ("Renders").createDirectory();
}

void MainComponent::ensureMetronome()
{
    auto& list = edit->getMasterPluginList();

    if (Helpers::getMetronome (*edit) == nullptr)
    {
        juce::ValueTree v (te::IDs::PLUGIN);
        v.setProperty (te::IDs::type, MetronomePlugin::xmlTypeName, nullptr);
        list.insertPlugin (v, -1);

        // Reprise du réglage d'un projet v0.2
        if (auto* m = Helpers::getMetronome (*edit))
            m->enabled = edit->clickTrackEnabled.get();
    }

    // Le moteur ne clique plus que pour le pré-compte
    edit->clickTrackEnabled = false;
    edit->clickTrackEmphasiseBars = true;

    if (auto* m = Helpers::getMetronome (*edit))
        m->syncToAudioThread();
}
juce::StringArray MainComponent::getRecentProjects()
{
    juce::StringArray list;
    list.addTokens (getSettings().getValue ("recentProjects"), "|", "");
    list.removeEmptyStrings();

    // On ne garde que les projets qui existent encore
    for (int i = list.size(); --i >= 0;)
        if (! juce::File (list[i]).existsAsFile())
            list.remove (i);

    return list;
}

void MainComponent::addToRecent (const juce::File& f)
{
    auto list = getRecentProjects();
    list.removeString (f.getFullPathName());
    list.insert (0, f.getFullPathName());

    while (list.size() > 10)
        list.remove (list.size() - 1);

    getSettings().setValue ("recentProjects", list.joinIntoString ("|"));
    JumpList::update (list);
}

void MainComponent::showRecentMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (tr ("Projets récents"));

    for (auto& path : getRecentProjects())
    {
        juce::File f (path);
        m.addItem (f.getFileNameWithoutExtension(), [this, f]
        {
            if (confirmDiscardChanges())
            {
                closeEdit();
                loadEdit (f);
            }
        });
    }

    if (m.getNumItems() == 0)
        m.addItem (tr ("Aucun projet récent"), false, false, [] {});

    m.showMenuAsync ({});
}

juce::String MainComponent::projectName() const
{
    if (edit == nullptr)
        return {};

    return untitled ? juce::String ("Sans titre") : edit->editFileRetriever().getFileNameWithoutExtension();
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);

    auto status = getLocalBounds().removeFromBottom (22);
    g.setColour (Theme::panel);
    g.fillRect (status);
    g.setColour (Theme::border);
    g.fillRect (status.removeFromTop (1));

    g.setColour (Theme::textDim);
    g.setFont (Theme::font (12.0f));
    g.drawText (statusText, status.reduced (10, 0), juce::Justification::centredLeft);
    g.drawText (tr ("Espace lecture/stop  |  Ctrl+R enreg.  |  S couper  |  H humaniser  |  G caler  |  Glisser = sélection"),
                status.reduced (10, 0), juce::Justification::centredRight);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();

    if (splash != nullptr)
        splash->setBounds (r);

    toolbar.setBounds (r.removeFromTop (52));
    r.removeFromBottom (22);

    juce::Rectangle<int> upper = r;

    if (mixerVisible && mixerView != nullptr)
    {
        juce::Component* comps[] = { nullptr, &resizerBar, mixerView.get() };
        layout.layOutComponents (comps, 3, r.getX(), r.getY(), r.getWidth(), r.getHeight(), true, true);
        upper = r.withHeight (layout.getItemCurrentAbsoluteSize (0));
        resizerBar.setVisible (true);
        mixerView->setVisible (true);
    }
    else
    {
        resizerBar.setVisible (false);
        if (mixerView != nullptr)
            mixerView->setVisible (false);
    }

    transportBar.setBounds (upper.removeFromBottom (54));

    if (arrangeView != nullptr)
        arrangeView->setBounds (upper);
}

//==============================================================================
// Projets
//==============================================================================
void MainComponent::closeEdit()
{
    FloatingWindows::get().closeAll();   // fenêtres FX et éditeurs MIDI liés à ce projet
    measuresWindow = nullptr;            // les mesures concernent l'ancien projet

    // Fenêtres de plugins (elles peuvent contenir une barre de transport liée à la session)
    if (edit != nullptr)
        for (auto p : te::getAllPlugins (*edit, false))
            p->windowState->hideWindowForShutdown();
    transportBar.setSession (nullptr);
    mixerView = nullptr;
    arrangeView = nullptr;
    selection.deselectAll();

    if (edit != nullptr)
        edit->getTransport().stop (false, true);

    currentSession = nullptr;
    session = nullptr;
    edit = nullptr;

    // Projet jamais sauvegardé : son dossier temporaire part avec lui
    if (untitled && tempSessionDir != juce::File())
        tempSessionDir.deleteRecursively();

    tempSessionDir = juce::File();
}
bool MainComponent::confirmDiscardChanges()
{
    if (edit == nullptr || ! edit->hasChangedSinceSaved())
        return true;

    const int res = juce::AlertWindow::showYesNoCancelBox (juce::MessageBoxIconType::QuestionIcon, "Insomnia",
                                                           "Enregistrer les modifications de \"" + projectName() + "\" ?",
                                                           "Enregistrer", "Ne pas enregistrer", "Annuler", this, nullptr);
    if (res == 0)
        return false;

    if (res == 1)
        save();
    else
        getAutosaveFile().deleteFile();

    return true;
}

void MainComponent::newProject()
{
    if (! confirmDiscardChanges())
        return;

    closeEdit();

    tempSessionDir = getTempRoot().getChildFile ("Session-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S"))
                                  .getNonexistentSibling();
    tempSessionDir.createDirectory();
    untitled = true;

    edit = te::createEmptyEdit (engine, tempSessionDir.getChildFile ("Sans titre.tracktionedit"));
    edit->ensureNumberOfAudioTracks (2);

    int i = 0;
    for (auto* t : te::getAudioTracks (*edit))
    {
        t->setName ("Piste " + juce::String (i + 1));
        t->setColour (Theme::colourForIndex (i++));
    }

    loadEdit ({});
}
void MainComponent::openProject()
{
    if (! confirmDiscardChanges())
        return;

    juce::FileChooser fc ("Ouvrir un projet", getProjectsRoot(), "*.tracktionedit");

    if (fc.browseForFileToOpen())
    {
        closeEdit();
        loadEdit (fc.getResult());
    }
}
juce::File MainComponent::getAutosaveFile() const
{
    if (edit == nullptr)
        return {};

    auto f = edit->editFileRetriever();
    return f.getSiblingFile (f.getFileNameWithoutExtension() + ".autosave");
}

void MainComponent::loadEdit (const juce::File& file)
{
    if (file != juce::File())
    {
        // Sauvegarde automatique plus récente que le projet ? (plantage, coupure…)
        auto autosaveFile = file.getSiblingFile (file.getFileNameWithoutExtension() + ".autosave");

        if (autosaveFile.existsAsFile() && autosaveFile.getLastModificationTime() > file.getLastModificationTime())
        {
            const bool recover = juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Insomnia",
                tr ("Une sauvegarde automatique plus récente existe pour ce projet (")
                    + autosaveFile.getLastModificationTime().formatted ("%d/%m %H:%M")
                    + tr (").\nLa récupérer ? L'ancienne version sera gardée en .bak."),
                tr ("Récupérer"), "Ignorer", this, nullptr);

            if (recover)
            {
                file.copyFileTo (file.withFileExtension (".bak"));
                autosaveFile.copyFileTo (file);
            }

            autosaveFile.deleteFile();
        }

        untitled = false;
        edit = te::loadEditFromFile (engine, file);

        if (edit != nullptr)
            addToRecent (file);

        if (edit == nullptr)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Insomnia",
                                                    "Impossible d'ouvrir " + file.getFullPathName());
            newProject();
            return;
        }
    }

    edit->playInStopEnabled = true;   // permet d'entendre l'entrée même à l'arrêt
    Helpers::ensureMasterChain (*edit);
    ensureMetronome();
    ensureProjectFolders();

    for (auto* g : Helpers::getGroups (*edit))
        Helpers::ensureGroupMeter (*g);

    setupInputs();

    edit->getUndoManager().clearUndoHistory();
    te::EditFileOperations (*edit).save (true, true, false);

    session = std::make_unique<Session> (*edit, selection, getSettings().getBoolValue ("snapToBeats", true));
    currentSession = session.get();

    arrangeView = std::make_unique<ArrangeView> (*session);
    arrangeView->onExportSelection = [this] { exportWav (true); };
    arrangeView->onHumanize = [this] { humanize(); };
    arrangeView->keyForwarder = [this] (const juce::KeyPress& k) { return keyPressed (k); };
    addAndMakeVisible (*arrangeView);

    mixerView = std::make_unique<MixerView> (*edit, selection);
    addChildComponent (*mixerView);

    transportBar.setSession (session.get());

    if (splash != nullptr)
        splash->toFront (false);

    resized();
    updateTitle();
}

void MainComponent::save()
{
    if (edit == nullptr)
        return;

    // Premier enregistrement : on demande un nom et on crée le dossier du projet
    if (untitled)
    {
        saveAs();
        return;
    }

    te::EditFileOperations (*edit).save (true, true, false);
    getAutosaveFile().deleteFile();
    updateTitle();
}
bool MainComponent::askProjectName (juce::String& name)
{
    for (;;)
    {
        juce::AlertWindow w (tr ("Sauvegarder le projet"),
                             tr ("Nom du projet (un dossier à ce nom sera créé dans Documents/Insomnia/Projets) :"),
                             juce::MessageBoxIconType::NoIcon, this);
        w.addTextEditor ("name", name);
        w.addButton ("Sauvegarder", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w.addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        // Champ prêt à la saisie, texte sélectionné
        juce::Component::SafePointer<juce::TextEditor> ed (w.getTextEditor ("name"));
        juce::Timer::callAfterDelay (80, [ed]
        {
            if (ed != nullptr)
            {
                ed->grabKeyboardFocus();
                ed->selectAll();
            }
        });

        if (w.runModalLoop() != 1)
            return false;

        name = juce::File::createLegalFileName (w.getTextEditorContents ("name").trim());

        if (name.isEmpty())
            continue;

        auto dir = getProjectsRoot().getChildFile (name);

        if (! dir.exists() || dir == getProjectDir())
            return true;

        if (juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, tr ("Sauvegarder le projet"),
                                                tr ("Un projet « ") + name + tr (" » existe déjà. Le remplacer ?"),
                                                "Remplacer", "Choisir un autre nom", this, nullptr))
            return true;
    }
}

/** Copie les fichiers audio utilisés dans <nouveau dossier>/Audio, bascule l'edit sur le nouveau
    fichier projet, puis repointe les clips (chemins relatifs au nouveau fichier). */
void MainComponent::relocateMedia (const juce::File& newFile)
{
    const auto oldAudio = getProjectDir().getChildFile ("Audio");
    const auto newAudio = newFile.getParentDirectory().getChildFile ("Audio");
    newAudio.createDirectory();

    std::vector<std::pair<te::Clip::Ptr, juce::File>> moves;

    for (auto* t : te::getAudioTracks (*edit))
    {
        for (auto* c : t->getClips())
        {
            if (dynamic_cast<te::AudioClipBase*> (c) == nullptr)
                continue;

            auto src = c->getSourceFileReference().getFile();
            if (! src.existsAsFile())
                continue;

            auto target = src.isAChildOf (oldAudio) ? newAudio.getChildFile (src.getRelativePathFrom (oldAudio))
                                                    : newAudio.getChildFile (src.getFileName());

            if (target != src)
            {
                if (target.existsAsFile() && target.getSize() != src.getSize())
                    target = target.getNonexistentSibling();

                if (! target.existsAsFile())
                {
                    target.getParentDirectory().createDirectory();
                    src.copyFileTo (target);
                }
            }

            moves.emplace_back (c, target);
        }
    }

    edit->editFileRetriever = [newFile] { return newFile; };

    // Chemin relatif au dossier du projet (« Audio/prise.wav ») : le projet reste déplaçable
    for (auto& [clip, target] : moves)
        clip->getSourceFileReference().source = target.getRelativePathFrom (newFile.getParentDirectory())
                                                       .replaceCharacter ('\\', '/');
}

void MainComponent::saveAs()
{
    if (edit == nullptr)
        return;

    juce::String name = untitled ? juce::String ("Mon projet") : projectName();

    if (! askProjectName (name))
        return;

    edit->getTransport().stop (false, true);

    auto newDir = getProjectsRoot().getChildFile (name);
    auto newFile = newDir.getChildFile (name + ".tracktionedit");
    newDir.createDirectory();
    newDir.getChildFile ("Renders").createDirectory();
    getAutosaveFile().deleteFile();

    relocateMedia (newFile);

    if (! te::EditFileOperations (*edit).writeToFile (newFile, false))
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Insomnia",
                                                tr ("Impossible d'écrire ") + newFile.getFullPathName());
        return;
    }

    // On recharge depuis le nouveau dossier (le dossier temporaire disparaît avec l'ancien projet)
    edit->resetChangedStatus();
    closeEdit();
    loadEdit (newFile);
}
void MainComponent::autosave()
{
    if (edit == nullptr || ! edit->hasChangedSinceSaved())
        return;

    // Pas pendant la lecture : l'écriture du fichier pourrait faire craquer l'audio
    if (edit->getTransport().isPlaying() || edit->getTransport().isRecording())
        return;

    te::EditFileOperations (*edit).writeToFile (getAutosaveFile(), false);
}

void MainComponent::showExportMenu()
{
    if (session == nullptr || ! session->hasTimeSelection())
    {
        exportWav (false);
        return;
    }

    juce::PopupMenu m;
    m.addItem ("Tout le projet", [this] { exportWav (false); });
    m.addItem (tr ("La sélection (") + session->describeSelection() + ")", [this] { exportWav (true); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&toolbar.getExportButton()));
}

void MainComponent::exportWav (bool selectionOnly)
{
    if (edit == nullptr || session == nullptr)
        return;

    if (selectionOnly && ! session->hasTimeSelection())
        selectionOnly = false;

    if (edit->getLength() <= 0s)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Export", "Le projet est vide.");
        return;
    }

    // L'export va dans Renders : il faut donc que le projet ait son dossier
    if (untitled)
    {
        juce::AlertWindow::showMessageBox (juce::MessageBoxIconType::InfoIcon, "Export",
                                           tr ("Sauvegarde d'abord le projet : l'export ira dans son dossier Renders."), "OK", this);
        saveAs();

        if (untitled || session == nullptr)
            return;
    }

    const auto range = selectionOnly ? session->getTimeSelection() : te::TimeRange (0s, edit->getLength());
    auto renders = getProjectDir().getChildFile ("Renders");
    renders.createDirectory();

    auto baseName = projectName() + (selectionOnly ? " - " + session->describeSelection() : juce::String());
    auto def = renders.getChildFile (juce::File::createLegalFileName (baseName) + ".wav");
    if (def.exists())
        def = def.getNonexistentSibling();

    juce::FileChooser fc ("Exporter le mixage", def, "*.wav");

    if (! fc.browseForFileToSave (true))
        return;

    auto out = fc.getResult().withFileExtension (".wav");
    const bool wasLooping = edit->getTransport().looping.get();

    const bool ok = te::Renderer::renderToFile ({}, out, *edit, range, te::toBitSet (te::getAllTracks (*edit)), true, true, {}, true);

    edit->getTransport().looping = wasLooping;

    if (ok)
        out.revealToUser();
    else
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Export", tr ("L'export a échoué."));
}
void MainComponent::showMeasures()
{
    if (edit == nullptr)
        return;

    if (measuresWindow == nullptr)
    {
        measuresWindow = std::make_unique<MeasuresWindow>();
        measuresWindow->getView().onRefresh = [this] { runAnalysis(); };
    }

    measuresWindow->setVisible (true);
    measuresWindow->toFront (true);
    runAnalysis();
}

void MainComponent::runAnalysis()
{
    if (edit == nullptr || session == nullptr || measuresWindow == nullptr)
        return;

    auto& view = measuresWindow->getView();
    const bool sel = session->hasTimeSelection();
    const auto range = sel ? session->getTimeSelection() : te::TimeRange (0s, edit->getLength());

    const int secs = juce::roundToInt (range.getLength().inSeconds());
    const auto rangeText = (sel ? tr ("Sélection : ") + session->describeSelection() : tr ("Projet entier"))
                           + tr (" · durée ") + juce::String (secs / 60) + ":" + juce::String (secs % 60).paddedLeft ('0', 2)
                           + tr (" · survole un titre de colonne pour son explication");

    if (range.getLength().inSeconds() < 0.5)
    {
        view.setResults ({}, tr ("Projet vide : enregistre ou importe du son d'abord."));
        return;
    }

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Insomnia-Mesures");
    dir.deleteRecursively();
    dir.createDirectory();

    struct Job { TrackMeasures m; juce::File file; };
    auto jobs = std::make_shared<std::vector<Job>>();
    view.setBusy (tr ("Rendu des pistes..."));

    // Le master (avec ses effets), puis chaque piste seule (sans les effets du master)
    {
        Job j;
        j.m.name = "Master";
        j.m.isMaster = true;
        j.m.colour = Theme::accent;
        j.file = Analysis::renderForAnalysis (*edit, nullptr, range, dir.getChildFile ("master.wav"));
        jobs->push_back (j);
    }

    int n = 0;
    for (auto* t : te::getAudioTracks (*edit))
    {
        if (t->getClips().isEmpty() || t->isMuted (true))
            continue;

        Job j;
        j.m.name = t->getName();
        j.m.colour = Helpers::colourFor (*t);
        j.file = Analysis::renderForAnalysis (*edit, t, range, dir.getChildFile ("piste" + juce::String (++n) + ".wav"));
        jobs->push_back (j);
    }

    view.setBusy (tr ("Analyse en cours..."));
    juce::Component::SafePointer<MeasuresWindow> safe (measuresWindow.get());
    auto* eng = &engine;

    juce::Thread::launch ([jobs, safe, rangeText, eng]
    {
        std::vector<TrackMeasures> out;

        for (auto& j : *jobs)
        {
            if (j.file.existsAsFile())
                Analysis::measureFile (*eng, j.file, j.m);

            j.file.deleteFile();
            out.push_back (j.m);
        }

        juce::MessageManager::callAsync ([safe, rangeText, out = std::move (out)] () mutable
        {
            if (safe != nullptr)
                safe->getView().setResults (std::move (out), rangeText);
        });
    });
}

void MainComponent::importAudio()
{
    if (edit == nullptr || arrangeView == nullptr)
        return;

    auto& fm = engine.getAudioFileFormatManager().readFormatManager;
    juce::FileChooser fc ("Importer un fichier audio",
                          juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                          fm.getWildcardForAllFormats());

    if (! fc.browseForMultipleFilesToOpen())
        return;

    auto* track = getTargetTrack();

    if (track == nullptr)
    {
        edit->ensureNumberOfAudioTracks (1);
        track = te::getAudioTracks (*edit).getFirst();
    }

    auto t = session->getCursor();

    for (auto& f : fc.getResults())
    {
        arrangeView->insertAudioFile (*track, f, t);
        te::AudioFile af (engine, f);
        t = t + te::TimeDuration::fromSeconds (af.getLength());
    }
}

void MainComponent::openFiles (const juce::StringArray& paths)
{
    juce::Array<juce::File> audioFiles;

    for (auto& p : paths)
    {
        juce::File f (p.unquoted());

        if (! f.existsAsFile())
            continue;

        if (f.hasFileExtension (".tracktionedit"))
        {
            if (confirmDiscardChanges())
            {
                closeEdit();
                loadEdit (f);
            }
        }
        else if (engine.getAudioFileFormatManager().readFormatManager.findFormatForFileExtension (f.getFileExtension()) != nullptr)
        {
            audioFiles.add (f);
        }
    }

    if (audioFiles.isEmpty() || edit == nullptr || arrangeView == nullptr)
        return;

    auto* track = getTargetTrack();

    if (track == nullptr)
    {
        edit->ensureNumberOfAudioTracks (1);
        track = te::getAudioTracks (*edit).getFirst();
    }

    auto t = session->getCursor();

    for (auto& f : audioFiles)
    {
        arrangeView->insertAudioFile (*track, f, t);
        t = t + te::TimeDuration::fromSeconds (te::AudioFile (engine, f).getLength());
    }
}

void MainComponent::showPluginScanner()
{
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Plugins VST3 (clique sur Options > Scanner)";
    o.dialogBackgroundColour = Theme::panel;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;

    auto& pm = engine.getPluginManager();
    auto* list = new juce::PluginListComponent (pm.pluginFormatManager, pm.knownPluginList,
                                                engine.getTemporaryFileManager().getTempFile ("PluginScanDeadMansPedal"),
                                                std::addressof (getSettings()), true);
    list->setSize (800, 560);
    o.content.setOwned (list);
    o.launchAsync();
}

void MainComponent::showAudioSettings()
{
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = juce::String::fromUTF8 ("Réglages audio");
    o.dialogBackgroundColour = Theme::panel;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;

    auto* selector = new juce::AudioDeviceSelectorComponent (engine.getDeviceManager().deviceManager,
                                                             0, 64, 1, 64, false, false, true, false);
    selector->setSize (520, 460);
    o.content.setOwned (selector);
    o.launchAsync();
}


te::AudioTrack* MainComponent::getTargetTrack()
{
    if (edit == nullptr)
        return nullptr;

    auto* sel = selection.getSelectedObject (0);

    if (auto* t = dynamic_cast<te::AudioTrack*> (sel))
        return t;

    if (auto* c = dynamic_cast<te::Clip*> (sel))
        return dynamic_cast<te::AudioTrack*> (c->getTrack());

    return te::getAudioTracks (*edit).getFirst();
}

void MainComponent::deleteSelection()
{
    auto* sel = selection.getSelectedObject (0);
    selection.deselectAll();

    if (auto* c = dynamic_cast<te::Clip*> (sel))
        c->removeFromParent();
    else if (auto* t = dynamic_cast<te::Track*> (sel); t != nullptr && (t->isAudioTrack() || t->isFolderTrack()))
        edit->deleteTrack (t);
}

void MainComponent::duplicateSelectedTrack()
{
    if (auto* t = getTargetTrack())
        if (auto copy = Helpers::duplicateTrack (*t))
            selection.selectOnly (copy.get());
}

void MainComponent::groupSelectedTrack()
{
    auto* t = dynamic_cast<te::Track*> (selection.getSelectedObject (0));

    if (t == nullptr || ! (t->isAudioTrack() || t->isFolderTrack()))
        t = getTargetTrack();

    if (t != nullptr)
        if (auto* g = Helpers::createGroup (*edit, t->getParentTrack(), t))
        {
            Helpers::moveIntoGroup (*t, *g);
            selection.selectOnly (g);
        }
}

void MainComponent::humanize()
{
    if (edit == nullptr || session == nullptr)
        return;

    // Portée : clip sélectionné > clips de la sélection de mesures > clips de la piste sélectionnée
    juce::Array<te::Clip*> clips;
    juce::String scope;

    if (auto* c = dynamic_cast<te::Clip*> (selection.getSelectedObject (0)))
    {
        clips.add (c);
        scope = tr ("le clip sélectionné");
    }
    else if (session->hasTimeSelection())
    {
        for (auto* t : te::getAudioTracks (*edit))
            for (auto* c : t->getClips())
                if (session->getTimeSelection().contains (c->getPosition().getStart()))
                    clips.add (c);

        scope = juce::String (clips.size()) + tr (" clip(s) de la sélection (") + session->describeSelection() + ")";
    }
    else if (auto* t = dynamic_cast<te::AudioTrack*> (selection.getSelectedObject (0)))
    {
        clips.addArray (t->getClips());
        scope = juce::String (clips.size()) + tr (" clip(s) de « ") + t->getName() + tr (" »");
    }

    if (clips.isEmpty())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Humaniser",
                                                tr ("Sélectionne un clip, une piste ou une plage de mesures."));
        return;
    }

    juce::AlertWindow w ("Humaniser", tr ("Petites variations aléatoires sur ") + scope
                                       + tr (".\n(Pour les notes MIDI, viendra avec les pistes MIDI.)"),
                         juce::MessageBoxIconType::NoIcon, this);

    juce::Slider timing, level;
    for (auto* sl : { &timing, &level })
    {
        sl->setSliderStyle (juce::Slider::LinearHorizontal);
        sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
        sl->setSize (360, 30);
    }

    timing.setRange (0.0, 50.0, 1.0);
    timing.setValue (getSettings().getDoubleValue ("humanizeMs", 10.0));
    timing.setTextValueSuffix (" ms");
    level.setRange (0.0, 6.0, 0.1);
    level.setValue (getSettings().getDoubleValue ("humanizeDb", 1.0));
    level.setTextValueSuffix (" dB");

    w.addTextBlock (tr ("Décalage maximal (avance ou retard) :"));
    w.addCustomComponent (&timing);
    w.addTextBlock ("Variation de volume maximale :");
    w.addCustomComponent (&level);
    w.addButton ("Humaniser", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w.addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    if (w.runModalLoop() != 1)
        return;

    getSettings().setValue ("humanizeMs", timing.getValue());
    getSettings().setValue ("humanizeDb", level.getValue());

    edit->getUndoManager().beginNewTransaction ("Humaniser");
    juce::Random rnd;

    for (auto* c : clips)
    {
        const double shift = (rnd.nextDouble() * 2.0 - 1.0) * timing.getValue() / 1000.0;
        auto start = c->getPosition().getStart() + te::TimeDuration::fromSeconds (shift);
        c->setStart (juce::jmax (te::TimePosition(), start), false, true);

        if (auto* ac = dynamic_cast<te::AudioClipBase*> (c))
            ac->setGainDB (ac->getGainDB() + (float) ((rnd.nextDouble() * 2.0 - 1.0) * level.getValue()));
    }
}

void MainComponent::splitAtCursor()
{
    if (edit == nullptr)
        return;

    const auto t = edit->getTransport().getPosition();
    auto* sel = selection.getSelectedObject (0);

    if (auto* c = dynamic_cast<te::Clip*> (sel))
    {
        if (c->getPosition().time.contains (t))
            if (auto* ct = dynamic_cast<te::ClipTrack*> (c->getTrack()))
                ct->splitClip (*c, t);

        return;
    }

    if (auto* track = getTargetTrack())
        for (auto* c : track->getClips())
            if (c->getPosition().time.contains (t))
            {
                track->splitClip (*c, t);
                break;
            }
}

//==============================================================================
// Réglages et affichage
//==============================================================================
void MainComponent::setupInputs()
{
    auto& dm = engine.getDeviceManager();

    // Première fois avec ce type de carte son : entrées séparées en mono (1, 2…) plutôt qu'en paires
    if (auto* type = dm.deviceManager.getCurrentDeviceTypeObject())
    {
        const auto key = "monoInputs_" + type->getTypeName();

        if (! getSettings().getBoolValue (key, false) && dm.getNumWaveInDevices() > 0)
        {
            getSettings().setValue (key, true);
            dm.setAllWaveInputsToNumChannels (1);
        }
    }

    // Écoute des entrées audio coupée par défaut (sinon le souffle du préampli et le larsen
    // partent dans les enceintes dès qu'une piste est armée) ; bouton casque pour l'activer
    const bool firstMonitorSetup = ! getSettings().getBoolValue ("audioMonitorOffByDefault", false);
    getSettings().setValue ("audioMonitorOffByDefault", true);

    for (int i = 0; i < dm.getNumWaveInDevices(); ++i)
    {
        if (auto* wip = dm.getWaveInDevice (i))
        {
            if (firstMonitorSetup || wip->getMonitorMode() == te::InputDevice::MonitorMode::on)
                wip->setMonitorMode (te::InputDevice::MonitorMode::off);

            if (! wip->isEnabled())
                wip->setEnabled (true);
        }
    }

    // Claviers MIDI : actifs, avec écoute automatique quand la piste est armée
    for (int i = 0; i < dm.getNumMidiInDevices(); ++i)
    {
        if (auto mi = dm.getMidiInDevice (i))
        {
            if (! mi->isEnabled())
                mi->setEnabled (true);

            if (mi->getMonitorMode() == te::InputDevice::MonitorMode::on)
                mi->setMonitorMode (te::InputDevice::MonitorMode::automatic);
        }
    }

    if (edit != nullptr)
    {
        edit->getTransport().ensureContextAllocated();
        edit->restartPlayback();
    }
}

void MainComponent::setMixerVisible (bool b)
{
    mixerVisible = b;
    toolbar.setMixerVisible (b);
    getSettings().setValue ("mixerVisible", b);
    resized();
}

void MainComponent::setSnap (bool b)
{
    getSettings().setValue ("snapToBeats", b);
    toolbar.setSnap (b);

    if (session != nullptr)
        session->setSnap (b);
}

void MainComponent::toggleTheme()
{
    Theme::setDark (! Theme::isDark);
    getSettings().setValue ("darkTheme", Theme::isDark);
    lookAndFeel.applyTheme();

    if (auto* top = getTopLevelComponent())
    {
        top->sendLookAndFeelChange();
        top->repaint();
    }
}

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &engine.getDeviceManager())
    {
        setupInputs();
        updateTitle();
    }
}

void MainComponent::updateTitle()
{
    if (edit == nullptr)
        return;

    const bool dirty = edit->hasChangedSinceSaved();

    if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
        w->setName ("Insomnia - " + projectName() + (dirty ? " *" : ""));

    auto& dm = engine.getDeviceManager();
    auto newStatus = (untitled ? tr ("Projet non sauvegardé (Ctrl+S pour lui donner un nom)")
                               : getProjectDir().getFullPathName())
                   + "    |    " + juce::String (dm.getSampleRate() / 1000.0, 1) + " kHz, "
                   + juce::String (dm.getBlockSize()) + tr (" échantillons")
                   + "    |    CPU " + juce::String (juce::roundToInt (dm.getCpuUsage() * 100.0f)) + " %";

    if (newStatus != statusText)
    {
        statusText = newStatus;
        repaint (getLocalBounds().removeFromBottom (22));
    }
}

void MainComponent::timerCallback()
{
    updateTitle();

    // Sauvegarde automatique toutes les 2 minutes (fichier .autosave à côté du projet)
    if (++autosaveCounter >= 240)
    {
        autosaveCounter = 0;
        autosave();
    }
}

//==============================================================================
// Raccourcis clavier
//==============================================================================
bool MainComponent::keyPressed (const juce::KeyPress& k)
{
    if (edit == nullptr || session == nullptr)
        return false;

    if (splash != nullptr)
    {
        splash = nullptr;
        return true;
    }

    auto& transport = edit->getTransport();
    const auto mods = k.getModifiers();
    const auto code = k.getKeyCode();
    const bool cmd = mods.isCommandDown();
    const auto ch = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());

    if (code == juce::KeyPress::spaceKey)
    {
        if (cmd) session->pause();
        else     session->togglePlay();   // arrête aussi l'enregistrement
        return true;
    }

    if (code == juce::KeyPress::escapeKey)
    {
        session->clearTimeSelection();
        return true;
    }

    if (cmd)
    {
        // Avec Ctrl, le caractère tapé est un code de contrôle : on se fie au code de touche
        switch (juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) code))
        {
            case 'n': newProject(); return true;
            case 'o': openProject(); return true;
            case 's': if (mods.isShiftDown()) saveAs(); else save(); return true;
            case 'e': exportWav (mods.isShiftDown()); return true;
            case 'r': session->toggleRecord(); return true;
            case 'g': groupSelectedTrack(); return true;
            case 't': if (arrangeView) arrangeView->addTrack(); return true;
            case 'i': importAudio(); return true;
            case 'd': duplicateSelectedTrack(); return true;
            case 'm': setMixerVisible (! mixerVisible); return true;
            case 'y': edit->getUndoManager().redo(); return true;
            case 'z':
                if (mods.isShiftDown()) edit->getUndoManager().redo();
                else                    edit->getUndoManager().undo();
                return true;
            default: break;
        }
        return false;
    }

    if (code == juce::KeyPress::homeKey || ch == 'w') { session->goToStart(); return true; }
    if (code == juce::KeyPress::endKey)               { session->setCursor (toPosition (edit->getLength())); return true; }
    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) { deleteSelection(); return true; }

    switch (ch)
    {
        case 'r': session->toggleRecord(); return true;
        case 'l': transport.looping = ! transport.looping.get(); if (arrangeView) arrangeView->repaintLanes(); return true;
        case 'c': edit->clickTrackEnabled = ! edit->clickTrackEnabled.get(); return true;
        case 's': splitAtCursor(); return true;
        case 'h': humanize(); return true;
        case 't': transportBar.tap(); return true;
        case 'g': setSnap (! session->snapToBeats); return true;
        case '+': case '=': if (arrangeView) arrangeView->zoomOnPlayhead (1.4); return true;
        case '-':           if (arrangeView) arrangeView->zoomOnPlayhead (1.0 / 1.4); return true;
        case 'f':           if (arrangeView) arrangeView->zoomToFit(); return true;
        default: break;
    }

    return false;
}
