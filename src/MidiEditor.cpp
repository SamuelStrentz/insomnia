#include "MidiEditor.h"

namespace
{
    bool isBlackKey (int pitch)
    {
        const int n = pitch % 12;
        return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
    }

    juce::String noteName (int pitch)
    {
        static const char* names[] = { "Do", "Do#", "R\xc3\xa9", "R\xc3\xa9#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
        return juce::String::fromUTF8 (names[pitch % 12]) + " " + juce::String (pitch / 12 - 1);
    }

    te::MidiNote* findNote (te::MidiList& list, const juce::ValueTree& state)
    {
        for (auto* n : list.getNotes())
            if (n->state == state)
                return n;

        return nullptr;
    }

    /** Presse-papiers de notes (positions relatives à la première note copiée). */
    struct ClipboardNote { double offset, length; int pitch, velocity; };
    std::vector<ClipboardNote>& noteClipboard()
    {
        static std::vector<ClipboardNote> notes;
        return notes;
    }

    const te::MPESourceID& auditionSource()
    {
        static const auto id = te::createUniqueMPESourceID();
        return id;
    }
}

//==============================================================================
// Clavier vertical
//==============================================================================
struct MidiEditor::Keys : public juce::Component
{
    explicit Keys (MidiEditor& o) : owner (o) {}

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panel);

        for (int p = 0; p < 128; ++p)
        {
            const int y = owner.pitchToY (p);
            if (y > getHeight() || y + owner.noteHeight < 0)
                continue;

            auto r = juce::Rectangle<int> (0, y, getWidth(), owner.noteHeight);
            const bool black = isBlackKey (p);

            g.setColour (p == pressed ? Theme::accent.withAlpha (0.6f)
                                      : (black ? juce::Colour (0xff2a2f3a) : juce::Colour (0xfffbfcfd)));
            g.fillRect (black ? r.withWidth (getWidth() * 62 / 100) : r);

            if (black)
            {
                g.setColour (juce::Colour (0xfff1f3f6));
                g.fillRect (r.withTrimmedLeft (getWidth() * 62 / 100));
            }

            g.setColour (juce::Colour (0xffc9d1dc));
            g.fillRect (r.removeFromBottom (1));

            if (p % 12 == 0)
            {
                g.setColour (juce::Colour (0xff5b6677));
                g.setFont (Theme::font (10.5f, true));
                g.drawText (noteName (p), juce::Rectangle<int> (0, y, getWidth() - 4, owner.noteHeight),
                            juce::Justification::centredRight);
            }
        }

        g.setColour (Theme::border);
        g.fillRect (getWidth() - 1, 0, 1, getHeight());
    }

    void mouseDown (const juce::MouseEvent& e) override { play (owner.yToPitch (e.y)); }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int p = owner.yToPitch (e.y);
        if (p != pressed)
            play (p);
    }

    void mouseUp (const juce::MouseEvent&) override { pressed = -1; repaint(); }

    void play (int p)
    {
        pressed = p;
        owner.audition (p);
        repaint();
    }

    MidiEditor& owner;
    int pressed = -1;
};

//==============================================================================
// Règle (mesures)
//==============================================================================
struct MidiEditor::Ruler : public juce::Component
{
    explicit Ruler (MidiEditor& o) : owner (o) {}

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panel);

        const float c1 = owner.beatToX (owner.clipStartEditBeat()), c2 = owner.beatToX (owner.clipEndEditBeat());
        g.setColour (Helpers::colourFor (*owner.clip->getTrack()).withAlpha (0.25f));
        g.fillRect (juce::Rectangle<float> (c1, (float) getHeight() - 6.0f, c2 - c1, 6.0f));

        auto* ts = owner.clip->edit.tempoSequence.getTimeSig (0);
        const int beatsPerBar = ts != nullptr ? juce::jmax (1, ts->numerator.get()) : 4;
        const int first = (int) std::floor (owner.scrollBeat);
        const int last = (int) std::ceil (owner.xToBeat ((float) getWidth()));

        for (int b = juce::jmax (0, first); b <= last; ++b)
        {
            const float x = owner.beatToX (b);

            if (b % beatsPerBar == 0)
            {
                g.setColour (Theme::textDim);
                g.fillRect (x, (float) getHeight() - 10.0f, 1.0f, 10.0f);
                g.setFont (Theme::font (11.0f, true));
                g.drawText (juce::String (b / beatsPerBar + 1), juce::Rectangle<float> (x + 4.0f, 2.0f, 40.0f, 14.0f),
                            juce::Justification::centredLeft);
            }
            else if (owner.pxPerBeat > 18.0)
            {
                g.setColour (Theme::textDim.withAlpha (0.5f));
                g.fillRect (x, (float) getHeight() - 5.0f, 1.0f, 5.0f);
            }
        }

        g.setColour (Theme::border);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto& ts = owner.clip->edit.tempoSequence;
        const double b = owner.snapBeat (owner.xToBeat ((float) e.x), e.mods.isAltDown());
        owner.session.setCursor (ts.toTime (te::BeatPosition::fromBeats (b)));
    }

    MidiEditor& owner;
};

//==============================================================================
// Grille de notes
//==============================================================================
struct MidiEditor::Grid : public juce::Component, private juce::Timer
{
    explicit Grid (MidiEditor& o) : owner (o) {}

    // pending : bouton gauche enfoncé dans le vide (clic court = curseur, maintien ou glisser = note)
    // lasso : clic droit glissé dans le vide (clic droit simple = curseur)
    // create : note qui vient d'être posée, bouton toujours enfoncé (glisser = longueur + hauteur)
    // rightOnNote : clic droit sur une note (relâché sans bouger = sélection, glissé = vélocité)
    enum class Mode { none, pending, create, move, resize, velocity, rightOnNote, lasso };

    struct Original { juce::ValueTree state; double start, length; int pitch, velocity; };

    void paint (juce::Graphics& g) override
    {
        const bool dark = Theme::isDark;
        g.fillAll (dark ? juce::Colour (0xff151a22) : juce::Colour (0xfff6f8fa));

        // Lignes des touches noires
        for (int p = 0; p < 128; ++p)
        {
            const int y = owner.pitchToY (p);
            if (y > getHeight() || y + owner.noteHeight < 0)
                continue;

            if (isBlackKey (p))
            {
                g.setColour (dark ? juce::Colour (0xff11151c) : juce::Colour (0xffe9edf2));
                g.fillRect (0, y, getWidth(), owner.noteHeight);
            }

            g.setColour (p % 12 == 0 ? Theme::gridBar : Theme::grid);
            g.fillRect (0, y + owner.noteHeight - 1, getWidth(), 1);
        }

        // Lignes verticales : grille, temps, mesures
        auto* ts = owner.clip->edit.tempoSequence.getTimeSig (0);
        const int beatsPerBar = ts != nullptr ? juce::jmax (1, ts->numerator.get()) : 4;
        const double step = owner.gridBeats();
        const double end = owner.xToBeat ((float) getWidth());

        if (step * owner.pxPerBeat >= 6.0)
        {
            for (double b = std::floor (owner.scrollBeat / step) * step; b <= end; b += step)
            {
                const float x = owner.beatToX (b);
                const bool onBeat = std::abs (b - std::round (b)) < 1.0e-6;
                const bool onBar = onBeat && ((int) std::round (b)) % beatsPerBar == 0;
                g.setColour (onBar ? Theme::gridBar.darker (0.15f) : (onBeat ? Theme::gridBar : Theme::grid));
                g.fillRect (x, 0.0f, onBar ? 1.5f : 1.0f, (float) getHeight());
            }
        }

        // Hors du clip : grisé
        const float c1 = owner.beatToX (owner.clipStartEditBeat()), c2 = owner.beatToX (owner.clipEndEditBeat());
        g.setColour (juce::Colours::black.withAlpha (dark ? 0.35f : 0.07f));
        g.fillRect (juce::Rectangle<float> (0.0f, 0.0f, juce::jmax (0.0f, c1), (float) getHeight()));
        g.fillRect (juce::Rectangle<float> (c2, 0.0f, juce::jmax (0.0f, (float) getWidth() - c2), (float) getHeight()));

        // Notes
        const auto colour = Helpers::colourFor (*owner.clip->getTrack());

        for (auto* n : owner.notes().getNotes())
        {
            auto r = noteBounds (*n);
            if (! r.intersects (getLocalBounds().toFloat()))
                continue;

            const bool sel = owner.isSelected (*n);
            const float vel = (float) n->getVelocity() / 127.0f;

            g.setColour (sel ? Theme::accent : colour.withMultipliedSaturation (0.5f + 0.5f * vel)
                                                      .withMultipliedBrightness (Theme::isDark ? 1.0f : 1.1f - 0.25f * vel));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (sel ? Theme::text : colour.darker (0.5f));
            g.drawRoundedRectangle (r, 3.0f, sel ? 1.5f : 1.0f);

            if (r.getWidth() > 34.0f && owner.noteHeight >= 12)
            {
                g.setColour (juce::Colours::white.withAlpha (0.9f));
                g.setFont (Theme::font (10.0f, true));
                g.drawText (noteName (n->getNoteNumber()), r.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
            }
        }

        // Curseur et tête de lecture
        auto& ed = owner.clip->edit;
        auto& tseq = ed.tempoSequence;
        const float cx = owner.beatToX (tseq.toBeats (owner.session.getCursor()).inBeats());
        g.setColour (Theme::cursor.withAlpha (0.8f));
        const float dashes[] = { 5.0f, 4.0f };
        g.drawDashedLine (juce::Line<float> (cx, 0.0f, cx, (float) getHeight()), dashes, 2, 1.2f);

        const float px = owner.beatToX (tseq.toBeats (ed.getTransport().getPosition()).inBeats());
        g.setColour (ed.getTransport().isRecording() ? Theme::record : Theme::playhead);
        g.fillRect (px, 0.0f, 1.5f, (float) getHeight());
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (mode == Mode::lasso && ! lassoRect.isEmpty())
        {
            g.setColour (Theme::accent.withAlpha (0.12f));
            g.fillRect (lassoRect);
            g.setColour (Theme::accent);
            g.drawRect (lassoRect, 1.0f);
        }

        if (mode == Mode::velocity && feedback.isNotEmpty())
        {
            g.setFont (Theme::font (12.0f, true));
            auto r = juce::Rectangle<float> (feedbackPos.x + 14.0f, feedbackPos.y - 26.0f, 110.0f, 20.0f);
            g.setColour (Theme::text);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (Theme::panelLight);
            g.drawText (feedback, r, juce::Justification::centred);
        }
    }

    juce::Rectangle<float> noteBounds (const te::MidiNote& n) const
    {
        const float x1 = owner.beatToX (owner.noteStartEditBeat (n));
        const float x2 = owner.beatToX (owner.noteEndEditBeat (n));
        return { x1, (float) owner.pitchToY (n.getNoteNumber()) + 1.0f, juce::jmax (3.0f, x2 - x1), (float) owner.noteHeight - 2.0f };
    }

    te::MidiNote* noteAt (juce::Point<float> p) const
    {
        auto& list = owner.notes().getNotes();

        for (int i = list.size(); --i >= 0;)
            if (noteBounds (*list[i]).contains (p))
                return list[i];

        return nullptr;
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        auto* n = noteAt (e.position);
        const bool edge = n != nullptr && e.position.x > noteBounds (*n).getRight() - 6.0f;
        setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor
                             : (n != nullptr ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        owner.grabKeyboardFocus();
        owner.um().beginNewTransaction();
        downPos = e.position;
        auto* n = noteAt (e.position);

        if (e.mods.isPopupMenu())
        {
            if (n != nullptr)
            {
                // Clic droit sur une note : la sélectionne ; maintenu et glissé haut/bas = vélocité de la sélection
                if (! owner.isSelected (*n))
                    owner.select (*n, e.mods.isShiftDown() || e.mods.isCommandDown());

                mode = Mode::rightOnNote;
                beginGesture (*n, e.position);
            }
            else
            {
                mode = Mode::lasso;
                lassoRect = {};
                lassoAdds = e.mods.isShiftDown();
                lassoBase = owner.selection;
            }
            return;
        }

        if (n == nullptr)
        {
            // Clic court = placer le curseur ; maintien ou glisser = nouvelle note
            mode = Mode::pending;
            pendingAlt = e.mods.isAltDown();
            startTimer (250);
            return;
        }

        // Ctrl (ou Maj) + clic : ajoute ou retire la note de la sélection
        if (e.mods.isShiftDown() || e.mods.isCommandDown())
        {
            if (owner.isSelected (*n))
            {
                owner.selection.removeFirstMatchingValue (n->state);
                mode = Mode::none;
                repaint();
                return;
            }

            owner.select (*n, true);
        }
        else if (! owner.isSelected (*n))
        {
            owner.select (*n, false);
        }

        mode = e.position.x > noteBounds (*n).getRight() - 6.0f ? Mode::resize : Mode::move;
        owner.audition (n->getNoteNumber(), n->getVelocity());

        beginGesture (*n, e.position);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (mode == Mode::pending)
        {
            if (e.getDistanceFromDragStart() < 4)
                return;

            createPendingNote();
        }

        if (mode == Mode::lasso)
        {
            lassoRect = juce::Rectangle<float> (downPos, e.position);
            updateLassoSelection();
            repaint();
            return;
        }

        if (mode == Mode::rightOnNote && e.getDistanceFromDragStart() >= 3)
            mode = Mode::velocity;

        if (mode == Mode::velocity)
        {
            const int delta = juce::roundToInt ((downPos.y - e.position.y) / 2.0f);

            for (auto& o : originals)
                if (auto* n = findNote (owner.notes(), o.state))
                    n->setVelocity (juce::jlimit (1, 127, o.velocity + delta), &owner.um());

            feedback = tr ("Vélocité ") + (delta >= 0 ? "+" : "") + juce::String (delta);
            feedbackPos = e.position;
            repaint();
            return;
        }

        if (mode == Mode::none || originals.empty())
            return;

        const Original* main = nullptr;
        for (auto& o : originals)
            if (o.state == clicked)
                main = &o;

        if (main == nullptr)
            return;

        const bool free = e.mods.isAltDown();
        double maxEnd = 0.0;

        if (mode == Mode::move)
        {
            const double raw = main->start + (owner.xToBeat (e.position.x) - anchorBeat);
            const double delta = juce::jmax (owner.clipStartEditBeat() - main->start, owner.snapBeat (raw, free) - main->start);
            const int dp = owner.yToPitch (juce::roundToInt (e.position.y)) - anchorPitch;

            for (auto& o : originals)
                if (auto* n = findNote (owner.notes(), o.state))
                {
                    n->setStartAndLength (owner.editBeatToContent (o.start + delta), te::BeatDuration::fromBeats (o.length), &owner.um());
                    n->setNoteNumber (juce::jlimit (0, 127, o.pitch + dp), &owner.um());
                    maxEnd = juce::jmax (maxEnd, o.start + delta + o.length);
                }

            if (dp != lastPitchDelta)
            {
                lastPitchDelta = dp;
                owner.audition (juce::jlimit (0, 127, main->pitch + dp));
            }
        }
        else if (mode == Mode::create)
        {
            // Juste créée : la longueur suit la souris à droite, la hauteur suit la souris en haut / en bas
            const double minLen = juce::jmin (0.25, owner.gridBeats()) * (free ? 0.25 : 1.0);
            const double newEnd = owner.snapBeat (owner.xToBeat (e.position.x), free);
            const double len = juce::jmax (0.25, juce::jmax (minLen, newEnd - main->start));
            const int pitch = juce::jlimit (0, 127, main->pitch + owner.yToPitch (juce::roundToInt (e.position.y)) - anchorPitch);

            if (auto* n = findNote (owner.notes(), main->state))
            {
                n->setStartAndLength (owner.editBeatToContent (main->start), te::BeatDuration::fromBeats (len), &owner.um());
                n->setNoteNumber (pitch, &owner.um());
            }

            if (pitch != main->pitch + lastPitchDelta)
            {
                lastPitchDelta = pitch - main->pitch;
                owner.audition (pitch);
            }

            maxEnd = main->start + len;
        }
        else if (mode == Mode::resize)
        {
            const double minLen = juce::jmin (0.25, owner.gridBeats()) * (free ? 0.25 : 1.0);
            const double newEnd = owner.snapBeat (owner.xToBeat (e.position.x), free);
            const double newLen = juce::jmax (minLen, newEnd - main->start);
            const double delta = newLen - main->length;

            for (auto& o : originals)
                if (auto* n = findNote (owner.notes(), o.state))
                {
                    const double len = juce::jmax (minLen, o.length + delta);
                    n->setStartAndLength (owner.editBeatToContent (o.start), te::BeatDuration::fromBeats (len), &owner.um());
                    maxEnd = juce::jmax (maxEnd, o.start + len);
                }
        }

        owner.ensureClipCovers (maxEnd);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        stopTimer();

        // Clic court dans le vide (gauche ou droit) : on replace le curseur sur la grille
        if ((mode == Mode::pending) || (mode == Mode::lasso && lassoRect.isEmpty()))
        {
            if (! e.mods.isShiftDown())
                owner.clearSelection();

            auto& ts = owner.clip->edit.tempoSequence;
            const double b = owner.snapBeat (owner.xToBeat (downPos.x), e.mods.isAltDown());
            owner.session.setCursor (ts.toTime (te::BeatPosition::fromBeats (b)));
        }

        // Clic droit relâché sans bouger sur une note : sélection de cette note seulement
        if (mode == Mode::rightOnNote && ! e.mods.isShiftDown() && ! e.mods.isCommandDown())
            if (auto* n = findNote (owner.notes(), clicked))
                owner.select (*n, false);

        mode = Mode::none;
        originals.clear();
        lassoRect = {};
        feedback.clear();
        repaint();
    }

    //==============================================================================
    void timerCallback() override
    {
        stopTimer();

        if (mode == Mode::pending && juce::ModifierKeys::currentModifiers.isLeftButtonDown())
            createPendingNote();
    }

    /** Note créée au point cliqué : une double croche, calée sur la grille. */
    void createPendingNote()
    {
        stopTimer();
        owner.clearSelection();

        const double step = owner.gridBeats();
        double start = pendingAlt ? owner.xToBeat (downPos.x) : std::floor (owner.xToBeat (downPos.x) / step) * step;
        start = juce::jmax (owner.clipStartEditBeat(), start);
        const int pitch = owner.yToPitch (juce::roundToInt (downPos.y));

        owner.addNote (pitch, start, 0.25);

        auto* n = noteAt (juce::Point<float> (owner.beatToX (start) + 1.0f, downPos.y));
        if (n == nullptr)
        {
            mode = Mode::none;
            return;
        }

        owner.select (*n, false);
        mode = Mode::create;
        beginGesture (*n, downPos);
    }

    void beginGesture (te::MidiNote& n, juce::Point<float> pos)
    {
        clicked = n.state;
        anchorBeat = owner.xToBeat (pos.x);
        anchorPitch = owner.yToPitch (juce::roundToInt (pos.y));
        lastPitchDelta = 0;

        originals.clear();
        for (auto& s : owner.selection)
            if (auto* sn = findNote (owner.notes(), s))
                originals.push_back ({ s, owner.noteStartEditBeat (*sn), owner.noteEndEditBeat (*sn) - owner.noteStartEditBeat (*sn),
                                       sn->getNoteNumber(), sn->getVelocity() });

        owner.repaintAll();
    }

    void updateLassoSelection()
    {
        owner.selection = lassoAdds ? lassoBase : juce::Array<juce::ValueTree>();

        for (auto* n : owner.notes().getNotes())
            if (noteBounds (*n).intersects (lassoRect))
                owner.selection.addIfNotAlreadyThere (n->state);

        owner.repaintAll();
    }

    MidiEditor& owner;
    Mode mode = Mode::none;
    std::vector<Original> originals;
    juce::ValueTree clicked;
    juce::Point<float> downPos, feedbackPos;
    juce::Rectangle<float> lassoRect;
    juce::Array<juce::ValueTree> lassoBase;
    juce::String feedback;
    double anchorBeat = 0.0;
    int anchorPitch = 0, lastPitchDelta = 0;
    bool pendingAlt = false, lassoAdds = false;
};

//==============================================================================
// Vélocités
//==============================================================================
struct MidiEditor::Velocity : public juce::Component
{
    explicit Velocity (MidiEditor& o) : owner (o) {}

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panel);
        g.setColour (Theme::border);
        g.fillRect (0, 0, getWidth(), 1);

        const auto colour = Helpers::colourFor (*owner.clip->getTrack());
        const float h = (float) getHeight() - 8.0f;

        for (auto* n : owner.notes().getNotes())
        {
            const float x = owner.beatToX (owner.noteStartEditBeat (*n));
            if (x < -4.0f || x > (float) getWidth() + 4.0f)
                continue;

            const float top = (float) getHeight() - 2.0f - h * (float) n->getVelocity() / 127.0f;
            g.setColour (owner.isSelected (*n) ? Theme::accent : colour);
            g.fillRect (x, top, 3.0f, (float) getHeight() - top);
            g.fillEllipse (x - 2.5f, top - 3.0f, 8.0f, 6.0f);
        }

        g.setColour (Theme::textDim);
        g.setFont (Theme::font (10.0f, true));
        g.drawText (owner.selection.isEmpty() ? tr ("VÉLOCITÉ") : tr ("VÉLOCITÉ · glisser haut/bas = sélection (ou clic droit maintenu sur une note)"),
                    getLocalBounds().reduced (6, 4), juce::Justification::topRight);

        if (feedback.isNotEmpty())
        {
            g.setColour (Theme::text);
            g.setFont (Theme::font (12.0f, true));
            g.drawText (feedback, getLocalBounds().reduced (8, 4), juce::Justification::topLeft);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        owner.um().beginNewTransaction();
        originals.clear();

        // Notes sélectionnées : glisser haut / bas les monte ou les baisse toutes (écarts conservés)
        for (auto& s : owner.selection)
            if (auto* n = findNote (owner.notes(), s))
                originals.push_back ({ s, n->getVelocity() });

        if (originals.empty())
            paintAbsolute (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (originals.empty())
        {
            paintAbsolute (e);
            return;
        }

        const int delta = juce::roundToInt ((float) -e.getDistanceFromDragStartY() / 1.5f);

        for (auto& [state, v] : originals)
            if (auto* n = findNote (owner.notes(), state))
                n->setVelocity (juce::jlimit (1, 127, v + delta), &owner.um());

        feedback = tr ("Vélocité ") + (delta >= 0 ? "+" : "") + juce::String (delta);
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        originals.clear();
        feedback.clear();
        repaint();
    }

    /** Sans sélection : la vélocité suit la souris pour les notes sous le pointeur. */
    void paintAbsolute (const juce::MouseEvent& e)
    {
        const int v = juce::jlimit (1, 127, juce::roundToInt (127.0f * (1.0f - (e.position.y - 6.0f) / ((float) getHeight() - 8.0f))));

        for (auto* n : owner.notes().getNotes())
            if (std::abs (owner.beatToX (owner.noteStartEditBeat (*n)) - e.position.x) < 6.0f)
                n->setVelocity (v, &owner.um());
    }

    MidiEditor& owner;
    std::vector<std::pair<juce::ValueTree, int>> originals;
    juce::String feedback;
};

//==============================================================================
// MidiEditor
//==============================================================================
MidiEditor::MidiEditor (Session& s, te::MidiClip& c) : session (s), clip (&c)
{
    keys = std::make_unique<Keys> (*this);
    grid = std::make_unique<Grid> (*this);
    ruler = std::make_unique<Ruler> (*this);
    velocity = std::make_unique<Velocity> (*this);

    for (auto* comp : std::initializer_list<juce::Component*> { keys.get(), grid.get(), ruler.get(), velocity.get() })
        addAndMakeVisible (comp);

    gridBox.addItemList ({ "1/4", "1/8", "1/16", "1/32", "1/8 T", "1/16 T" }, 1);
    gridBox.setSelectedId (3, juce::dontSendNotification);
    gridBox.setTooltip ("Grille");
    gridBox.onChange = [this] { repaintAll(); };
    addAndMakeVisible (gridBox);

    snapButton.setToggleState (true, juce::dontSendNotification);
    snapButton.onClick = [this] { snapButton.setToggleState (! snapButton.getToggleState(), juce::dontSendNotification); };
    addAndMakeVisible (snapButton);

    velocityLabel.setText (tr ("Vélocité"), juce::dontSendNotification);
    velocityLabel.setFont (Theme::font (12.0f));
    addAndMakeVisible (velocityLabel);

    velocitySlider.setRange (1.0, 127.0, 1.0);
    velocitySlider.setValue (100.0, juce::dontSendNotification);
    velocitySlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 20);
    velocitySlider.setTooltip (tr ("Vélocité des nouvelles notes"));
    addAndMakeVisible (velocitySlider);

    quantizeButton.onClick = [this] { quantize(); };
    humanizeButton.onClick = [this] { humanize(); };
    addAndMakeVisible (quantizeButton);
    addAndMakeVisible (humanizeButton);

    transport.setSession (&session);
    addAndMakeVisible (transport);

    for (auto* sb : { &hScroll, &vScroll })
    {
        sb->addListener (this);
        sb->setAutoHide (false);
        addAndMakeVisible (sb);
    }

    for (auto* comp : getChildren())
        if (comp != &transport)
            comp->setWantsKeyboardFocus (false);

    setWantsKeyboardFocus (true);

    // Vue de départ : le clip, centré autour des notes existantes (ou du Do 4)
    scrollBeat = juce::jmax (0.0, clipStartEditBeat() - 0.5);
    int lo = 60, hi = 72;
    if (notes().getNumNotes() > 0)
    {
        lo = 127; hi = 0;
        for (auto* n : notes().getNotes()) { lo = juce::jmin (lo, n->getNoteNumber()); hi = juce::jmax (hi, n->getNoteNumber()); }
    }
    scrollY = juce::jmax (0, (127 - (lo + hi) / 2) * noteHeight - 220);

    clip->state.addListener (this);
    startTimerHz (30);
    setSize (1100, 640);
}

MidiEditor::~MidiEditor()
{
    transport.setSession (nullptr);
    clip->state.removeListener (this);
}

double MidiEditor::noteStartEditBeat (const te::MidiNote& n) const
{
    return clip->edit.tempoSequence.toBeats (clip->getTimeOfContentBeat (n.getStartBeat())).inBeats();
}

double MidiEditor::noteEndEditBeat (const te::MidiNote& n) const
{
    return clip->edit.tempoSequence.toBeats (clip->getTimeOfContentBeat (n.getEndBeat())).inBeats();
}

te::BeatPosition MidiEditor::editBeatToContent (double editBeat) const
{
    return clip->getContentBeatAtTime (clip->edit.tempoSequence.toTime (te::BeatPosition::fromBeats (editBeat)));
}

double MidiEditor::clipStartEditBeat() const { return clip->edit.tempoSequence.toBeats (clip->getPosition().getStart()).inBeats(); }
double MidiEditor::clipEndEditBeat() const   { return clip->edit.tempoSequence.toBeats (clip->getPosition().getEnd()).inBeats(); }

double MidiEditor::gridBeats() const
{
    switch (gridBox.getSelectedId())
    {
        case 1:  return 1.0;
        case 2:  return 0.5;
        case 4:  return 0.125;
        case 5:  return 1.0 / 3.0;
        case 6:  return 1.0 / 6.0;
        default: return 0.25;
    }
}

double MidiEditor::snapBeat (double b, bool bypass) const
{
    if (bypass || ! snapButton.getToggleState())
        return b;

    const double step = gridBeats();
    return std::round (b / step) * step;
}

void MidiEditor::select (te::MidiNote& n, bool add)
{
    if (! add)
        selection.clear();

    selection.addIfNotAlreadyThere (n.state);
    repaintAll();
}

juce::Array<te::MidiNote*> MidiEditor::getSelectedOrAll() const
{
    juce::Array<te::MidiNote*> result;

    for (auto& s : selection)
        if (auto* n = findNote (notes(), s))
            result.add (n);

    if (result.isEmpty())
        result.addArray (notes().getNotes());

    return result;
}

void MidiEditor::addNote (int pitch, double editBeat, double lengthBeats)
{
    const int vel = (int) velocitySlider.getValue();
    notes().addNote (pitch, editBeatToContent (editBeat), te::BeatDuration::fromBeats (lengthBeats), vel, 0, &um());
    ensureClipCovers (editBeat + lengthBeats);
    audition (pitch, vel);
}

void MidiEditor::deleteSelected()
{
    um().beginNewTransaction();

    for (auto& s : selection)
        if (auto* n = findNote (notes(), s))
            notes().removeNote (*n, &um());

    selection.clear();
    repaintAll();
}

void MidiEditor::copySelection()
{
    auto& cb = noteClipboard();
    juce::Array<te::MidiNote*> sel;

    for (auto& st : selection)
        if (auto* n = findNote (notes(), st))
            sel.add (n);

    if (sel.isEmpty())
        return;

    double first = 1.0e12;
    for (auto* n : sel)
        first = juce::jmin (first, noteStartEditBeat (*n));

    cb.clear();
    for (auto* n : sel)
        cb.push_back ({ noteStartEditBeat (*n) - first, noteEndEditBeat (*n) - noteStartEditBeat (*n),
                        n->getNoteNumber(), n->getVelocity() });
}

void MidiEditor::paste (bool afterSelection)
{
    auto& cb = noteClipboard();
    if (cb.empty())
        return;

    // Collage au curseur ; Ctrl+D (dupliquer) colle juste après la sélection
    double at = clip->edit.tempoSequence.toBeats (session.getCursor()).inBeats();

    if (afterSelection)
    {
        double first = 1.0e12, last = 0.0;
        for (auto& st : selection)
            if (auto* n = findNote (notes(), st))
            {
                first = juce::jmin (first, noteStartEditBeat (*n));
                last = juce::jmax (last, noteEndEditBeat (*n));
            }

        if (last > 0.0)
            at = first + std::ceil ((last - first) / gridBeats() - 1.0e-6) * gridBeats();
    }

    at = juce::jmax (clipStartEditBeat(), at);
    um().beginNewTransaction (tr ("Coller des notes"));
    selection.clear();

    double maxEnd = 0.0;
    for (auto& c : cb)
    {
        if (auto* n = notes().addNote (c.pitch, editBeatToContent (at + c.offset), te::BeatDuration::fromBeats (c.length),
                                       c.velocity, 0, &um()))
            selection.add (n->state);

        maxEnd = juce::jmax (maxEnd, at + c.offset + c.length);
    }

    ensureClipCovers (maxEnd);
    repaintAll();
}

void MidiEditor::quantize()
{
    um().beginNewTransaction ("Quantifier");
    const double step = gridBeats();

    for (auto* n : getSelectedOrAll())
    {
        const double start = noteStartEditBeat (*n);
        const double len = noteEndEditBeat (*n) - start;
        n->setStartAndLength (editBeatToContent (std::round (start / step) * step), te::BeatDuration::fromBeats (len), &um());
    }
}

void MidiEditor::humanize()
{
    auto targets = getSelectedOrAll();
    if (targets.isEmpty())
        return;

    juce::AlertWindow w ("Humaniser les notes",
                         juce::String (targets.size()) + (selection.isEmpty() ? tr (" note(s) du clip") : tr (" note(s) sélectionnée(s)")),
                         juce::MessageBoxIconType::NoIcon, this);

    juce::Slider timing, vel;
    for (auto* sl : { &timing, &vel })
    {
        sl->setSliderStyle (juce::Slider::LinearHorizontal);
        sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
        sl->setSize (340, 30);
    }

    timing.setRange (0.0, 50.0, 1.0);  timing.setValue (12.0);  timing.setTextValueSuffix (" ms");
    vel.setRange (0.0, 40.0, 1.0);     vel.setValue (10.0);

    w.addTextBlock (tr ("Décalage maximal (avance ou retard) :"));
    w.addCustomComponent (&timing);
    w.addTextBlock (tr ("Variation de vélocité maximale :"));
    w.addCustomComponent (&vel);
    w.addButton ("Humaniser", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w.addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    if (w.runModalLoop() != 1)
        return;

    um().beginNewTransaction ("Humaniser");
    juce::Random rnd;
    auto& tseq = clip->edit.tempoSequence;

    for (auto* n : getSelectedOrAll())
    {
        const auto t = clip->getTimeOfContentBeat (n->getStartBeat())
                       + te::TimeDuration::fromSeconds ((rnd.nextDouble() * 2.0 - 1.0) * timing.getValue() / 1000.0);
        const double start = juce::jmax (clipStartEditBeat(), tseq.toBeats (t).inBeats());
        n->setStartAndLength (editBeatToContent (start), n->getLengthBeats(), &um());
        n->setVelocity (juce::jlimit (1, 127, n->getVelocity() + juce::roundToInt ((rnd.nextDouble() * 2.0 - 1.0) * vel.getValue())), &um());
    }
}

void MidiEditor::ensureClipCovers (double editBeat)
{
    if (editBeat <= clipEndEditBeat())
        return;

    auto& tseq = clip->edit.tempoSequence;
    auto* ts = tseq.getTimeSig (0);
    const int beatsPerBar = ts != nullptr ? juce::jmax (1, ts->numerator.get()) : 4;
    const double newEnd = std::ceil (editBeat / beatsPerBar) * beatsPerBar;
    clip->setEnd (tseq.toTime (te::BeatPosition::fromBeats (newEnd)), true);
}

void MidiEditor::audition (int pitch, int vel)
{
    if (auto* track = dynamic_cast<te::AudioTrack*> (clip->getTrack()))
    {
        track->edit.getTransport().ensureContextAllocated();
        track->injectLiveMidiMessage (juce::MidiMessage::noteOn (1, pitch, (juce::uint8) juce::jlimit (1, 127, vel)), auditionSource());

        te::AudioTrack::Ptr keep (track);
        juce::Timer::callAfterDelay (220, [keep, pitch]
        {
            keep->injectLiveMidiMessage (juce::MidiMessage::noteOff (1, pitch), auditionSource());
        });
    }
}

void MidiEditor::repaintAll()
{
    grid->repaint();
    velocity->repaint();
    ruler->repaint();
    keys->repaint();
}

void MidiEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    g.setColour (Theme::border);
    g.fillRect (0, toolbarHeight - 1, getWidth(), 1);

    // Coin entre clavier et règle
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (11.0f, true));
    g.drawText (clip->getTrack()->getName(), juce::Rectangle<int> (6, toolbarHeight, keyWidth - 8, rulerHeight),
                juce::Justification::centredLeft, true);
}

void MidiEditor::resized()
{
    auto r = getLocalBounds();
    auto bar = r.removeFromTop (toolbarHeight).reduced (10, 8);

    gridBox.setBounds (bar.removeFromLeft (90));
    bar.removeFromLeft (6);
    snapButton.setBounds (bar.removeFromLeft (bar.getHeight()));
    bar.removeFromLeft (16);
    velocityLabel.setBounds (bar.removeFromLeft (60));
    velocitySlider.setBounds (bar.removeFromLeft (180));
    bar.removeFromLeft (16);
    quantizeButton.setBounds (bar.removeFromLeft (120));
    bar.removeFromLeft (6);
    humanizeButton.setBounds (bar.removeFromLeft (120));

    // Même barre de transport que l'écran principal, en bas
    transport.setBounds (r.removeFromBottom (54));

    vScroll.setBounds (r.removeFromRight (scrollSize).withTrimmedTop (rulerHeight).withTrimmedBottom (velocityHeight + scrollSize));
    auto bottom = r.removeFromBottom (scrollSize);
    hScroll.setBounds (bottom.withTrimmedLeft (keyWidth));

    auto vel = r.removeFromBottom (velocityHeight);
    velocity->setBounds (vel.withTrimmedLeft (keyWidth));

    auto top = r.removeFromTop (rulerHeight);
    ruler->setBounds (top.withTrimmedLeft (keyWidth));

    keys->setBounds (r.removeFromLeft (keyWidth));
    grid->setBounds (r);

    updateScrollBars();
}

void MidiEditor::updateScrollBars()
{
    const int total = 128 * noteHeight;
    scrollY = juce::jlimit (0, juce::jmax (0, total - grid->getHeight()), scrollY);
    vScroll.setRangeLimits (0.0, (double) total, juce::dontSendNotification);
    vScroll.setCurrentRange ((double) scrollY, (double) grid->getHeight(), juce::dontSendNotification);

    const double visible = grid->getWidth() / pxPerBeat;
    const double totalBeats = juce::jmax (clipEndEditBeat() + 16.0, scrollBeat + visible);
    hScroll.setRangeLimits (0.0, totalBeats, juce::dontSendNotification);
    hScroll.setCurrentRange (scrollBeat, visible, juce::dontSendNotification);
}

void MidiEditor::scrollBarMoved (juce::ScrollBar* sb, double start)
{
    if (sb == &vScroll) scrollY = (int) start;
    else                scrollBeat = juce::jmax (0.0, start);

    repaintAll();
}

void MidiEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown())
    {
        // Ctrl + molette : défilement vertical (les notes)
        scrollY -= juce::roundToInt (w.deltaY * 260.0f);
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        scrollBeat = juce::jmax (0.0, scrollBeat - d * 200.0 / pxPerBeat);
    }
    else
    {
        // Molette seule : zoom horizontal autour de la souris (comme l'écran principal)
        const float x = (float) (e.getEventRelativeTo (grid.get()).x);
        const double anchor = xToBeat (x);
        pxPerBeat = juce::jlimit (8.0, 600.0, pxPerBeat * (w.deltaY > 0 ? 1.15 : 1.0 / 1.15));
        scrollBeat = juce::jmax (0.0, anchor - x / pxPerBeat);
    }

    updateScrollBars();
    repaintAll();
}

bool MidiEditor::keyPressed (const juce::KeyPress& k)
{
    const auto code = k.getKeyCode();
    const auto ch = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());
    const bool cmd = k.getModifiers().isCommandDown();

    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) { deleteSelected(); return true; }
    if (code == juce::KeyPress::escapeKey) { clearSelection(); return true; }

    if (cmd && juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) code) == 'a')
    {
        selection.clear();
        for (auto* n : notes().getNotes())
            selection.add (n->state);
        repaintAll();
        return true;
    }

    if (cmd)
    {
        switch (juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) code))
        {
            case 'c': copySelection(); return true;
            case 'x': copySelection(); deleteSelected(); return true;
            case 'v': paste(); return true;
            case 'd': copySelection(); paste (true); return true;
            default: break;
        }
    }

    if (! cmd && ch == 'q') { quantize(); return true; }
    if (! cmd && ch == 'h') { humanize(); return true; }

    return forwardKey != nullptr && forwardKey (k);
}

void MidiEditor::timerCallback()
{
    // Clip supprimé (ou annulé) : on ferme l'éditeur
    if (clip->getTrack() == nullptr || ! clip->state.getParent().isValid())
    {
        if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
            FloatingWindows::get().close (w);

        stopTimer();
        return;
    }

    auto& transport = clip->edit.getTransport();
    const float x = beatToX (clip->edit.tempoSequence.toBeats (transport.getPosition()).inBeats());

    if (std::abs (x - lastPlayheadX) >= 0.5f)
    {
        grid->repaint (juce::Rectangle<int> ((int) lastPlayheadX - 3, 0, 8, grid->getHeight()));
        grid->repaint (juce::Rectangle<int> ((int) x - 3, 0, 8, grid->getHeight()));
        lastPlayheadX = x;
    }

    // Suivi pendant la lecture
    if (transport.isPlaying() && (x > (float) grid->getWidth() - 20.0f || x < 0.0f))
    {
        scrollBeat = juce::jmax (0.0, xToBeat (x) - 1.0);
        updateScrollBars();
        repaintAll();
    }
}
