#include "PitchTracker.h"
#include "TransportBar.h"

namespace
{
    constexpr float minLevelDb = -48.0f;   // en dessous : silence, pas de note
    constexpr float minClarity = 0.82f;

    juce::String noteNameOf (int pitch)
    {
        static const char* names[] = { "Do", "Do#", "R\xc3\xa9", "R\xc3\xa9#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
        pitch = juce::jlimit (0, 127, pitch);
        return juce::String::fromUTF8 (names[pitch % 12]) + " " + juce::String (pitch / 12 - 1);
    }

    float freqToMidi (float hz) { return 69.0f + 12.0f * std::log2 (hz / 440.0f); }

    /** Couleur selon l'écart au demi-ton le plus proche : vert juste, orange limite, rouge faux. */
    juce::Colour deviationColour (float midi)
    {
        const float cents = std::abs (midi - std::round (midi)) * 100.0f;
        if (cents <= 15.0f) return Theme::solo;
        if (cents <= 35.0f) return Theme::mute;
        return Theme::record;
    }

    float rmsDb (const float* x, int n)
    {
        double sum = 0.0;
        for (int i = 0; i < n; ++i)
            sum += (double) x[i] * x[i];

        return juce::Decibels::gainToDecibels ((float) std::sqrt (sum / juce::jmax (1, n)), -100.0f);
    }
}

//==============================================================================
// Détection de hauteur (YIN, de Cheveigné & Kawahara 2002)
//==============================================================================
float PitchTrackerPlugin::detectPitch (const float* x, int n, double sr, float& clarity)
{
    clarity = 0.0f;
    const int tauMin = juce::jmax (2, (int) (sr / 1000.0));   // 1000 Hz max
    const int tauMax = juce::jmin (n / 2, (int) (sr / 65.0)); // 65 Hz min
    const int w = n - tauMax;

    if (tauMax <= tauMin || w <= 0)
        return 0.0f;

    std::vector<float> d ((size_t) tauMax + 1, 0.0f);

    for (int tau = 1; tau <= tauMax; ++tau)
    {
        float sum = 0.0f;
        for (int j = 0; j < w; ++j)
        {
            const float diff = x[j] - x[j + tau];
            sum += diff * diff;
        }
        d[(size_t) tau] = sum;
    }

    // Différence moyenne normalisée cumulée
    std::vector<float> cmnd ((size_t) tauMax + 1, 1.0f);
    float running = 0.0f;

    for (int tau = 1; tau <= tauMax; ++tau)
    {
        running += d[(size_t) tau];
        cmnd[(size_t) tau] = running > 0.0f ? d[(size_t) tau] * (float) tau / running : 1.0f;
    }

    int best = -1;
    for (int tau = tauMin; tau < tauMax; ++tau)
    {
        if (cmnd[(size_t) tau] < 0.15f)
        {
            while (tau + 1 < tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau])
                ++tau;
            best = tau;
            break;
        }
    }

    if (best < 0)
    {
        // Pas de creux franc : meilleur minimum, s'il est assez net
        best = tauMin;
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (cmnd[(size_t) tau] < cmnd[(size_t) best])
                best = tau;

        if (cmnd[(size_t) best] > 0.3f)
            return 0.0f;
    }

    // Interpolation parabolique pour la précision (quelques cents)
    double refined = best;
    if (best > 1 && best < tauMax - 1)
    {
        const double s0 = cmnd[(size_t) best - 1], s1 = cmnd[(size_t) best], s2 = cmnd[(size_t) best + 1];
        const double denom = 2.0 * (2.0 * s1 - s2 - s0);
        if (std::abs (denom) > 1.0e-9)
            refined = best + (s2 - s0) / denom;
    }

    clarity = 1.0f - juce::jlimit (0.0f, 1.0f, cmnd[(size_t) best]);
    return (float) (sr / refined);
}

//==============================================================================
PitchTrackerPlugin::PitchTrackerPlugin (te::PluginCreationInfo info) : te::Plugin (info)
{
    startTimerHz (60);
}

PitchTrackerPlugin::~PitchTrackerPlugin()
{
    stopTimer();
    notifyListenersOfDeletion();
}

void PitchTrackerPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    sampleRate = info.sampleRate;
    decimation = juce::jmax (1, juce::roundToInt (sampleRate / 11025.0));
    decimAccum = 0.0f;
    decimCount = 0;
}

void PitchTrackerPlugin::applyToBuffer (const te::PluginRenderContext& rc)
{
    // Le son passe sans modification ; on n'en garde qu'une copie mono sous-échantillonnée
    if (rc.destBuffer == nullptr || rc.isRendering)
        return;

    auto& buf = *rc.destBuffer;
    const int numCh = juce::jmin (2, buf.getNumChannels());
    if (numCh == 0)
        return;

    const double blockStart = rc.isPlaying ? rc.editTime.getStart().inSeconds() : -1.0;
    const double secPerSample = rc.editTime.getLength().inSeconds() / juce::jmax (1, rc.bufferNumSamples);

    for (int i = 0; i < rc.bufferNumSamples; ++i)
    {
        float s = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
            s += buf.getSample (ch, rc.bufferStartSample + i);

        decimAccum += s / (float) numCh;

        if (++decimCount >= decimation)
        {
            const Sample out { decimAccum / (float) decimation, blockStart >= 0.0 ? blockStart + i * secPerSample : -1.0 };
            decimAccum = 0.0f;
            decimCount = 0;

            const auto scope = fifo.write (1);
            if (scope.blockSize1 > 0)
                fifoData[(size_t) scope.startIndex1] = out;
        }
    }
}

void PitchTrackerPlugin::timerCallback()
{
    // Vide la FIFO et lance une détection tous les 'hopSize' échantillons
    while (fifo.getNumReady() > 0)
    {
        const auto scope = fifo.read (1);
        if (scope.blockSize1 <= 0)
            break;

        const auto& smp = fifoData[(size_t) scope.startIndex1];
        std::rotate (window.begin(), window.begin() + 1, window.end());
        std::rotate (windowTimes.begin(), windowTimes.begin() + 1, windowTimes.end());
        window.back() = smp.value;
        windowTimes.back() = smp.time;

        if (++sinceLastHop >= hopSize)
        {
            sinceLastHop = 0;
            analyseWindow();
        }
    }
}

void PitchTrackerPlugin::analyseWindow()
{
    const float level = rmsDb (window.data(), windowSize);
    float clarity = 0.0f;
    const float hz = level > minLevelDb ? detectPitch (window.data(), windowSize, decimatedRate(), clarity) : 0.0f;

    liveLevel = level;
    liveMidi = (hz > 0.0f && clarity >= minClarity) ? freqToMidi (hz) : -1.0f;

    // Point sur la courbe seulement pendant la lecture / l'enregistrement
    const double t = windowTimes[(size_t) windowSize / 2];
    if (liveMidi > 0.0f && t >= 0.0)
        addPoint ({ t, liveMidi, level });
}

void PitchTrackerPlugin::addPoint (const Point& p)
{
    points[(juce::int64) std::floor (p.time * 100.0)] = p;
    ++version;
}

void PitchTrackerPlugin::analyseRecordedClips()
{
    auto* track = dynamic_cast<te::AudioTrack*> (getOwnerTrack());
    if (track == nullptr || analysing)
        return;

    struct Job { juce::File file; double clipStart, offset, length; };
    std::vector<Job> jobs;

    for (auto* c : track->getClips())
        if (auto* wc = dynamic_cast<te::WaveAudioClip*> (c))
        {
            auto pos = c->getPosition();
            jobs.push_back ({ wc->getAudioFile().getFile(), pos.getStart().inSeconds(), pos.getOffset().inSeconds(), pos.getLength().inSeconds() });
        }

    if (jobs.empty())
        return;

    analysing = true;
    te::Plugin::Ptr keep (this);
    auto* formats = &edit.engine.getAudioFileFormatManager().readFormatManager;

    juce::Thread::launch ([keep, jobs, formats]
    {
        std::vector<Point> found;
        std::vector<std::pair<double, double>> ranges;

        for (auto& job : jobs)
        {
            std::unique_ptr<juce::AudioFormatReader> reader (formats->createReaderFor (job.file));
            if (reader == nullptr)
                continue;

            const double sr = reader->sampleRate;
            const int dec = juce::jmax (1, juce::roundToInt (sr / 11025.0));
            const double decRate = sr / dec;
            const auto start = (juce::int64) (job.offset * sr);
            const auto total = (juce::int64) (job.length * sr);

            // Lecture mono sous-échantillonnée
            std::vector<float> mono;
            mono.reserve ((size_t) (total / dec + 1));
            juce::AudioBuffer<float> chunk ((int) juce::jmax (1u, reader->numChannels), 65536);

            for (juce::int64 pos = 0; pos < total; pos += chunk.getNumSamples())
            {
                const int n = (int) juce::jmin ((juce::int64) chunk.getNumSamples(), total - pos);
                reader->read (&chunk, 0, n, start + pos, true, true);

                float acc = 0.0f;
                int cnt = 0;
                for (int i = 0; i < n; ++i)
                {
                    float s = 0.0f;
                    for (int ch = 0; ch < chunk.getNumChannels(); ++ch)
                        s += chunk.getSample (ch, i);

                    acc += s / (float) chunk.getNumChannels();
                    if (++cnt == dec)
                    {
                        mono.push_back (acc / (float) dec);
                        acc = 0.0f;
                        cnt = 0;
                    }
                }
            }

            for (size_t i = 0; i + windowSize <= mono.size(); i += hopSize)
            {
                const float level = rmsDb (&mono[i], windowSize);
                if (level <= minLevelDb)
                    continue;

                float clarity = 0.0f;
                const float hz = detectPitch (&mono[i], windowSize, decRate, clarity);

                if (hz > 0.0f && clarity >= minClarity)
                    found.push_back ({ job.clipStart + ((double) i + windowSize / 2) / decRate, freqToMidi (hz), level });
            }

            ranges.emplace_back (job.clipStart, job.clipStart + job.length);
        }

        juce::MessageManager::callAsync ([keep, found, ranges]
        {
            if (auto* p = dynamic_cast<PitchTrackerPlugin*> (keep.get()))
            {
                // Les zones analysées remplacent l'ancienne courbe
                for (auto& [a, b] : ranges)
                    for (auto it = p->points.begin(); it != p->points.end();)
                        it = (it->second.time >= a && it->second.time <= b) ? p->points.erase (it) : std::next (it);

                for (auto& pt : found)
                    p->addPoint (pt);

                p->analysing = false;
                ++p->version;
            }
        });
    });
}

//==============================================================================
// Éditeur
//==============================================================================
PitchTrackerEditor::PitchTrackerEditor (PitchTrackerPlugin& p) : plugin (p)
{
    analyseButton.setTooltip (tr ("Calcule la courbe de justesse des prises déjà enregistrées sur cette piste"));
    analyseButton.onClick = [this] { plugin.analyseRecordedClips(); repaint(); };
    clearButton.onClick = [this] { plugin.clearPoints(); repaint(); };
    followButton.setToggleState (true, juce::dontSendNotification);

    for (auto* c : std::initializer_list<juce::Component*> { &analyseButton, &clearButton, &followButton })
    {
        c->setWantsKeyboardFocus (false);
        addAndMakeVisible (c);
    }

    for (auto* sb : { &hScroll, &vScroll })
    {
        sb->addListener (this);
        sb->setAutoHide (false);
        addAndMakeVisible (sb);
    }

    if (currentSession != nullptr)
    {
        auto bar = std::make_unique<TransportBar>();
        bar->setSession (currentSession);
        transport = std::move (bar);
        addAndMakeVisible (*transport);
    }

    // Vue de départ : autour de la voix (Do 3 - Do 5)
    scrollY = (127 - 74) * noteHeight;

    if (auto* track = plugin.getOwnerTrack())
        if (! track->edit.getTransport().isPlaying())
            scrollSeconds = juce::jmax (0.0, track->edit.getTransport().getPosition().inSeconds() - 1.0);

    constrainer.setMinimumSize (700, 420);
    setSize (1100, 640);
    startTimerHz (30);
}

PitchTrackerEditor::~PitchTrackerEditor()
{
    if (auto* bar = dynamic_cast<TransportBar*> (transport.get()))
        bar->setSession (nullptr);
}

juce::Rectangle<int> PitchTrackerEditor::canvasArea() const
{
    auto r = getLocalBounds().withTrimmedTop (topHeight + rulerHeight);
    if (transport != nullptr) r.removeFromBottom (54);
    r.removeFromBottom (scrollSize);
    r.removeFromRight (scrollSize);
    return r.withTrimmedLeft (keyWidth);
}

void PitchTrackerEditor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (topHeight).reduced (12, 16);

    analyseButton.setBounds (top.removeFromRight (170));
    top.removeFromRight (8);
    clearButton.setBounds (top.removeFromRight (150));
    top.removeFromRight (8);
    followButton.setBounds (top.removeFromRight (160));

    if (transport != nullptr)
        transport->setBounds (r.removeFromBottom (54));

    auto canvas = canvasArea();
    hScroll.setBounds (canvas.getX(), canvas.getBottom(), canvas.getWidth(), scrollSize);
    vScroll.setBounds (canvas.getRight(), canvas.getY(), scrollSize, canvas.getHeight());
    updateScrollBars();
}

void PitchTrackerEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);

    auto canvas = canvasArea();
    paintLiveReadout (g, getLocalBounds().removeFromTop (topHeight));
    paintRuler (g, juce::Rectangle<int> (canvas.getX(), topHeight, canvas.getWidth(), rulerHeight));

    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (canvas);
        paintCanvas (g, canvas);
    }

    {
        juce::Graphics::ScopedSaveState s (g);
        auto keys = juce::Rectangle<int> (0, canvas.getY(), keyWidth, canvas.getHeight());
        g.reduceClipRegion (keys);
        paintKeyboard (g, keys);
    }

    g.setColour (Theme::border);
    g.fillRect (0, topHeight - 1, getWidth(), 1);
}

void PitchTrackerEditor::paintLiveReadout (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto r = area.reduced (16, 8);
    const float m = plugin.getLiveMidi();

    auto badge = r.removeFromLeft (230);
    g.setColour (Theme::panelLight);
    g.fillRoundedRectangle (badge.toFloat(), 8.0f);
    g.setColour (Theme::border);
    g.drawRoundedRectangle (badge.toFloat().reduced (0.5f), 8.0f, 1.0f);

    if (m > 0.0f)
    {
        const int nearest = juce::roundToInt (m);
        const int cents = juce::roundToInt ((m - (float) nearest) * 100.0f);
        const auto colour = deviationColour (m);

        g.setColour (colour);
        g.fillEllipse (badge.getX() + 14.0f, badge.getCentreY() - 7.0f, 14.0f, 14.0f);
        g.setColour (Theme::text);
        g.setFont (Theme::font (24.0f, true));
        g.drawText (noteNameOf (nearest), badge.withTrimmedLeft (40).withWidth (100), juce::Justification::centredLeft);
        g.setColour (colour);
        g.setFont (Theme::font (18.0f, true));
        g.drawText ((cents > 0 ? "+" : "") + juce::String (cents) + " cents", badge.withTrimmedLeft (130), juce::Justification::centredLeft);
    }
    else
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (15.0f));
        g.drawText (tr ("En attente de chant..."), badge, juce::Justification::centred);
    }

    r.removeFromLeft (16);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (12.0f));
    juce::String help = plugin.isAnalysing() ? tr ("Analyse des prises en cours...")
                                             : tr ("Vert : juste (±15 c) · Orange : limite (±35 c) · Rouge : faux.  "
                                                   "En direct : active le casque de la piste.");
    g.drawFittedText (help, r.withRight (followButton.getX() - 10), juce::Justification::centredLeft, 2);
}

void PitchTrackerEditor::paintRuler (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto* track = plugin.getOwnerTrack();
    if (track == nullptr)
        return;

    auto& ts = track->edit.tempoSequence;
    g.setColour (Theme::panel);
    g.fillRect (area);

    const int firstBar = juce::jmax (0, ts.toBarsAndBeats (te::TimePosition::fromSeconds (juce::jmax (0.0, scrollSeconds))).bars);

    for (int bar = firstBar; ; ++bar)
    {
        const double t = ts.toTime (te::tempo::BarsAndBeats { bar }).inSeconds();
        const float x = timeToX (t);
        if (x > (float) area.getRight())
            break;

        g.setColour (Theme::textDim);
        g.fillRect (x, (float) area.getBottom() - 10.0f, 1.0f, 10.0f);
        g.setFont (Theme::font (11.0f, true));
        g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 4.0f, (float) area.getY() + 2.0f, 40.0f, 14.0f),
                    juce::Justification::centredLeft);
    }

    g.setColour (Theme::border);
    g.fillRect (area.removeFromBottom (1));
}

void PitchTrackerEditor::paintKeyboard (juce::Graphics& g, juce::Rectangle<int> area)
{
    const float live = plugin.getLiveMidi();
    const int liveKey = live > 0.0f ? juce::roundToInt (live) : -1;

    for (int p = 0; p < 128; ++p)
    {
        const float y = midiToY ((float) p) - (float) noteHeight * 0.5f;
        if (y > (float) area.getBottom() || y + (float) noteHeight < (float) area.getY())
            continue;

        auto r = juce::Rectangle<float> ((float) area.getX(), y, (float) area.getWidth(), (float) noteHeight);
        const int n = p % 12;
        const bool black = n == 1 || n == 3 || n == 6 || n == 8 || n == 10;

        g.setColour (p == liveKey ? deviationColour (live) : (black ? juce::Colour (0xff2a2f3a) : juce::Colour (0xfffbfcfd)));
        g.fillRect (black && p != liveKey ? r.withWidth (r.getWidth() * 0.62f) : r);
        if (black && p != liveKey)
        {
            g.setColour (juce::Colour (0xfff1f3f6));
            g.fillRect (r.withTrimmedLeft (r.getWidth() * 0.62f));
        }

        g.setColour (juce::Colour (0xffc9d1dc));
        g.fillRect (r.removeFromBottom (1.0f));

        if (n == 0)
        {
            g.setColour (juce::Colour (0xff5b6677));
            g.setFont (Theme::font (10.0f, true));
            g.drawText (noteNameOf (p), juce::Rectangle<float> ((float) area.getX(), y, (float) area.getWidth() - 4.0f, (float) noteHeight),
                        juce::Justification::centredRight);
        }
    }

    g.setColour (Theme::border);
    g.fillRect (area.getRight() - 1, area.getY(), 1, area.getHeight());
}

void PitchTrackerEditor::paintCanvas (juce::Graphics& g, juce::Rectangle<int> area)
{
    const bool dark = Theme::isDark;
    g.setColour (dark ? juce::Colour (0xff151a22) : juce::Colour (0xfff6f8fa));
    g.fillRect (area);

    for (int p = 0; p < 128; ++p)
    {
        const float y = midiToY ((float) p) - (float) noteHeight * 0.5f;
        if (y > (float) area.getBottom() || y + (float) noteHeight < (float) area.getY())
            continue;

        const int n = p % 12;
        if (n == 1 || n == 3 || n == 6 || n == 8 || n == 10)
        {
            g.setColour (dark ? juce::Colour (0xff11151c) : juce::Colour (0xffe9edf2));
            g.fillRect (juce::Rectangle<float> ((float) area.getX(), y, (float) area.getWidth(), (float) noteHeight));
        }

        g.setColour (n == 0 ? Theme::gridBar : Theme::grid);
        g.fillRect (juce::Rectangle<float> ((float) area.getX(), y + (float) noteHeight - 1.0f, (float) area.getWidth(), 1.0f));
    }

    auto* track = plugin.getOwnerTrack();
    if (track == nullptr)
        return;

    auto& edit = track->edit;

    // Mesures
    auto& ts = edit.tempoSequence;
    const int firstBar = juce::jmax (0, ts.toBarsAndBeats (te::TimePosition::fromSeconds (juce::jmax (0.0, scrollSeconds))).bars);
    for (int bar = firstBar; ; ++bar)
    {
        const float x = timeToX (ts.toTime (te::tempo::BarsAndBeats { bar }).inSeconds());
        if (x > (float) area.getRight())
            break;

        g.setColour (Theme::gridBar);
        g.fillRect (x, (float) area.getY(), 1.0f, (float) area.getHeight());
    }

    // Repères : notes MIDI des autres pistes (mélodie de référence), en filigrane
    for (auto* t : te::getAudioTracks (edit))
        for (auto* c : t->getClips())
            if (auto* mc = dynamic_cast<te::MidiClip*> (c))
                for (auto* n : mc->getSequence().getNotes())
                {
                    const float x1 = timeToX (mc->getTimeOfContentBeat (n->getStartBeat()).inSeconds());
                    const float x2 = timeToX (mc->getTimeOfContentBeat (n->getEndBeat()).inSeconds());
                    if (x2 < (float) area.getX() || x1 > (float) area.getRight())
                        continue;

                    const float y = midiToY ((float) n->getNoteNumber()) - (float) noteHeight * 0.5f;
                    g.setColour (Theme::textDim.withAlpha (0.18f));
                    g.fillRoundedRectangle (juce::Rectangle<float> (x1, y + 1.0f, x2 - x1, (float) noteHeight - 2.0f), 3.0f);
                }

    // Courbe de justesse : segments colorés selon l'écart au demi-ton
    const auto& pts = plugin.getPoints();
    const juce::Point<float>* prev = nullptr;
    juce::Point<float> prevPt;
    double prevTime = -1.0;
    const double t0 = xToTime ((float) area.getX()) - 0.1, t1 = xToTime ((float) area.getRight()) + 0.1;

    for (auto it = pts.lower_bound ((juce::int64) std::floor (t0 * 100.0)); it != pts.end(); ++it)
    {
        const auto& p = it->second;
        if (p.time > t1)
            break;

        const juce::Point<float> pt (timeToX (p.time), midiToY (p.midi));
        const auto colour = deviationColour (p.midi);

        if (prev != nullptr && p.time - prevTime < 0.06 && std::abs (pt.y - prevPt.y) < (float) noteHeight * 3.0f)
        {
            g.setColour (colour);
            g.drawLine (juce::Line<float> (prevPt, pt), 2.5f);
        }
        else
        {
            g.setColour (colour);
            g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (pt));
        }

        prevPt = pt;
        prev = &prevPt;
        prevTime = p.time;
    }

    // Curseur et tête de lecture
    if (currentSession != nullptr)
    {
        const float cx = timeToX (currentSession->getCursor().inSeconds());
        g.setColour (Theme::cursor.withAlpha (0.8f));
        const float dashes[] = { 5.0f, 4.0f };
        g.drawDashedLine (juce::Line<float> (cx, (float) area.getY(), cx, (float) area.getBottom()), dashes, 2, 1.2f);
    }

    const float px = timeToX (edit.getTransport().getPosition().inSeconds());
    g.setColour (edit.getTransport().isRecording() ? Theme::record : Theme::playhead);
    g.fillRect (px, (float) area.getY(), 1.5f, (float) area.getHeight());

    // Note en direct : trait horizontal sur toute la largeur
    const float live = plugin.getLiveMidi();
    if (live > 0.0f)
    {
        g.setColour (deviationColour (live).withAlpha (0.5f));
        g.fillRect (juce::Rectangle<float> ((float) area.getX(), midiToY (live) - 1.0f, (float) area.getWidth(), 2.0f));
    }

    if (pts.empty() && ! plugin.isAnalysing())
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (14.0f));
        g.drawText (tr ("Lance la lecture d'une prise ou clique sur « Analyser les prises » pour tracer la courbe"),
                    area, juce::Justification::centred);
    }
}

void PitchTrackerEditor::mouseDown (const juce::MouseEvent& e)
{
    // Clic dans la grille ou la règle : curseur
    auto canvas = canvasArea();
    if (currentSession != nullptr && e.x >= canvas.getX() && e.y >= topHeight && e.y < canvas.getBottom())
        currentSession->setCursor (currentSession->snap (te::TimePosition::fromSeconds (juce::jmax (0.0, xToTime ((float) e.x))),
                                                          e.mods.isAltDown()));
}

void PitchTrackerEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown())
    {
        scrollY -= juce::roundToInt (w.deltaY * 260.0f);
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        scrollSeconds = juce::jmax (0.0, scrollSeconds - d * 300.0 / pxPerSecond);
    }
    else
    {
        const double anchor = xToTime ((float) e.x);
        pxPerSecond = juce::jlimit (10.0, 2000.0, pxPerSecond * (w.deltaY > 0 ? 1.15 : 1.0 / 1.15));
        scrollSeconds = juce::jmax (0.0, anchor - (e.x - canvasArea().getX()) / pxPerSecond);
    }

    updateScrollBars();
    repaint();
}

void PitchTrackerEditor::updateScrollBars()
{
    auto canvas = canvasArea();
    const int total = 128 * noteHeight;
    scrollY = juce::jlimit (0, juce::jmax (0, total - canvas.getHeight()), scrollY);
    vScroll.setRangeLimits (0.0, (double) total, juce::dontSendNotification);
    vScroll.setCurrentRange ((double) scrollY, (double) canvas.getHeight(), juce::dontSendNotification);

    double end = 60.0;
    if (auto* track = plugin.getOwnerTrack())
        end = juce::jmax (end, track->edit.getLength().inSeconds() + 10.0);

    const double visible = canvas.getWidth() / pxPerSecond;
    hScroll.setRangeLimits (0.0, juce::jmax (end, scrollSeconds + visible), juce::dontSendNotification);
    hScroll.setCurrentRange (scrollSeconds, visible, juce::dontSendNotification);
}

void PitchTrackerEditor::scrollBarMoved (juce::ScrollBar* sb, double start)
{
    if (sb == &vScroll) scrollY = (int) start;
    else                scrollSeconds = juce::jmax (0.0, start);
    repaint();
}

void PitchTrackerEditor::timerCallback()
{
    auto* track = plugin.getOwnerTrack();
    if (track == nullptr)
        return;

    auto& transport = track->edit.getTransport();

    // Suit la tête de lecture et la voix
    if (followButton.getToggleState() && transport.isPlaying())
    {
        const auto canvas = canvasArea();
        const float x = timeToX (transport.getPosition().inSeconds());

        if (x > (float) canvas.getRight() - 40.0f || x < (float) canvas.getX())
        {
            scrollSeconds = juce::jmax (0.0, transport.getPosition().inSeconds() - 1.0);
            updateScrollBars();
        }

        const float live = plugin.getLiveMidi();
        if (live > 0.0f)
        {
            const float y = midiToY (live);
            if (y < (float) canvas.getY() + 30.0f || y > (float) canvas.getBottom() - 30.0f)
            {
                scrollY += juce::roundToInt (y - (float) canvas.getCentreY());
                updateScrollBars();
            }
        }
    }

    repaint();
    lastVersion = plugin.getVersion();
}
