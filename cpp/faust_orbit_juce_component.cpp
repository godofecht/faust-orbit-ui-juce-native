#include "faust_orbit_juce_component.hpp"

#if FAUST_ORBIT_HAS_JUCE

#include <cmath>

namespace faust_orbit {

namespace {
juce::Colour colourFromCssHsl(const std::string& css) {
  if (css.rfind("hsl(", 0) != 0) return juce::Colours::skyblue;
  const auto firstSpace = css.find(' ');
  if (firstSpace == std::string::npos) return juce::Colours::skyblue;
  const auto hueToken = css.substr(4, firstSpace - 4);
  const float hue = std::fmod(std::abs(std::stof(hueToken)), 360.0f) / 360.0f;
  return juce::Colour::fromHSV(hue, 0.68f, 0.92f, 1.0f);
}
} // namespace

FaustOrbitJuceComponent::FaustOrbitJuceComponent(FaustOrbitUI engine)
    : engine_(std::move(engine)) {
  setWantsKeyboardFocus(true);
}

FaustOrbitUI& FaustOrbitJuceComponent::engine() { return engine_; }
const FaustOrbitUI& FaustOrbitJuceComponent::engine() const { return engine_; }

void FaustOrbitJuceComponent::paint(juce::Graphics& g) {
  const auto st = engine_.getOrbitState();
  g.fillAll(juce::Colour(0xff111111));

  const float gridStep = static_cast<float>(std::max(8.0, st.outerRadius / 2.0));
  g.setColour(juce::Colours::white.withAlpha(0.06f));
  for (float x = static_cast<float>(st.center.x); x <= static_cast<float>(getWidth()); x += gridStep) {
    g.drawVerticalLine(static_cast<int>(x), 0.0f, static_cast<float>(getHeight()));
  }
  for (float x = static_cast<float>(st.center.x) - gridStep; x >= 0.0f; x -= gridStep) {
    g.drawVerticalLine(static_cast<int>(x), 0.0f, static_cast<float>(getHeight()));
  }
  for (float y = static_cast<float>(st.center.y); y <= static_cast<float>(getHeight()); y += gridStep) {
    g.drawHorizontalLine(static_cast<int>(y), 0.0f, static_cast<float>(getWidth()));
  }
  for (float y = static_cast<float>(st.center.y) - gridStep; y >= 0.0f; y -= gridStep) {
    g.drawHorizontalLine(static_cast<int>(y), 0.0f, static_cast<float>(getWidth()));
  }

  g.setColour(juce::Colours::white.withAlpha(0.22f));
  g.drawEllipse(static_cast<float>(st.center.x - st.outerRadius),
                static_cast<float>(st.center.y - st.outerRadius),
                static_cast<float>(st.outerRadius * 2.0),
                static_cast<float>(st.outerRadius * 2.0), 1.5f);

  g.setColour(juce::Colours::white.withAlpha(0.16f));
  g.fillEllipse(static_cast<float>(st.center.x - st.innerRadius),
                static_cast<float>(st.center.y - st.innerRadius),
                static_cast<float>(st.innerRadius * 2.0),
                static_cast<float>(st.innerRadius * 2.0));

  g.setColour(juce::Colours::white.withAlpha(0.8f));
  g.drawLine(static_cast<float>(st.center.x - 6.0), static_cast<float>(st.center.y),
             static_cast<float>(st.center.x + 6.0), static_cast<float>(st.center.y), 1.0f);
  g.drawLine(static_cast<float>(st.center.x), static_cast<float>(st.center.y - 6.0),
             static_cast<float>(st.center.x), static_cast<float>(st.center.y + 6.0), 1.0f);

  g.setFont(juce::Font(11.0f));
  for (const auto& [_, control] : st.controls) {
    const auto c = control.enabled ? colourFromCssHsl(control.color) : juce::Colours::grey;
    g.setColour(c);
    g.fillEllipse(static_cast<float>(control.x - 8.0), static_cast<float>(control.y - 8.0), 16.0f, 16.0f);
    g.setColour(juce::Colours::black.withAlpha(0.7f));
    g.drawEllipse(static_cast<float>(control.x - 8.0), static_cast<float>(control.y - 8.0), 16.0f, 16.0f, 1.0f);
    g.setColour(control.enabled ? juce::Colours::white.withAlpha(0.9f) : juce::Colours::grey.withAlpha(0.8f));
    g.drawText(control.label, static_cast<int>(control.x + 10.0), static_cast<int>(control.y - 15.0), 100, 20,
               juce::Justification::left, false);
  }
}

void FaustOrbitJuceComponent::resized() {
  engine_.setViewportSize(static_cast<double>(getWidth()), static_cast<double>(getHeight()));
}

void FaustOrbitJuceComponent::mouseDown(const juce::MouseEvent& event) {
  const auto p = toWorld(event.position);
  const auto hit = engine_.hitTest(p.x, p.y);
  if (!hit.has_value()) return;
  activeHit_ = hit;
  updateCursor(hit->mode);
}

void FaustOrbitJuceComponent::mouseDrag(const juce::MouseEvent& event) {
  if (!activeHit_.has_value()) return;
  const auto p = toWorld(event.position);
  if (activeHit_->mode == OrbitPointerMode::Slider && activeHit_->path.has_value()) {
    engine_.setControlPosition(*activeHit_->path, p.x, p.y, true);
    repaint();
    return;
  }
  if (activeHit_->mode == OrbitPointerMode::Center) {
    engine_.setCenterPosition(p.x, p.y, true);
    repaint();
    return;
  }
  if (activeHit_->mode == OrbitPointerMode::Outer) {
    engine_.setOuterRadiusFromPoint(p.x, p.y, true);
    repaint();
  }
}

void FaustOrbitJuceComponent::mouseUp(const juce::MouseEvent&) {
  activeHit_.reset();
  updateCursor(std::nullopt);
}

void FaustOrbitJuceComponent::mouseMove(const juce::MouseEvent& event) {
  const auto p = toWorld(event.position);
  hoverHit_ = engine_.hitTest(p.x, p.y);
  if (!activeHit_.has_value()) {
    if (hoverHit_.has_value()) updateCursor(hoverHit_->mode);
    else updateCursor(std::nullopt);
  }
}

void FaustOrbitJuceComponent::mouseExit(const juce::MouseEvent&) {
  hoverHit_.reset();
  if (!activeHit_.has_value()) updateCursor(std::nullopt);
}

juce::Point<float> FaustOrbitJuceComponent::toWorld(const juce::Point<float>& p) const {
  return p;
}

void FaustOrbitJuceComponent::updateCursor(const std::optional<OrbitPointerMode>& mode) {
  if (!mode.has_value()) {
    setMouseCursor(juce::MouseCursor::NormalCursor);
    return;
  }
  if (*mode == OrbitPointerMode::Slider) {
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    return;
  }
  if (*mode == OrbitPointerMode::Center) {
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    return;
  }
  setMouseCursor(juce::MouseCursor::UpDownLeftRightResizeCursor);
}

} // namespace faust_orbit

#endif
