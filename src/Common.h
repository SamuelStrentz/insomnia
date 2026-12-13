#pragma once

#include <JuceHeader.h>

namespace te = tracktion;
using namespace std::literals;

/** Raccourci pour les textes accentués (les littéraux "..." seuls sont lus comme de l'ASCII). */
inline juce::String tr (const char* utf8)   { return juce::String::fromUTF8 (utf8); }

//==============================================================================
// Palettes : clair (par défaut, bleus et gris) et sombre
//==============================================================================
namespace Theme
{
    inline bool isDark = false;

    inline juce::Colour bg, panel, panelLight, button, lane, laneAlt, laneSelected, border, grid, gridBar,
                        text, textDim, accent, record, mute, solo, playhead, cursor, meterBg, waveform;

    inline void setDark (bool dark)
    {
        isDark = dark;
        using C = juce::Colour;

        if (dark)
        {
            bg = C (0xff10141b);  panel = C (0xff171c25);  panelLight = C (0xff1f2530);  button = C (0xff252c38);
            lane = C (0xff131821); laneAlt = C (0xff151a23); laneSelected = C (0xff1a2230);
            border = C (0xff2a3240); grid = C (0xff1e2530); gridBar = C (0xff2c3544);
            text = C (0xffe4e9f0); textDim = C (0xff8792a2);
            accent = C (0xff5b9bff); record = C (0xffff4d5e); mute = C (0xfff2b33d); solo = C (0xff3fcf86);
            playhead = C (0xfff4f6f9); cursor = C (0xff5b9bff); meterBg = C (0xff0b0e13); waveform = C (0xffdfe6f0);
        }
        else
        {
            bg = C (0xffe8ecf1);  panel = C (0xfff6f8fa);  panelLight = C (0xffffffff);  button = C (0xffe2e7ee);
            lane = C (0xfff3f5f8); laneAlt = C (0xffeef1f5); laneSelected = C (0xffe3ecf8);
            border = C (0xffc9d1dc); grid = C (0xffe1e6ec); gridBar = C (0xffc4cdd8);
            text = C (0xff1d2533); textDim = C (0xff687485);
            accent = C (0xff2f6fd6); record = C (0xffe0414b); mute = C (0xffd99a00); solo = C (0xff23a05f);
            playhead = C (0xff1d2533); cursor = C (0xff2f6fd6); meterBg = C (0xffd3dae3); waveform = C (0xff1f2a3a);
        }
    }

    inline const bool initialised = (setDark (false), true);

    inline const juce::Colour trackColours[] =
    {
        juce::Colour (0xff4a8fe7), juce::Colour (0xff36b3c9), juce::Colour (0xff47b881),
        juce::Colour (0xff8a7cf0), juce::Colour (0xffe0a63a), juce::Colour (0xffe8755a),
        juce::Colour (0xffd9628f), juce::Colour (0xff7d8ca3)
    };

    inline juce::Colour colourForIndex (int i)
    {
        return trackColours[(size_t) juce::jmax (0, i) % std::size (trackColours)];
    }

    inline juce::Font font (float height, bool bold = false)
    {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    }

    constexpr int headerWidth      = 250;
    constexpr int trackHeight      = 84;
    constexpr int automationHeight = 64;
    constexpr int masterHeight     = 62;
    constexpr int groupHeight      = 62;
    constexpr int indentPerLevel   = 14;
    constexpr int rulerHeight      = 28;
}

//==============================================================================
// Raccourcis sur l'API Tracktion
//==============================================================================
namespace Helpers
{
    //==============================================================================
    // Entrées
    inline juce::Array<te::InputDeviceInstance*> getWaveInputs (te::Edit& edit)
    {
        juce::Array<te::InputDeviceInstance*> result;

        for (auto* in : edit.getAllInputDevices())
            if (in->getInputDevice().getDeviceType() == te::InputDevice::waveDevice)
                result.add (in);

        return result;
    }

    inline juce::Array<te::InputDeviceInstance*> getMidiInputs (te::Edit& edit)
    {
        juce::Array<te::InputDeviceInstance*> result;

        for (auto* in : edit.getAllInputDevices())
            if (in->getInputDevice().getDeviceType() == te::InputDevice::physicalMidiDevice)
                result.add (in);

        return result;
    }

    inline te::InputDeviceInstance* getTrackInput (te::AudioTrack& t)
    {
        for (auto* in : getMidiInputs (t.edit))
            if (te::isOnTargetTrack (*in, t, 0))
                return in;

        for (auto* in : getWaveInputs (t.edit))
            if (te::isOnTargetTrack (*in, t, 0))
                return in;

        return nullptr;
    }

    inline void setTrackInput (te::AudioTrack& t, te::InputDeviceInstance* newInput)
    {
        const bool wasArmed = [&]
        {
            if (auto* in = getTrackInput (t))
                return in->isRecordingEnabled (t.itemID);
            return false;
        }();

        auto all = getWaveInputs (t.edit);
        all.addArray (getMidiInputs (t.edit));

        for (auto* in : all)
            if (te::isOnTargetTrack (*in, t, 0))
                [[maybe_unused]] auto r = in->removeTarget (t.itemID, &t.edit.getUndoManager());

        if (newInput != nullptr)
        {
            [[maybe_unused]] auto r = newInput->setTarget (t.itemID, false, &t.edit.getUndoManager(), 0);
            newInput->setRecordingEnabled (t.itemID, wasArmed);
        }
    }

    inline bool isArmed (te::AudioTrack& t)
    {
        if (auto* in = getTrackInput (t))
            return in->isRecordingEnabled (t.itemID);

        return false;
    }

    inline void setArmed (te::AudioTrack& t, bool shouldBeArmed)
    {
        auto* in = getTrackInput (t);

        if (in == nullptr && shouldBeArmed)
        {
            auto inputs = getWaveInputs (t.edit);

            if (inputs.isEmpty())
                return;

            setTrackInput (t, inputs.getFirst());
            in = getTrackInput (t);
        }

        if (in != nullptr)
            in->setRecordingEnabled (t.itemID, shouldBeArmed);
    }

    /** « channel 1 » → « Entrée 1 », « channel 1 + 2 » → « Entrée 1+2 » */
    inline juce::String prettyInputName (const juce::String& raw)
    {
        auto s = raw.trim();

        if (s.startsWithIgnoreCase ("channel "))
            return tr ("Entrée ") + s.fromFirstOccurrenceOf (" ", false, false).removeCharacters (" ");

        return s;
    }

    /** Un instrument virtuel (synthé, sampler, VST3 instrument) sur la piste ? */
    inline te::Plugin* getInstrument (te::AudioTrack& t)
    {
        for (auto* p : t.pluginList)
            if (p->isSynth())
                return p;

        return nullptr;
    }

    //==============================================================================
    // Bus (piste avec un Aux Return) et envois (Aux Send)
    inline te::AuxReturnPlugin* getAuxReturn (te::Track& t)
    {
        return t.pluginList.findFirstPluginOfType<te::AuxReturnPlugin>();
    }

    inline bool isBus (te::Track& t)   { return getAuxReturn (t) != nullptr; }

    inline juce::Array<te::AuxSendPlugin*> getSends (te::Track& t)
    {
        juce::Array<te::AuxSendPlugin*> result;

        for (auto* p : t.pluginList)
            if (auto* s = dynamic_cast<te::AuxSendPlugin*> (p))
                result.add (s);

        return result;
    }

    inline juce::Array<te::AudioTrack*> getBuses (te::Edit& edit)
    {
        juce::Array<te::AudioTrack*> result;

        for (auto* t : te::getAudioTracks (edit))
            if (isBus (*t))
                result.add (t);

        return result;
    }

    inline void addSend (te::AudioTrack& t, int busNumber)
    {
        for (auto* s : getSends (t))
            if (s->getBusNumber() == busNumber)
                return;

        if (auto p = t.edit.getPluginCache().createNewPlugin (te::AuxSendPlugin::xmlTypeName, {}))
        {
            if (auto* send = dynamic_cast<te::AuxSendPlugin*> (p.get()))
            {
                send->busNumber = busNumber;
                send->setGainDb (-6.0f);
            }

            // Envoi post-fader : juste après le volume de la piste
            int index = -1;
            if (auto* vol = t.getVolumePlugin())
                index = t.pluginList.indexOf (vol) + 1;

            t.pluginList.insertPlugin (p, index, nullptr);
        }
    }

    /** Crée une piste de bus (à la fin) ; avec une réverbe si demandé. */
    inline te::AudioTrack* createBus (te::Edit& edit, const juce::String& name, bool withReverb)
    {
        int bus = 0;
        for (auto* b : getBuses (edit))
            bus = juce::jmax (bus, getAuxReturn (*b)->busNumber.get() + 1);

        if (bus > 31)
            return nullptr;

        auto tracks = te::getAudioTracks (edit);
        auto t = edit.insertNewAudioTrack (te::TrackInsertPoint (nullptr, tracks.getLast()), nullptr);

        if (t == nullptr)
            return nullptr;

        t->setName (name);
        t->setColour (juce::Colour (0xff7d8ca3));
        edit.setAuxBusName (bus, name);

        if (auto ret = edit.getPluginCache().createNewPlugin (te::AuxReturnPlugin::xmlTypeName, {}))
        {
            if (auto* r = dynamic_cast<te::AuxReturnPlugin*> (ret.get()))
                r->busNumber = bus;

            t->pluginList.insertPlugin (ret, 0, nullptr);
        }

        if (withReverb)
            if (auto rev = edit.getPluginCache().createNewPlugin (te::ReverbPlugin::xmlTypeName, {}))
                t->pluginList.insertPlugin (rev, 1, nullptr);

        return t.get();
    }

    //==============================================================================
    // Master : Insomnia place son propre volume + vumètre en fin de chaîne master,
    // pour que le vumètre soit après le fader.
    inline te::VolumeAndPanPlugin* getMasterVolume (te::Edit& edit)
    {
        return edit.getMasterPluginList().findFirstPluginOfType<te::VolumeAndPanPlugin>();
    }

    inline te::LevelMeterPlugin* getMasterMeter (te::Edit& edit)
    {
        return edit.getMasterPluginList().findFirstPluginOfType<te::LevelMeterPlugin>();
    }

    inline void ensureMasterChain (te::Edit& edit)
    {
        auto& list = edit.getMasterPluginList();

        if (getMasterVolume (edit) == nullptr)
        {
            // Le volume master d'origine du moteur reste neutre ; c'est le nôtre qui sert de fader
            if (auto mv = edit.getMasterVolumePlugin())
                mv->setVolumeDb (0.0f);

            if (auto p = list.insertPlugin (te::VolumeAndPanPlugin::create(), -1))
                if (auto* v = dynamic_cast<te::VolumeAndPanPlugin*> (p.get()))
                    v->setVolumeDb (0.0f);
        }

        // Le vumètre juste après notre volume
        if (getMasterMeter (edit) == nullptr)
            list.insertPlugin (te::LevelMeterPlugin::create(), list.indexOf (getMasterVolume (edit)) + 1);
    }

    //==============================================================================
    inline juce::String formatTime (double seconds)
    {
        seconds = juce::jmax (0.0, seconds);
        const auto ms = (int) std::round (seconds * 1000.0);
        return juce::String::formatted ("%d:%02d.%03d", ms / 60000, (ms / 1000) % 60, ms % 1000);
    }

    inline juce::String formatBarsBeats (te::Edit& edit, te::TimePosition t)
    {
        auto bb = edit.tempoSequence.toBarsAndBeats (t);
        return juce::String (bb.bars + 1) + "." + juce::String ((int) bb.getWholeBeats() + 1);
    }

    inline juce::String formatDb (float db)
    {
        if (db <= -60.0f) return "-inf";
        return (db > 0.05f ? "+" : "") + juce::String (db, 1);
    }

    inline int indexOfTrack (te::Track& t)
    {
        return te::getAllTracks (t.edit).indexOf (&t);
    }

    inline juce::Colour colourFor (te::Track& t)
    {
        if (t.getColour().isTransparent())
            return Theme::colourForIndex (indexOfTrack (t));

        return t.getColour();
    }

    //==============================================================================
    // Affichage de l'automation (propriété d'interface rangée dans le projet)
    inline const juce::Identifier showAutomationID { "insomniaShowAutomation" };

    inline bool isAutomationShown (te::Track& t)        { return t.state.getProperty (showAutomationID, false); }
    inline void setAutomationShown (te::Track& t, bool b) { t.state.setProperty (showAutomationID, b, nullptr); }

    inline int heightFor (te::Track& t)
    {
        if (t.isFolderTrack())
            return Theme::groupHeight;

        return Theme::trackHeight + (isAutomationShown (t) ? Theme::automationHeight : 0);
    }

    //==============================================================================
    // Groupes (pistes dossier en « submix » : les effets du groupe s'appliquent à ses pistes)
    inline const juce::Identifier collapsedID { "insomniaCollapsed" };

    inline bool isCollapsed (te::Track& t)          { return t.state.getProperty (collapsedID, false); }
    inline void setCollapsed (te::Track& t, bool b) { t.state.setProperty (collapsedID, b, nullptr); }

    inline te::FolderTrack* getParentGroup (te::Track& t)
    {
        return dynamic_cast<te::FolderTrack*> (t.getParentTrack());
    }

    inline int depthOf (te::Track& t)
    {
        int d = 0;
        for (auto* p = t.getParentTrack(); p != nullptr; p = p->getParentTrack())
            ++d;
        return d;
    }

    inline juce::Array<te::FolderTrack*> getGroups (te::Edit& edit)
    {
        juce::Array<te::FolderTrack*> result;

        for (auto* t : te::getAllTracks (edit))
            if (auto* f = dynamic_cast<te::FolderTrack*> (t))
                result.add (f);

        return result;
    }

    /** Pistes audio et groupes dans l'ordre d'affichage ; visibleOnly saute le contenu des groupes repliés. */
    inline juce::Array<te::Track*> getDisplayTracks (te::Edit& edit, bool visibleOnly)
    {
        juce::Array<te::Track*> result;

        for (auto* t : te::getAllTracks (edit))
        {
            if (! (t->isAudioTrack() || t->isFolderTrack()))
                continue;

            if (visibleOnly)
            {
                bool hidden = false;
                for (auto* p = t->getParentTrack(); p != nullptr; p = p->getParentTrack())
                    hidden = hidden || isCollapsed (*p);

                if (hidden)
                    continue;
            }

            result.add (t);
        }

        return result;
    }

    inline te::LevelMeterPlugin* ensureGroupMeter (te::FolderTrack& f)
    {
        if (auto* m = f.pluginList.findFirstPluginOfType<te::LevelMeterPlugin>())
            return m;

        f.pluginList.insertPlugin (te::LevelMeterPlugin::create(), -1);
        return f.pluginList.findFirstPluginOfType<te::LevelMeterPlugin>();
    }

    inline te::VolumeAndPanPlugin* getVolumeOf (te::Track& t)
    {
        if (auto* a = dynamic_cast<te::AudioTrack*> (&t))  return a->getVolumePlugin();
        if (auto* f = dynamic_cast<te::FolderTrack*> (&t)) return f->getVolumePlugin();
        return nullptr;
    }

    inline te::LevelMeterPlugin* getMeterOf (te::Track& t)
    {
        if (auto* a = dynamic_cast<te::AudioTrack*> (&t))  return a->getLevelMeterPlugin();
        if (auto* f = dynamic_cast<te::FolderTrack*> (&t)) return ensureGroupMeter (*f);
        return nullptr;
    }

    inline void moveIntoGroup (te::Track& t, te::FolderTrack& group)
    {
        if (&t == &group)
            return;

        t.edit.moveTrack (&t, te::TrackInsertPoint (&group, group.getAllSubTracks (false).getLast()));
    }

    inline void moveOutOfGroup (te::Track& t)
    {
        if (auto* parent = t.getParentTrack())
            t.edit.moveTrack (&t, te::TrackInsertPoint (parent->getParentTrack(), parent));
    }

    inline te::FolderTrack* createGroup (te::Edit& edit, te::Track* parent, te::Track* after)
    {
        auto f = edit.insertNewFolderTrack (te::TrackInsertPoint (parent, after), nullptr, true);

        if (f == nullptr)
            return nullptr;

        f->setName ("Groupe " + juce::String (getGroups (edit).size()));
        f->setColour (juce::Colour (0xff5d7fa8));
        ensureGroupMeter (*f);
        return f.get();
    }

    /** Sort les pistes du groupe puis supprime le groupe. */
    inline void ungroup (te::FolderTrack& group)
    {
        auto children = group.getAllSubTracks (false);

        for (int i = children.size(); --i >= 0;)
            group.edit.moveTrack (children[i], te::TrackInsertPoint (group.getParentTrack(), &group));

        group.edit.deleteTrack (&group);
    }

    /** « Piste 3 » → « Piste 4 » (premier numéro libre) ; « Voix » → « Voix 2 ». */
    inline juce::String nextTrackName (te::Edit& edit, const juce::String& name)
    {
        auto base = name.trimEnd();
        int n = 1;

        const auto digits = base.substring (base.trimCharactersAtEnd ("0123456789").length());
        if (digits.isNotEmpty())
        {
            n = digits.getIntValue();
            base = base.dropLastCharacters (digits.length()).trimEnd();
        }

        juce::StringArray existing;
        for (auto* t : te::getAllTracks (edit))
            existing.add (t->getName());

        for (int i = n + 1; ; ++i)
        {
            auto candidate = base + " " + juce::String (i);
            if (! existing.contains (candidate))
                return candidate;
        }
    }

    /** Écoute de l'entrée (renvoi du micro / de la guitare dans les enceintes) pour l'entrée de la piste. */
    inline bool isMonitoring (te::AudioTrack& t)
    {
        if (auto* in = getTrackInput (t))
            return in->getInputDevice().getMonitorMode() != te::InputDevice::MonitorMode::off;

        return false;
    }

    inline void setMonitoring (te::AudioTrack& t, bool on)
    {
        if (auto* in = getTrackInput (t))
            in->getInputDevice().setMonitorMode (on ? te::InputDevice::MonitorMode::automatic
                                                    : te::InputDevice::MonitorMode::off);
    }

    /** Copie de piste : nom numéroté, même entrée que l'originale. */
    inline te::Track::Ptr duplicateTrack (te::AudioTrack& t)
    {
        auto copy = t.edit.copyTrack (&t, te::TrackInsertPoint (t.getParentTrack(), &t));

        if (auto* at = dynamic_cast<te::AudioTrack*> (copy.get()))
        {
            at->setName (nextTrackName (t.edit, t.getName()));

            if (auto* in = getTrackInput (t))
                setTrackInput (*at, in);
        }

        return copy;
    }
}
