#pragma once

#include "TrackControls.h"

//==============================================================================
// En-tête de piste : nom, armement, mute/solo, automation, entrée, FX, volume, pan, vumètre
//==============================================================================
class TrackHeader : public juce::Component, private juce::Timer
{
public:
    TrackHeader (te::AudioTrack&, te::SelectionManager&, int depth);
    ~TrackHeader() override;

    te::AudioTrack& getTrack() { return *track; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void lookAndFeelChanged() override;

private:
    te::AudioTrack::Ptr track;
    te::SelectionManager& selection;
    int indent = 0;

    juce::Label nameLabel;
    juce::TextButton armButton { juce::String::fromUTF8 ("\xe2\x97\x8f") }, muteButton { "M" }, soloButton { "S" },
                     autoButton { "A" }, inputButton { "In" }, fxButton { "FX" };
    IconButton monitorButton { tr ("Écouter l'entrée dans les enceintes / le casque"), IconButton::Icon::headphones };
    juce::Slider volume { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox },
                 pan    { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    LevelMeter meter;

    void timerCallback() override;
    void refreshButtons();
};

//==============================================================================
// En-tête de groupe : repli, nom, FX, mute/solo, volume, pan, vumètre
//==============================================================================
class GroupHeader : public juce::Component, private juce::Timer
{
public:
    GroupHeader (te::FolderTrack&, te::SelectionManager&, int depth);
    ~GroupHeader() override;

    te::FolderTrack& getGroup() { return *group; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void lookAndFeelChanged() override;

private:
    te::FolderTrack::Ptr group;
    te::SelectionManager& selection;
    int indent = 0;

    juce::Label nameLabel;
    juce::TextButton foldButton, muteButton { "M" }, soloButton { "S" }, fxButton { "FX" };
    juce::TextButton dummyArm;
    juce::Slider volume { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox },
                 pan    { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    LevelMeter meter;

    void timerCallback() override;
};

//==============================================================================
// En-tête de la piste master (en haut de l'arrangement)
//==============================================================================
class MasterHeader : public juce::Component, private juce::Timer
{
public:
    MasterHeader (te::Edit&, te::SelectionManager&);
    ~MasterHeader() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    te::Edit& edit;
    te::SelectionManager& selection;

    juce::TextButton fxButton { "FX" };
    juce::Label dbLabel;
    juce::Slider volume { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox },
                 pan    { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    LevelMeter meter;

    void timerCallback() override;
};
