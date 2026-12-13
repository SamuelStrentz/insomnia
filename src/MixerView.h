#pragma once

#include "TrackControls.h"

//==============================================================================
// Tranche de console : piste audio, bus, groupe ou master (track == nullptr)
//==============================================================================
class ChannelStrip : public juce::Component, private juce::Timer
{
public:
    ChannelStrip (te::Edit&, te::SelectionManager&, te::Track* track);
    ~ChannelStrip() override;

    static constexpr int width = 100;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void lookAndFeelChanged() override;

private:
    te::Edit& edit;
    te::SelectionManager& selection;
    te::Track::Ptr track;

    juce::Label nameLabel, dbLabel;
    juce::TextButton fxButton { "FX" }, addSendButton { "+ Envoi" }, inputButton { "In" },
                     armButton { juce::String::fromUTF8 ("\xe2\x97\x8f") }, muteButton { "M" }, soloButton { "S" };
    juce::Slider pan    { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox },
                 fader  { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    LevelMeter meter;

    struct SendRow
    {
        te::Plugin::Ptr send;
        te::AuxSendPlugin* get() const { return dynamic_cast<te::AuxSendPlugin*> (send.get()); }
        juce::Slider knob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        juce::Label label;
    };
    juce::OwnedArray<SendRow> sendRows;

    bool isMaster() const              { return track == nullptr; }
    te::AudioTrack* audio() const      { return dynamic_cast<te::AudioTrack*> (track.get()); }
    te::FolderTrack* groupTrack() const { return dynamic_cast<te::FolderTrack*> (track.get()); }
    bool isBus() const                 { return audio() != nullptr && Helpers::isBus (*audio()); }
    juce::String parentName() const;
    te::VolumeAndPanPlugin* getVolume() const;
    void rebuildSends();
    void timerCallback() override;
};

//==============================================================================
// Table de mixage : master fixe à gauche, puis les pistes (défilement horizontal)
//==============================================================================
class MixerView : public juce::Component,
                  private juce::ValueTree::Listener,
                  private juce::AsyncUpdater,
                  private juce::ChangeListener
{
public:
    MixerView (te::Edit&, te::SelectionManager&);
    ~MixerView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    te::Edit& edit;
    te::SelectionManager& selection;

    ChannelStrip master { edit, selection, nullptr };
    juce::Viewport viewport;
    juce::Component stripsHolder;
    juce::OwnedArray<ChannelStrip> strips;

    void rebuild();
    void handleAsyncUpdate() override { rebuild(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override;
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override;
    void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override;
};
