#include "PluginEditor.h"

namespace {
faust_orbit::FaustWidgetType widgetTypeFromString(const juce::String& type) {
  return faust_orbit::parseFaustWidgetType(type.toStdString());
}
} // namespace

FaustOrbitPluginAudioProcessorEditor::FaustOrbitPluginAudioProcessorEditor(
    FaustOrbitPluginAudioProcessor& p)
    : AudioProcessorEditor(&p), processor_(p) {
  setWantsKeyboardFocus(true);
  setSize(980, 620);

  faust_orbit::FaustOrbitUIOptions options;
  options.title = "Orbit Plugin";
  options.viewportWidth = 980.0;
  options.viewportHeight = 580.0;
  options.onInteractionStart = []() {};
  options.onInteractionEnd = []() {};

  faust_orbit::FaustOrbitUI engine(
      [this](const faust_orbit::Path& path, faust_orbit::ParamValue value) {
        processor_.setParameterFromPath(path, static_cast<float>(value));
      },
      std::move(options));
  orbit_ = std::make_unique<faust_orbit::FaustOrbitJuceComponent>(std::move(engine));

  std::vector<faust_orbit::FaustUIItem> controls;
  controls.reserve(processor_.getPathSpecs().size());
  for (const auto& spec : processor_.getPathSpecs()) {
    faust_orbit::FaustUIItem item;
    item.path = spec.path.toStdString();
    item.type = widgetTypeFromString(spec.widgetType);
    item.label = spec.label.toStdString();
    item.min = spec.min;
    item.max = spec.max;
    item.step = spec.step;
    controls.push_back(std::move(item));
  }

  if (controls.empty()) {
    processor_.forEachPathParameter([&](const juce::String& path, juce::RangedAudioParameter& parameter) {
      const auto range = parameter.getNormalisableRange();
      faust_orbit::FaustUIItem item;
      item.path = path.toStdString();
      item.type = faust_orbit::parseFaustWidgetType("hslider");
      item.label = parameter.getName(64).toStdString();
      item.min = range.start;
      item.max = range.end;
      item.step = range.interval > 0.0f ? range.interval : (range.end - range.start) / 256.0f;
      if (item.max <= item.min) item.max = item.min + 1.0;
      controls.push_back(std::move(item));
    });
  }

  orbit_->engine().setOrbitState(orbit_->engine().buildControls(controls));

  title_.setText("Orbit UI", juce::dontSendNotification);
  title_.setFont(juce::Font(13.0f, juce::Font::bold));
  title_.setColour(juce::Label::textColourId, juce::Colour(0xffb9ccdf));
  title_.setJustificationType(juce::Justification::centredLeft);
  addAndMakeVisible(title_);

  randomMix_.addItem("0.25", 1);
  randomMix_.addItem("0.5", 2);
  randomMix_.addItem("0.75", 3);
  randomMix_.addItem("1.0", 4);
  randomMix_.setSelectedId(2);
  addAndMakeVisible(randomMix_);

  zoom_.addItem("75%", 1);
  zoom_.addItem("100%", 2);
  zoom_.addItem("125%", 3);
  zoom_.addItem("150%", 4);
  zoom_.addItem("200%", 5);
  zoom_.setSelectedId(2);
  addAndMakeVisible(zoom_);

  centerButton_.onClick = [this]() {
    orbit_->engine().center();
    orbit_->repaint();
  };
  addAndMakeVisible(centerButton_);

  randomButton_.onClick = [this]() {
    orbit_->engine().random(currentRandomMix());
    orbit_->repaint();
  };
  addAndMakeVisible(randomButton_);

  zoom_.onChange = [this]() {
    orbit_->engine().setZoom(currentZoom());
    orbit_->repaint();
  };

  addAndMakeVisible(*orbit_);
  resized();
  startTimerHz(30);
}

FaustOrbitPluginAudioProcessorEditor::~FaustOrbitPluginAudioProcessorEditor() { stopTimer(); }

void FaustOrbitPluginAudioProcessorEditor::paint(juce::Graphics& g) {
  g.fillAll(juce::Colour(0xff0d1016));
  g.setColour(juce::Colour(0xff263242));
  g.drawLine(0.0f, 44.0f, static_cast<float>(getWidth()), 44.0f, 1.0f);
}

void FaustOrbitPluginAudioProcessorEditor::resized() {
  auto area = getLocalBounds();
  auto header = area.removeFromTop(44).reduced(10, 7);

  title_.setBounds(header.removeFromLeft(220));
  header.removeFromLeft(8);
  centerButton_.setBounds(header.removeFromLeft(80));
  header.removeFromLeft(8);
  randomButton_.setBounds(header.removeFromLeft(84));
  header.removeFromLeft(8);
  randomMix_.setBounds(header.removeFromLeft(76));
  header.removeFromLeft(8);
  zoom_.setBounds(header.removeFromLeft(86));

  if (orbit_ != nullptr) {
    orbit_->setBounds(area);
    orbit_->engine().setViewportSize(static_cast<double>(area.getWidth()), static_cast<double>(area.getHeight()));
    orbit_->engine().center();
    orbit_->repaint();
  }
}

bool FaustOrbitPluginAudioProcessorEditor::keyPressed(const juce::KeyPress& key) {
  if (key.getTextCharacter() == 'r' || key.getTextCharacter() == 'R') {
    orbit_->engine().random(currentRandomMix());
    orbit_->repaint();
    return true;
  }
  return false;
}

void FaustOrbitPluginAudioProcessorEditor::timerCallback() {
  if (orbit_ != nullptr && (orbit_->getWidth() <= 1 || orbit_->getHeight() <= 1)) {
    auto area = getLocalBounds();
    area.removeFromTop(44);
    orbit_->setBounds(area);
    orbit_->engine().setViewportSize(static_cast<double>(area.getWidth()), static_cast<double>(area.getHeight()));
    orbit_->engine().center();
    orbit_->repaint();
  }
  pushHostParamsToOrbit();
}

void FaustOrbitPluginAudioProcessorEditor::pushHostParamsToOrbit() {
  if (orbit_ == nullptr) return;
  processor_.forEachPathParameter([this](const juce::String& path, juce::RangedAudioParameter& parameter) {
    const auto value = parameter.convertFrom0to1(parameter.getValue());
    orbit_->engine().setParamValue(path.toStdString(), value);
  });
  orbit_->repaint();
}

double FaustOrbitPluginAudioProcessorEditor::currentRandomMix() const {
  switch (randomMix_.getSelectedId()) {
    case 1: return 0.25;
    case 2: return 0.5;
    case 3: return 0.75;
    case 4: return 1.0;
    default: return 0.5;
  }
}

double FaustOrbitPluginAudioProcessorEditor::currentZoom() const {
  switch (zoom_.getSelectedId()) {
    case 1: return 75.0;
    case 2: return 100.0;
    case 3: return 125.0;
    case 4: return 150.0;
    case 5: return 200.0;
    default: return 100.0;
  }
}
