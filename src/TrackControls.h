#pragma once

#include "FxPanel.h"

//==============================================================================
// Menus partagés entre l'en-tête de piste (arrangement) et la tranche du mixeur
//==============================================================================
namespace TrackControls
{
    inline void showInputMenu (te::AudioTrack::Ptr track, juce::Component* target)
    {
        juce::PopupMenu m;
        auto current = Helpers::getTrackInput (*track);
        auto inputs = Helpers::getWaveInputs (track->edit);

        m.addSectionHeader (tr ("Entrée"));
        m.addItem ("Aucune", true, current == nullptr, [track] { Helpers::setTrackInput (*track, nullptr); });

        for (auto* in : inputs)
            m.addItem (Helpers::prettyInputName (in->getInputDevice().getName()), true, in == current,
                       [track, in] { Helpers::setTrackInput (*track, in); });

        if (inputs.isEmpty())
            m.addItem (tr ("Aucune entrée active : voir Réglages audio"), false, false, [] {});

        // Claviers / contrôleurs MIDI (pour jouer et enregistrer un instrument virtuel)
        auto midiInputs = Helpers::getMidiInputs (track->edit);

        if (! midiInputs.isEmpty())
        {
            m.addSectionHeader ("MIDI");

            for (auto* in : midiInputs)
                m.addItem (in->getInputDevice().getName(), true, in == current,
                           [track, in] { Helpers::setTrackInput (*track, in); });
        }

        m.addSeparator();

        // Regroupement des canaux de la carte son : mono (1, 2…) ou paires stéréo (1+2…)
        auto& dm = track->edit.engine.getDeviceManager();
        m.addItem (tr ("Entrées séparées en mono (1, 2, 3…)"), [&dm] { dm.setAllWaveInputsToNumChannels (1); });
        m.addItem (tr ("Entrées en paires stéréo (1+2, 3+4…)"), [&dm] { dm.setAllWaveInputsToNumChannels (2); });

        if (current != nullptr)
        {
            auto& dev = current->getInputDevice();
            m.addSeparator();
            m.addItem (tr ("Écouter l'entrée quand la piste est armée"), true,
                       dev.getMonitorMode() == te::InputDevice::MonitorMode::automatic,
                       [&dev]
                       {
                           dev.setMonitorMode (dev.getMonitorMode() == te::InputDevice::MonitorMode::automatic
                                                ? te::InputDevice::MonitorMode::off
                                                : te::InputDevice::MonitorMode::automatic);
                       });
        }

        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
    }

    /** Sous-menu « Envoyer vers » : bus existants + création d'un bus. */
    inline juce::PopupMenu createSendMenu (te::AudioTrack::Ptr track)
    {
        juce::PopupMenu m;
        auto& edit = track->edit;
        auto existing = Helpers::getSends (*track);

        for (auto* bus : Helpers::getBuses (edit))
        {
            if (bus == track.get())
                continue;

            const int n = Helpers::getAuxReturn (*bus)->busNumber;
            const bool already = std::any_of (existing.begin(), existing.end(), [n] (auto* s) { return s->getBusNumber() == n; });

            m.addItem (bus->getName(), ! already, already, [track, n] { Helpers::addSend (*track, n); });
        }

        if (m.getNumItems() > 0)
            m.addSeparator();

        m.addItem (tr ("Nouveau bus avec réverbe"), [track]
        {
            if (auto* bus = Helpers::createBus (track->edit, tr ("Bus Réverbe"), true))
                Helpers::addSend (*track, Helpers::getAuxReturn (*bus)->busNumber);
        });

        m.addItem ("Nouveau bus vide", [track]
        {
            const int n = Helpers::getBuses (track->edit).size() + 1;
            if (auto* bus = Helpers::createBus (track->edit, "Bus " + juce::String (n), false))
                Helpers::addSend (*track, Helpers::getAuxReturn (*bus)->busNumber);
        });

        return m;
    }

    /** Sous-menu « Groupe » : entrer dans un groupe existant, en créer un, en sortir. */
    inline juce::PopupMenu createGroupMenu (te::Track::Ptr track)
    {
        juce::PopupMenu m;
        auto& edit = track->edit;
        auto* parent = Helpers::getParentGroup (*track);

        for (auto* g : Helpers::getGroups (edit))
        {
            if (g == track.get())
                continue;

            // Pas de groupe dans un de ses propres sous-groupes
            bool isDescendant = false;
            for (auto* p = g->getParentTrack(); p != nullptr; p = p->getParentTrack())
                isDescendant = isDescendant || p == track.get();

            if (! isDescendant)
                m.addItem (tr ("Déplacer dans « ") + g->getName() + tr (" »"), g != parent, g == parent,
                           [track, g] { Helpers::moveIntoGroup (*track, *g); });
        }

        if (m.getNumItems() > 0)
            m.addSeparator();

        m.addItem (tr ("Nouveau groupe contenant cette piste (Ctrl+G)"), [track]
        {
            if (auto* g = Helpers::createGroup (track->edit, track->getParentTrack(), track.get()))
                Helpers::moveIntoGroup (*track, *g);
        });

        if (parent != nullptr)
            m.addItem (tr ("Sortir du groupe"), [track] { Helpers::moveOutOfGroup (*track); });

        return m;
    }

    inline juce::PopupMenu createColourMenu (te::Track::Ptr track)
    {
        juce::PopupMenu colours;

        for (int i = 0; i < (int) std::size (Theme::trackColours); ++i)
            colours.addColouredItem (1000 + i, "Couleur " + juce::String (i + 1), Theme::trackColours[i], true, false,
                                     nullptr);

        return colours;
    }

    inline void showMenuWithColours (juce::PopupMenu& m, te::Track::Ptr track)
    {
        m.showMenuAsync (juce::PopupMenu::Options(), [track] (int res)
        {
            if (res >= 1000 && res < 1000 + (int) std::size (Theme::trackColours))
                track->setColour (Theme::trackColours[res - 1000]);
        });
    }

    inline void showTrackMenu (te::AudioTrack::Ptr track, std::function<void()> onRename)
    {
        juce::PopupMenu m;
        m.addItem ("Renommer", onRename);
        m.addSubMenu ("Couleur", createColourMenu (track));
        m.addItem ("Afficher l'automation du volume", true, Helpers::isAutomationShown (*track),
                   [track] { Helpers::setAutomationShown (*track, ! Helpers::isAutomationShown (*track)); });

        if (! Helpers::isBus (*track))
            m.addSubMenu ("Envoyer vers un bus", createSendMenu (track));

        m.addSubMenu ("Groupe", createGroupMenu (track));

        m.addSeparator();
        m.addItem ("Dupliquer la piste (Ctrl+D)", [track] { Helpers::duplicateTrack (*track); });
        m.addItem ("Supprimer la piste", [track] { track->edit.deleteTrack (track.get()); });

        showMenuWithColours (m, track);
    }

    inline void showGroupMenu (te::FolderTrack::Ptr group, std::function<void()> onRename)
    {
        juce::PopupMenu m;
        m.addItem ("Renommer", onRename);
        m.addSubMenu ("Couleur", createColourMenu (group));
        m.addItem (Helpers::isCollapsed (*group) ? tr ("Déplier le groupe") : tr ("Replier le groupe"),
                   [group] { Helpers::setCollapsed (*group, ! Helpers::isCollapsed (*group)); });

        m.addItem ("Nouvelle piste dans ce groupe", [group]
        {
            auto& edit = group->edit;
            if (auto t = edit.insertNewAudioTrack (te::TrackInsertPoint (group.get(), group->getAllSubTracks (false).getLast()), nullptr))
            {
                t->setName ("Piste " + juce::String (te::getAudioTracks (edit).size()));
                t->setColour (Theme::colourForIndex (te::getAudioTracks (edit).size() - 1));
            }
        });

        m.addSubMenu ("Groupe parent", createGroupMenu (group));
        m.addSeparator();
        m.addItem (tr ("Dégrouper (garder les pistes)"), [group] { Helpers::ungroup (*group); });
        m.addItem ("Supprimer le groupe et ses pistes", [group] { group->edit.deleteTrack (group.get()); });

        showMenuWithColours (m, group);
    }

}

//==============================================================================
// Réglages communs des curseurs volume / pan
//==============================================================================
namespace TrackControls
{
    inline void setupVolumeSlider (juce::Slider& s)
    {
        s.setRange (-60.0, 6.0, 0.1);
        s.setSkewFactorFromMidPoint (-12.0);
        s.setDoubleClickReturnValue (true, 0.0);
        s.setTextValueSuffix (" dB");
        s.setPopupDisplayEnabled (true, true, nullptr);
        s.setTooltip (tr ("Volume (double-clic = 0 dB)"));
        s.setWantsKeyboardFocus (false);
    }

    inline void setupPanSlider (juce::Slider& s)
    {
        s.setRange (-1.0, 1.0, 0.01);
        s.setDoubleClickReturnValue (true, 0.0);
        s.setPopupDisplayEnabled (true, true, nullptr);
        s.textFromValueFunction = [] (double v)
        {
            if (std::abs (v) < 0.005) return juce::String ("C");
            return juce::String (juce::roundToInt (std::abs (v) * 100.0)) + (v < 0 ? " G" : " D");
        };
        s.setTooltip ("Panoramique (double-clic = centre)");
        s.setWantsKeyboardFocus (false);
    }

    /** Couleurs des boutons Rec / M / S selon la palette courante. */
    inline void styleStateButtons (juce::TextButton& arm, juce::TextButton& mute, juce::TextButton& solo)
    {
        arm.setColour (juce::TextButton::buttonOnColourId, Theme::record);
        arm.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        arm.setColour (juce::TextButton::textColourOffId, Theme::record);
        mute.setColour (juce::TextButton::buttonOnColourId, Theme::mute);
        mute.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        solo.setColour (juce::TextButton::buttonOnColourId, Theme::solo);
        solo.setColour (juce::TextButton::textColourOnId, juce::Colours::white);

        for (auto* b : { &arm, &mute, &solo })
        {
            b->setColour (juce::TextButton::buttonColourId, Theme::button);
            b->setWantsKeyboardFocus (false);
        }
    }
}
