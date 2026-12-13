#pragma once

#include "Common.h"

//==============================================================================
// Logo : croissant de lune bleuté
//==============================================================================
namespace Logo
{
    /** Contour du croissant inscrit dans area (cercle extérieur moins un cercle décalé). */
    inline juce::Path crescent (juce::Rectangle<float> area)
    {
        using P = juce::Point<double>;
        const double R = 1.0, r = 0.84;
        const P I (0.42, -0.26);                       // centre du cercle qui « mange » la lune
        const double d = std::hypot (I.x, I.y);
        const double a = (R * R - r * r + d * d) / (2.0 * d);
        const double h = std::sqrt (juce::jmax (0.0, R * R - a * a));
        const P u (I.x / d, I.y / d), perp (-u.y, u.x);
        const P p1 (a * u.x + h * perp.x, a * u.y + h * perp.y);
        const P p2 (a * u.x - h * perp.x, a * u.y - h * perp.y);

        constexpr double twoPi = juce::MathConstants<double>::twoPi;
        auto norm = [] (double x) { x = std::fmod (x, twoPi); return x < 0 ? x + twoPi : x; };

        // Échantillonne l'arc de 'from' à 'to' qui passe par l'angle 'via'
        auto arc = [&] (juce::Path& path, P c, double radius, double from, double to, double via, bool first)
        {
            double sweep = norm (to - from);
            if (norm (via - from) > sweep)
                sweep -= twoPi;

            const int n = 96;
            for (int i = 0; i <= n; ++i)
            {
                const double t = from + sweep * i / n;
                const P p (c.x + radius * std::cos (t), c.y + radius * std::sin (t));
                const auto fp = juce::Point<float> ((float) p.x, (float) p.y);

                if (first && i == 0) path.startNewSubPath (fp);
                else                 path.lineTo (fp);
            }
        };

        const double awayFromI = std::atan2 (-I.y, -I.x);
        juce::Path p;
        arc (p, { 0, 0 }, R, std::atan2 (p1.y, p1.x), std::atan2 (p2.y, p2.x), awayFromI, true);
        arc (p, I, r, std::atan2 (p2.y - I.y, p2.x - I.x), std::atan2 (p1.y - I.y, p1.x - I.x), awayFromI, false);
        p.closeSubPath();

        auto sq = area.withSizeKeepingCentre (juce::jmin (area.getWidth(), area.getHeight()),
                                              juce::jmin (area.getWidth(), area.getHeight()));
        p.applyTransform (juce::AffineTransform::scale (sq.getWidth() * 0.5f * 0.92f)
                              .translated (sq.getCentreX() - sq.getWidth() * 0.03f, sq.getCentreY() + sq.getHeight() * 0.02f));
        return p;
    }

    inline void draw (juce::Graphics& g, juce::Rectangle<float> area, float alpha = 1.0f, float glow = 1.0f)
    {
        auto path = crescent (area);
        auto b = path.getBounds();

        if (glow > 0.0f)
            juce::DropShadow (juce::Colour (0xff5ea8ff).withAlpha (0.55f * alpha * glow),
                              juce::jmax (2, juce::roundToInt (area.getWidth() * 0.16f)), {}).drawForPath (g, path);

        juce::ColourGradient grad (juce::Colour (0xffc9e6ff).withAlpha (alpha), b.getTopLeft(),
                                   juce::Colour (0xff2f6fd6).withAlpha (alpha), b.getBottomRight(), false);
        grad.addColour (0.45, juce::Colour (0xff7db8ff).withAlpha (alpha));
        g.setGradientFill (grad);
        g.fillPath (path);

        g.setColour (juce::Colours::white.withAlpha (0.25f * alpha));
        g.strokePath (path, juce::PathStrokeType (juce::jmax (0.6f, area.getWidth() * 0.01f)));
    }
}

//==============================================================================
// LookAndFeel : suit la palette courante (Theme::setDark puis applyTheme)
//==============================================================================
class InsomniaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    InsomniaLookAndFeel() { applyTheme(); }

    void applyTheme()
    {
        auto scheme = Theme::isDark ? getDarkColourScheme() : getLightColourScheme();
        scheme.setUIColour (ColourScheme::windowBackground, Theme::bg);
        scheme.setUIColour (ColourScheme::widgetBackground, Theme::button);
        scheme.setUIColour (ColourScheme::menuBackground,   Theme::panelLight);
        scheme.setUIColour (ColourScheme::outline,          Theme::border);
        scheme.setUIColour (ColourScheme::defaultText,      Theme::text);
        scheme.setUIColour (ColourScheme::defaultFill,      Theme::accent);
        scheme.setUIColour (ColourScheme::highlightedText,  Theme::text);
        scheme.setUIColour (ColourScheme::highlightedFill,  Theme::accent.withAlpha (0.25f));
        scheme.setUIColour (ColourScheme::menuText,         Theme::text);
        setColourScheme (scheme);

        setColour (juce::ResizableWindow::backgroundColourId, Theme::bg);
        setColour (juce::DocumentWindow::backgroundColourId,  Theme::bg);
        setColour (juce::TextButton::buttonColourId,          Theme::button);
        setColour (juce::TextButton::buttonOnColourId,        Theme::accent);
        setColour (juce::TextButton::textColourOffId,         Theme::text);
        setColour (juce::TextButton::textColourOnId,          juce::Colours::white);
        setColour (juce::ToggleButton::textColourId,          Theme::text);
        setColour (juce::ToggleButton::tickColourId,          Theme::accent);
        setColour (juce::ToggleButton::tickDisabledColourId,  Theme::textDim);
        setColour (juce::Label::textColourId,                 Theme::text);
        setColour (juce::Label::textWhenEditingColourId,      Theme::text);
        setColour (juce::Label::backgroundWhenEditingColourId, Theme::panelLight);
        setColour (juce::Label::outlineWhenEditingColourId,   Theme::accent);
        setColour (juce::TextEditor::backgroundColourId,      Theme::panelLight);
        setColour (juce::TextEditor::textColourId,            Theme::text);
        setColour (juce::TextEditor::outlineColourId,         Theme::border);
        setColour (juce::TextEditor::focusedOutlineColourId,  Theme::accent);
        setColour (juce::TextEditor::highlightColourId,       Theme::accent.withAlpha (0.3f));
        setColour (juce::Slider::thumbColourId,               Theme::text);
        setColour (juce::Slider::trackColourId,               Theme::accent);
        setColour (juce::Slider::backgroundColourId,          Theme::meterBg);
        setColour (juce::Slider::rotarySliderFillColourId,    Theme::accent);
        setColour (juce::Slider::rotarySliderOutlineColourId, Theme::border);
        setColour (juce::Slider::textBoxTextColourId,         Theme::text);
        setColour (juce::Slider::textBoxBackgroundColourId,   Theme::panelLight);
        setColour (juce::Slider::textBoxOutlineColourId,      Theme::border);
        setColour (juce::ScrollBar::thumbColourId,            (Theme::isDark ? Theme::border.brighter (0.3f) : Theme::border.darker (0.1f)));
        setColour (juce::PopupMenu::backgroundColourId,       Theme::panelLight);
        setColour (juce::PopupMenu::textColourId,             Theme::text);
        setColour (juce::PopupMenu::headerTextColourId,       Theme::textDim);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Theme::accent.withAlpha (0.2f));
        setColour (juce::PopupMenu::highlightedTextColourId,  Theme::text);
        setColour (juce::TooltipWindow::backgroundColourId,   Theme::panelLight);
        setColour (juce::TooltipWindow::textColourId,         Theme::text);
        setColour (juce::TooltipWindow::outlineColourId,      Theme::border);
        setColour (juce::AlertWindow::backgroundColourId,     Theme::panel);
        setColour (juce::AlertWindow::textColourId,           Theme::text);
        setColour (juce::AlertWindow::outlineColourId,        Theme::border);
        setColour (juce::ListBox::backgroundColourId,         Theme::panelLight);
        setColour (juce::ListBox::textColourId,               Theme::text);
        setColour (juce::ComboBox::backgroundColourId,        Theme::panelLight);
        setColour (juce::ComboBox::textColourId,              Theme::text);
        setColour (juce::ComboBox::outlineColourId,           Theme::border);
        setColour (juce::ComboBox::arrowColourId,             Theme::textDim);
        setColour (juce::TableHeaderComponent::backgroundColourId, Theme::panel);
        setColour (juce::TableHeaderComponent::textColourId,  Theme::text);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bgColour,
                               bool isOver, bool isDown) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : bgColour;

        if (isDown)      c = c.darker (0.12f);
        else if (isOver) c = Theme::isDark ? c.brighter (0.08f) : c.darker (0.05f);

        g.setColour (c);
        g.fillRoundedRectangle (r, 5.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override
    {
        return Theme::font (juce::jmin (13.5f, (float) h * 0.55f), true);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h,
                           float sliderPos, float, float, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const auto fill = s.findColour (juce::Slider::trackColourId);

        if (style == juce::Slider::LinearVertical)
        {
            auto trackR = r.withSizeKeepingCentre (4.0f, r.getHeight());
            g.setColour (Theme::meterBg);
            g.fillRoundedRectangle (trackR, 2.0f);
            g.setColour (fill);
            g.fillRoundedRectangle (trackR.withTop (sliderPos), 2.0f);

            // Repère 0 dB pour les faders de volume
            if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
            {
                const float y0 = (float) s.getPositionOfValue (0.0);
                g.setColour (Theme::textDim.withAlpha (0.6f));
                g.fillRect (r.getCentreX() - 8.0f, y0, 16.0f, 1.0f);
            }

            auto thumb = juce::Rectangle<float> (22.0f, 10.0f).withCentre ({ r.getCentreX(), sliderPos });
            g.setColour (Theme::isDark ? juce::Colour (0xffcfd6e0) : Theme::panelLight);
            g.fillRoundedRectangle (thumb, 3.0f);
            g.setColour (Theme::border.darker (0.2f));
            g.drawRoundedRectangle (thumb, 3.0f, 1.0f);
            g.setColour (fill);
            g.fillRect (thumb.withSizeKeepingCentre (12.0f, 2.0f));
            return;
        }

        auto trackR = r.withSizeKeepingCentre (r.getWidth(), 4.0f);
        g.setColour (Theme::meterBg);
        g.fillRoundedRectangle (trackR, 2.0f);

        g.setColour (fill);
        g.fillRoundedRectangle (trackR.withRight (sliderPos), 2.0f);

        auto thumb = juce::Rectangle<float> (11.0f, 11.0f).withCentre ({ sliderPos, r.getCentreY() });
        g.setColour (Theme::isDark ? juce::Colour (0xffcfd6e0) : Theme::panelLight);
        g.fillEllipse (thumb);
        g.setColour (Theme::border.darker (0.25f));
        g.drawEllipse (thumb, 1.0f);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
        auto radius = juce::jmin (r.getWidth(), r.getHeight()) / 2.0f;
        auto centre = r.getCentre();
        auto angle = startAngle + pos * (endAngle - startAngle);
        auto midAngle = (startAngle + endAngle) * 0.5f;

        g.setColour (Theme::panelLight);
        g.fillEllipse (juce::Rectangle<float> (radius * 1.3f, radius * 1.3f).withCentre (centre));

        juce::Path bgArc;
        bgArc.addCentredArc (centre.x, centre.y, radius - 1.5f, radius - 1.5f, 0, startAngle, endAngle, true);
        g.setColour (Theme::border);
        g.strokePath (bgArc, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        juce::Path valArc;
        valArc.addCentredArc (centre.x, centre.y, radius - 1.5f, radius - 1.5f, 0,
                              bipolar ? juce::jmin (midAngle, angle) : startAngle,
                              bipolar ? juce::jmax (midAngle, angle) : angle, true);
        g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (valArc, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path needle;
        needle.addRoundedRectangle (-1.0f, -(radius * 0.62f), 2.0f, radius * 0.42f, 1.0f);
        g.setColour (Theme::text);
        g.fillPath (needle, juce::AffineTransform::rotation (angle).translated (centre));
    }

    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parentArea) override
    {
        const int w = juce::jmin (380, juce::GlyphArrangement::getStringWidthInt (Theme::font (13.0f), text) + 22);
        const int h = 28;
        return juce::Rectangle<int> (pos.x > parentArea.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                                     pos.y + 18, w, h).constrainedWithin (parentArea);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        auto r = juce::Rectangle<float> ((float) w, (float) h);
        g.setColour (Theme::isDark ? juce::Colour (0xffe4e9f0) : juce::Colour (0xff1d2533));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (Theme::isDark ? juce::Colour (0xff10141b) : juce::Colours::white);
        g.setFont (Theme::font (13.0f));
        g.drawText (text, r.reduced (10.0f, 0.0f), juce::Justification::centred, true);
    }

    juce::Font getPopupMenuFont() override            { return Theme::font (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    juce::Font getAlertWindowMessageFont() override   { return Theme::font (14.0f); }
};

//==============================================================================
// Bouton à icône vectorielle
//==============================================================================
class IconButton : public juce::Button
{
public:
    enum class Icon { play, pause, stop, record, loop, toStart, metronome, plus, settings, plug, save, folder,
                      file, exportFile, undo, redo, mixer, themeToggle, magnet, headphones, meter };

    /** Clic droit (menu contextuel du bouton). */
    std::function<void()> onRightClick;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onRightClick)
        {
            onRightClick();
            return;
        }

        juce::Button::mouseDown (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onRightClick)
            return;

        juce::Button::mouseUp (e);
    }

    IconButton (const juce::String& tooltip, Icon i, juce::Colour onColour = {})
        : juce::Button (tooltip), icon (i), customOn (onColour)
    {
        setTooltip (tooltip);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);   // les raccourcis restent à la fenêtre
    }

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        const auto activeColour = icon == Icon::record ? Theme::record : (customOn.isTransparent() ? Theme::accent : customOn);

        auto base = on ? activeColour.withAlpha (Theme::isDark ? 0.2f : 0.14f) : Theme::button;
        if (isOver && ! on) base = Theme::isDark ? base.brighter (0.08f) : base.darker (0.05f);

        g.setColour (base);
        g.fillRoundedRectangle (r, 6.0f);

        if (on)
        {
            g.setColour (activeColour.withAlpha (0.7f));
            g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        }

        auto c = on ? activeColour : Theme::text.withAlpha (isOver ? 1.0f : 0.82f);
        if (isDown) c = c.withMultipliedBrightness (0.85f);
        if (! isEnabled()) c = Theme::textDim.withAlpha (0.4f);

        auto s = juce::jmin (r.getWidth(), r.getHeight()) * 0.42f;
        auto ir = juce::Rectangle<float> (s, s).withCentre (r.getCentre());
        g.setColour (c);
        drawIcon (g, ir);
    }

private:
    Icon icon;
    juce::Colour customOn;

    void drawIcon (juce::Graphics& g, juce::Rectangle<float> r)
    {
        juce::Path p;
        const auto stroke = juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        switch (icon)
        {
            case Icon::play:
                p.addTriangle (r.getX() + r.getWidth() * 0.12f, r.getY(), r.getX() + r.getWidth() * 0.12f, r.getBottom(),
                               r.getRight(), r.getCentreY());
                g.fillPath (p);
                break;

            case Icon::pause:
                g.fillRoundedRectangle (r.withWidth (r.getWidth() * 0.32f).translated (r.getWidth() * 0.06f, 0), 1.5f);
                g.fillRoundedRectangle (r.withWidth (r.getWidth() * 0.32f).translated (r.getWidth() * 0.62f, 0), 1.5f);
                break;

            case Icon::stop:
                g.fillRoundedRectangle (r.reduced (r.getWidth() * 0.06f), 2.0f);
                break;

            case Icon::record:
                g.setColour (Theme::record.withAlpha (isEnabled() ? 1.0f : 0.4f));
                g.fillEllipse (r.reduced (r.getWidth() * 0.04f));
                break;

            case Icon::toStart:
                g.fillRect (r.withWidth (r.getWidth() * 0.16f));
                p.addTriangle (r.getRight(), r.getY(), r.getRight(), r.getBottom(), r.getX() + r.getWidth() * 0.2f, r.getCentreY());
                g.fillPath (p);
                break;

            case Icon::loop:
            {
                auto rr = r.reduced (0.0f, r.getHeight() * 0.18f);
                p.addRoundedRectangle (rr, rr.getHeight() * 0.45f);
                g.strokePath (p, stroke);
                juce::Path arrow;
                arrow.addTriangle (rr.getCentreX() + 3, rr.getY(), rr.getCentreX() - 2, rr.getY() - 3.5f, rr.getCentreX() - 2, rr.getY() + 3.5f);
                g.fillPath (arrow);
                break;
            }

            case Icon::metronome:
                p.startNewSubPath (r.getX() + r.getWidth() * 0.2f, r.getBottom());
                p.lineTo (r.getX() + r.getWidth() * 0.38f, r.getY());
                p.lineTo (r.getX() + r.getWidth() * 0.62f, r.getY());
                p.lineTo (r.getX() + r.getWidth() * 0.8f, r.getBottom());
                p.closeSubPath();
                g.strokePath (p, stroke);
                g.drawLine (r.getCentreX(), r.getBottom() - 2, r.getRight(), r.getY() + 2, 1.6f);
                break;

            case Icon::plus:
                g.drawLine (r.getCentreX(), r.getY(), r.getCentreX(), r.getBottom(), 2.0f);
                g.drawLine (r.getX(), r.getCentreY(), r.getRight(), r.getCentreY(), 2.0f);
                break;

            case Icon::settings:
            {
                g.drawEllipse (r.reduced (r.getWidth() * 0.22f), 1.6f);
                for (int i = 0; i < 8; ++i)
                {
                    auto a = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
                    auto c0 = r.getCentre();
                    auto r1 = r.getWidth() * 0.36f, r2 = r.getWidth() * 0.5f;
                    g.drawLine (c0.x + std::sin (a) * r1, c0.y + std::cos (a) * r1,
                                c0.x + std::sin (a) * r2, c0.y + std::cos (a) * r2, 2.0f);
                }
                break;
            }

            case Icon::plug:
                g.drawRoundedRectangle (r.reduced (r.getWidth() * 0.12f, r.getHeight() * 0.3f).translated (0, 2), 2.0f, 1.6f);
                g.drawLine (r.getX() + r.getWidth() * 0.35f, r.getY(), r.getX() + r.getWidth() * 0.35f, r.getY() + r.getHeight() * 0.3f, 1.6f);
                g.drawLine (r.getX() + r.getWidth() * 0.65f, r.getY(), r.getX() + r.getWidth() * 0.65f, r.getY() + r.getHeight() * 0.3f, 1.6f);
                g.drawLine (r.getCentreX(), r.getBottom() - r.getHeight() * 0.18f, r.getCentreX(), r.getBottom() + 2, 1.6f);
                break;

            case Icon::save:
                p.addRoundedRectangle (r, 2.0f);
                g.strokePath (p, stroke);
                g.fillRect (r.reduced (r.getWidth() * 0.25f, 0).withHeight (r.getHeight() * 0.3f));
                g.drawRect (r.reduced (r.getWidth() * 0.2f, 0).withTrimmedTop (r.getHeight() * 0.55f), 1.4f);
                break;

            case Icon::folder:
                p.startNewSubPath (r.getX(), r.getBottom());
                p.lineTo (r.getX(), r.getY() + 1);
                p.lineTo (r.getX() + r.getWidth() * 0.4f, r.getY() + 1);
                p.lineTo (r.getX() + r.getWidth() * 0.5f, r.getY() + r.getHeight() * 0.2f);
                p.lineTo (r.getRight(), r.getY() + r.getHeight() * 0.2f);
                p.lineTo (r.getRight(), r.getBottom());
                p.closeSubPath();
                g.strokePath (p, stroke);
                break;

            case Icon::file:
                p.startNewSubPath (r.getX() + r.getWidth() * 0.15f, r.getY());
                p.lineTo (r.getX() + r.getWidth() * 0.6f, r.getY());
                p.lineTo (r.getRight() - r.getWidth() * 0.15f, r.getY() + r.getHeight() * 0.3f);
                p.lineTo (r.getRight() - r.getWidth() * 0.15f, r.getBottom());
                p.lineTo (r.getX() + r.getWidth() * 0.15f, r.getBottom());
                p.closeSubPath();
                g.strokePath (p, stroke);
                break;

            case Icon::exportFile:
                g.drawLine (r.getCentreX(), r.getY(), r.getCentreX(), r.getBottom() - r.getHeight() * 0.3f, 1.8f);
                p.addTriangle (r.getCentreX() - 4, r.getBottom() - r.getHeight() * 0.45f,
                               r.getCentreX() + 4, r.getBottom() - r.getHeight() * 0.45f,
                               r.getCentreX(), r.getBottom() - r.getHeight() * 0.2f);
                g.fillPath (p);
                g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getBottom(), 1.8f);
                break;

            case Icon::undo:
            case Icon::redo:
            {
                const bool flip = icon == Icon::redo;
                juce::Path arc;
                arc.addCentredArc (r.getCentreX(), r.getCentreY() + 2, r.getWidth() * 0.38f, r.getHeight() * 0.34f,
                                   0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
                juce::Path head;
                head.addTriangle (r.getCentreX() - 1, r.getY() - 2, r.getCentreX() - 1, r.getY() + 7, r.getCentreX() - 7, r.getY() + 2.5f);
                auto t = flip ? juce::AffineTransform::scale (-1.0f, 1.0f, r.getCentreX(), r.getCentreY()) : juce::AffineTransform();
                g.strokePath (arc, stroke, t);
                g.fillPath (head, t);
                break;
            }

            case Icon::mixer:
                for (int i = 0; i < 3; ++i)
                {
                    const float x = r.getX() + r.getWidth() * (0.18f + 0.32f * (float) i);
                    const float ky = r.getY() + r.getHeight() * (i == 1 ? 0.25f : (i == 0 ? 0.6f : 0.45f));
                    g.drawLine (x, r.getY(), x, r.getBottom(), 1.4f);
                    g.fillRoundedRectangle (juce::Rectangle<float> (7.0f, 4.0f).withCentre ({ x, ky }), 1.0f);
                }
                break;

            case Icon::headphones:
            {
                juce::Path arc;
                arc.addCentredArc (r.getCentreX(), r.getCentreY() + r.getHeight() * 0.1f, r.getWidth() * 0.45f, r.getHeight() * 0.45f,
                                   0.0f, -juce::MathConstants<float>::halfPi * 1.1f, juce::MathConstants<float>::halfPi * 1.1f, true);
                g.strokePath (arc, stroke);
                g.fillRoundedRectangle (juce::Rectangle<float> (r.getX() - 1.0f, r.getCentreY() + 1.0f, r.getWidth() * 0.28f, r.getHeight() * 0.5f), 1.5f);
                g.fillRoundedRectangle (juce::Rectangle<float> (r.getRight() - r.getWidth() * 0.28f + 1.0f, r.getCentreY() + 1.0f, r.getWidth() * 0.28f, r.getHeight() * 0.5f), 1.5f);
                break;
            }

            case Icon::meter:
            {
                // Spectre : barres de hauteurs différentes
                const float hs[] = { 0.45f, 0.8f, 1.0f, 0.65f, 0.35f };
                const float bw = r.getWidth() / 5.0f;
                for (int i = 0; i < 5; ++i)
                    g.fillRoundedRectangle (r.getX() + i * bw + bw * 0.15f, r.getBottom() - r.getHeight() * hs[i],
                                            bw * 0.7f, r.getHeight() * hs[i], 1.0f);
                break;
            }

            case Icon::magnet:
            {
                // Aimant en U, pointes vers le bas
                juce::Path u;
                const float w = r.getWidth(), h = r.getHeight();
                u.startNewSubPath (r.getX() + w * 0.18f, r.getBottom());
                u.lineTo (r.getX() + w * 0.18f, r.getY() + h * 0.45f);
                u.addCentredArc (r.getCentreX(), r.getY() + h * 0.45f, w * 0.32f, h * 0.42f, 0.0f,
                                 -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi);
                u.lineTo (r.getRight() - w * 0.18f, r.getBottom());
                g.strokePath (u, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
                g.fillRect (juce::Rectangle<float> (r.getX() + w * 0.18f - 1.6f, r.getBottom() - h * 0.18f, 3.2f, h * 0.18f));
                g.fillRect (juce::Rectangle<float> (r.getRight() - w * 0.18f - 1.6f, r.getBottom() - h * 0.18f, 3.2f, h * 0.18f));
                break;
            }

            case Icon::themeToggle:
                if (Theme::isDark)
                {
                    // Soleil : passer en clair
                    g.fillEllipse (r.reduced (r.getWidth() * 0.28f));
                    for (int i = 0; i < 8; ++i)
                    {
                        auto a = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
                        auto c0 = r.getCentre();
                        g.drawLine (c0.x + std::sin (a) * r.getWidth() * 0.34f, c0.y + std::cos (a) * r.getWidth() * 0.34f,
                                    c0.x + std::sin (a) * r.getWidth() * 0.5f,  c0.y + std::cos (a) * r.getWidth() * 0.5f, 1.6f);
                    }
                }
                else
                {
                    // Lune : passer en sombre
                    g.fillPath (Logo::crescent (r.expanded (2.0f)));
                }
                break;
        }
    }
};

//==============================================================================
// Vumètre stéréo branché sur un LevelMeasurer Tracktion
//==============================================================================
class LevelMeter : public juce::Component, private juce::Timer
{
public:
    LevelMeter() { startTimerHz (30); }
    ~LevelMeter() override { detach(); }

    void attachTo (te::LevelMeasurer* m)
    {
        detach();
        measurer = m;

        if (measurer != nullptr)
            measurer->addClient (client);
    }

    void detach()
    {
        if (measurer != nullptr)
            measurer->removeClient (client);

        measurer = nullptr;
    }

    void setVertical (bool v) { vertical = v; repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Theme::meterBg);
        g.fillRoundedRectangle (r, 2.0f);

        for (int ch = 0; ch < 2; ++ch)
        {
            auto cr = vertical ? r.withWidth (r.getWidth() / 2).withX (r.getX() + ch * r.getWidth() / 2).reduced (1.0f)
                               : r.withHeight (r.getHeight() / 2).withY (r.getY() + ch * r.getHeight() / 2).reduced (1.0f);

            const float prop = dbToProportion (levels[ch]);
            auto fill = vertical ? cr.withTrimmedTop (cr.getHeight() * (1.0f - prop))
                                 : cr.withWidth (cr.getWidth() * prop);

            juce::ColourGradient grad (Theme::solo, vertical ? cr.getBottomLeft() : cr.getTopLeft(),
                                       Theme::record, vertical ? cr.getTopLeft() : cr.getTopRight(), false);
            grad.addColour (0.72, Theme::mute);
            g.setGradientFill (grad);
            g.fillRect (fill);

            if (clipHold[ch] > 0)
            {
                g.setColour (Theme::record);
                g.fillRect (vertical ? cr.withHeight (3.0f) : cr.withTrimmedLeft (cr.getWidth() - 3.0f));
            }
        }
    }

    void mouseDown (const juce::MouseEvent&) override { clipHold[0] = clipHold[1] = 0; }

private:
    te::LevelMeasurer* measurer = nullptr;
    te::LevelMeasurer::Client client;
    float levels[2] { -100.0f, -100.0f };
    int clipHold[2] { 0, 0 };
    bool vertical = true;

    static float dbToProportion (float db)
    {
        const float p = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
        return std::pow (p, 1.6f);
    }

    void timerCallback() override
    {
        bool changed = false;
        float incoming[2] { -100.0f, -100.0f };

        if (measurer != nullptr)
        {
            incoming[0] = client.getAndClearAudioLevel (0).dB;
            incoming[1] = client.getNumChannelsUsed() > 1 ? client.getAndClearAudioLevel (1).dB : incoming[0];
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            const float newDb = incoming[ch];
            const float v = juce::jmax (newDb, levels[ch] - 1.5f, -100.0f);

            if (newDb > 0.0f)            clipHold[ch] = 60;
            else if (clipHold[ch] > 0)   --clipHold[ch];

            if (std::abs (v - levels[ch]) > 0.05f)
            {
                levels[ch] = v;
                changed = true;
            }
        }

        if (changed)
            repaint();
    }
};
