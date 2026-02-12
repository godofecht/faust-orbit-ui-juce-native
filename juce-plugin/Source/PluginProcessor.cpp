#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace {
const char* kDefaultUiJson = R"json(
[
  {
    "type": "vgroup",
    "label": "synth",
    "items": [
      { "type": "hslider", "label": "frequency", "address": "/synth/frequency", "init": 440, "min": 20, "max": 2000, "step": 1 },
      { "type": "hslider", "label": "pressure", "address": "/synth/pressure", "init": 0.5, "min": 0, "max": 1, "step": 0.01 },
      { "type": "hslider", "label": "brightness", "address": "/synth/brightness", "init": 0.35, "min": 0, "max": 1, "step": 0.01 },
      { "type": "checkbox", "label": "bypass", "address": "/synth/bypass" },
      { "type": "button", "label": "trigger", "address": "/synth/trigger" },
      {
        "type": "hgroup",
        "label": "mod",
        "items": [
          { "type": "nentry", "label": "amount", "address": "/synth/mod/amount", "init": 0.2, "min": 0, "max": 1, "step": 0.01 },
          { "type": "nentry", "label": "rate", "address": "/synth/mod/rate", "init": 2, "min": 0.1, "max": 20, "step": 0.1 }
        ]
      }
    ]
  }
]
)json";

bool isControlType(const juce::String& type) {
  return type == "hslider" || type == "vslider" || type == "nentry" || type == "button" || type == "checkbox";
}

juce::var getPropertyOr(const juce::DynamicObject& obj, const juce::Identifier& key, const juce::var& fallback) {
  return obj.hasProperty(key) ? obj.getProperty(key) : fallback;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout
FaustOrbitPluginAudioProcessor::createParameterLayout(std::vector<PathSpec>& outSpecs) {
  juce::AudioProcessorValueTreeState::ParameterLayout layout;
  const juce::var parsed = juce::JSON::parse(kDefaultUiJson);
  if (!parsed.isArray()) return layout;

  for (const auto& root : *parsed.getArray()) collectPathSpecs(root, outSpecs);

  for (const auto& spec : outSpecs) {
    if (spec.isBoolean) {
      layout.add(std::make_unique<juce::AudioParameterBool>(spec.path, spec.label, spec.init >= 0.5f));
      continue;
    }
    juce::NormalisableRange<float> range(spec.min, spec.max, spec.step <= 0.0f ? 0.0f : spec.step);
    layout.add(std::make_unique<juce::AudioParameterFloat>(spec.path, spec.label, range, spec.init));
  }
  return layout;
}

void FaustOrbitPluginAudioProcessor::collectPathSpecs(const juce::var& node, std::vector<PathSpec>& outSpecs) {
  const auto* obj = node.getDynamicObject();
  if (obj == nullptr) return;
  const juce::String type = obj->getProperty("type").toString();
  if (isControlType(type)) {
    const juce::String path = obj->hasProperty("address") ? obj->getProperty("address").toString()
                                                           : obj->getProperty("path").toString();
    if (path.isEmpty()) return;
    PathSpec spec;
    spec.path = path;
    spec.label = obj->hasProperty("label") ? obj->getProperty("label").toString() : path;
    spec.widgetType = type;
    spec.min = static_cast<float>(getPropertyOr(*obj, "min", 0.0));
    spec.max = static_cast<float>(getPropertyOr(*obj, "max", 1.0));
    spec.step = static_cast<float>(getPropertyOr(*obj, "step", 0.01));
    spec.init = static_cast<float>(getPropertyOr(*obj, "init", spec.min));
    spec.isBoolean = type == "button" || type == "checkbox";
    if (spec.isBoolean) {
      spec.min = 0.0f;
      spec.max = 1.0f;
      spec.step = 1.0f;
    }
    spec.init = juce::jlimit(spec.min, spec.max, spec.init);
    outSpecs.push_back(spec);
    return;
  }

  if (obj->hasProperty("items")) {
    const juce::var items = obj->getProperty("items");
    if (items.isArray()) {
      for (const auto& child : *items.getArray()) collectPathSpecs(child, outSpecs);
    }
  }
}

FaustOrbitPluginAudioProcessor::FaustOrbitPluginAudioProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "Params", createParameterLayout(pathSpecs_)),
      uiDescription_(juce::JSON::parse(kDefaultUiJson)) {}

FaustOrbitPluginAudioProcessor::~FaustOrbitPluginAudioProcessor() = default;

const juce::String FaustOrbitPluginAudioProcessor::getName() const { return JucePlugin_Name; }
bool FaustOrbitPluginAudioProcessor::acceptsMidi() const { return false; }
bool FaustOrbitPluginAudioProcessor::producesMidi() const { return false; }
bool FaustOrbitPluginAudioProcessor::isMidiEffect() const { return false; }
double FaustOrbitPluginAudioProcessor::getTailLengthSeconds() const { return 0.0; }
int FaustOrbitPluginAudioProcessor::getNumPrograms() { return 1; }
int FaustOrbitPluginAudioProcessor::getCurrentProgram() { return 0; }
void FaustOrbitPluginAudioProcessor::setCurrentProgram(int) {}
const juce::String FaustOrbitPluginAudioProcessor::getProgramName(int) { return {}; }
void FaustOrbitPluginAudioProcessor::changeProgramName(int, const juce::String&) {}
bool FaustOrbitPluginAudioProcessor::hasEditor() const { return true; }

void FaustOrbitPluginAudioProcessor::prepareToPlay(double, int) {}
void FaustOrbitPluginAudioProcessor::releaseResources() {}

bool FaustOrbitPluginAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
  if (layouts.getMainInputChannelSet() != layouts.getMainOutputChannelSet()) return false;
  return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
      || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void FaustOrbitPluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
  juce::ScopedNoDenormals noDenormals;
  for (int channel = getTotalNumInputChannels(); channel < getTotalNumOutputChannels(); ++channel) {
    buffer.clear(channel, 0, buffer.getNumSamples());
  }
}

void FaustOrbitPluginAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
  if (auto xml = apvts_.copyState().createXml()) copyXmlToBinary(*xml, destData);
}

void FaustOrbitPluginAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
  std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
  if (xmlState == nullptr) return;
  if (!xmlState->hasTagName(apvts_.state.getType())) return;
  apvts_.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessorEditor* FaustOrbitPluginAudioProcessor::createEditor() {
  return new FaustOrbitPluginAudioProcessorEditor(*this);
}

juce::var FaustOrbitPluginAudioProcessor::getUiDescription() const { return uiDescription_; }
const std::vector<FaustOrbitPluginAudioProcessor::PathSpec>& FaustOrbitPluginAudioProcessor::getPathSpecs() const {
  return pathSpecs_;
}

void FaustOrbitPluginAudioProcessor::forEachPathParameter(
    const std::function<void(const juce::String&, juce::RangedAudioParameter&)>& fn) {
  for (const auto& spec : pathSpecs_) {
    if (auto* p = apvts_.getParameter(spec.path)) fn(spec.path, *p);
  }
}

void FaustOrbitPluginAudioProcessor::setParameterFromPath(const juce::String& path, float value) {
  auto* param = apvts_.getParameter(path);
  if (param == nullptr) return;
  const auto range = param->getNormalisableRange();
  const float clamped = juce::jlimit(range.start, range.end, value);
  const float norm = range.convertTo0to1(clamped);
  param->beginChangeGesture();
  param->setValueNotifyingHost(norm);
  param->endChangeGesture();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FaustOrbitPluginAudioProcessor(); }
