#include "Analysis.h"

//==============================================================================
juce::File Analysis::renderForAnalysis (te::Edit& edit, te::Track* track, te::TimeRange range, const juce::File& dest)
{
    auto& engine = edit.engine;
    const te::Edit::ScopedRenderStatus srs (edit, true);

    juce::Array<te::Track*> list;
    if (track != nullptr) list.add (track);
    else                  list = te::getAllTracks (edit);

    te::Track::Array tracks;
    for (auto* t : list)
        tracks.add (t);

    const te::FreezePointPlugin::ScopedTrackSoloIsolator isolator (edit, tracks);
    const te::Renderer::ScopedClipSlotDisabler slotDisabler (edit, tracks);
    te::TransportControl::stopAllTransports (engine, false, true);

    dest.deleteFile();

    te::Renderer::Parameters p (edit);
    p.destFile = dest;
    p.audioFormat = engine.getAudioFileFormatManager().getWavFormat();
    p.bitDepth = 24;
    p.sampleRateForAudio = engine.getDeviceManager().getSampleRate();
    p.blockSizeForAudio = engine.getDeviceManager().getBlockSize();
    p.time = range;
    p.usePlugins = true;
    p.useMasterPlugins = (track == nullptr);   // une piste seule : sans les effets du master
    p.canRenderInMono = false;
    p.tracksToDo = te::toBitSet (list);

    if (auto task = te::render_utils::createRenderTask (p, track != nullptr ? track->getName() : juce::String ("Master"), nullptr, nullptr))
        engine.getUIBehaviour().runTaskWithProgressBar (*task);

    return dest;
}

void Analysis::measureFile (te::Engine& engine, const juce::File& f, TrackMeasures& m)
{
    te::AudioAnalysisOptions options;
    options.envelopePoints = 600;     // fenêtres courtes : utile pour le bruit de fond entre les phrases
    options.spectrogramSlices = 60;

    auto res = te::analyseAudioFile (engine, f, options);

    if (! res.has_value())
    {
        m.error = res.error();
        return;
    }

    const auto& v = *res;
    m.raw = v;
    m.valid = true;

    auto getF = [] (const juce::var& o, const char* key, float& out) -> bool
    {
        const auto x = o.getProperty (key, {});
        if (x.isVoid() || x.isUndefined()) return false;
        out = (float) (double) x;
        return true;
    };

    getF (v, "truePeakDb", m.truePeak);
    getF (v, "peakDb", m.peak);
    m.hasLufs = getF (v, "integratedLufs", m.lufs);
    getF (v, "maxShortTermLufs", m.maxShortTerm);
    m.hasLra = getF (v, "loudnessRangeLu", m.lra);
    m.clipped = (juce::int64) v.getProperty ("clippedSamples", 0);
    m.hasPlr = getF (v["dynamics"], "plrDb", m.plr);

    const auto balance = v["spectrum"]["balance"];
    m.lowPct = (int) balance.getProperty ("lowPct", 0);
    m.midPct = (int) balance.getProperty ("midPct", 0);
    m.highPct = (int) balance.getProperty ("highPct", 0);

    if (auto* bands = v["spectrogram"]["bands"].getArray())
        for (int i = 0; i < juce::jmin (TrackMeasures::numBands, bands->size()); ++i)
            m.bandDb[i] = (float) (double) bands->getReference (i).getProperty ("meanDb", -100.0);

    const auto stereo = v["stereo"];
    m.hasStereo = stereo.isObject() && getF (stereo, "correlation", m.correlation);

    // Bruit de fond : 10e centile des fenêtres RMS non muettes (les blancs entre les phrases)
    if (auto* rms = v["envelope"]["rmsDb"].getArray())
    {
        std::vector<float> levels;
        for (auto& x : *rms)
            if ((double) x > -90.0)
                levels.push_back ((float) (double) x);

        if (levels.size() >= 10)
        {
            // On ne garde que les vrais blancs : au moins 25 dB sous le niveau courant de la piste.
            // Sans blanc (son continu), pas de mesure plutôt qu'une valeur trompeuse.
            std::sort (levels.begin(), levels.end());
            const float typical = levels[levels.size() * 3 / 4];
            std::vector<float> quiet;

            for (auto l : levels)
                if (l < typical - 25.0f)
                    quiet.push_back (l);

            if (quiet.size() >= 3)
                m.noiseFloor = quiet[quiet.size() / 2];
        }
    }
}

juce::StringArray Analysis::observations (const std::vector<TrackMeasures>& all)
{
    juce::StringArray out;
    auto f1 = [] (float x) { return juce::String (x, 1); };

    for (auto& m : all)
    {
        if (! m.valid)
            continue;

        const auto who = m.isMaster ? juce::String ("Master") : m.name;

        if (m.clipped > 0)
            out.add (who + tr (" : ") + juce::String (m.clipped) + tr (" échantillons écrêtés (saturation numérique). Baisse le gain ou le fader en amont."));

        if (m.isMaster)
        {
            if (m.hasLufs && m.lufs > -12.0f)
                out.add (tr ("Master à ") + f1 (m.lufs) + tr (" LUFS : plus fort que la cible des plateformes (-14). YouTube ou Spotify le baisseront, et la dynamique perdue ne reviendra pas."));
            else if (m.hasLufs && m.lufs < -18.0f)
                out.add (tr ("Master à ") + f1 (m.lufs) + tr (" LUFS : assez faible par rapport aux autres titres (-14 environ). Un limiteur en fin de chaîne peut le remonter."));

            if (m.truePeak > -1.0f)
                out.add (tr ("Crête vraie du master à ") + f1 (m.truePeak) + tr (" dBTP : au-dessus de -1, la conversion en MP3 ou en streaming risque de saturer."));

            if (m.hasPlr && m.plr < 7.0f)
                out.add (tr ("Dynamique du master très réduite (PLR ") + f1 (m.plr) + tr (" dB) : le mix est très compressé, il peut sonner plat et fatigant."));

            if (m.lowPct > 55)
                out.add (tr ("Le master a beaucoup de graves (") + juce::String (m.lowPct) + tr (" % de l'énergie sous 250 Hz) : vérifie basse, grosse caisse et coupe-bas sur les autres pistes."));

            if (m.hasStereo && m.correlation < 0.0f)
                out.add (tr ("Corrélation stéréo négative sur le master : problème de phase probable, le mix perdra du son en mono (téléphone, enceinte Bluetooth)."));

            continue;
        }

        if (m.hasLufs && m.lufs < -40.0f)
            out.add (who + tr (" : très faible (") + f1 (m.lufs) + tr (" LUFS). Monte plutôt le gain d'entrée à l'enregistrement qu'en mixage, le bruit montera moins."));

        if (m.noiseFloor > -55.0f && m.noiseFloor < -20.0f)
            out.add (who + tr (" : bruit de fond élevé (") + f1 (m.noiseFloor) + tr (" dBFS dans les blancs). Une porte de bruit ou un nettoyage des silences aiderait."));

        // Énergie sous 60 Hz alors que le corps du son est plus haut : souvent du grondement inutile
        const float body = juce::jmax (m.bandDb[2], m.bandDb[3], m.bandDb[4]);
        if (m.bandDb[0] > body - 6.0f && m.bandDb[0] > -60.0f)
            out.add (who + tr (" : beaucoup d'énergie sous 60 Hz. Si ce n'est pas une basse ou une grosse caisse, un coupe-bas (80-100 Hz) nettoiera."));
    }

    // Pistes qui se disputent la même zone (bandes de 400 Hz à 5 kHz)
    for (size_t a = 0; a < all.size(); ++a)
        for (size_t b = a + 1; b < all.size(); ++b)
        {
            const auto& x = all[a];
            const auto& y = all[b];

            if (x.isMaster || y.isMaster || ! x.valid || ! y.valid)
                continue;

            const float topX = *std::max_element (std::begin (x.bandDb), std::end (x.bandDb));
            const float topY = *std::max_element (std::begin (y.bandDb), std::end (y.bandDb));

            for (int band = 3; band <= 5; ++band)
                if (x.bandDb[band] > topX - 3.0f && y.bandDb[band] > topY - 3.0f
                     && std::abs (x.bandDb[band] - y.bandDb[band]) < 6.0f && x.bandDb[band] > -50.0f)
                {
                    out.add (x.name + tr (" et ") + y.name + tr (" sont tous deux au plus fort en ") + tr (bandRanges[band])
                             + tr (" : ils risquent de se masquer. Creuse un peu cette zone sur l'un des deux."));
                    break;
                }
        }

    if (out.isEmpty() && ! all.empty())
        out.add (tr ("Rien de flagrant : niveaux, crêtes et spectre sont dans des valeurs courantes."));

    return out;
}

//==============================================================================
namespace
{
    struct Column { const char* title; int width; const char* help; };

    const Column columns[] =
    {
        { "Piste",          150, "" },
        { "Volume",          96, "Volume perçu moyen sur toute la durée, en LUFS (norme EBU R128). Les plateformes visent environ -14 LUFS pour le master." },
        { "Max 3 s",         70, "Volume perçu le plus fort sur 3 secondes : le passage le plus fort (souvent le refrain)." },
        { "Crête vraie",     84, "Pic réel du signal, y compris entre les échantillons (dBTP). Garde le master sous -1 dBTP pour éviter la saturation en MP3 et en streaming." },
        { "Dynamique",       80, "Écart entre la crête et le volume moyen (PLR, en dB). Moins de 7 : très compressé. 8 à 14 : courant. Plus de 16 : très dynamique." },
        { "Variation",       76, "Écart de volume entre passages calmes et forts (LRA, en LU). Une voix naturelle varie beaucoup ; une piste très compressée presque pas." },
        { "Bruit de fond",   92, "Niveau des blancs entre les phrases (au moins 25 dB sous le reste), en dBFS. Au-dessus de -55, le souffle commence à s'entendre. Tiret : pas de blanc détecté." },
        { "Écrêtage",        70, "Nombre d'échantillons à 0 dBFS ou plus : de la saturation numérique, à éviter." },
        { "Stéréo",          64, "Corrélation de phase : 1 = mono, 0 = très large, négatif = problème de phase (le son disparaît en mono)." },
    };

    constexpr int rowHeight = 46, headerHeight = 30, notesTitle = 34;

    juce::Colour grade (int level)   // 0 = bon, 1 = attention, 2 = problème
    {
        return level == 0 ? juce::Colour (0xff3fa86b) : (level == 1 ? juce::Colour (0xffd9902f) : juce::Colour (0xffd9534f));
    }

    int spectrumX()
    {
        int x = 0;
        for (auto& c : columns) x += c.width;
        return x;
    }
}

MeasuresView::MeasuresView()
{
    refreshButton.setWantsKeyboardFocus (false);
    refreshButton.onClick = [this] { if (onRefresh) onRefresh(); };
    addAndMakeVisible (refreshButton);

    viewport.setViewedComponent (&body, false);
    viewport.setScrollBarsShown (true, true);
    addAndMakeVisible (viewport);
}

void MeasuresView::setResults (std::vector<TrackMeasures> r, juce::String range)
{
    results = std::move (r);
    notes = Analysis::observations (results);
    rangeText = std::move (range);
    busyText.clear();
    refreshButton.setEnabled (true);
    resized();
    repaint();
}

void MeasuresView::setBusy (const juce::String& message)
{
    busyText = message;
    refreshButton.setEnabled (false);
    repaint();
    body.repaint();
}

void MeasuresView::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);

    auto top = getLocalBounds().removeFromTop (48).reduced (14, 0);
    g.setColour (Theme::text);
    g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    g.drawText (tr ("Mesures du mix"), top.removeFromLeft (170), juce::Justification::centredLeft);

    g.setColour (Theme::textDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (busyText.isNotEmpty() ? busyText : rangeText, top, juce::Justification::centredLeft);
}

void MeasuresView::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (48).reduced (14, 10);
    refreshButton.setBounds (top.removeFromRight (150));
    viewport.setBounds (r);

    const int w = juce::jmax (viewport.getMaximumVisibleWidth(), spectrumX() + 260);
    body.setSize (w, juce::jmax (body.heightNeeded(), viewport.getMaximumVisibleHeight()));
}

int MeasuresView::Body::heightNeeded() const
{
    return headerHeight + (int) owner.results.size() * rowHeight + notesTitle + owner.notes.size() * 22 + 30;
}

void MeasuresView::Body::paint (juce::Graphics& g)
{
    auto& res = owner.results;
    g.fillAll (Theme::bg);

    // En-têtes de colonnes
    auto header = getLocalBounds().removeFromTop (headerHeight);
    g.setColour (Theme::panelLight);
    g.fillRect (header);
    g.setColour (Theme::textDim);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));

    int x = 0;
    for (auto& c : columns)
    {
        g.drawText (tr (c.title), x + 10, 0, c.width - 12, headerHeight, juce::Justification::centredLeft);
        x += c.width;
    }
    g.drawText (tr ("Spectre (sub → air)"), x + 10, 0, 200, headerHeight, juce::Justification::centredLeft);

    if (res.empty())
    {
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (owner.busyText.isNotEmpty() ? owner.busyText : tr ("Aucune piste avec du son à analyser."),
                    getLocalBounds().withTrimmedTop (headerHeight + 20).removeFromTop (30), juce::Justification::centred);
        return;
    }

    auto val = [&] (juce::Graphics& gr, int col, int y, const juce::String& text, int level)
    {
        int cx = 0;
        for (int i = 0; i < col; ++i) cx += columns[i].width;

        gr.setColour (level < 0 ? Theme::text : grade (level));
        gr.setFont (juce::FontOptions (14.0f, level < 0 ? juce::Font::plain : juce::Font::bold));
        gr.drawText (text, cx + 10, y, columns[col].width - 12, rowHeight, juce::Justification::centredLeft);
    };

    auto dash = juce::String::fromUTF8 ("—");

    for (size_t i = 0; i < res.size(); ++i)
    {
        const auto& m = res[i];
        const int y = headerHeight + (int) i * rowHeight;

        g.setColour (m.isMaster ? Theme::laneSelected : (i % 2 ? Theme::laneAlt : Theme::lane));
        g.fillRect (0, y, getWidth(), rowHeight);
        g.setColour (m.colour);
        g.fillRect (0, y + 6, 4, rowHeight - 12);
        g.setColour (Theme::border);
        g.fillRect (0, y + rowHeight - 1, getWidth(), 1);

        g.setColour (Theme::text);
        g.setFont (juce::FontOptions (14.0f, m.isMaster ? juce::Font::bold : juce::Font::plain));
        g.drawText (m.isMaster ? juce::String ("MASTER") : m.name, 12, y, columns[0].width - 16, rowHeight, juce::Justification::centredLeft);

        if (! m.valid)
        {
            g.setColour (Theme::textDim);
            g.drawText (m.error.isNotEmpty() ? m.error : tr ("Pas de son sur cette plage"), columns[0].width + 10, y, 500, rowHeight,
                        juce::Justification::centredLeft);
            continue;
        }

        const bool master = m.isMaster;
        auto lvl = [master] (bool good, bool warn) { return master ? (good ? 0 : (warn ? 1 : 2)) : -1; };

        val (g, 1, y, m.hasLufs ? juce::String (m.lufs, 1) + " LUFS" : dash,
             m.hasLufs ? lvl (m.lufs >= -16.0f && m.lufs <= -12.0f, m.lufs >= -18.0f && m.lufs <= -10.0f) : -1);
        val (g, 2, y, m.maxShortTerm > -90.0f ? juce::String (m.maxShortTerm, 1) : dash, -1);
        val (g, 3, y, juce::String (m.truePeak, 1) + " dBTP",
             master ? lvl (m.truePeak <= -1.0f, m.truePeak <= 0.0f) : (m.truePeak > 0.0f ? 2 : -1));
        val (g, 4, y, m.hasPlr ? juce::String (m.plr, 1) + " dB" : dash,
             m.hasPlr ? lvl (m.plr >= 8.0f && m.plr <= 14.0f, m.plr >= 6.0f && m.plr <= 18.0f) : -1);
        val (g, 5, y, m.hasLra ? juce::String (m.lra, 1) + " LU" : dash, -1);
        val (g, 6, y, m.noiseFloor > -99.0f ? juce::String (m.noiseFloor, 1) + " dB" : dash,
             master || m.noiseFloor <= -99.0f ? -1 : (m.noiseFloor < -65.0f ? 0 : (m.noiseFloor < -55.0f ? 1 : 2)));
        val (g, 7, y, juce::String (m.clipped), m.clipped > 0 ? 2 : 0);
        val (g, 8, y, m.hasStereo ? juce::String (m.correlation, 2) : tr ("mono"),
             m.hasStereo ? (m.correlation >= 0.3f ? -1 : (m.correlation >= 0.0f ? 1 : 2)) : -1);

        // Mini spectre en 8 bandes, relatif à la bande la plus forte de la piste
        const float top = *std::max_element (std::begin (m.bandDb), std::end (m.bandDb));
        const int sx = spectrumX() + 10;
        const int bw = 22;

        for (int b = 0; b < TrackMeasures::numBands; ++b)
        {
            const float h = juce::jlimit (0.04f, 1.0f, (m.bandDb[b] - (top - 36.0f)) / 36.0f);
            const float bh = h * (rowHeight - 14);
            g.setColour (m.colour.withAlpha (0.25f));
            g.fillRoundedRectangle ((float) (sx + b * (bw + 4)), (float) (y + 7), (float) bw, (float) (rowHeight - 14), 2.0f);
            g.setColour (m.colour);
            g.fillRoundedRectangle ((float) (sx + b * (bw + 4)), (float) (y + rowHeight - 7) - bh, (float) bw, bh, 2.0f);
        }
    }

    // Repères
    int y = headerHeight + (int) res.size() * rowHeight + 8;
    g.setColour (Theme::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (tr ("Repères"), 12, y, 300, notesTitle - 8, juce::Justification::centredLeft);
    y += notesTitle - 4;

    g.setFont (juce::FontOptions (13.5f));
    for (auto& n : owner.notes)
    {
        g.setColour (Theme::accent);
        g.fillEllipse (16.0f, (float) y + 8.0f, 5.0f, 5.0f);
        g.setColour (Theme::text);
        g.drawText (n, 28, y, getWidth() - 40, 22, juce::Justification::centredLeft, true);
        y += 22;
    }
}

juce::String MeasuresView::Body::getTooltip()
{
    const auto p = getMouseXYRelative();

    if (p.y > headerHeight + (int) owner.results.size() * rowHeight)
        return {};

    int x = 0;
    for (auto& c : columns)
    {
        if (p.x >= x && p.x < x + c.width)
            return tr (c.help);
        x += c.width;
    }

    if (p.y < headerHeight || p.x >= x)
    {
        juce::String s = tr ("Niveau moyen par bande, relatif à la bande la plus forte de la piste :");
        for (int b = 0; b < TrackMeasures::numBands; ++b)
            s << "\n" << tr (Analysis::bandNames[b]) << " : " << tr (Analysis::bandRanges[b]);
        return s;
    }

    return {};
}

//==============================================================================
MeasuresWindow::MeasuresWindow()
    : DocumentWindow (tr ("Mesures"), Theme::panel, DocumentWindow::closeButton | DocumentWindow::maximiseButton, true)
{
    setUsingNativeTitleBar (true);
    setContentNonOwned (&view, false);
    setResizable (true, false);
    setResizeLimits (700, 300, 4000, 3000);
    centreWithSize (1180, 560);
}
