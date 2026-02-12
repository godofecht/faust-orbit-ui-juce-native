#include "faust_orbit_ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <stdexcept>

namespace faust_orbit {

namespace {
constexpr double kPi = 3.14159265358979323846;

bool isInputType(const FaustWidgetType& type) {
  return type.kind == FaustWidgetType::Kind::Input;
}

bool isBooleanLike(OrbitWidgetType t) {
  return t == OrbitWidgetType::Button || t == OrbitWidgetType::Checkbox;
}

} // namespace

FaustOrbitUI::FaustOrbitUI(ParamChangeByUI paramChangeByUI, FaustOrbitUIOptions options)
    : FaustUICore(std::move(paramChangeByUI)), options_(std::move(options)) {
  baseWidth_ = clamp(options_.viewportWidth, 1.0, 1e9);
  baseHeight_ = clamp(options_.viewportHeight, 1.0, 1e9);
  state_.zoom = 100.0;
  state_.center = {0.5, 0.5};
  state_.innerRadius = 20.0;
  state_.outerRadius = 90.0;
  std::srand(static_cast<unsigned int>(std::time(nullptr)));
  center();
}

OrbitState FaustOrbitUI::getState() const { return getOrbitState(); }

void FaustOrbitUI::setState(const OrbitState& state) { setOrbitState(state); }

OrbitState FaustOrbitUI::getOrbitState() const { return state_; }

void FaustOrbitUI::setOrbitState(const OrbitState& state) {
  state_ = state;
  initialOuterRadius_ = state_.outerRadius;
  controlOrder_.clear();
  controlOrder_.reserve(state_.controls.size());
  for (const auto& [path, _] : state_.controls) controlOrder_.push_back(path);
  ensureRadii();
  constrainControlPositions();
  requestRender();
  requestStateEmit();
}

void FaustOrbitUI::setOrbitStateFromJson(const nlohmann::json& input) {
#if FAUST_ORBIT_HAS_JSON
  const auto normalized = normalizeStateFromJson(input);
  if (!normalized.has_value()) {
    warn("invalid_orbit_state", input.dump());
    return;
  }
  setOrbitState(*normalized);
#else
  (void)input;
  warn("json_disabled", "Install nlohmann/json.hpp to use setOrbitStateFromJson");
#endif
}

OrbitState FaustOrbitUI::buildControls(const std::vector<FaustUIItem>& ui) {
  std::vector<OrbitControl> controls;
  controls.reserve(ui.size());
  for (const auto& item : ui) {
    if (!isInputType(item.type)) continue;
    OrbitControl c;
    c.path = item.path;
    c.type = item.type.input;
    c.label = item.label;
    c.min = item.min;
    c.max = item.max;
    c.step = item.step;
    c.color = colorFromPath(c.path);
    controls.push_back(c);
  }
  return buildControlsFromSpecs(controls);
}

OrbitState FaustOrbitUI::buildControlsFromJson(const nlohmann::json& input) {
#if FAUST_ORBIT_HAS_JSON
  return buildControls(parseFaustUiControlsFromJson(input));
#else
  (void)input;
  throw std::runtime_error("JSON support is disabled. Install nlohmann/json.hpp.");
#endif
}

OrbitState FaustOrbitUI::buildControlsFromSpecs(const std::vector<OrbitControl>& controls) {
  OrbitState next = getOrbitState();
  next.controls.clear();
  controlOrder_.clear();
  controlOrder_.reserve(controls.size());
  for (const auto& c : controls) controlOrder_.push_back(c.path);

  const int count = std::max(1, static_cast<int>(controls.size()));
  for (int index = 0; index < static_cast<int>(controls.size()); ++index) {
    const auto& control = controls[static_cast<size_t>(index)];
    OrbitControl out = control;
    const auto prevIt = state_.controls.find(control.path);
    const bool hasPrev = prevIt != state_.controls.end();

    out.enabled = hasPrev ? prevIt->second.enabled : options_.disabledPaths.count(control.path) == 0;
    if (hasPrev && !prevIt->second.color.empty()) out.color = prevIt->second.color;
    if (hasPrev && !prevIt->second.label.empty()) out.label = prevIt->second.label;
    if (hasPrev && std::isfinite(prevIt->second.step)) out.step = prevIt->second.step;

    if (hasPrev && std::isfinite(prevIt->second.x) && std::isfinite(prevIt->second.y)) {
      out.x = prevIt->second.x;
      out.y = prevIt->second.y;
    } else {
      const double angle = (static_cast<double>(index) / static_cast<double>(count)) * 2.0 * kPi - (kPi / 2.0);
      const auto paramIt = paramValues_.find(control.path);
      const double current = (paramIt != paramValues_.end() && std::isfinite(paramIt->second)) ? paramIt->second : control.min;
      const double distance = distanceFromValue(out, current, &next);
      out.x = next.center.x + std::cos(angle) * distance;
      out.y = next.center.y + std::sin(angle) * distance;
    }

    next.controls[out.path] = out;
  }

  return next;
}

void FaustOrbitUI::setParamValue(const Path& path, ParamValue value) {
  if (path.empty() || !std::isfinite(value)) return;
  auto it = state_.controls.find(path);
  paramValues_[path] = value;
  if (it == state_.controls.end()) return;
  if (!it->second.enabled) return;
  if (isValueCompatibleWithCurrentPosition(it->second, value)) return;
  const auto p = positionFromValue(path, value);
  if (!p.has_value()) return;
  it->second.x = p->first;
  it->second.y = p->second;
  requestRender();
}

void FaustOrbitUI::setParams(const std::unordered_map<Path, ParamValue>& values) {
  transaction([&]() {
    for (const auto& [path, value] : values) setParamValue(path, value);
  });
}

void FaustOrbitUI::setZoom(double percent) {
  const double zoom = std::isfinite(percent) ? clamp(std::round(percent), 50.0, 300.0) : 100.0;
  if (zoom == state_.zoom) return;
  state_.zoom = zoom;
  requestRender();
  requestStateEmit();
}

double FaustOrbitUI::getZoom() const { return state_.zoom; }

void FaustOrbitUI::setViewportSize(double width, double height) {
  baseWidth_ = clamp(width, 1.0, 1e9);
  baseHeight_ = clamp(height, 1.0, 1e9);
  ensureRadii();
  constrainControlPositions();
  requestRender();
}

void FaustOrbitUI::center() {
  state_.center = {baseWidth_ / 2.0, baseHeight_ / 2.0};
  const double defaultOuter = std::max(60.0, std::min(baseWidth_, baseHeight_) * 0.36);
  state_.outerRadius = defaultOuter;
  initialOuterRadius_ = defaultOuter;
  state_.innerRadius = std::max(14.0, defaultOuter * 0.18);

  int index = 0;
  const int count = std::max(1, static_cast<int>(state_.controls.size()));
  for (auto& [path, control] : state_.controls) {
    const double angle = (static_cast<double>(index) / static_cast<double>(count)) * 2.0 * kPi - (kPi / 2.0);
    const auto paramIt = paramValues_.find(path);
    const double pv = paramIt == paramValues_.end() ? control.min : paramIt->second;
    const double distance = distanceFromValue(control, pv);
    control.x = state_.center.x + std::cos(angle) * distance;
    control.y = state_.center.y + std::sin(angle) * distance;
    ++index;
  }
  ensureRadii();
  constrainControlPositions();
  requestRender();
  requestStateEmit();
}

void FaustOrbitUI::random(double c) {
  const double mix = clamp(c, 0.0, 1.0);
  if (options_.onInteractionStart) {
    try {
      options_.onInteractionStart();
    } catch (...) {
    }
  }
  transaction([&]() {
    for (auto& [_, control] : state_.controls) {
      if (!control.enabled) continue;
      const auto paramIt = paramValues_.find(control.path);
      const double v0 = (paramIt != paramValues_.end() && std::isfinite(paramIt->second))
                            ? paramIt->second
                            : valueFromPosition(control, control.x, control.y);
      const double r = static_cast<double>(std::rand()) / static_cast<double>(RAND_MAX);
      double v1 = (mix * (control.min + r * (control.max - control.min))) + ((1.0 - mix) * v0);
      if (!isBooleanLike(control.type) && control.step > 0.0) {
        const double steps = std::round((v1 - control.min) / control.step);
        v1 = control.min + steps * control.step;
      }
      v1 = clamp(v1, control.min, control.max);
      const auto p = positionFromValue(control.path, v1);
      if (!p.has_value()) continue;
      control.x = p->first;
      control.y = p->second;
      emitValueForControl(control);
    }
    requestRender();
    requestStateEmit();
  });
  if (options_.onInteractionEnd) {
    try {
      options_.onInteractionEnd();
    } catch (...) {
    }
  }
}

std::optional<OrbitHit> FaustOrbitUI::hitTest(double x, double y) const {
  for (const auto& [path, c] : state_.controls) {
    const double d = std::hypot(c.x - x, c.y - y);
    if (d <= 12.0) {
      OrbitHit hit;
      hit.mode = OrbitPointerMode::Slider;
      hit.path = path;
      return hit;
    }
  }
  const double centerDistance = std::hypot(state_.center.x - x, state_.center.y - y);
  if (centerDistance <= state_.innerRadius + 6.0) {
    OrbitHit hit;
    hit.mode = OrbitPointerMode::Center;
    return hit;
  }
  if (std::fabs(centerDistance - state_.outerRadius) <= 8.0) {
    OrbitHit hit;
    hit.mode = OrbitPointerMode::Outer;
    return hit;
  }
  return std::nullopt;
}

void FaustOrbitUI::setControlPosition(const Path& path, double x, double y, bool emitValue) {
  auto it = state_.controls.find(path);
  if (it == state_.controls.end()) return;
  it->second.x = clamp(x, 0.0, baseWidth_);
  it->second.y = clamp(y, 0.0, baseHeight_);
  if (emitValue) emitValueForControl(it->second);
  requestRender();
  requestStateEmit();
}

void FaustOrbitUI::setCenterPosition(double x, double y, bool emitAllValues) {
  state_.center.x = clamp(x, 0.0, baseWidth_);
  state_.center.y = clamp(y, 0.0, baseHeight_);
  ensureRadii();
  if (emitAllValues) emitValuesForAllControls();
  requestRender();
  requestStateEmit();
}

void FaustOrbitUI::setOuterRadiusFromPoint(double x, double y, bool emitAllValues) {
  state_.outerRadius = std::hypot(x - state_.center.x, y - state_.center.y);
  ensureRadii();
  if (emitAllValues) emitValuesForAllControls();
  requestRender();
  requestStateEmit();
}

void FaustOrbitUI::destroy() {
  destroyed_ = true;
  FaustUICore::destroy();
}

void FaustOrbitUI::flushRender() {
  // Non-DOM C++ port: render integration is host-owned.
}

void FaustOrbitUI::emitState() {
  if (!options_.onOrbitStateChange) return;
  try {
    options_.onOrbitStateChange(getOrbitState());
  } catch (...) {
  }
}

std::optional<OrbitState> FaustOrbitUI::normalizeStateFromJson(const nlohmann::json& state) {
#if FAUST_ORBIT_HAS_JSON
  if (!state.is_object()) return std::nullopt;
  if (!state.contains("controls") || !state.at("controls").is_object()) return std::nullopt;

  OrbitState normalized;
  normalized.zoom = state.contains("zoom") && state.at("zoom").is_number() ? clamp(state.at("zoom").get<double>(), 50.0, 300.0) : state_.zoom;
  normalized.center.x = state.contains("center") && state.at("center").is_object()
                            ? clamp(state.at("center").value("x", state_.center.x), 0.0, baseWidth_)
                            : state_.center.x;
  normalized.center.y = state.contains("center") && state.at("center").is_object()
                            ? clamp(state.at("center").value("y", state_.center.y), 0.0, baseHeight_)
                            : state_.center.y;
  normalized.innerRadius = state.value("innerRadius", state_.innerRadius);
  normalized.outerRadius = state.value("outerRadius", state_.outerRadius);

  for (auto it = state.at("controls").begin(); it != state.at("controls").end(); ++it) {
    if (!it.value().is_object()) continue;
    const auto& raw = it.value();
    const Path path = it.key();
    if (path.empty()) continue;

    const double min = raw.value("min", 0.0);
    const double max = raw.value("max", 1.0);
    const double step = raw.value("step", 0.0);
    if (!(std::isfinite(min) && std::isfinite(max) && std::isfinite(step)) || max <= min) continue;

    OrbitControl c;
    c.path = path;
    c.label = raw.value("label", path);
    c.min = min;
    c.max = max;
    c.step = step;
    c.color = raw.value("color", colorFromPath(path));
    c.x = clamp(raw.value("x", normalized.center.x), 0.0, baseWidth_);
    c.y = clamp(raw.value("y", normalized.center.y), 0.0, baseHeight_);
    c.enabled = raw.value("enabled", false);

    const std::string rawType = raw.value("type", "");
    if (isFaustInputWidgetType(rawType)) {
      c.type = parseFaustInputWidgetType(rawType);
    } else {
      c.type = (step >= 1.0 && min == 0.0 && max == 1.0) ? OrbitWidgetType::Checkbox : OrbitWidgetType::HSlider;
    }

    normalized.controls[path] = c;
  }
  return normalized;
#else
  (void)state;
  return std::nullopt;
#endif
}

void FaustOrbitUI::ensureRadii() {
  const double maxOuter = std::max(40.0, std::min(baseWidth_, baseHeight_) * 0.47);
  state_.outerRadius = clamp(state_.outerRadius, 30.0, maxOuter);
  state_.innerRadius = clamp(state_.innerRadius, 8.0, state_.outerRadius - 6.0);
  if (!initialOuterRadius_.has_value()) initialOuterRadius_ = state_.outerRadius;
}

void FaustOrbitUI::constrainControlPositions() {
  for (auto& [_, control] : state_.controls) {
    control.x = clamp(control.x, 0.0, baseWidth_);
    control.y = clamp(control.y, 0.0, baseHeight_);
  }
}

double FaustOrbitUI::distanceFromValue(const OrbitControl& control, std::optional<double> value,
                                       const OrbitState* stateOverride) const {
  const OrbitState& st = stateOverride ? *stateOverride : state_;
  const double v = (value.has_value() && std::isfinite(*value)) ? *value : control.min;
  const double u = clamp((v - control.min) / (control.max - control.min), 0.0, 1.0);
  return st.outerRadius - u * (st.outerRadius - st.innerRadius);
}

double FaustOrbitUI::valueFromPosition(const OrbitControl& control, double x, double y) const {
  const double d = std::hypot(x - state_.center.x, y - state_.center.y);
  const double u = d <= state_.innerRadius
                       ? 1.0
                       : d >= state_.outerRadius
                             ? 0.0
                             : (state_.outerRadius - d) / (state_.outerRadius - state_.innerRadius);
  if (isBooleanLike(control.type)) {
    const double threshold = (state_.innerRadius + state_.outerRadius) / 2.0;
    return d <= threshold ? 1.0 : 0.0;
  }
  double value = control.min + u * (control.max - control.min);
  if (control.step > 0.0) {
    const double steps = std::round((value - control.min) / control.step);
    value = control.min + steps * control.step;
  }
  return clamp(value, control.min, control.max);
}

bool FaustOrbitUI::isValueCompatibleWithCurrentPosition(const OrbitControl& control, double value) const {
  const double expected = valueFromPosition(control, control.x, control.y);
  if (isBooleanLike(control.type)) return std::round(value) == std::round(expected);
  const double range = std::max(1e-9, control.max - control.min);
  const double tolerance = control.step > 0.0 ? (control.step / 2.0) + 1e-9 : range * 1e-3;
  return std::fabs(value - expected) <= tolerance;
}

std::optional<std::pair<double, double>> FaustOrbitUI::positionFromValue(const Path& path, double value) const {
  auto it = state_.controls.find(path);
  if (it == state_.controls.end()) return std::nullopt;
  const OrbitControl& control = it->second;
  const double distance = distanceFromValue(control, value);
  double dx = control.x - state_.center.x;
  double dy = control.y - state_.center.y;
  const double mag = std::hypot(dx, dy);
  if (mag < 1e-6) {
    auto pos = std::find(controlOrder_.begin(), controlOrder_.end(), path);
    const int idx = pos == controlOrder_.end() ? 0 : static_cast<int>(std::distance(controlOrder_.begin(), pos));
    const int count = std::max(1, static_cast<int>(controlOrder_.size()));
    const double angle = (static_cast<double>(idx) / static_cast<double>(count)) * 2.0 * kPi - (kPi / 2.0);
    dx = std::cos(angle);
    dy = std::sin(angle);
  } else {
    dx /= mag;
    dy /= mag;
  }
  return std::make_pair(clamp(state_.center.x + dx * distance, 0.0, baseWidth_),
                        clamp(state_.center.y + dy * distance, 0.0, baseHeight_));
}

void FaustOrbitUI::emitValueForControl(const OrbitControl& control) {
  if (!control.enabled) return;
  const double value = valueFromPosition(control, control.x, control.y);
  paramValues_[control.path] = value;
  try {
    paramChangeByUI_(control.path, value);
  } catch (...) {
  }
}

void FaustOrbitUI::emitValuesForAllControls() {
  for (const auto& [_, control] : state_.controls) emitValueForControl(control);
}

void FaustOrbitUI::warn(const std::string& code, const std::string& details) const {
  std::cerr << "[FaustOrbitUI] " << code << " " << details << "\n";
}

double FaustOrbitUI::clamp(double value, double min, double max) {
  return std::max(min, std::min(max, value));
}

std::string FaustOrbitUI::colorFromPath(const std::string& path) {
  int hash = 0;
  for (const char ch : path) hash = ((hash << 5) - hash + static_cast<int>(ch));
  const int hue = std::abs(hash) % 360;
  return "hsl(" + std::to_string(hue) + " 68% 62%)";
}

} // namespace faust_orbit
