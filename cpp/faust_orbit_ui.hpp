#pragma once

#include "faust_core_ui.hpp"
#include "faust_ui_parse.hpp"

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace faust_orbit {

using OrbitWidgetType = FaustInputWidgetType;

struct OrbitControl {
  Path path;
  OrbitWidgetType type {OrbitWidgetType::HSlider};
  std::string label;
  double min {0.0};
  double max {1.0};
  double step {0.0};
  std::string color;
  double x {0.0};
  double y {0.0};
  bool enabled {true};
};

struct OrbitState {
  double zoom {100.0};
  struct {
    double x {0.5};
    double y {0.5};
  } center;
  double innerRadius {20.0};
  double outerRadius {90.0};
  std::unordered_map<Path, OrbitControl> controls;
};

enum class OrbitPointerMode { Slider, Center, Outer };

struct OrbitHit {
  OrbitPointerMode mode {OrbitPointerMode::Slider};
  std::optional<Path> path;
};

struct OrbitTooltips {
  std::string centerButton;
  std::string randomButton;
  std::string randomMix;
  std::string zoomSelect;
  std::string hintSlider;
  std::string hintCenter;
  std::string hintOuter;
};

struct FaustOrbitUIOptions {
  std::string title {"Orbit UI"};
  std::function<void(const OrbitState&)> onOrbitStateChange;
  std::function<void()> onInteractionStart;
  std::function<void()> onInteractionEnd;
  std::unordered_set<Path> disabledPaths;
  OrbitTooltips tooltips;
  double viewportWidth {640.0};
  double viewportHeight {480.0};
};

class FaustOrbitUI : public FaustUICore {
public:
  explicit FaustOrbitUI(ParamChangeByUI paramChangeByUI, FaustOrbitUIOptions options = {});

  OrbitState getState() const;
  void setState(const OrbitState& state);

  OrbitState getOrbitState() const;
  void setOrbitState(const OrbitState& state);
  void setOrbitStateFromJson(const nlohmann::json& input);

  OrbitState buildControls(const std::vector<FaustUIItem>& ui);
  OrbitState buildControlsFromJson(const nlohmann::json& input);

  void setParamValue(const Path& path, ParamValue value);
  void setParams(const std::unordered_map<Path, ParamValue>& values);

  void setZoom(double percent);
  double getZoom() const;

  void setViewportSize(double width, double height);
  void center();
  void random(double c);
  std::optional<OrbitHit> hitTest(double x, double y) const;
  void setControlPosition(const Path& path, double x, double y, bool emitValue = true);
  void setCenterPosition(double x, double y, bool emitAllValues = true);
  void setOuterRadiusFromPoint(double x, double y, bool emitAllValues = true);

  void destroy();

protected:
  void flushRender() override;
  void emitState() override;

private:
  OrbitState buildControlsFromSpecs(const std::vector<OrbitControl>& controls);
  std::optional<OrbitState> normalizeStateFromJson(const nlohmann::json& state);
  void ensureRadii();
  void constrainControlPositions();
  double distanceFromValue(const OrbitControl& control, std::optional<double> value,
                           const OrbitState* stateOverride = nullptr) const;
  double valueFromPosition(const OrbitControl& control, double x, double y) const;
  bool isValueCompatibleWithCurrentPosition(const OrbitControl& control, double value) const;
  std::optional<std::pair<double, double>> positionFromValue(const Path& path, double value) const;
  void emitValueForControl(const OrbitControl& control);
  void emitValuesForAllControls();
  void warn(const std::string& code, const std::string& details) const;

  static double clamp(double value, double min, double max);
  static std::string colorFromPath(const std::string& path);

private:
  FaustOrbitUIOptions options_;
  OrbitState state_;
  std::vector<Path> controlOrder_;
  std::unordered_map<Path, double> paramValues_;

  double baseWidth_ {1.0};
  double baseHeight_ {1.0};
  std::optional<double> initialOuterRadius_;
  bool destroyed_ {false};
};

} // namespace faust_orbit
