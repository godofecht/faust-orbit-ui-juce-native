#pragma once

#include "faust_orbit_ui.hpp"

#if __has_include(<juce_gui_basics/juce_gui_basics.h>)
#include <juce_gui_basics/juce_gui_basics.h>
#define FAUST_ORBIT_HAS_JUCE 1
#else
#define FAUST_ORBIT_HAS_JUCE 0
#endif

namespace faust_orbit {

#if FAUST_ORBIT_HAS_JUCE
class FaustOrbitJuceComponent : public juce::Component {
public:
  explicit FaustOrbitJuceComponent(FaustOrbitUI engine);

  FaustOrbitUI& engine();
  const FaustOrbitUI& engine() const;

  void paint(juce::Graphics& g) override;
  void resized() override;
  void mouseDown(const juce::MouseEvent& event) override;
  void mouseDrag(const juce::MouseEvent& event) override;
  void mouseUp(const juce::MouseEvent& event) override;
  void mouseMove(const juce::MouseEvent& event) override;
  void mouseExit(const juce::MouseEvent&) override;

private:
  juce::Point<float> toWorld(const juce::Point<float>& p) const;
  void updateCursor(const std::optional<OrbitPointerMode>& mode);

private:
  FaustOrbitUI engine_;
  std::optional<OrbitHit> activeHit_;
  std::optional<OrbitHit> hoverHit_;
};
#endif

} // namespace faust_orbit
