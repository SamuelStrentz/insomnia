#pragma once

#include "Plugins.h"

//==============================================================================
/**
    Petite fenêtre « FX » : à gauche la chaîne déjà appliquée (clic = ouvrir),
    à droite le catalogue séparé en Instruments et Effets, avec une recherche.
*/
class FxPanel : public juce::Component,
                public juce::DragAndDropContainer,
                public juce::DragAndDropTarget,
                private juce::Timer
{
public:
    FxPanel (te::Edit& e, te::PluginList& l, const juce::String& title, bool allowInstruments)
        : edit (e), list (l), heading (title), instrumentsAllowed (allowInstruments)
    {
        search.setTextToShowWhenEmpty ("Rechercher...", Theme::textDim);
        search.setFont (Theme::font (13.0f));
        search.onTextChange = [this] { rebuildCatalog(); };
        addAndMakeVisible (search);

        chainBox.setModel (&chainModel);
        chainBox.setRowHeight (30);
        chainBox.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (chainBox);

        catalogBox.setModel (&catalogModel);
        catalogBox.setRowHeight (26);
        catalogBox.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        catalogBox.addMouseListener (this, true);   // survol des lignes
        catalogBox.setRowSelectedOnMouseDown (false); // le clic n'ajoute qu'au relâchement : on peut glisser
        addAndMakeVisible (catalogBox);

        rebuildCatalog();
        setSize (640, 430);
        startTimerHz (4);
    }

    te::PluginList& getList() const { return list; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panelLight);

        auto r = getLocalBounds().reduced (12);
        g.setColour (Theme::text);
        g.setFont (Theme::font (15.0f, true));
        g.drawText (heading, r.removeFromTop (24), juce::Justification::centredLeft);

        g.setColour (Theme::textDim);
        g.setFont (Theme::font (11.0f, true));
        g.drawText (tr ("APPLIQUÉS (clic pour ouvrir)"), chainBox.getBounds().withHeight (16).translated (0, -18), juce::Justification::centredLeft);
        g.drawText (tr ("CATALOGUE (clic ou glisser à gauche pour ajouter)"), catalogBox.getBounds().withHeight (16).translated (0, -48), juce::Justification::centredLeft);

        g.setColour (Theme::border);
        g.fillRect (chainBox.getRight() + 9, chainBox.getY() - 20, 1, chainBox.getHeight() + 20);

        if (dropHover)
        {
            g.setColour (Theme::accent.withAlpha (0.08f));
            g.fillRoundedRectangle (chainBox.getBounds().toFloat().expanded (4.0f), 6.0f);
            g.setColour (Theme::accent);
            g.drawRoundedRectangle (chainBox.getBounds().toFloat().expanded (4.0f), 6.0f, 1.5f);

            if (dropRow >= 0)
            {
                const int y = chainBox.getY() + dropRow * chainBox.getRowHeight();
                g.fillRect (chainBox.getX(), y - 1, chainBox.getWidth(), 3);
            }
        }

        if (chainModel.getNumRows() == 0)
        {
            g.setColour (Theme::textDim);
            g.setFont (Theme::font (13.0f));
            g.drawText ("Aucun effet pour l'instant", chainBox.getBounds().withHeight (40), juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        r.removeFromTop (30);
        auto left = r.removeFromLeft (250);
        left.removeFromTop (20);
        chainBox.setBounds (left);

        r.removeFromLeft (20);
        r.removeFromTop (20);
        search.setBounds (r.removeFromTop (26));
        r.removeFromTop (4);
        catalogBox.setBounds (r);
    }

private:
    te::Edit& edit;
    te::PluginList& list;
    juce::String heading;
    bool instrumentsAllowed;

    juce::TextEditor search;
    juce::ListBox chainBox, catalogBox;

    //==============================================================================
    // Chaîne appliquée
    struct ChainModel : public juce::ListBoxModel
    {
        explicit ChainModel (FxPanel& o) : owner (o) {}
        FxPanel& owner;
        te::Plugin::Array plugins;

        int getNumRows() override { return plugins.size(); }
        void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}

        juce::Component* refreshComponentForRow (int row, bool, juce::Component* existing) override
        {
            auto* comp = dynamic_cast<ChainRow*> (existing);

            if (comp == nullptr)
            {
                delete existing;
                comp = new ChainRow (owner);
            }

            comp->setPlugin (juce::isPositiveAndBelow (row, plugins.size()) ? plugins[row] : nullptr, row);
            return comp;
        }
    };

    struct ChainRow : public juce::Component
    {
        explicit ChainRow (FxPanel& o) : owner (o)
        {
            for (auto* b : { &bypass, &up, &remove })
            {
                b->setWantsKeyboardFocus (false);
                addAndMakeVisible (b);
            }

            bypass.setTooltip ("Activer / bypass");
            up.setTooltip (tr ("Monter dans la chaîne"));
            remove.setTooltip ("Supprimer");

            bypass.onClick = [this] { if (plugin) { plugin->setEnabled (! plugin->isEnabled()); owner.refreshChain(); } };
            up.onClick     = [this] { if (plugin) owner.moveUp (plugin); };
            remove.onClick = [this] { if (plugin) { plugin->deleteFromParent(); owner.refreshChain(); } };
        }

        void setPlugin (te::Plugin::Ptr p, int row)
        {
            plugin = p;
            index = row;
            bypass.setToggleState (p != nullptr && p->isEnabled(), juce::dontSendNotification);
            up.setEnabled (row > 0);
            setVisible (p != nullptr);
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            if (plugin == nullptr)
                return;

            auto r = getLocalBounds().reduced (0, 2);
            g.setColour (isMouseOver() ? Theme::accent.withAlpha (0.12f) : Theme::button.withAlpha (0.6f));
            g.fillRoundedRectangle (r.toFloat(), 5.0f);

            auto text = r.reduced (8, 0).withTrimmedRight (82);
            g.setColour (plugin->isEnabled() ? Theme::text : Theme::textDim);
            g.setFont (Theme::font (13.0f, true));
            g.drawText (juce::String (index + 1) + ". " + plugin->getName(), text, juce::Justification::centredLeft, true);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (4, 5);
            remove.setBounds (r.removeFromRight (22));
            r.removeFromRight (3);
            up.setBounds (r.removeFromRight (22));
            r.removeFromRight (3);
            bypass.setBounds (r.removeFromRight (26));
        }

        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (plugin != nullptr && ! e.mods.isPopupMenu())
                plugin->showWindowExplicitly();
        }

        FxPanel& owner;
        te::Plugin::Ptr plugin;
        int index = 0;
        juce::TextButton bypass { "On" }, up { juce::String::fromUTF8 ("\xe2\x86\x91") }, remove { juce::String::fromUTF8 ("\xc3\x97") };
    };

    //==============================================================================
    // Catalogue
    struct Entry
    {
        bool isHeader = false;
        bool isInstrument = false;
        juce::String name, detail, builtInType;
        juce::PluginDescription desc;
    };

    struct CatalogModel : public juce::ListBoxModel
    {
        explicit CatalogModel (FxPanel& o) : owner (o) {}
        FxPanel& owner;
        std::vector<Entry> entries;

        int getNumRows() override { return (int) entries.size(); }

        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
        {
            if (! juce::isPositiveAndBelow (row, (int) entries.size()))
                return;

            auto& e = entries[(size_t) row];
            auto r = juce::Rectangle<int> (w, h);

            if (e.isHeader)
            {
                g.setColour (Theme::accent);
                g.setFont (Theme::font (11.5f, true));
                g.drawText (e.name, r.withTrimmedTop (6).reduced (4, 0), juce::Justification::centredLeft);
                return;
            }

            if (row == owner.hoverRow)
            {
                g.setColour (Theme::accent.withAlpha (0.12f));
                g.fillRoundedRectangle (r.toFloat().reduced (0.0f, 1.0f), 4.0f);
            }

            g.setColour (Theme::text);
            g.setFont (Theme::font (13.0f));
            g.drawText (e.name, r.reduced (10, 0), juce::Justification::centredLeft, true);

            g.setColour (Theme::textDim);
            g.setFont (Theme::font (11.0f));
            g.drawText (e.detail, r.reduced (10, 0), juce::Justification::centredRight, true);
        }

        void listBoxItemClicked (int row, const juce::MouseEvent&) override  { owner.addEntry (row); }

        juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override
        {
            if (rows.isEmpty() || ! juce::isPositiveAndBelow (rows[0], (int) entries.size()) || entries[(size_t) rows[0]].isHeader)
                return {};

            return "fx:" + juce::String (rows[0]);
        }
    };

    ChainModel chainModel { *this };
    CatalogModel catalogModel { *this };
    int hoverRow = -1;

    void rebuildCatalog()
    {
        const auto filter = search.getText().trim();
        auto matches = [&] (const juce::String& s) { return filter.isEmpty() || s.containsIgnoreCase (filter); };

        std::vector<Entry> instruments, effects;

        auto builtIn = [&] (std::vector<Entry>& dest, const char* type, const juce::String& name, bool instr)
        {
            if (matches (name))
                dest.push_back ({ false, instr, name, tr ("intégré"), type, {} });
        };

        builtIn (instruments, te::FourOscPlugin::xmlTypeName, tr ("Synthé 4OSC"), true);
        builtIn (instruments, te::SamplerPlugin::xmlTypeName, "Sampler", true);

        builtIn (effects, te::EqualiserPlugin::xmlTypeName,  tr ("Égaliseur"), false);
        builtIn (effects, te::CompressorPlugin::xmlTypeName, "Compresseur", false);
        builtIn (effects, te::ReverbPlugin::xmlTypeName,     tr ("Réverbe"), false);
        builtIn (effects, te::DelayPlugin::xmlTypeName,      "Delay", false);
        builtIn (effects, te::ChorusPlugin::xmlTypeName,     "Chorus", false);
        builtIn (effects, te::PhaserPlugin::xmlTypeName,     "Phaser", false);
        builtIn (effects, te::LowPassPlugin::xmlTypeName,    "Filtre passe-bas/haut", false);
        builtIn (effects, te::PitchShiftPlugin::xmlTypeName, "Pitch shift", false);
        builtIn (effects, PitchTrackerPlugin::xmlTypeName,   tr ("Suivi de justesse (topline)"), false);

        auto types = edit.engine.getPluginManager().knownPluginList.getTypes();
        std::sort (types.begin(), types.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });

        for (auto& d : types)
            if (matches (d.name) || matches (d.manufacturerName))
                (d.isInstrument ? instruments : effects).push_back ({ false, d.isInstrument, d.name, d.manufacturerName, {}, d });

        // Ordre alphabétique (intégrés et VST3 mélangés), sans tenir compte des accents ni de la casse
        auto key = [] (const juce::String& n)
        {
            return n.toLowerCase().replaceCharacters (tr ("éèêëàâäîïôöûùüç"), "eeeeaaaiioouuuc");
        };
        auto byName = [key] (const Entry& a, const Entry& b)
        {
            return key (a.name).compareNatural (key (b.name), false) < 0;
        };
        std::sort (instruments.begin(), instruments.end(), byName);
        std::sort (effects.begin(), effects.end(), byName);

        auto& out = catalogModel.entries;
        out.clear();

        if (instrumentsAllowed)
        {
            out.push_back ({ true, false, "INSTRUMENTS", {}, {}, {} });
            out.insert (out.end(), instruments.begin(), instruments.end());
        }

        out.push_back ({ true, false, "EFFETS", {}, {}, {} });
        out.insert (out.end(), effects.begin(), effects.end());

        if (types.isEmpty())
            out.push_back ({ true, false, tr ("VST3 : lance un scan (icône prise en haut à droite)"), {}, {}, {} });

        catalogBox.updateContent();
        catalogBox.repaint();
        refreshChain();
    }

    void addEntry (int row, int beforeChainRow = -1)
    {
        if (! juce::isPositiveAndBelow (row, (int) catalogModel.entries.size()))
            return;

        auto e = catalogModel.entries[(size_t) row];
        if (e.isHeader)
            return;

        auto p = e.builtInType.isNotEmpty()
                    ? edit.getPluginCache().createNewPlugin (e.builtInType, {})
                    : edit.getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, e.desc);

        if (p == nullptr)
            return;

        // Instruments en tête de chaîne ; effets juste avant le volume, ou là où on les a déposés
        int index = PluginMenus::preFaderIndex (list);
        auto user = PluginMenus::getUserPlugins (list);

        if (e.isInstrument)
            index = 0;
        else if (juce::isPositiveAndBelow (beforeChainRow, user.size()))
            index = list.indexOf (user[beforeChainRow].get());

        list.insertPlugin (p, index, nullptr);
        p->showWindowExplicitly();
        refreshChain();
    }

    void moveUp (te::Plugin::Ptr p)
    {
        auto user = PluginMenus::getUserPlugins (list);
        const int i = user.indexOf (p);

        if (i <= 0)
            return;

        auto parent = p->state.getParent();
        parent.moveChild (parent.indexOf (p->state), parent.indexOf (user[i - 1]->state), &edit.getUndoManager());
        refreshChain();
    }

    void refreshChain()
    {
        auto current = PluginMenus::getUserPlugins (list);

        if (current != chainModel.plugins)
        {
            chainModel.plugins = current;
            chainBox.updateContent();
        }

        chainBox.repaint();
        repaint();
    }

    void timerCallback() override { refreshChain(); }

    //==============================================================================
    // Glisser-déposer du catalogue vers la chaîne
    bool dropHover = false;
    int dropRow = -1;

    bool isInterestedInDragSource (const SourceDetails& d) override
    {
        return d.description.toString().startsWith ("fx:");
    }

    void itemDragMove (const SourceDetails& d) override
    {
        const bool over = chainBox.getBounds().expanded (6).contains (d.localPosition);
        const int row = over ? juce::jlimit (0, chainModel.getNumRows(),
                                             (d.localPosition.y - chainBox.getY() + chainBox.getRowHeight() / 2) / chainBox.getRowHeight())
                             : -1;

        if (over != dropHover || row != dropRow)
        {
            dropHover = over;
            dropRow = row;
            repaint();
        }
    }

    void itemDragExit (const SourceDetails&) override
    {
        dropHover = false;
        dropRow = -1;
        repaint();
    }

    void itemDropped (const SourceDetails& d) override
    {
        const bool over = dropHover;
        const int row = dropRow;
        itemDragExit (d);

        if (over)
            addEntry (d.description.toString().fromFirstOccurrenceOf ("fx:", false, false).getIntValue(), row);
    }

    void mouseMove (const juce::MouseEvent& e) override { updateHover (e); }

    void updateHover (const juce::MouseEvent& e)
    {
        auto pos = e.getEventRelativeTo (&catalogBox).getPosition();
        const int row = catalogBox.getLocalBounds().contains (pos) ? catalogBox.getRowContainingPosition (pos.x, pos.y) : -1;

        if (row != hoverRow)
        {
            hoverRow = row;
            catalogBox.repaint();
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FxPanel)
};

//==============================================================================
/**
    Fenêtres flottantes d'Insomnia (FX, éditeur MIDI). Non modales : le moteur
    refuse d'ouvrir l'interface d'un plugin tant qu'une fenêtre modale est ouverte.
*/
class FloatingWindows
{
public:
    static FloatingWindows& get() { static FloatingWindows w; return w; }

    void add (juce::DocumentWindow* w)   { windows.add (w); }

    void close (juce::DocumentWindow* w)
    {
        juce::MessageManager::callAsync ([this, safe = juce::Component::SafePointer<juce::DocumentWindow> (w)]
        {
            if (safe != nullptr)
                windows.removeObject (safe.getComponent());
        });
    }

    void closeAll() { windows.clear(); }

    template <typename Pred>
    juce::DocumentWindow* find (Pred&& pred)
    {
        for (auto* w : windows)
            if (pred (*w))
                return w;

        return nullptr;
    }

private:
    juce::OwnedArray<juce::DocumentWindow> windows;
};

//==============================================================================
class FxWindow : public juce::DocumentWindow
{
public:
    FxWindow (te::Edit& edit, te::PluginList& list, const juce::String& title, bool allowInstruments)
        : DocumentWindow (title, Theme::panelLight, DocumentWindow::closeButton, true)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new FxPanel (edit, list, title, allowInstruments), true);
        setResizable (false, false);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        return globalKeyHandler != nullptr && globalKeyHandler (k);
    }

    te::PluginList& getList() const { return static_cast<FxPanel*> (getContentComponent())->getList(); }

    void closeButtonPressed() override { FloatingWindows::get().close (this); }
};

namespace PluginMenus
{
    /** Bouton FX d'une piste, d'un groupe ou du master : ouvre (ou ramène devant) sa fenêtre d'effets. */
    inline void showFxPanel (te::Edit& edit, te::PluginList& list, const juce::String& title,
                             bool allowInstruments, juce::Component& anchor)
    {
        auto* existing = FloatingWindows::get().find ([&list] (juce::DocumentWindow& w)
        {
            auto* fx = dynamic_cast<FxWindow*> (&w);
            return fx != nullptr && &fx->getList() == &list;
        });

        if (existing != nullptr)
        {
            existing->toFront (true);
            return;
        }

        auto* w = new FxWindow (edit, list, title, allowInstruments);
        FloatingWindows::get().add (w);

        auto pos = anchor.getScreenBounds().getBottomLeft() + juce::Point<int> (0, 6);
        auto area = juce::Desktop::getInstance().getDisplays().getDisplayForPoint (pos)->userArea;
        w->setTopLeftPosition (juce::Rectangle<int> (pos.x, pos.y, w->getWidth(), w->getHeight()).constrainedWithin (area).getPosition());
        w->setVisible (true);
        w->toFront (true);
    }
}
