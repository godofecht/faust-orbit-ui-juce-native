#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <vector>

class FaustOrbitPluginAudioProcessor : public juce::AudioProcessor {
public:
  struct PathSpec {
    juce::String path;
    juce::String label;
    juce::String widgetType {"hslider"};
    float init {0.0f};
    float min {0.0f};
    float max {1.0f};
    float step {0.01f};
    bool isBoolean {false};
  };

  FaustOrbitPluginAudioProcessor();
  ~FaustOrbitPluginAudioProcessor() override;

  void prepareToPlay(double sampleRate, int samplesPerBlock) override;
  void releaseResources() override;
  bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override;

  const juce::String getName() const override;
  bool acceptsMidi() const override;
  bool producesMidi() const override;
  bool isMidiEffect() const override;
  double getTailLengthSeconds() const override;

  int getNumPrograms() override;
  int getCurrentProgram() override;
  void setCurrentProgram(int index) override;
  const juce::String getProgramName(int index) override;
  void changeProgramName(int index, const juce::String& newName) override;

  void getStateInformation(juce::MemoryBlock& destData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  juce::var getUiDescription() const;
  const std::vector<PathSpec>& getPathSpecs() const;
  void forEachPathParameter(const std::function<void(const juce::String&, juce::RangedAudioParameter&)>& fn);
  void setParameterFromPath(const juce::String& path, float value);

private:
  static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout(
      std::vector<PathSpec>& outSpecs);
  static void collectPathSpecs(const juce::var& node, std::vector<PathSpec>& outSpecs);

  std::vector<PathSpec> pathSpecs_;
  juce::AudioProcessorValueTreeState apvts_;
  juce::var uiDescription_;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FaustOrbitPluginAudioProcessor)
};
