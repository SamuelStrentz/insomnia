#include "ArrangeView.h"
#include "MidiEditor.h"

//==============================================================================
// Grille
//==============================================================================
void ArrangeView::drawGrid (juce::Graphics& g, juce::Rectangle<int> area, bool inRuler) const
{
    auto& ts = edit.tempoSequence;
    const auto t0 = view.xToTime (0.0f);
    const auto t1 = view.xToTime ((float) area.getWidth());

    const auto bb0 = ts.toBarsAndBeats (t0);
    const int firstBar = juce::jmax (0, bb0.bars);
    const int beatsPerBar = juce::jmax (1, bb0.numerator);

    const float barWidth  = view.timeToX (ts.toTime (te::tempo::BarsAndBeats { firstBar + 1 }))
                          - view.timeToX (ts.toTime (te::tempo::BarsAndBeats { firstBar }));
    const float beatWidth = barWidth / (float) beatsPerBar;

    // Quand on dézoome fort, on n'affiche qu'une mesure sur N
    int barStep = 1;
    while (barWidth * (float) barStep < 40.0f && barStep < 1024)
        barStep *= 2;

    for (int bar = firstBar - (firstBar % barStep); ; bar += barStep)
    {
        const auto barTime = ts.toTime (te::tempo::BarsAndBeats { bar });
        if (barTime > t1)
            break;

        const float x = (float) area.getX() + view.timeToX (barTime);

        if (inRuler)
        {
            g.setColour (Theme::textDim);
            g.fillRect (x, (float) area.getBottom() - 10.0f, 1.0f, 10.0f);
            g.setFont (Theme::font (11.0f, true));
            g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 4.0f, (float) area.getY() + 2.0f, 40.0f, 14.0f),
                        juce::Justification::centredLeft);
        }
        else
        {
            g.setColour (Theme::gridBar);
            g.fillRect (x, (float) area.getY(), 1.0f, (float) area.getHeight());
        }

        if (barStep == 1 && beatWidth >= 14.0f)
        {
            for (int beat = 1; beat < beatsPerBar; ++beat)
            {
                const float bx = x + beatWidth * (float) beat;

                if (inRuler)
                {
                    g.setColour (Theme::textDim.withAlpha (0.5f));
                    g.fillRect (bx, (float) area.getBottom() - 5.0f, 1.0f, 5.0f);
                }
                else
                {
                    g.setColour (Theme::grid);
                    g.fillRect (bx, (float) area.getY(), 1.0f, (float) area.getHeight());
                }
            }
        }
    }
}

//==============================================================================
// Règle
//==============================================================================
void Ruler::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);

    auto& transport = owner.edit.getTransport();
    auto loop = transport.getLoopRange();

    if (transport.looping && ! loop.isEmpty())
    {
        const float x1 = owner.view.timeToX (loop.getStart()), x2 = owner.view.timeToX (loop.getEnd());
        g.setColour (Theme::accent.withAlpha (0.18f));
        g.fillRect (juce::Rectangle<float> (x1, 0.0f, x2 - x1, (float) getHeight()));
    }

    if (owner.session.hasTimeSelection())
    {
        auto sel = owner.session.getTimeSelection();
        const float x1 = owner.view.timeToX (sel.getStart()), x2 = owner.view.timeToX (sel.getEnd());
        g.setColour (Theme::accent.withAlpha (0.28f));
        g.fillRect (juce::Rectangle<float> (x1, 0.0f, x2 - x1, (float) getHeight()));
        g.setColour (Theme::accent);
        g.fillRect (juce::Rectangle<float> (x1, 0.0f, 1.0f, (float) getHeight()));
        g.fillRect (juce::Rectangle<float> (x2 - 1.0f, 0.0f, 1.0f, (float) getHeight()));
    }

    owner.drawGrid (g, getLocalBounds(), true);

    // Repère du curseur d'édition
    const float cx = owner.view.timeToX (owner.session.getCursor());
    juce::Path marker;
    marker.addTriangle (cx - 6.0f, (float) getHeight() - 9.0f, cx + 6.0f, (float) getHeight() - 9.0f, cx, (float) getHeight() - 1.0f);
    g.setColour (Theme::cursor);
    g.fillPath (marker);

    g.setColour (Theme::border);
    g.fillRect (getLocalBounds().removeFromBottom (1));
}

void Ruler::mouseDown (const juce::MouseEvent& e)
{
    dragStartRaw = owner.view.xToTime ((float) e.x);
    dragStart = owner.snap (dragStartRaw, e.mods.isAltDown());
}

void Ruler::mouseDrag (const juce::MouseEvent& e)
{
    if (! e.mouseWasDraggedSinceMouseDown())
        return;

    auto t = owner.view.xToTime ((float) e.x);
    auto a = owner.snap (juce::jmin (dragStartRaw, t), e.mods.isAltDown());
    auto b = owner.snap (juce::jmax (dragStartRaw, t), e.mods.isAltDown());
    if (b > a)
        owner.session.setTimeSelection (te::TimeRange (a, b));
}

void Ruler::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mouseWasDraggedSinceMouseDown())
        owner.session.setCursor (dragStart);
}

//==============================================================================
// ClipView
//==============================================================================
ClipView::ClipView (ArrangeView& o, te::Clip& c) : owner (o), clip (&c)
{
    if (auto* wac = dynamic_cast<te::WaveAudioClip*> (clip.get()))
    {
        te::AudioFile proxy (wac->getPlaybackFile());

        if (proxy.isValid() || wac->getAudioFile().isValid())
            thumbnail = std::make_unique<te::SmartThumbnail> (owner.edit.engine,
                                                              proxy.isValid() ? proxy : wac->getAudioFile(),
                                                              *this, &owner.edit);
    }
}

void ClipView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f, 1.0f);
    auto* lane = dynamic_cast<TrackLane*> (getParentComponent());
    const auto colour = lane != nullptr ? Helpers::colourFor (lane->getTrack()) : Theme::accent;
    const bool selected = owner.selection.isSelected (clip.get());

    g.setColour (colour.withAlpha (selected ? 0.42f : 0.26f));
    g.fillRoundedRectangle (r, 5.0f);

    // Bandeau titre
    auto title = r.removeFromTop (16.0f);
    g.setColour (colour.withAlpha (selected ? 0.9f : 0.65f));
    g.fillRoundedRectangle (title.withHeight (20.0f), 5.0f);
    g.setColour (juce::Colours::white);
    g.setFont (Theme::font (11.5f, true));

    // Le nom reste lisible quand le début du clip sort de l'écran à gauche
    auto visible = g.getClipBounds();
    const float titleX = (float) juce::jmax (0, -getX());
    g.drawText (clip->getName(), title.withTrimmedLeft (titleX).reduced (6.0f, 0.0f).toNearestInt(),
                juce::Justification::centredLeft, true);

    // Forme d'onde (uniquement la partie visible à l'écran)
    // Clip MIDI : aperçu des notes
    if (auto* mc = dynamic_cast<te::MidiClip*> (clip.get()))
    {
        auto& list = mc->getSequence().getNotes();
        auto area = r.reduced (0.0f, 4.0f);
        int lo = 127, hi = 0;

        for (auto* n : list) { lo = juce::jmin (lo, n->getNoteNumber()); hi = juce::jmax (hi, n->getNoteNumber()); }

        if (list.isEmpty())
        {
            g.setColour (Theme::textDim);
            g.setFont (Theme::font (11.0f));
            g.drawText (tr ("Double-clic pour écrire des notes"), area.toNearestInt(), juce::Justification::centred, true);
        }
        else
        {
            lo = juce::jmax (0, lo - 2); hi = juce::jmin (127, hi + 2);
            const float rowH = area.getHeight() / (float) juce::jmax (1, hi - lo + 1);
            const auto clipStart = clip->getPosition().getStart();

            g.setColour (Theme::waveform.withAlpha (0.85f));

            for (auto* n : list)
            {
                const float x1 = owner.view.durationToWidth (mc->getTimeOfContentBeat (n->getStartBeat()) - clipStart);
                const float x2 = owner.view.durationToWidth (mc->getTimeOfContentBeat (n->getEndBeat()) - clipStart);
                const float y = area.getBottom() - (float) (n->getNoteNumber() - lo + 1) * rowH;
                g.fillRect (juce::Rectangle<float> (x1, y, juce::jmax (2.0f, x2 - x1), juce::jmax (2.0f, rowH - 1.0f)));
            }
        }
    }

    if (auto* ac = dynamic_cast<te::AudioClipBase*> (clip.get()); ac != nullptr && thumbnail != nullptr)
    {
        auto waveArea = r.reduced (0.0f, 3.0f).toNearestInt().getIntersection (visible);

        if (thumbnail->isGeneratingProxy())
        {
            g.setColour (Theme::text.withAlpha (0.5f));
            g.drawText ("Analyse...", waveArea, juce::Justification::centred);
        }
        else if (! waveArea.isEmpty() && waveArea.getWidth() < 20000)
        {
            const auto pos = clip->getPosition();
            const double pps = owner.view.pixelsPerSecond;
            const double speed = clip->getSpeedRatio();
            const double s0 = (pos.getOffset().inSeconds() + waveArea.getX() / pps) * speed;
            const double s1 = (pos.getOffset().inSeconds() + waveArea.getRight() / pps) * speed;

            g.setColour (Theme::waveform.withAlpha (0.8f));
            thumbnail->drawChannels (g, waveArea, te::TimeRange (te::TimePosition::fromSeconds (s0),
                                                                 te::TimePosition::fromSeconds (s1)), ac->getGain());
        }

        // Fondus
        const float fin = owner.view.durationToWidth (ac->getFadeIn());
        const float fout = owner.view.durationToWidth (ac->getFadeOut());
        auto full = getLocalBounds().toFloat();

        g.setColour (juce::Colours::black.withAlpha (Theme::isDark ? 0.4f : 0.18f));
        if (fin > 1.0f)
        {
            juce::Path p;
            p.addTriangle (full.getX(), full.getY(), full.getX() + fin, full.getY(), full.getX(), full.getBottom());
            g.fillPath (p);
        }
        if (fout > 1.0f)
        {
            juce::Path p;
            p.addTriangle (full.getRight(), full.getY(), full.getRight() - fout, full.getY(), full.getRight(), full.getBottom());
            g.fillPath (p);
        }
    }

    g.setColour (selected ? Theme::text : colour.withAlpha (0.8f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f, 1.0f), 5.0f, selected ? 1.5f : 1.0f);
}

ClipView::DragMode ClipView::modeForPosition (juce::Point<int> p) const
{
    const int edge = juce::jmin (8, getWidth() / 4);

    if (p.y < 18)   // poignées de fondu dans le bandeau titre
    {
        if (p.x < edge)               return DragMode::fadeIn;
        if (p.x > getWidth() - edge)  return DragMode::fadeOut;
    }

    if (p.x < edge)               return DragMode::trimStart;
    if (p.x > getWidth() - edge)  return DragMode::trimEnd;
    return DragMode::move;
}

void ClipView::mouseMove (const juce::MouseEvent& e)
{
    switch (modeForPosition (e.getPosition()))
    {
        case DragMode::trimStart:
        case DragMode::trimEnd:   setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); break;
        case DragMode::fadeIn:
        case DragMode::fadeOut:   setMouseCursor (juce::MouseCursor::CrosshairCursor); break;
        default:                  setMouseCursor (juce::MouseCursor::NormalCursor); break;
    }
}

void ClipView::mouseDown (const juce::MouseEvent& e)
{
    owner.selection.selectOnly (clip.get());

    // Le curseur suit le clic, même sur un clip
    owner.session.setCursor (owner.snap (owner.view.xToTime ((float) (getX() + e.x)), e.mods.isAltDown()));
    owner.repaint();

    if (e.mods.isPopupMenu())
    {
        showContextMenu();
        return;
    }

    dragMode = modeForPosition (e.getPosition());
    posAtMouseDown = clip->getPosition();

    if (auto* ac = dynamic_cast<te::AudioClipBase*> (clip.get()))
        fadeAtMouseDown = dragMode == DragMode::fadeIn ? ac->getFadeIn() : ac->getFadeOut();

    stretching = e.mods.isCommandDown()
                  && (dragMode == DragMode::trimStart || dragMode == DragMode::trimEnd)
                  && dynamic_cast<te::WaveAudioClip*> (clip.get()) != nullptr;
    stretchTarget = posAtMouseDown.time;

    owner.edit.getUndoManager().beginNewTransaction();
}

void ClipView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::none || ! e.mouseWasDraggedSinceMouseDown())
        return;

    const auto delta = te::TimeDuration::fromSeconds (e.getDistanceFromDragStartX() / owner.view.pixelsPerSecond);
    const bool noSnap = e.mods.isAltDown();
    const auto minLen = te::TimeDuration::fromSeconds (0.01);

    if (stretching)
    {
        // Étirement : de 25 % à 400 % de la longueur d'origine ; aperçu en fantôme, appliqué au relâchement
        const auto len0 = posAtMouseDown.getLength();
        auto lo = len0 * 0.25, hi = len0 * 4.0;

        if (dragMode == DragMode::trimEnd)
        {
            auto end = owner.snap (posAtMouseDown.getEnd() + delta, noSnap);
            end = juce::jlimit (posAtMouseDown.getStart() + lo, posAtMouseDown.getStart() + hi, end);
            stretchTarget = { posAtMouseDown.getStart(), end };
        }
        else
        {
            auto start = owner.snap (posAtMouseDown.getStart() + delta, noSnap);
            start = juce::jlimit (juce::jmax (te::TimePosition(), posAtMouseDown.getEnd() - hi), posAtMouseDown.getEnd() - lo, start);
            stretchTarget = { start, posAtMouseDown.getEnd() };
        }

        const float x1 = owner.view.timeToX (stretchTarget.getStart()), x2 = owner.view.timeToX (stretchTarget.getEnd());
        juce::Rectangle<int> r ((int) x1, getY(), juce::jmax (2, (int) (x2 - x1)), getHeight());
        owner.setGhost (owner.getLocalArea (getParentComponent(), r));

        return;
    }

    switch (dragMode)
    {
        case DragMode::move:
        {
            auto newStart = owner.snap (juce::jmax (te::TimePosition(), posAtMouseDown.getStart() + delta), noSnap);
            clip->setStart (newStart, false, true);

            // Fantôme si on vise une autre piste
            auto* target = owner.trackAtScreenY (e.getScreenY());
            auto* lane = dynamic_cast<TrackLane*> (getParentComponent());

            if (target != nullptr && lane != nullptr && target != &lane->getTrack())
            {
                auto r = owner.getLocalArea (this, getLocalBounds());
                const int dy = e.getScreenY() - getScreenY() - e.getMouseDownY();
                owner.setGhost (r.translated (0, dy));
            }
            else
            {
                owner.setGhost ({});
            }
            break;
        }

        case DragMode::trimStart:
        {
            auto newStart = owner.snap (posAtMouseDown.getStart() + delta, noSnap);
            newStart = juce::jlimit (juce::jmax (te::TimePosition(), posAtMouseDown.getStartOfSource()),
                                     posAtMouseDown.getEnd() - minLen, newStart);
            clip->setStart (newStart, true, false);
            break;
        }

        case DragMode::trimEnd:
        {
            auto newEnd = owner.snap (posAtMouseDown.getEnd() + delta, noSnap);
            auto maxEnd = posAtMouseDown.getStartOfSource() + clip->getMaximumLength();
            newEnd = juce::jlimit (posAtMouseDown.getStart() + minLen, juce::jmax (posAtMouseDown.getStart() + minLen, maxEnd), newEnd);
            clip->setEnd (newEnd, true);
            break;
        }

        case DragMode::fadeIn:
        case DragMode::fadeOut:
        {
            if (auto* ac = dynamic_cast<te::AudioClipBase*> (clip.get()))
            {
                const auto d = dragMode == DragMode::fadeIn ? delta : te::TimeDuration() - delta;
                const auto len = juce::jlimit (te::TimeDuration(), clip->getPosition().getLength(), fadeAtMouseDown + d);

                if (dragMode == DragMode::fadeIn) ac->setFadeIn (len);
                else                              ac->setFadeOut (len);

                repaint();
            }
            break;
        }

        case DragMode::none:
            break;
    }
}

void ClipView::applyStretch()
{
    auto* wc = dynamic_cast<te::WaveAudioClip*> (clip.get());
    const auto oldLen = posAtMouseDown.getLength().inSeconds();
    const auto newLen = stretchTarget.getLength().inSeconds();

    if (wc == nullptr || oldLen <= 0.0 || std::abs (newLen - oldLen) < 0.001)
        return;

    // Vitesse de lecture ajustée, hauteur conservée (SoundTouch) ; le début du son reste le même
    const double oldSpeed = wc->getSpeedRatio();
    const double newSpeed = oldSpeed * oldLen / newLen;

    if (wc->getTimeStretchMode() == te::TimeStretcher::disabled)
        wc->setTimeStretchMode (te::TimeStretcher::defaultMode);

    wc->setSpeedRatio (newSpeed);
    const auto newOffset = posAtMouseDown.getOffset() * (oldSpeed / wc->getSpeedRatio());
    wc->setPosition ({ stretchTarget, newOffset });
}

void ClipView::mouseUp (const juce::MouseEvent& e)
{
    owner.setGhost ({});

    if (stretching)
    {
        stretching = false;

        if (e.mouseWasDraggedSinceMouseDown())
            applyStretch();

        dragMode = DragMode::none;
        owner.repaint();
        return;
    }

    if (dragMode == DragMode::move && e.mouseWasDraggedSinceMouseDown())
    {
        auto* target = owner.trackAtScreenY (e.getScreenY());
        auto* lane = dynamic_cast<TrackLane*> (getParentComponent());

        if (target != nullptr && lane != nullptr && target != &lane->getTrack())
        {
            dragMode = DragMode::none;
            clip->moveTo (*target);   // détruit ce composant (reconstruction asynchrone)
            return;
        }
    }

    dragMode = DragMode::none;
}

void ClipView::mouseDoubleClick (const juce::MouseEvent&)
{
    // Clip MIDI : ouvre l'éditeur de notes ; clip audio : curseur au début du clip
    if (auto* mc = dynamic_cast<te::MidiClip*> (clip.get()))
        MidiEditorWindow::open (owner.session, *mc, owner.keyForwarder);
    else
        owner.session.setCursor (clip->getPosition().getStart());
}

void ClipView::showContextMenu()
{
    juce::PopupMenu m;
    auto c = clip;
    auto& edit = owner.edit;

    m.addItem ("Scinder au curseur (S)", [c, &edit]
    {
        const auto t = edit.getTransport().getPosition();   // curseur ou tête de lecture
        if (c->getPosition().time.contains (t))
            if (auto* ct = dynamic_cast<te::ClipTrack*> (c->getTrack()))
                ct->splitClip (*c, t);
    });

    if (auto* ac = dynamic_cast<te::AudioClipBase*> (c.get()))
    {
        juce::Component::SafePointer<ClipView> safe (this);
        m.addItem ("Gain du clip...", [ac, safe]
        {
            auto* w = new juce::AlertWindow ("Gain du clip", "Gain en dB (ex : -3, 0, 4.5)", juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("db", juce::String (juce::Decibels::gainToDecibels (ac->getGain()), 1));
            w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([w, ac, safe] (int r)
            {
                if (r == 1)
                {
                    ac->setGainDB (juce::jlimit (-60.0f, 24.0f, w->getTextEditorContents ("db").getFloatValue()));
                    if (safe != nullptr) safe->repaint();
                }
            }), true);
        });

        m.addItem ("Retirer les fondus", [ac] { ac->setFadeIn ({}); ac->setFadeOut ({}); });
    }

    m.addSeparator();
    m.addItem ("Supprimer (Suppr)", [c] { c->removeFromParent(); });

    m.showMenuAsync ({});
}

//==============================================================================
// AutomationLane
//==============================================================================
AutomationLane::AutomationLane (ArrangeView& o, te::AudioTrack& t) : owner (o), track (&t)
{
    setRepaintsOnMouseActivity (true);
}

te::AutomatableParameter* AutomationLane::getParam() const
{
    if (auto* v = track->getVolumePlugin())
        return v->volParam.get();

    return nullptr;
}

float AutomationLane::valueToY (float v) const
{
    auto* p = getParam();
    auto range = p != nullptr ? p->getValueRange() : juce::Range<float> (0.0f, 1.0f);
    const float prop = (v - range.getStart()) / juce::jmax (0.0001f, range.getLength());
    return 5.0f + (1.0f - prop) * ((float) getHeight() - 10.0f);
}

float AutomationLane::yToValue (float y) const
{
    auto* p = getParam();
    auto range = p != nullptr ? p->getValueRange() : juce::Range<float> (0.0f, 1.0f);
    const float prop = 1.0f - (y - 5.0f) / juce::jmax (1.0f, (float) getHeight() - 10.0f);
    return range.clipValue (range.getStart() + juce::jlimit (0.0f, 1.0f, prop) * range.getLength());
}

int AutomationLane::pointAt (juce::Point<float> pos) const
{
    if (auto* p = getParam())
    {
        auto& curve = p->getCurve();

        for (int i = curve.getNumPoints(); --i >= 0;)
        {
            juce::Point<float> pt (owner.view.timeToX (curve.getPointTime (i)), valueToY (curve.getPointValue (i)));
            if (pt.getDistanceFrom (pos) < 7.0f)
                return i;
        }
    }

    return -1;
}

void AutomationLane::paint (juce::Graphics& g)
{
    g.setColour (Theme::bg.withAlpha (0.45f));
    g.fillAll();
    g.setColour (Theme::border);
    g.fillRect (0, 0, getWidth(), 1);

    auto* p = getParam();
    if (p == nullptr)
        return;

    const auto colour = Helpers::colourFor (*track);

    // Repère 0 dB
    const float y0 = valueToY (te::decibelsToVolumeFaderPosition (0.0f));
    g.setColour (Theme::textDim.withAlpha (0.35f));
    const float dashes[] = { 4.0f, 4.0f };
    g.drawDashedLine (juce::Line<float> (0.0f, y0, (float) getWidth(), y0), dashes, 2, 1.0f);

    auto& curve = p->getCurve();
    const int n = curve.getNumPoints();

    if (n == 0)
    {
        const float y = valueToY (p->getCurrentValue());
        g.setColour (colour.withAlpha (0.45f));
        g.drawLine (0.0f, y, (float) getWidth(), y, 1.5f);
        return;
    }

    juce::Path line, fill;
    for (int x = 0; x <= getWidth(); x += 2)
    {
        const float y = valueToY (curve.getValueAt (owner.view.xToTime ((float) x), p->getCurrentValue()));
        if (x == 0) { line.startNewSubPath (0.0f, y); fill.startNewSubPath (0.0f, (float) getHeight()); fill.lineTo (0.0f, y); }
        else        { line.lineTo ((float) x, y); fill.lineTo ((float) x, y); }
    }
    fill.lineTo ((float) getWidth(), (float) getHeight());
    fill.closeSubPath();

    g.setColour (colour.withAlpha (0.12f));
    g.fillPath (fill);
    g.setColour (colour);
    g.strokePath (line, juce::PathStrokeType (1.8f));

    for (int i = 0; i < n; ++i)
    {
        juce::Point<float> pt (owner.view.timeToX (curve.getPointTime (i)), valueToY (curve.getPointValue (i)));

        if (pt.x < -10.0f || pt.x > (float) getWidth() + 10.0f)
            continue;

        const bool hot = i == hoverPoint || i == dragPoint;
        g.setColour (Theme::panelLight);
        g.fillEllipse (juce::Rectangle<float> (hot ? 11.0f : 8.0f, hot ? 11.0f : 8.0f).withCentre (pt));
        g.setColour (colour);
        g.drawEllipse (juce::Rectangle<float> (hot ? 11.0f : 8.0f, hot ? 11.0f : 8.0f).withCentre (pt), 2.0f);

        if (hot)
        {
            const auto db = te::volumeFaderPositionToDB (curve.getPointValue (i));
            g.setColour (Theme::text);
            g.setFont (Theme::font (11.0f, true));
            g.drawText (Helpers::formatDb (db) + " dB", juce::Rectangle<float> (pt.x + 8.0f, pt.y - 18.0f, 70.0f, 14.0f),
                        juce::Justification::centredLeft);
        }
    }
}

void AutomationLane::mouseMove (const juce::MouseEvent& e)
{
    const int p = pointAt (e.position);
    if (p != hoverPoint) { hoverPoint = p; repaint(); }
    setMouseCursor (p >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
}

void AutomationLane::mouseDown (const juce::MouseEvent& e)
{
    auto* p = getParam();
    if (p == nullptr)
        return;

    auto& um = owner.edit.getUndoManager();
    auto& curve = p->getCurve();
    um.beginNewTransaction();
    owner.selection.selectOnly (track.get());

    const int hit = pointAt (e.position);

    if (e.mods.isPopupMenu())
    {
        if (hit >= 0)
        {
            curve.removePoint (hit, &um);
            hoverPoint = -1;
        }
        else
        {
            juce::PopupMenu m;
            m.addItem ("Effacer toute l'automation du volume", [p, &um] { p->getCurve().clear (&um); });
            m.showMenuAsync ({});
        }

        repaint();
        return;
    }

    if (hit >= 0)
    {
        dragPoint = hit;
    }
    else
    {
        const auto t = owner.snap (owner.view.xToTime (e.position.x), e.mods.isAltDown());
        dragPoint = curve.addPoint (t, yToValue (e.position.y), 0.0f, &um);
    }

    repaint();
}

void AutomationLane::mouseDrag (const juce::MouseEvent& e)
{
    auto* p = getParam();
    if (p == nullptr || dragPoint < 0)
        return;

    const auto t = owner.snap (owner.view.xToTime (e.position.x), e.mods.isAltDown());
    dragPoint = p->getCurve().movePoint (*p, dragPoint, t, yToValue (e.position.y), false, &owner.edit.getUndoManager());
    repaint();
}

void AutomationLane::mouseUp (const juce::MouseEvent&)
{
    dragPoint = -1;
    repaint();
}

//==============================================================================
// TrackLane
//==============================================================================
TrackLane::TrackLane (ArrangeView& o, te::AudioTrack& t) : owner (o), track (&t)
{
    track->state.addListener (this);
    rebuildClips();
}

TrackLane::~TrackLane()
{
    track->state.removeListener (this);
}

void TrackLane::paint (juce::Graphics& g)
{
    const bool selected = owner.selection.isSelected (track.get());
    auto clipArea = getLocalBounds().withHeight (clipAreaHeight());

    g.setColour (selected ? Theme::laneSelected : Theme::lane);
    g.fillRect (clipArea);

    owner.drawGrid (g, getLocalBounds(), false);

    auto& transport = owner.edit.getTransport();
    if (transport.looping)
    {
        auto loop = transport.getLoopRange();
        const float x1 = owner.view.timeToX (loop.getStart()), x2 = owner.view.timeToX (loop.getEnd());
        g.setColour (Theme::accent.withAlpha (0.05f));
        g.fillRect (juce::Rectangle<float> (x1, 0.0f, x2 - x1, (float) getHeight()));
    }

    g.setColour (Theme::border);
    g.fillRect (getLocalBounds().removeFromBottom (1));
}

void TrackLane::paintOverChildren (juce::Graphics& g)
{
    auto& transport = owner.edit.getTransport();

    if (transport.isRecording() && Helpers::isArmed (*track))
    {
        const float x1 = owner.view.timeToX (transport.getTimeWhenStarted());
        const float x2 = owner.view.timeToX (transport.getPosition());

        if (x2 > x1)
        {
            auto r = juce::Rectangle<float> (x1, 1.0f, x2 - x1, (float) clipAreaHeight() - 2.0f);
            g.setColour (Theme::record.withAlpha (0.22f));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (Theme::record);
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
            g.setFont (Theme::font (11.5f, true));
            g.drawText ("REC", r.reduced (6.0f, 2.0f).toNearestInt(), juce::Justification::topLeft);
        }
    }

    if (dropHighlight)
    {
        g.setColour (Theme::accent.withAlpha (0.15f));
        g.fillAll();
        g.setColour (Theme::accent);
        g.drawRect (getLocalBounds(), 2);
    }
}

void TrackLane::resized()
{
    if (Helpers::isAutomationShown (*track))
    {
        if (automation == nullptr)
        {
            automation = std::make_unique<AutomationLane> (owner, *track);
            addAndMakeVisible (*automation);
        }

        automation->setBounds (0, clipAreaHeight(), getWidth(), getHeight() - clipAreaHeight() - 1);
    }
    else
    {
        automation = nullptr;
    }

    updateClipBounds();
}

void TrackLane::updateClipBounds()
{
    for (auto* cv : clips)
    {
        auto pos = cv->getClip().getPosition();
        const int x1 = juce::roundToInt (owner.view.timeToX (pos.getStart()));
        const int x2 = juce::roundToInt (owner.view.timeToX (pos.getEnd()));
        cv->setBounds (x1, 0, juce::jmax (4, x2 - x1), clipAreaHeight() - 1);
    }

    repaint();
}

void TrackLane::rebuildClips()
{
    needsRebuild = false;
    clips.clear();

    for (auto* c : track->getClips())
    {
        auto* cv = clips.add (new ClipView (owner, *c));
        addAndMakeVisible (cv);
    }

    updateClipBounds();
}

void TrackLane::handleAsyncUpdate()
{
    if (needsRebuild)
        rebuildClips();
    else
        updateClipBounds();
}

void TrackLane::mouseDown (const juce::MouseEvent& e)  { owner.backgroundMouseDown (e, track.get()); }

void TrackLane::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.y >= clipAreaHeight())
        return;

    // Pas encore d'instrument : on ouvre la fenêtre FX sur le catalogue (section Instruments)
    if (Helpers::getInstrument (*track) == nullptr)
    {
        PluginMenus::showFxPanel (owner.edit, track->pluginList, "Effets - " + track->getName(), true, *this);
        return;
    }

    auto& ts = owner.edit.tempoSequence;
    const auto t = owner.view.xToTime ((float) e.x);

    // Un clip MIDI existe déjà ici : on l'ouvre
    for (auto* c : track->getClips())
        if (auto* mc = dynamic_cast<te::MidiClip*> (c); mc != nullptr && c->getPosition().time.contains (t))
        {
            MidiEditorWindow::open (owner.session, *mc, owner.keyForwarder);
            return;
        }

    // Sinon : nouveau clip MIDI de 4 mesures à partir de la mesure cliquée (ou sur la sélection)
    te::TimeRange range;

    if (owner.session.hasTimeSelection() && owner.session.getTimeSelection().contains (t))
    {
        range = owner.session.getTimeSelection();
    }
    else
    {
        const int bar = ts.toBarsAndBeats (t).bars;
        range = { ts.toTime (te::tempo::BarsAndBeats { bar }), ts.toTime (te::tempo::BarsAndBeats { bar + 4 }) };
    }

    owner.edit.getUndoManager().beginNewTransaction ("Nouveau clip MIDI");

    if (auto mc = track->insertMIDIClip (track->getName() + " MIDI", range, nullptr))
    {
        owner.selection.selectOnly (mc.get());
        MidiEditorWindow::open (owner.session, *mc, owner.keyForwarder);
    }
}
void TrackLane::mouseDrag (const juce::MouseEvent& e)  { owner.backgroundMouseDrag (e); }
void TrackLane::mouseUp (const juce::MouseEvent& e)    { owner.backgroundMouseUp (e); }

bool TrackLane::isInterestedInFileDrag (const juce::StringArray& files)
{
    auto& fm = owner.edit.engine.getAudioFileFormatManager().readFormatManager;

    for (auto& f : files)
        if (fm.findFormatForFileExtension (juce::File (f).getFileExtension()) != nullptr)
            return true;

    return false;
}

void TrackLane::filesDropped (const juce::StringArray& files, int x, int)
{
    dropHighlight = false;
    auto t = owner.snap (owner.view.xToTime ((float) x));

    for (auto& f : files)
    {
        owner.insertAudioFile (*track, juce::File (f), t);

        te::AudioFile af (owner.edit.engine, juce::File (f));
        if (af.isValid())
            t = t + te::TimeDuration::fromSeconds (af.getLength());
    }

    repaint();
}

void TrackLane::valueTreeChildAdded (juce::ValueTree&, juce::ValueTree& c)
{
    if (te::Clip::isClipState (c)) { needsRebuild = true; triggerAsyncUpdate(); }
}

void TrackLane::valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& c, int)
{
    if (te::Clip::isClipState (c)) { needsRebuild = true; triggerAsyncUpdate(); }
}

void TrackLane::valueTreePropertyChanged (juce::ValueTree& v, const juce::Identifier& id)
{
    if (te::Clip::isClipState (v))
    {
        if (id == te::IDs::start || id == te::IDs::length || id == te::IDs::offset)
            triggerAsyncUpdate();
        else
            for (auto* cv : clips)
                cv->repaint();
    }
    else if (v == track->state && id == te::IDs::colour)
    {
        for (auto* cv : clips)
            cv->repaint();

        if (automation != nullptr)
            automation->repaint();
    }
    else if (automation != nullptr && v.hasType (te::IDs::AUTOMATIONCURVE))
    {
        automation->repaint();
    }
}

//==============================================================================
// MasterLane / TracksContainer
//==============================================================================
void MasterLane::paint (juce::Graphics& g)
{
    g.fillAll (Theme::laneAlt);
    owner.drawGrid (g, getLocalBounds(), false);
    g.setColour (Theme::border);
    g.fillRect (getLocalBounds().removeFromBottom (2));
}

void MasterLane::mouseDown (const juce::MouseEvent& e) { owner.backgroundMouseDown (e, nullptr); }
void MasterLane::mouseDrag (const juce::MouseEvent& e) { owner.backgroundMouseDrag (e); }
void MasterLane::mouseUp (const juce::MouseEvent& e)   { owner.backgroundMouseUp (e); }

void GroupLane::paint (juce::Graphics& g)
{
    const auto colour = Helpers::colourFor (*group);
    const bool selected = owner.selection.isSelected (group.get());

    g.fillAll ((selected ? Theme::laneSelected : Theme::laneAlt).interpolatedWith (colour, 0.06f));
    owner.drawGrid (g, getLocalBounds(), false);

    // Silhouettes des clips de toutes les pistes du groupe
    auto band = getLocalBounds().reduced (0, 12).toFloat();

    for (auto* t : group->getAllAudioSubTracks (true))
        for (auto* c : t->getClips())
        {
            auto pos = c->getPosition();
            const float x1 = owner.view.timeToX (pos.getStart()), x2 = owner.view.timeToX (pos.getEnd());

            if (x2 < 0.0f || x1 > (float) getWidth())
                continue;

            g.setColour (Helpers::colourFor (*t).withAlpha (0.35f));
            g.fillRoundedRectangle (juce::Rectangle<float> (x1, band.getY(), x2 - x1, band.getHeight()), 3.0f);
        }

    g.setColour (Theme::border);
    g.fillRect (getLocalBounds().removeFromBottom (1));
}

void GroupLane::mouseDown (const juce::MouseEvent& e) { owner.backgroundMouseDown (e, group.get()); }
void GroupLane::mouseDrag (const juce::MouseEvent& e) { owner.backgroundMouseDrag (e); }
void GroupLane::mouseUp (const juce::MouseEvent& e)   { owner.backgroundMouseUp (e); }

void TracksContainer::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);

    auto empty = getLocalBounds().withTrimmedTop (tracksBottom);

    if (empty.getHeight() > 40)
    {
        g.setColour (Theme::textDim.withAlpha (0.8f));
        g.setFont (Theme::font (13.0f));
        g.drawText (tr ("Double-clic ici (ou Ctrl+T) pour ajouter une piste   |   Glisse des fichiers audio sur une piste"),
                    empty.removeFromTop (60), juce::Justification::centred);
    }
}

void TracksContainer::mouseDown (const juce::MouseEvent&)
{
    owner.selection.deselectAll();
    owner.repaintLanes();
}

void TracksContainer::mouseDoubleClick (const juce::MouseEvent&)
{
    owner.addTrack();
}

//==============================================================================
// ArrangeView
//==============================================================================
ArrangeView::ArrangeView (Session& s)
    : session (s), edit (s.edit), selection (s.selection)
{
    addAndMakeVisible (ruler);

    container.addAndMakeVisible (masterHeader);
    container.addAndMakeVisible (masterLane);

    viewport.setViewedComponent (&container, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    viewport.interceptWheel = [this] (const juce::MouseEvent& ev, const juce::MouseWheelDetails& w)
    {
        // Molette seule = zoom, Maj = défilement horizontal (gérés ici) ; Ctrl = défilement vertical (Viewport)
        if (! ev.mods.isCommandDown())
        {
            mouseWheelMove (ev.getEventRelativeTo (this), w);
            return true;
        }
        return false;
    };
    addAndMakeVisible (viewport);

    hScroll.addListener (this);
    hScroll.setAutoHide (false);
    addAndMakeVisible (hScroll);

    edit.state.addListener (this);
    edit.getTransport().addChangeListener (this);
    selection.addChangeListener (this);
    session.addChangeListener (this);

    rebuildTracks();
    startTimerHz (30);
}

ArrangeView::~ArrangeView()
{
    session.removeChangeListener (this);
    selection.removeChangeListener (this);
    edit.getTransport().removeChangeListener (this);
    edit.state.removeListener (this);
    hScroll.removeListener (this);
}

juce::Rectangle<int> ArrangeView::getLaneArea() const
{
    return getLocalBounds().withTrimmedLeft (Theme::headerWidth).withTrimmedTop (Theme::rulerHeight).withTrimmedBottom (12);
}

void ArrangeView::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);

    auto corner = getLocalBounds().removeFromTop (Theme::rulerHeight).removeFromLeft (Theme::headerWidth);
    g.setColour (Theme::panel);
    g.fillRect (corner);
    g.setColour (Theme::border);
    g.fillRect (corner.removeFromBottom (1));
    g.fillRect (corner.removeFromRight (1));

    g.setFont (Theme::font (11.0f, true));
    g.setColour (Theme::textDim);
    g.drawText ("PISTES", corner.reduced (12, 0), juce::Justification::centredLeft);

    g.setColour (Theme::panel);
    g.fillRect (getLocalBounds().removeFromBottom (12).removeFromLeft (Theme::headerWidth));
}

void ArrangeView::paintOverChildren (juce::Graphics& g)
{
    auto area = getLaneArea().withTop (0);
    auto& transport = edit.getTransport();

    // Sélection de mesures
    if (session.hasTimeSelection())
    {
        auto sel = session.getTimeSelection();
        const float x1 = juce::jmax ((float) area.getX(), (float) area.getX() + view.timeToX (sel.getStart()));
        const float x2 = juce::jmin ((float) area.getRight(), (float) area.getX() + view.timeToX (sel.getEnd()));

        if (x2 > x1)
        {
            auto band = juce::Rectangle<float> (x1, (float) Theme::rulerHeight, x2 - x1, (float) (area.getBottom() - Theme::rulerHeight));
            g.setColour (Theme::accent.withAlpha (0.10f));
            g.fillRect (band);
        }
    }

    // Curseur d'édition (là où on a cliqué)
    const float cx = (float) area.getX() + view.timeToX (session.getCursor());
    if (cx >= (float) area.getX() && cx <= (float) area.getRight())
    {
        g.setColour (Theme::cursor.withAlpha (0.8f));
        const float dashes[] = { 5.0f, 4.0f };
        g.drawDashedLine (juce::Line<float> (cx, (float) Theme::rulerHeight, cx, (float) area.getBottom()), dashes, 2, 1.2f);
    }

    // Tête de lecture
    const float x = (float) area.getX() + view.timeToX (transport.getPosition());

    if (x >= (float) area.getX() && x <= (float) area.getRight())
    {
        g.setColour (transport.isRecording() ? Theme::record : Theme::playhead);
        g.fillRect (x, 0.0f, 1.5f, (float) area.getBottom());

        juce::Path tri;
        tri.addTriangle (x - 5.0f, 0.0f, x + 6.5f, 0.0f, x + 0.75f, 7.0f);
        g.fillPath (tri);
    }

    if (! ghost.isEmpty())
    {
        g.setColour (Theme::accent.withAlpha (0.2f));
        g.fillRoundedRectangle (ghost.toFloat(), 5.0f);
        g.setColour (Theme::accent);
        g.drawRoundedRectangle (ghost.toFloat(), 5.0f, 1.5f);
    }
}

void ArrangeView::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (Theme::rulerHeight);
    ruler.setBounds (top.withTrimmedLeft (Theme::headerWidth));

    hScroll.setBounds (r.removeFromBottom (12).withTrimmedLeft (Theme::headerWidth));
    viewport.setBounds (r);

    layoutTracks();
}

void ArrangeView::layoutTracks()
{
    const int w = viewport.getMaximumVisibleWidth();
    int y = 0;

    masterHeader.setBounds (0, y, Theme::headerWidth, Theme::masterHeight);
    masterLane.setBounds (Theme::headerWidth, y, w - Theme::headerWidth, Theme::masterHeight);
    y += Theme::masterHeight;

    for (auto& row : rows)
    {
        const int h = Helpers::heightFor (*row.track);
        row.header->setBounds (0, y, Theme::headerWidth, h);
        row.lane->setBounds (Theme::headerWidth, y, w - Theme::headerWidth, h);
        y += h;
    }

    container.tracksBottom = y;
    container.setSize (w, juce::jmax (y + 140, viewport.getMaximumVisibleHeight()));
    updateScrollBar();
    container.repaint();
}

void ArrangeView::rebuildTracks()
{
    needsRebuild = false;
    lanes.clear();
    rows.clear();

    for (auto* t : Helpers::getDisplayTracks (edit, true))
    {
        Row row;
        row.track = t;
        const int depth = Helpers::depthOf (*t);

        if (auto* at = dynamic_cast<te::AudioTrack*> (t))
        {
            row.header = std::make_unique<TrackHeader> (*at, selection, depth);
            auto lane = std::make_unique<TrackLane> (*this, *at);
            lanes.add (lane.get());
            row.lane = std::move (lane);
        }
        else if (auto* ft = dynamic_cast<te::FolderTrack*> (t))
        {
            row.header = std::make_unique<GroupHeader> (*ft, selection, depth);
            row.lane = std::make_unique<GroupLane> (*this, *ft);
        }
        else
        {
            continue;
        }

        container.addAndMakeVisible (*row.header);
        container.addAndMakeVisible (*row.lane);
        rows.push_back (std::move (row));
    }

    layoutTracks();
    repaint();
}

void ArrangeView::handleAsyncUpdate()
{
    if (needsRebuild) rebuildTracks();
    else              layoutTracks();
}

void ArrangeView::addTrack()
{
    auto tracks = te::getAudioTracks (edit);
    te::Track* parent = nullptr;
    te::Track* after = nullptr;

    if (auto* g = dynamic_cast<te::FolderTrack*> (selection.getSelectedObject (0)))
    {
        // Groupe sélectionné : la piste va dedans, à la fin
        parent = g;
        after = g->getAllSubTracks (false).getLast();
    }
    else if (auto* sel = dynamic_cast<te::AudioTrack*> (selection.getSelectedObject (0)))
    {
        parent = sel->getParentTrack();
        after = sel;
    }
    else
    {
        after = te::getTopLevelTracks (edit).getLast();
    }

    if (auto t = edit.insertNewAudioTrack (te::TrackInsertPoint (parent, after), nullptr))
    {
        t->setName ("Piste " + juce::String (tracks.size() + 1));
        t->setColour (Theme::colourForIndex (tracks.size()));
        selection.selectOnly (t.get());
    }
}

void ArrangeView::viewChanged()
{
    view.scrollSeconds = juce::jmax (0.0, view.scrollSeconds);

    for (auto* l : lanes)
        l->updateClipBounds();

    updateScrollBar();
    repaintLanes();
}

void ArrangeView::updateScrollBar()
{
    const double visible = getLaneArea().getWidth() / view.pixelsPerSecond;
    const double total = juce::jmax (edit.getLength().inSeconds() + visible * 0.5, view.scrollSeconds + visible, 60.0);

    hScroll.setRangeLimits (0.0, total, juce::dontSendNotification);
    hScroll.setCurrentRange (view.scrollSeconds, visible, juce::dontSendNotification);
}

void ArrangeView::scrollBarMoved (juce::ScrollBar*, double newStart)
{
    view.scrollSeconds = newStart;
    viewChanged();
}

void ArrangeView::zoom (double factor, float anchorX)
{
    const double anchorTime = view.scrollSeconds + anchorX / view.pixelsPerSecond;
    view.pixelsPerSecond = juce::jlimit (2.0, 4000.0, view.pixelsPerSecond * factor);
    view.scrollSeconds = anchorTime - anchorX / view.pixelsPerSecond;
    viewChanged();
}

void ArrangeView::zoomOnPlayhead (double factor)
{
    // Le zoom se fait autour de la tête de lecture (position de lecture, ou curseur à l'arrêt)
    const float width = (float) getLaneArea().getWidth();
    const float x = view.timeToX (edit.getTransport().getPosition());

    if (x >= 0.0f && x <= width)
    {
        zoom (factor, x);
        return;
    }

    // Tête de lecture hors de l'écran : on zoome puis on la ramène au centre
    view.pixelsPerSecond = juce::jlimit (2.0, 4000.0, view.pixelsPerSecond * factor);
    view.scrollSeconds = juce::jmax (0.0, edit.getTransport().getPosition().inSeconds() - width * 0.5 / view.pixelsPerSecond);
    viewChanged();
}

void ArrangeView::zoomToFit()
{
    const double len = juce::jmax (10.0, edit.getLength().inSeconds());
    view.pixelsPerSecond = juce::jlimit (2.0, 4000.0, (getLaneArea().getWidth() - 20) / len);
    view.scrollSeconds = 0.0;
    viewChanged();
}

void ArrangeView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float x = (float) (e.x - Theme::headerWidth);

    // Ctrl + molette (sur la règle ou les en-têtes) : défilement vertical des pistes
    if (e.mods.isCommandDown())
    {
        auto pos = viewport.getViewPosition();
        viewport.setViewPosition (pos.x, pos.y - juce::roundToInt (w.deltaY * 260.0f));
        return;
    }

    // Maj + molette, ou molette horizontale : défilement dans le temps
    if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        const float delta = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        view.scrollSeconds -= delta * 300.0 / view.pixelsPerSecond;
        viewChanged();
        return;
    }

    // Molette seule : zoom autour de la tête de lecture
    juce::ignoreUnused (x);
    zoomOnPlayhead (w.deltaY > 0 ? 1.15 : 1.0 / 1.15);
}

te::AudioTrack* ArrangeView::trackAtScreenY (int screenY)
{
    for (auto* l : lanes)
    {
        auto sb = l->getScreenBounds();
        if (screenY >= sb.getY() && screenY < sb.getBottom())
            return &l->getTrack();
    }

    return nullptr;
}

void ArrangeView::insertAudioFile (te::AudioTrack& track, const juce::File& original, te::TimePosition start)
{
    if (! te::AudioFile (edit.engine, original).isValid())
        return;

    // Le fichier est copié dans le dossier Audio du projet (projet autonome, déplaçable)
    auto file = original;
    auto audioDir = edit.editFileRetriever().getParentDirectory().getChildFile ("Audio");

    if (audioDir.createDirectory() && ! original.isAChildOf (audioDir))
    {
        auto target = audioDir.getChildFile (original.getFileName());

        if (target.existsAsFile() && target.getSize() != original.getSize())
            target = target.getNonexistentSibling();

        if (target.existsAsFile() || original.copyFileTo (target))
            file = target;
    }

    te::AudioFile af (edit.engine, file);

    track.insertWaveClip (file.getFileNameWithoutExtension(), file,
                          { { start, te::TimeDuration::fromSeconds (af.getLength()) }, {} }, false);
}

void ArrangeView::repaintLanes()
{
    for (auto& r : rows)
    {
        r.lane->repaint();
        r.header->repaint();
    }

    masterLane.repaint();
    ruler.repaint();
    repaint();
}

void ArrangeView::renameNewTakes()
{
    // Les clips enregistrés s'appellent « Piste 1 Recording 1 » : on les francise
    juce::Timer::callAfterDelay (800, [safe = juce::Component::SafePointer<ArrangeView> (this)]
    {
        if (safe == nullptr)
            return;

        for (auto* t : te::getAudioTracks (safe->edit))
            for (auto* c : t->getClips())
                if (c->getName().contains ("Recording"))
                    c->setName (c->getName().replace ("Recording", "Prise"));
    });
}

void ArrangeView::timerCallback()
{
    auto& transport = edit.getTransport();
    const auto area = getLaneArea();
    float x = view.timeToX (transport.getPosition());

    // Défilement automatique pendant la lecture
    if (transport.isPlaying() && ! transport.isUserDragging() && (x > (float) area.getWidth() - 20.0f || x < 0.0f))
    {
        view.scrollSeconds = transport.getPosition().inSeconds() - (area.getWidth() * 0.1) / view.pixelsPerSecond;
        viewChanged();
        x = view.timeToX (transport.getPosition());
    }

    const float absX = (float) area.getX() + x;

    if (std::abs (absX - lastPlayheadX) >= 0.5f)
    {
        auto strip = [&] (float px) { return juce::Rectangle<int> ((int) px - 7, 0, 16, getHeight()); };
        repaint (strip (lastPlayheadX));
        repaint (strip (absX));
        lastPlayheadX = absX;
    }

    const bool rec = transport.isRecording();

    if (rec || wasRecording)
        for (auto* l : lanes)
            if (Helpers::isArmed (l->getTrack()))
                l->repaint();

    if (wasRecording && ! rec)
        renameNewTakes();

    wasRecording = rec;
}

void ArrangeView::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    // Curseur déplacé hors de la vue (retour au début, Fin…) : on fait défiler jusqu'à lui
    if (source == &session && session.getCursor() != lastCursor)
    {
        lastCursor = session.getCursor();
        const float x = view.timeToX (lastCursor);

        if (x < 0.0f || x > (float) getLaneArea().getWidth() - 10.0f)
        {
            view.scrollSeconds = juce::jmax (0.0, lastCursor.inSeconds() - (getLaneArea().getWidth() * 0.1) / view.pixelsPerSecond);
            viewChanged();
            return;
        }
    }

    repaintLanes();
}

void ArrangeView::valueTreeChildAdded (juce::ValueTree&, juce::ValueTree& c)
{
    if (te::TrackList::isTrack (c)) { needsRebuild = true; triggerAsyncUpdate(); }
}

void ArrangeView::valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& c, int)
{
    if (te::TrackList::isTrack (c)) { needsRebuild = true; triggerAsyncUpdate(); }
}

void ArrangeView::valueTreeChildOrderChanged (juce::ValueTree& v, int a, int b)
{
    if (te::TrackList::isTrack (v.getChild (a)) || te::TrackList::isTrack (v.getChild (b)))
    {
        needsRebuild = true;
        triggerAsyncUpdate();
    }
}

void ArrangeView::valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier& id)
{
    if (id == Helpers::showAutomationID)
        triggerAsyncUpdate();

    if (id == Helpers::collapsedID)
    {
        needsRebuild = true;
        triggerAsyncUpdate();
    }
}

//==============================================================================
// Clic / glisser dans le vide : curseur, ou sélection de mesures
//==============================================================================
void ArrangeView::backgroundMouseDown (const juce::MouseEvent& e, te::Track* trackToSelect)
{
    const auto t = view.xToTime ((float) e.x);

    if (e.mods.isPopupMenu())
    {
        if (session.hasTimeSelection() && session.getTimeSelection().contains (t))
            showSelectionMenu();

        return;
    }

    if (trackToSelect != nullptr) selection.selectOnly (trackToSelect);
    else                          selection.deselectAll();

    dragAnchor = snap (t, e.mods.isAltDown());
    dragAnchorRaw = t;
    draggingSelection = false;
    repaintLanes();
}

void ArrangeView::backgroundMouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 4)
        return;

    draggingSelection = true;

    // La sélection se cale sur les temps si le calage est actif (Alt = libre)
    const auto t = view.xToTime ((float) e.x);
    auto a = snap (juce::jmin (dragAnchorRaw, t), e.mods.isAltDown());
    auto b = snap (juce::jmax (dragAnchorRaw, t), e.mods.isAltDown());

    if (b <= a)
        return;

    session.setTimeSelection (te::TimeRange (a, b));
}

void ArrangeView::backgroundMouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;

    if (! draggingSelection)
    {
        session.clearTimeSelection();
        session.setCursor (dragAnchor);
    }

    draggingSelection = false;
}

void ArrangeView::showSelectionMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (tr ("Sélection : ") + session.describeSelection());
    m.addItem (tr ("Exporter la sélection en WAV..."), [this] { if (onExportSelection) onExportSelection(); });
    m.addItem (tr ("Boucler sur la sélection"), [this]
    {
        edit.getTransport().setLoopRange (session.getTimeSelection());
        edit.getTransport().looping = true;
        repaintLanes();
    });
    m.addItem (tr ("Humaniser les clips de la sélection (H)"), [this] { if (onHumanize) onHumanize(); });
    m.addSeparator();
    m.addItem (tr ("Effacer la sélection (Échap)"), [this] { session.clearTimeSelection(); });
    m.showMenuAsync ({});
}
