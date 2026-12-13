#include "MixerView.h"

//==============================================================================
// ChannelStrip
//==============================================================================
ChannelStrip::ChannelStrip (te::Edit& e, te::SelectionManager& sm, te::Track* t)
    : edit (e), selection (sm), track (t)
{
    nameLabel.setText (isMaster() ? juce::String ("MASTER") : track->getName(), juce::dontSendNotification);
    nameLabel.setFont (Theme::font (13.0f, true));
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setEditable (false, ! isMaster(), false);
    nameLabel.onTextChange = [this] { if (track) track->setName (nameLabel.getText()); };
    nameLabel.addMouseListener (this, false);
    addAndMakeVisible (nameLabel);

    dbLabel.setFont (Theme::font (11.5f));
    dbLabel.setJustificationType (juce::Justification::centred);
    dbLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (dbLabel);

    fxButton.onClick = [this]
    {
        PluginMenus::showFxPanel (edit, isMaster() ? edit.getMasterPluginList() : track->pluginList,
                                  "Effets - " + (isMaster() ? juce::String ("Master") : track->getName()),
                                  audio() != nullptr, fxButton);
    };
    addAndMakeVisible (fxButton);

    TrackControls::setupPanSlider (pan);
    pan.onValueChange = [this] { if (auto* v = getVolume()) v->setPan ((float) pan.getValue()); };
    addAndMakeVisible (pan);

    TrackControls::setupVolumeSlider (fader);
    fader.onValueChange = [this] { if (auto* v = getVolume()) v->setVolumeDb ((float) fader.getValue()); };
    addAndMakeVisible (fader);

    if (isMaster())
    {
        if (auto* m = Helpers::getMasterMeter (edit))
            meter.attachTo (&m->measurer);
    }
    else
    {
        if (auto* m = Helpers::getMeterOf (*track))
            meter.attachTo (&m->measurer);

        muteButton.onClick = [this] { track->setMute (! track->isMuted (false)); };
        soloButton.onClick = [this] { track->setSolo (! track->isSolo (false)); };
        addAndMakeVisible (muteButton);
        addAndMakeVisible (soloButton);

        if (auto* a = audio())
        {
            te::AudioTrack::Ptr at (a);
            armButton.onClick  = [at] { Helpers::setArmed (*at, ! Helpers::isArmed (*at)); };
            inputButton.onClick = [this, at] { TrackControls::showInputMenu (at, &inputButton); };
            addSendButton.setTooltip (tr ("Envoyer vers un bus (réverbe partagée...)"));
            addSendButton.onClick = [this, at]
            {
                TrackControls::createSendMenu (at).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addSendButton));
            };

            for (auto* b : { &armButton, &inputButton, &addSendButton })
                addAndMakeVisible (b);
        }
    }

    addAndMakeVisible (meter);

    for (auto* c : getChildren())
        if (dynamic_cast<juce::Label*> (c) == nullptr)
            c->setWantsKeyboardFocus (false);

    lookAndFeelChanged();
    rebuildSends();
    timerCallback();
    startTimerHz (8);
}

ChannelStrip::~ChannelStrip()
{
    meter.detach();
}

te::VolumeAndPanPlugin* ChannelStrip::getVolume() const
{
    return isMaster() ? Helpers::getMasterVolume (edit) : Helpers::getVolumeOf (*track);
}

juce::String ChannelStrip::parentName() const
{
    if (track != nullptr)
        if (auto* g = Helpers::getParentGroup (*track))
            return g->getName();

    return {};
}

void ChannelStrip::lookAndFeelChanged()
{
    TrackControls::styleStateButtons (armButton, muteButton, soloButton);
    dbLabel.setColour (juce::Label::textColourId, Theme::textDim);
    fader.setColour (juce::Slider::trackColourId, isMaster() ? Theme::accent : Helpers::colourFor (*track));

    for (auto* row : sendRows)
        row->label.setColour (juce::Label::textColourId, Theme::textDim);

    repaint();
}

void ChannelStrip::rebuildSends()
{
    sendRows.clear();

    if (audio() == nullptr || isBus())
    {
        addSendButton.setVisible (false);
        resized();
        return;
    }

    addSendButton.setVisible (true);

    for (auto* s : Helpers::getSends (*audio()))
    {
        auto* row = sendRows.add (new SendRow());
        row->send = s;

        row->knob.setRange (-60.0, 6.0, 0.1);
        row->knob.setSkewFactorFromMidPoint (-12.0);
        row->knob.setDoubleClickReturnValue (true, 0.0);
        row->knob.setTextValueSuffix (" dB");
        row->knob.setPopupDisplayEnabled (true, true, nullptr);
        row->knob.setValue (s->getGainDb(), juce::dontSendNotification);
        row->knob.setTooltip (tr ("Niveau d'envoi (clic droit : supprimer l'envoi)"));
        row->knob.setWantsKeyboardFocus (false);
        row->knob.onValueChange = [row] { if (auto* sp = row->get()) sp->setGainDb ((float) row->knob.getValue()); };
        row->knob.addMouseListener (this, false);
        addAndMakeVisible (row->knob);

        row->label.setText (s->getBusName(), juce::dontSendNotification);
        row->label.setFont (Theme::font (11.0f));
        row->label.setColour (juce::Label::textColourId, Theme::textDim);
        row->label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (row->label);
    }

    resized();
}

void ChannelStrip::paint (juce::Graphics& g)
{
    const bool selected = track != nullptr && selection.isSelected (track.get());
    auto r = getLocalBounds().reduced (2, 0);

    g.setColour (selected ? Theme::laneSelected : Theme::panel);
    g.fillRoundedRectangle (r.toFloat(), 6.0f);
    g.setColour (Theme::border);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.0f, 1.0f);

    g.setColour (isMaster() ? Theme::accent : Helpers::colourFor (*track));
    g.fillRoundedRectangle (r.removeFromTop (5).toFloat(), 2.0f);

    // Étiquette sous le nom : BUS, GROUPE, ou le groupe parent
    juce::String tag = isBus() ? juce::String ("BUS") : (groupTrack() != nullptr ? juce::String ("GROUPE") : juce::String());
    if (tag.isEmpty() && parentName().isNotEmpty())
        tag = juce::String::fromUTF8 ("\xe2\x96\xb8 ") + parentName();

    if (tag.isNotEmpty())
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (10.0f, true));
        g.drawText (tag, getLocalBounds().reduced (6, 0).withHeight (14).translated (0, 26), juce::Justification::centred, true);
    }
}

void ChannelStrip::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    r.removeFromTop (3);

    nameLabel.setBounds (r.removeFromTop (20));
    const bool hasTag = isBus() || groupTrack() != nullptr || parentName().isNotEmpty();
    r.removeFromTop (hasTag ? 12 : 2);
    fxButton.setBounds (r.removeFromTop (20));
    r.removeFromTop (4);

    // Envois
    for (auto* row : sendRows)
    {
        auto line = r.removeFromTop (22);
        row->knob.setBounds (line.removeFromLeft (22));
        line.removeFromLeft (3);
        row->label.setBounds (line);
        r.removeFromTop (2);
    }

    if (addSendButton.isVisible())
    {
        addSendButton.setBounds (r.removeFromTop (18));
        r.removeFromTop (4);
    }

    // Bas : entrée, M/S/Rec, dB
    if (! isMaster())
    {
        const bool recordable = audio() != nullptr && ! isBus();
        inputButton.setVisible (recordable);
        armButton.setVisible (recordable);

        if (inputButton.isVisible())
        {
            inputButton.setBounds (r.removeFromBottom (20));
            r.removeFromBottom (4);
        }

        auto buttons = r.removeFromBottom (22);
        const int n = recordable ? 3 : 2;
        const int bw = (buttons.getWidth() - 3 * (n - 1)) / n;
        muteButton.setBounds (buttons.removeFromLeft (bw));
        buttons.removeFromLeft (3);
        soloButton.setBounds (buttons.removeFromLeft (bw));
        buttons.removeFromLeft (3);
        if (recordable)
            armButton.setBounds (buttons);
        r.removeFromBottom (4);
    }

    dbLabel.setBounds (r.removeFromBottom (16));
    r.removeFromBottom (2);

    pan.setBounds (r.removeFromTop (30).withSizeKeepingCentre (30, 30));
    r.removeFromTop (4);

    auto faderArea = r;
    meter.setBounds (faderArea.removeFromRight (12));
    faderArea.removeFromRight (4);
    fader.setBounds (faderArea);
}

void ChannelStrip::mouseDown (const juce::MouseEvent& e)
{
    // Clic droit sur un bouton d'envoi : suppression
    for (auto* row : sendRows)
    {
        if (e.eventComponent == &row->knob)
        {
            if (e.mods.isPopupMenu())
            {
                juce::PopupMenu m;
                auto send = row->send;
                m.addItem ("Supprimer l'envoi vers " + row->label.getText(), [send] { send->deleteFromParent(); });
                m.showMenuAsync ({});
            }
            return;
        }
    }

    if (isMaster())
    {
        selection.deselectAll();
        return;
    }

    selection.selectOnly (track.get());

    if (e.mods.isPopupMenu())
    {
        auto rename = [safe = juce::Component::SafePointer<ChannelStrip> (this)]
        {
            if (safe != nullptr)
                safe->nameLabel.showEditor();
        };

        if (auto* a = audio())
            TrackControls::showTrackMenu (a, rename);
        else if (auto* g = groupTrack())
            TrackControls::showGroupMenu (g, rename);
    }
}

void ChannelStrip::timerCallback()
{
    if (auto* v = getVolume())
    {
        if (! fader.isMouseButtonDown())
            fader.setValue (v->getVolumeDb(), juce::dontSendNotification);

        if (! pan.isMouseButtonDown())
            pan.setValue (v->getPan(), juce::dontSendNotification);

        dbLabel.setText (Helpers::formatDb (v->getVolumeDb()) + " dB", juce::dontSendNotification);
    }

    auto& list = isMaster() ? edit.getMasterPluginList() : track->pluginList;
    const int numFx = PluginMenus::getUserPlugins (list).size();
    fxButton.setButtonText (numFx > 0 ? "FX " + juce::String (numFx) : juce::String ("FX"));
    fxButton.setToggleState (numFx > 0, juce::dontSendNotification);

    if (isMaster())
        return;

    if (! nameLabel.isBeingEdited() && nameLabel.getText() != track->getName())
        nameLabel.setText (track->getName(), juce::dontSendNotification);

    muteButton.setToggleState (track->isMuted (false), juce::dontSendNotification);
    soloButton.setToggleState (track->isSolo (false), juce::dontSendNotification);

    auto* a = audio();
    if (a == nullptr)
        return;

    armButton.setToggleState (Helpers::isArmed (*a), juce::dontSendNotification);
    auto* in = Helpers::getTrackInput (*a);
    inputButton.setButtonText (in != nullptr ? Helpers::prettyInputName (in->getInputDevice().getName()) : tr ("Pas d'entrée"));

    const auto c = Helpers::colourFor (*track);
    if (fader.findColour (juce::Slider::trackColourId) != c)
    {
        fader.setColour (juce::Slider::trackColourId, c);
        repaint();
    }

    // Envois ajoutés / supprimés ?
    auto sends = Helpers::getSends (*a);
    bool same = sends.size() == sendRows.size();

    for (int i = 0; same && i < sends.size(); ++i)
        same = sendRows[i]->send.get() == sends[i];

    if (! same)
    {
        rebuildSends();
    }
    else
    {
        for (auto* row : sendRows)
            if (auto* s = row->get(); s != nullptr && ! row->knob.isMouseButtonDown())
            {
                row->knob.setValue (s->getGainDb(), juce::dontSendNotification);
                row->label.setText (s->getBusName(), juce::dontSendNotification);
            }
    }
}

//==============================================================================
// MixerView
//==============================================================================
MixerView::MixerView (te::Edit& e, te::SelectionManager& sm) : edit (e), selection (sm)
{
    addAndMakeVisible (master);

    viewport.setViewedComponent (&stripsHolder, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);

    edit.state.addListener (this);
    selection.addChangeListener (this);
    rebuild();
}

MixerView::~MixerView()
{
    selection.removeChangeListener (this);
    edit.state.removeListener (this);
}

void MixerView::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);

    if (strips.isEmpty())
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (13.0f));
        g.drawText ("Aucune piste", getLocalBounds().withTrimmedLeft (ChannelStrip::width + 16), juce::Justification::centred);
    }

    // Séparation master / pistes
    g.setColour (Theme::border);
    g.fillRect (ChannelStrip::width + 11, 8, 2, getHeight() - 16);
}

void MixerView::resized()
{
    auto r = getLocalBounds().reduced (4, 6);
    master.setBounds (r.removeFromLeft (ChannelStrip::width));
    r.removeFromLeft (14);
    viewport.setBounds (r);

    const int h = viewport.getHeight() - viewport.getScrollBarThickness();
    stripsHolder.setSize (juce::jmax (r.getWidth(), strips.size() * (ChannelStrip::width + 4)), h);

    int x = 0;
    for (auto* s : strips)
    {
        s->setBounds (x, 0, ChannelStrip::width, h);
        x += ChannelStrip::width + 4;
    }
}

void MixerView::rebuild()
{
    strips.clear();

    for (auto* t : Helpers::getDisplayTracks (edit, false))
        stripsHolder.addAndMakeVisible (strips.add (new ChannelStrip (edit, selection, t)));

    resized();
    repaint();
}

void MixerView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    for (auto* s : strips)
        s->repaint();
}

void MixerView::valueTreeChildAdded (juce::ValueTree&, juce::ValueTree& c)
{
    if (te::TrackList::isTrack (c))
        triggerAsyncUpdate();
}

void MixerView::valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& c, int)
{
    if (te::TrackList::isTrack (c))
        triggerAsyncUpdate();
}

void MixerView::valueTreeChildOrderChanged (juce::ValueTree& v, int a, int b)
{
    if (te::TrackList::isTrack (v.getChild (a)) || te::TrackList::isTrack (v.getChild (b)))
        triggerAsyncUpdate();
}
