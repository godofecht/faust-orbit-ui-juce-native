#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <faust_orbit_ui/faust_orbit_ui.h>

class FaustOrbitPluginAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
  explicit FaustOrbitPluginAudioProcessorEditor(FaustOrbitPluginAudioProcessor&);
  ~FaustOrbitPluginAudioProcessorEditor() override;

  void paint(juce::Graphics&) override;
  void resized() override;
  bool keyPressed(const juce::KeyPress& key) override;

private:
  void timerCallback() override;
  void pushHostParamsToOrbit();
  double currentRandomMix() const;
  double currentZoom() const;

  FaustOrbitPluginAudioProcessor& processor_;
  std::unique_ptr<faust_orbit::FaustOrbitJuceComponent> orbit_;
  juce::Label title_;
  juce::TextButton centerButton_ {"Center"};
  juce::TextButton randomButton_ {"Random"};
  juce::ComboBox randomMix_;
  juce::ComboBox zoom_;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FaustOrbitPluginAudioProcessorEditor)
};
