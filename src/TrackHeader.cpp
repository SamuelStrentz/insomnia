#include "TrackHeader.h"

TrackHeader::TrackHeader (te::AudioTrack& t, te::SelectionManager& sm, int depth)
    : track (&t), selection (sm), indent (depth * Theme::indentPerLevel)
{
    nameLabel.setText (track->getName(), juce::dontSendNotification);
    nameLabel.setFont (Theme::font (14.0f, true));
    nameLabel.setEditable (false, true, false);
    nameLabel.setTooltip ("Double-clic pour renommer");
    nameLabel.onTextChange = [this] { track->setName (nameLabel.getText()); };
    nameLabel.addMouseListener (this, false);
    addAndMakeVisible (nameLabel);

    armButton.setTooltip ("Armer l'enregistrement");
    armButton.onClick = [this] { Helpers::setArmed (*track, ! Helpers::isArmed (*track)); refreshButtons(); };

    muteButton.setTooltip ("Mute");
    muteButton.onClick = [this] { track->setMute (! track->isMuted (false)); refreshButtons(); };

    soloButton.setTooltip ("Solo");
    soloButton.onClick = [this] { track->setSolo (! track->isSolo (false)); refreshButtons(); };

    autoButton.setTooltip ("Afficher l'automation du volume");
    autoButton.onClick = [this] { Helpers::setAutomationShown (*track, ! Helpers::isAutomationShown (*track)); };

    monitorButton.onClick = [this] { Helpers::setMonitoring (*track, ! Helpers::isMonitoring (*track)); refreshButtons(); };
    addAndMakeVisible (monitorButton);

    inputButton.setTooltip (tr ("Entrée audio de la piste"));
    inputButton.onClick = [this] { TrackControls::showInputMenu (track, &inputButton); };

    fxButton.setTooltip ("Effets de la piste");
    fxButton.onClick = [this] { PluginMenus::showFxPanel (track->edit, track->pluginList, "Effets - " + track->getName(), true, fxButton); };

    for (auto* c : std::initializer_list<juce::Component*> { &armButton, &muteButton, &soloButton, &autoButton, &inputButton, &fxButton })
    {
        c->setWantsKeyboardFocus (false);
        addAndMakeVisible (c);
    }

    TrackControls::setupVolumeSlider (volume);
    volume.onValueChange = [this]
    {
        if (auto* v = track->getVolumePlugin())
            v->setVolumeDb ((float) volume.getValue());
    };
    addAndMakeVisible (volume);

    TrackControls::setupPanSlider (pan);
    pan.onValueChange = [this]
    {
        if (auto* v = track->getVolumePlugin())
            v->setPan ((float) pan.getValue());
    };
    addAndMakeVisible (pan);

    if (auto* m = track->getLevelMeterPlugin())
        meter.attachTo (&m->measurer);
    addAndMakeVisible (meter);

    lookAndFeelChanged();
    timerCallback();
    startTimerHz (8);
}

TrackHeader::~TrackHeader()
{
    meter.detach();
}

void TrackHeader::lookAndFeelChanged()
{
    TrackControls::styleStateButtons (armButton, muteButton, soloButton);
    autoButton.setColour (juce::TextButton::buttonOnColourId, Theme::accent);
    volume.setColour (juce::Slider::trackColourId, Helpers::colourFor (*track));
    repaint();
}

void TrackHeader::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    const bool selected = selection.isSelected (track.get());

    g.setColour (selected ? Theme::laneSelected : Theme::panel);
    g.fillRect (r);

    // Retrait des pistes rangées dans un groupe (filet de la couleur du groupe)
    if (indent > 0)
    {
        auto in = r.removeFromLeft (indent);
        g.setColour (Theme::bg);
        g.fillRect (in);

        if (auto* parent = Helpers::getParentGroup (*track))
        {
            g.setColour (Helpers::colourFor (*parent).withAlpha (0.6f));
            g.fillRect (in.removeFromRight (3));
        }
    }

    g.setColour (Helpers::colourFor (*track));
    g.fillRect (r.removeFromLeft (4));

    // Zone d'automation sous les contrôles
    if (Helpers::isAutomationShown (*track))
    {
        auto a = getLocalBounds().withTrimmedLeft (indent + 4).withTop (Theme::trackHeight);
        g.setColour (Theme::bg.withAlpha (0.5f));
        g.fillRect (a);
        g.setColour (Theme::border);
        g.fillRect (a.removeFromTop (1));
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (12.0f, true));
        g.drawText ("Volume", a.reduced (12, 0).removeFromTop (24), juce::Justification::centredLeft);
        g.setFont (Theme::font (11.0f));
        g.drawText (tr ("Clic : ajouter un point · Clic droit : supprimer"),
                    a.reduced (12, 0).withTrimmedTop (22).removeFromTop (18), juce::Justification::centredLeft);
    }

    g.setColour (Theme::border);
    g.fillRect (getLocalBounds().removeFromBottom (1));
    g.fillRect (getLocalBounds().removeFromRight (1));
}

void TrackHeader::resized()
{
    auto r = getLocalBounds().withHeight (Theme::trackHeight).withTrimmedLeft (indent + 4).reduced (8, 6);

    meter.setBounds (r.removeFromRight (10));
    r.removeFromRight (8);

    auto top = r.removeFromTop (22);
    fxButton.setBounds (top.removeFromRight (40));
    top.removeFromRight (4);
    nameLabel.setBounds (top);

    r.removeFromTop (5);
    auto mid = r.removeFromTop (22);
    const int bw = indent > 20 ? 21 : 23;
    for (auto* b : std::initializer_list<juce::Component*> { &armButton, &muteButton, &soloButton, &autoButton, &monitorButton })
    {
        b->setBounds (mid.removeFromLeft (bw));
        mid.removeFromLeft (3);
    }
    mid.removeFromLeft (1);
    inputButton.setBounds (mid);

    r.removeFromTop (4);
    auto bottom = r.removeFromTop (22);
    pan.setBounds (bottom.removeFromRight (24));
    bottom.removeFromRight (6);
    volume.setBounds (bottom);
}

void TrackHeader::mouseDown (const juce::MouseEvent& e)
{
    selection.selectOnly (track.get());

    if (e.mods.isPopupMenu())
        TrackControls::showTrackMenu (track, [safe = juce::Component::SafePointer<TrackHeader> (this)]
        {
            if (safe != nullptr)
                safe->nameLabel.showEditor();
        });
}

void TrackHeader::timerCallback()
{
    if (auto* v = track->getVolumePlugin())
    {
        if (! volume.isMouseButtonDown())
            volume.setValue (v->getVolumeDb(), juce::dontSendNotification);

        if (! pan.isMouseButtonDown())
            pan.setValue (v->getPan(), juce::dontSendNotification);
    }

    if (! nameLabel.isBeingEdited() && nameLabel.getText() != track->getName())
        nameLabel.setText (track->getName(), juce::dontSendNotification);

    const auto c = Helpers::colourFor (*track);
    if (volume.findColour (juce::Slider::trackColourId) != c)
    {
        volume.setColour (juce::Slider::trackColourId, c);
        repaint();
    }

    refreshButtons();
}

void TrackHeader::refreshButtons()
{
    const bool bus = Helpers::isBus (*track);

    armButton.setVisible (! bus);
    monitorButton.setVisible (! bus);
    monitorButton.setEnabled (Helpers::getTrackInput (*track) != nullptr);
    monitorButton.setToggleState (Helpers::isMonitoring (*track), juce::dontSendNotification);
    armButton.setToggleState (Helpers::isArmed (*track), juce::dontSendNotification);
    muteButton.setToggleState (track->isMuted (false), juce::dontSendNotification);
    soloButton.setToggleState (track->isSolo (false), juce::dontSendNotification);
    autoButton.setToggleState (Helpers::isAutomationShown (*track), juce::dontSendNotification);

    if (bus)
    {
        inputButton.setEnabled (false);
        inputButton.setButtonText ("Bus (retour d'effets)");
    }
    else
    {
        auto* in = Helpers::getTrackInput (*track);
        inputButton.setEnabled (true);
        inputButton.setButtonText (in != nullptr ? Helpers::prettyInputName (in->getInputDevice().getName()) : tr ("Pas d'entrée"));
    }

    const int numFx = PluginMenus::getUserPlugins (track->pluginList).size();
    fxButton.setButtonText (numFx > 0 ? "FX " + juce::String (numFx) : juce::String ("FX"));
    fxButton.setToggleState (numFx > 0, juce::dontSendNotification);
}

//==============================================================================
// MasterHeader
//==============================================================================
MasterHeader::MasterHeader (te::Edit& e, te::SelectionManager& sm) : edit (e), selection (sm)
{
    fxButton.setTooltip ("Effets du master");
    fxButton.setWantsKeyboardFocus (false);
    fxButton.onClick = [this] { PluginMenus::showFxPanel (edit, edit.getMasterPluginList(), "Effets - Master", false, fxButton); };
    addAndMakeVisible (fxButton);

    dbLabel.setFont (Theme::font (12.0f));
    dbLabel.setJustificationType (juce::Justification::centredRight);
    dbLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (dbLabel);

    TrackControls::setupVolumeSlider (volume);
    volume.onValueChange = [this]
    {
        if (auto* v = Helpers::getMasterVolume (edit))
            v->setVolumeDb ((float) volume.getValue());
    };
    addAndMakeVisible (volume);

    TrackControls::setupPanSlider (pan);
    pan.onValueChange = [this]
    {
        if (auto* v = Helpers::getMasterVolume (edit))
            v->setPan ((float) pan.getValue());
    };
    addAndMakeVisible (pan);

    if (auto* m = Helpers::getMasterMeter (edit))
        meter.attachTo (&m->measurer);
    addAndMakeVisible (meter);

    timerCallback();
    startTimerHz (8);
}

MasterHeader::~MasterHeader()
{
    meter.detach();
}

void MasterHeader::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (Theme::panel);
    g.fillRect (r);

    g.setColour (Theme::accent);
    g.fillRect (r.removeFromLeft (4));

    auto text = getLocalBounds().withTrimmedLeft (4).reduced (12, 6).removeFromTop (22);
    g.setColour (Theme::text);
    g.setFont (Theme::font (14.0f, true));
    g.drawText ("MASTER", text, juce::Justification::centredLeft);

    g.setColour (Theme::border);
    g.fillRect (getLocalBounds().removeFromBottom (2));
    g.fillRect (getLocalBounds().removeFromRight (1));
}

void MasterHeader::resized()
{
    auto r = getLocalBounds().withTrimmedLeft (4).reduced (8, 6);
    meter.setBounds (r.removeFromRight (10));
    r.removeFromRight (8);

    auto top = r.removeFromTop (22);
    fxButton.setBounds (top.removeFromRight (40));
    top.removeFromRight (6);
    dbLabel.setBounds (top.removeFromRight (70));

    r.removeFromTop (6);
    auto bottom = r.removeFromTop (22);
    pan.setBounds (bottom.removeFromRight (24));
    bottom.removeFromRight (6);
    volume.setBounds (bottom);
}

void MasterHeader::mouseDown (const juce::MouseEvent&)
{
    selection.deselectAll();
}

void MasterHeader::timerCallback()
{
    if (auto* v = Helpers::getMasterVolume (edit))
    {
        if (! volume.isMouseButtonDown())
            volume.setValue (v->getVolumeDb(), juce::dontSendNotification);

        if (! pan.isMouseButtonDown())
            pan.setValue (v->getPan(), juce::dontSendNotification);

        dbLabel.setText (Helpers::formatDb (v->getVolumeDb()) + " dB", juce::dontSendNotification);
    }

    dbLabel.setColour (juce::Label::textColourId, Theme::textDim);

    const int numFx = PluginMenus::getUserPlugins (edit.getMasterPluginList()).size();
    fxButton.setButtonText (numFx > 0 ? "FX " + juce::String (numFx) : juce::String ("FX"));
    fxButton.setToggleState (numFx > 0, juce::dontSendNotification);
}

//==============================================================================
// GroupHeader
//==============================================================================
GroupHeader::GroupHeader (te::FolderTrack& f, te::SelectionManager& sm, int depth)
    : group (&f), selection (sm), indent (depth * Theme::indentPerLevel)
{
    nameLabel.setText (group->getName(), juce::dontSendNotification);
    nameLabel.setFont (Theme::font (14.0f, true));
    nameLabel.setEditable (false, true, false);
    nameLabel.setTooltip ("Double-clic pour renommer");
    nameLabel.onTextChange = [this] { group->setName (nameLabel.getText()); };
    nameLabel.addMouseListener (this, false);
    addAndMakeVisible (nameLabel);

    foldButton.setTooltip (tr ("Replier / déplier le groupe"));
    foldButton.onClick = [this] { Helpers::setCollapsed (*group, ! Helpers::isCollapsed (*group)); };

    muteButton.onClick = [this] { group->setMute (! group->isMuted (false)); };
    soloButton.onClick = [this] { group->setSolo (! group->isSolo (false)); };
    fxButton.setTooltip (tr ("Effets du groupe (appliqués à toutes ses pistes)"));
    fxButton.onClick = [this] { PluginMenus::showFxPanel (group->edit, group->pluginList, "Effets - " + group->getName(), false, fxButton); };

    for (auto* b : { &foldButton, &muteButton, &soloButton, &fxButton })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    TrackControls::setupVolumeSlider (volume);
    volume.onValueChange = [this] { if (auto* v = group->getVolumePlugin()) v->setVolumeDb ((float) volume.getValue()); };
    addAndMakeVisible (volume);

    TrackControls::setupPanSlider (pan);
    pan.onValueChange = [this] { if (auto* v = group->getVolumePlugin()) v->setPan ((float) pan.getValue()); };
    addAndMakeVisible (pan);

    if (auto* m = Helpers::getMeterOf (*group))
        meter.attachTo (&m->measurer);
    addAndMakeVisible (meter);

    lookAndFeelChanged();
    timerCallback();
    startTimerHz (8);
}

GroupHeader::~GroupHeader()
{
    meter.detach();
}

void GroupHeader::lookAndFeelChanged()
{
    TrackControls::styleStateButtons (dummyArm, muteButton, soloButton);
    volume.setColour (juce::Slider::trackColourId, Helpers::colourFor (*group));
    repaint();
}

void GroupHeader::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    const bool selected = selection.isSelected (group.get());
    const auto colour = Helpers::colourFor (*group);

    g.setColour (selected ? Theme::laneSelected : Theme::panel.interpolatedWith (colour, 0.08f));
    g.fillRect (r);

    if (indent > 0)
    {
        g.setColour (Theme::bg);
        g.fillRect (r.removeFromLeft (indent));
    }

    g.setColour (colour);
    g.fillRect (r.removeFromLeft (6));

    g.setColour (Theme::textDim);
    g.setFont (Theme::font (10.0f, true));
    g.drawText ("GROUPE", getLocalBounds().withTrimmedLeft (indent + 40).withHeight (14).translated (0, 4),
                juce::Justification::centredLeft);

    g.setColour (Theme::border);
    g.fillRect (getLocalBounds().removeFromBottom (1));
    g.fillRect (getLocalBounds().removeFromRight (1));
}

void GroupHeader::resized()
{
    auto r = getLocalBounds().withTrimmedLeft (indent + 6).reduced (8, 6);
    meter.setBounds (r.removeFromRight (10));
    r.removeFromRight (8);

    auto top = r.removeFromTop (24);
    foldButton.setBounds (top.removeFromLeft (22).withSizeKeepingCentre (22, 22));
    top.removeFromLeft (4);
    fxButton.setBounds (top.removeFromRight (40));
    top.removeFromRight (3);
    soloButton.setBounds (top.removeFromRight (22));
    top.removeFromRight (3);
    muteButton.setBounds (top.removeFromRight (22));
    top.removeFromRight (4);
    nameLabel.setBounds (top.withTrimmedTop (6));

    r.removeFromTop (4);
    auto bottom = r.removeFromTop (22);
    pan.setBounds (bottom.removeFromRight (24));
    bottom.removeFromRight (6);
    volume.setBounds (bottom);
}

void GroupHeader::mouseDown (const juce::MouseEvent& e)
{
    selection.selectOnly (group.get());

    if (e.mods.isPopupMenu())
        TrackControls::showGroupMenu (group, [safe = juce::Component::SafePointer<GroupHeader> (this)]
        {
            if (safe != nullptr)
                safe->nameLabel.showEditor();
        });
}

void GroupHeader::timerCallback()
{
    if (auto* v = group->getVolumePlugin())
    {
        if (! volume.isMouseButtonDown()) volume.setValue (v->getVolumeDb(), juce::dontSendNotification);
        if (! pan.isMouseButtonDown())    pan.setValue (v->getPan(), juce::dontSendNotification);
    }

    if (! nameLabel.isBeingEdited() && nameLabel.getText() != group->getName())
        nameLabel.setText (group->getName(), juce::dontSendNotification);

    foldButton.setButtonText (juce::String::fromUTF8 (Helpers::isCollapsed (*group) ? "\xe2\x96\xb8" : "\xe2\x96\xbe"));
    muteButton.setToggleState (group->isMuted (false), juce::dontSendNotification);
    soloButton.setToggleState (group->isSolo (false), juce::dontSendNotification);

    const int numFx = PluginMenus::getUserPlugins (group->pluginList).size();
    fxButton.setButtonText (numFx > 0 ? "FX " + juce::String (numFx) : juce::String ("FX"));
    fxButton.setToggleState (numFx > 0, juce::dontSendNotification);

    const auto c = Helpers::colourFor (*group);
    if (volume.findColour (juce::Slider::trackColourId) != c)
    {
        volume.setColour (juce::Slider::trackColourId, c);
        repaint();
    }
}
