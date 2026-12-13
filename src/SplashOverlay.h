#pragma once

#include "Widgets.h"

//==============================================================================
// Animation d'ouverture : la lune apparaît, puis le nom, puis tout s'efface.
// Un clic ou une touche la passe.
//==============================================================================
class SplashOverlay : public juce::Component, private juce::Timer
{
public:
    std::function<void()> onFinished;

    SplashOverlay()
    {
        setWantsKeyboardFocus (true);
        startTimerHz (60);

        // Quelques étoiles, toujours au même endroit
        juce::Random rnd (42);
        for (int i = 0; i < 70; ++i)
            stars.add ({ rnd.nextFloat(), rnd.nextFloat(), 0.6f + rnd.nextFloat() * 1.4f, rnd.nextFloat() * 6.28f });
    }

    void paint (juce::Graphics& g) override
    {
        const float t = elapsed();
        const float fadeOut = 1.0f - smooth ((t - 1.9f) / 0.6f);
        auto b = getLocalBounds().toFloat();

        // Ciel de nuit
        juce::ColourGradient sky (juce::Colour (0xff0b1424).withAlpha (fadeOut), b.getCentreX(), b.getY(),
                                  juce::Colour (0xff1c2f52).withAlpha (fadeOut), b.getCentreX(), b.getBottom(), false);
        g.setGradientFill (sky);
        g.fillRect (b);

        for (auto& s : stars)
        {
            const float twinkle = 0.5f + 0.5f * std::sin (t * 3.0f + s.phase);
            g.setColour (juce::Colours::white.withAlpha (0.15f + 0.45f * twinkle * smooth (t / 0.8f) * fadeOut));
            g.fillEllipse (s.x * b.getWidth(), s.y * b.getHeight(), s.size, s.size);
        }

        // Lune : monte et grossit légèrement
        const float appear = smooth (t / 0.9f);
        const float size = juce::jmin (b.getWidth(), b.getHeight()) * (0.24f + 0.04f * appear);
        auto moon = juce::Rectangle<float> (size, size).withCentre ({ b.getCentreX(), b.getCentreY() - size * 0.35f + (1.0f - appear) * 30.0f });
        Logo::draw (g, moon, appear * fadeOut, 1.4f * appear);

        // Nom
        const float textIn = smooth ((t - 0.55f) / 0.7f);
        g.setColour (juce::Colour (0xffe8f1ff).withAlpha (textIn * fadeOut));
        g.setFont (Theme::font (juce::jmax (28.0f, size * 0.32f), true).withExtraKerningFactor (0.25f - 0.12f * textIn));
        g.drawText ("INSOMNIA", juce::Rectangle<float> (0.0f, moon.getBottom() + size * 0.12f, b.getWidth(), size * 0.4f),
                    juce::Justification::centred);

        g.setColour (juce::Colour (0xff8fb4e8).withAlpha (smooth ((t - 0.9f) / 0.6f) * fadeOut));
        g.setFont (Theme::font (14.0f));
        g.drawText (tr ("Station audio"), juce::Rectangle<float> (0.0f, moon.getBottom() + size * 0.52f, b.getWidth(), 20.0f),
                    juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent&) override     { finish(); }
    bool keyPressed (const juce::KeyPress&) override      { finish(); return true; }

private:
    struct Star { float x, y, size, phase; };
    juce::Array<Star> stars;
    double startTime = 0.0;
    bool done = false;

    // L'horloge démarre au premier affichage (le chargement peut prendre un moment)
    float elapsed() const { return startTime > 0.0 ? (float) ((juce::Time::getMillisecondCounterHiRes() - startTime) / 1000.0) : 0.0f; }

    static float smooth (float x)
    {
        x = juce::jlimit (0.0f, 1.0f, x);
        return x * x * (3.0f - 2.0f * x);
    }

    void timerCallback() override
    {
        if (startTime <= 0.0 && isShowing())
            startTime = juce::Time::getMillisecondCounterHiRes();

        repaint();

        if (elapsed() > 2.5f)
            finish();
    }

    void finish()
    {
        if (done)
            return;

        done = true;
        stopTimer();

        if (onFinished)
            juce::MessageManager::callAsync (onFinished);
    }
};
