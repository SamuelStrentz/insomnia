#include "TransportBar.h"

TransportBar::TransportBar()
{
    for (auto* b : { &toStartButton, &stopButton, &pauseButton, &playButton, &recordButton, &loopButton, &clickButton })
    {
        b->setWantsKeyboardFocus (false);   // l'espace doit lancer la lecture, pas « cliquer » le dernier bouton
        addAndMakeVisible (b);
    }

    toStartButton.onClick = [this] { if (session) session->goToStart(); };
    stopButton.onClick    = [this] { if (session) session->stop(); };
    pauseButton.onClick   = [this] { if (session) session->pause(); };
    playButton.onClick    = [this] { if (session) session->togglePlay(); };
    recordButton.onClick  = [this] { if (session) session->toggleRecord(); };

    loopButton.onClick = [this]
    {
        if (edit == nullptr) return;
        edit->getTransport().looping = ! edit->getTransport().looping.get();
        updateButtons();
    };

    clickButton.onClick = [this]
    {
        if (edit == nullptr) return;

        if (auto* m = Helpers::getMetronome (*edit))
        {
            m->enabled = ! m->enabled.get();
            m->syncToAudioThread();
        }

        updateButtons();
    };
    clickButton.onRightClick = [this] { showMetronomeMenu(); };

    timeLabel.setFont (Theme::font (22.0f, true));
    timeLabel.setJustificationType (juce::Justification::centred);
    beatsLabel.setFont (Theme::font (12.0f));
    beatsLabel.setJustificationType (juce::Justification::centred);

    bpmLabel.setFont (Theme::font (17.0f, true));
    bpmLabel.setJustificationType (juce::Justification::centred);
    bpmLabel.setEditable (false, true, false);
    bpmLabel.setTooltip ("Double-clic pour changer le tempo");
    bpmLabel.onTextChange = [this]
    {
        if (edit == nullptr) return;
        const auto v = juce::jlimit (20.0, 400.0, bpmLabel.getText().getDoubleValue());

        if (auto* tempo = edit->tempoSequence.getTempo (0))
            tempo->setBpm (v);

        bpmLabel.setText (juce::String (v, 1), juce::dontSendNotification);
    };

    tapButton.setTooltip (tr ("Tape au moins 3 fois en rythme pour régler le tempo (touche T)"));
    tapButton.setWantsKeyboardFocus (false);
    tapButton.setTriggeredOnMouseDown (true);   // plus précis : le tap compte à l'appui
    tapButton.onClick = [this] { tap(); };
    addAndMakeVisible (tapButton);

    sigLabel.setFont (Theme::font (17.0f, true));
    sigLabel.setJustificationType (juce::Justification::centred);
    sigLabel.setTooltip ("Clic : choisir la signature rythmique");
    sigLabel.setInterceptsMouseClicks (false, false);

    bpmCaption.setText ("BPM", juce::dontSendNotification);
    sigCaption.setText ("SIGNATURE", juce::dontSendNotification);

    for (auto* l : { &bpmCaption, &sigCaption })
    {
        l->setFont (Theme::font (10.5f, true));
        l->setJustificationType (juce::Justification::centred);
        l->setInterceptsMouseClicks (false, false);
    }

    for (auto* l : { &timeLabel, &beatsLabel, &bpmLabel, &bpmCaption, &sigLabel, &sigCaption })
        addAndMakeVisible (l);

    lookAndFeelChanged();
    startTimerHz (30);
}

TransportBar::~TransportBar()
{
    setSession (nullptr);
}

void TransportBar::lookAndFeelChanged()
{
    for (auto* l : { &beatsLabel, &bpmCaption, &sigCaption })
        l->setColour (juce::Label::textColourId, Theme::textDim);

    for (auto* l : { &timeLabel, &bpmLabel, &sigLabel })
        l->setColour (juce::Label::textColourId, Theme::text);

    repaint();
}

void TransportBar::setSession (Session* s)
{
    if (session != nullptr)
    {
        session->removeChangeListener (this);
        edit->getTransport().removeChangeListener (this);
    }

    session = s;
    edit = s != nullptr ? &s->edit : nullptr;

    if (session != nullptr)
    {
        session->addChangeListener (this);
        edit->getTransport().addChangeListener (this);
    }

    timerCallback();
    updateButtons();
}

void TransportBar::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    g.setColour (Theme::border);
    g.fillRect (getLocalBounds().removeFromTop (1));
    g.fillRect (getLocalBounds().removeFromBottom (1));

    auto box = [&] (juce::Rectangle<int> r)
    {
        g.setColour (Theme::panelLight);
        g.fillRoundedRectangle (r.toFloat(), 7.0f);
        g.setColour (Theme::border);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 7.0f, 1.0f);
    };

    box (counterArea);
    box (bpmArea);
    box (sigArea);
}

void TransportBar::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    const int b = r.getHeight();
    auto place = [&] (juce::Component& c, int w) { c.setBounds (r.removeFromLeft (w)); r.removeFromLeft (4); };

    place (toStartButton, b);
    place (stopButton, b);
    place (pauseButton, b);
    place (playButton, b + 12);
    place (recordButton, b);
    r.removeFromLeft (8);
    place (loopButton, b);
    place (clickButton, b);
    r.removeFromLeft (14);

    counterArea = r.removeFromLeft (180);
    auto c = counterArea.reduced (8, 3);
    timeLabel.setBounds (c.removeFromTop (c.getHeight() * 6 / 10));
    beatsLabel.setBounds (c);
    r.removeFromLeft (8);

    bpmArea = r.removeFromLeft (78);
    auto ba = bpmArea.reduced (2, 3);
    bpmLabel.setBounds (ba.removeFromTop (ba.getHeight() * 6 / 10));
    bpmCaption.setBounds (ba);
    r.removeFromLeft (4);
    tapButton.setBounds (r.removeFromLeft (44).reduced (0, 6));
    r.removeFromLeft (8);

    sigArea = r.removeFromLeft (84);
    auto sa = sigArea.reduced (2, 3);
    sigLabel.setBounds (sa.removeFromTop (sa.getHeight() * 6 / 10));
    sigCaption.setBounds (sa);
}

void TransportBar::tap()
{
    if (edit == nullptr)
        return;

    const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;

    // Plus de 2 s depuis le dernier tap : on recommence une mesure
    if (! tapTimes.isEmpty() && now - tapTimes.getLast() > 2.0)
        tapTimes.clear();

    tapTimes.add (now);
    while (tapTimes.size() > 8)
        tapTimes.remove (0);

    if (tapTimes.size() >= 3)
    {
        const double interval = (tapTimes.getLast() - tapTimes.getFirst()) / (tapTimes.size() - 1);
        const double bpm = juce::jlimit (20.0, 400.0, std::round (600.0 / interval) / 10.0);

        if (auto* tempo = edit->tempoSequence.getTempo (0))
            tempo->setBpm (bpm);

        bpmLabel.setText (juce::String (bpm, 1), juce::dontSendNotification);
    }

    tapButton.setButtonText (tapTimes.size() < 3 ? "Tap " + juce::String (tapTimes.size()) : juce::String ("Tap"));
}

void TransportBar::mouseDown (const juce::MouseEvent& e)
{
    if (sigArea.contains (e.getPosition()))
        showSignatureMenu();
}

void TransportBar::showSignatureMenu()
{
    if (edit == nullptr)
        return;

    auto current = sigLabel.getText();
    juce::PopupMenu m;
    m.addSectionHeader ("Signature rythmique");

    for (auto s : { "2/4", "3/4", "4/4", "5/4", "6/4", "3/8", "5/8", "6/8", "7/8", "9/8", "12/8", "7/16", "9/16", "11/16" })
        m.addItem (s, true, current == s, [this, sig = juce::String (s)] { setSignature (sig); });

    m.addSeparator();
    m.addItem (tr ("Autre..."), [this]
    {
        auto* w = new juce::AlertWindow ("Signature rythmique", tr ("Format n/d, par exemple 15/16"), juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("sig", sigLabel.getText());
        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int res)
        {
            if (res == 1)
                setSignature (w->getTextEditorContents ("sig"));
        }), true);
    });

    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (sigArea)));
}

void TransportBar::setSignature (const juce::String& s)
{
    const int num = s.upToFirstOccurrenceOf ("/", false, false).getIntValue();
    const int den = s.fromFirstOccurrenceOf ("/", false, false).getIntValue();
    const bool validDen = den == 2 || den == 4 || den == 8 || den == 16 || den == 32;

    if (edit == nullptr || num < 1 || num > 32 || ! validDen)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Signature",
                                                tr ("Signature invalide. Exemple : 3/4, 6/8, 9/16 (dénominateur 2, 4, 8, 16 ou 32)."));
        return;
    }

    if (auto* ts = edit->tempoSequence.getTimeSig (0))
        ts->setStringTimeSig (juce::String (num) + "/" + juce::String (den));

    timerCallback();

    if (auto* p = getParentComponent())
        p->repaint();
}

void TransportBar::timerCallback()
{
    if (edit == nullptr)
        return;

    auto pos = edit->getTransport().getPosition();
    timeLabel.setText (Helpers::formatTime (pos.inSeconds()), juce::dontSendNotification);
    beatsLabel.setText ("Mesure " + Helpers::formatBarsBeats (*edit, pos), juce::dontSendNotification);

    if (! bpmLabel.isBeingEdited())
        if (auto* tempo = edit->tempoSequence.getTempo (0))
            bpmLabel.setText (juce::String (tempo->getBpm(), 1), juce::dontSendNotification);

    if (auto* ts = edit->tempoSequence.getTimeSig (0))
        sigLabel.setText (ts->getStringTimeSig(), juce::dontSendNotification);
}

void TransportBar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    updateButtons();
}

void TransportBar::updateButtons()
{
    if (edit == nullptr || session == nullptr)
    {
        for (auto* b : { &playButton, &pauseButton, &recordButton, &loopButton, &clickButton })
            b->setToggleState (false, juce::dontSendNotification);
        return;
    }

    auto& t = edit->getTransport();
    playButton.setToggleState (t.isPlaying() && ! t.isRecording(), juce::dontSendNotification);
    pauseButton.setToggleState (session->isPaused(), juce::dontSendNotification);
    recordButton.setToggleState (t.isRecording(), juce::dontSendNotification);
    loopButton.setToggleState (t.looping.get(), juce::dontSendNotification);
    auto* metro = Helpers::getMetronome (*edit);
    clickButton.setToggleState (metro != nullptr && metro->enabled.get(), juce::dontSendNotification);
    repaint();
}

//==============================================================================
// Menu du métronome (clic droit)
//==============================================================================
namespace
{
    /** Curseur de volume intégré au menu. */
    struct VolumeItem : public juce::PopupMenu::CustomComponent
    {
        explicit VolumeItem (MetronomePlugin& m) : CustomComponent (false), metro (m)
        {
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
            slider.setRange (-40.0, 6.0, 0.5);
            slider.setTextValueSuffix (" dB");
            slider.setValue (metro.gainDb.get(), juce::dontSendNotification);
            slider.onValueChange = [this]
            {
                metro.gainDb = (float) slider.getValue();
                metro.syncToAudioThread();
            };
            addAndMakeVisible (slider);
        }

        void getIdealSize (int& w, int& h) override { w = 250; h = 32; }
        void resized() override { slider.setBounds (getLocalBounds().reduced (12, 4)); }

        MetronomePlugin& metro;
        juce::Slider slider;
    };
}

void TransportBar::showMetronomeMenu()
{
    if (edit == nullptr)
        return;

    auto* metro = Helpers::getMetronome (*edit);
    if (metro == nullptr)
        return;

    juce::PopupMenu m;
    te::Plugin::Ptr keep (metro);
    auto update = [this, keep]
    {
        if (auto* mp = dynamic_cast<MetronomePlugin*> (keep.get()))
            mp->syncToAudioThread();
        updateButtons();
    };

    m.addItem (tr ("Métronome activé (C)"), true, metro->enabled.get(), [metro, update] { metro->enabled = ! metro->enabled.get(); update(); });

    m.addSectionHeader ("Volume du clic");
    m.addCustomItem (9999, std::make_unique<VolumeItem> (*metro), nullptr, "Volume");

    m.addSectionHeader ("Clic sur");
    const std::pair<int, const char*> subs[] = { { 1, "Chaque temps (noire)" }, { 2, "Chaque croche" },
                                                 { 3, "Chaque triolet" }, { 4, "Chaque double croche" } };
    for (auto& [n, label] : subs)
        m.addItem (label, true, metro->subdivision.get() == n, [metro, update, n = n] { metro->subdivision = n; update(); });

    m.addSeparator();
    m.addItem ("Accentuer le premier temps", true, metro->accent.get(), [metro, update] { metro->accent = ! metro->accent.get(); update(); });
    m.addItem ("Seulement pendant l'enregistrement", true, metro->recordingOnly.get(),
               [metro, update] { metro->recordingOnly = ! metro->recordingOnly.get(); update(); });

    m.addSectionHeader (tr ("Avant d'enregistrer (pré-compte)"));
    auto* e = edit;
    const auto current = e->getCountInMode();
    m.addItem (tr ("Pas de pré-compte"), true, current == te::Edit::CountIn::none,   [e] { e->setCountInMode (te::Edit::CountIn::none); });
    m.addItem ("1 mesure de clic",        true, current == te::Edit::CountIn::oneBar, [e] { e->setCountInMode (te::Edit::CountIn::oneBar); });
    m.addItem ("2 mesures de clic",       true, current == te::Edit::CountIn::twoBar, [e] { e->setCountInMode (te::Edit::CountIn::twoBar); });

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&clickButton));
}
