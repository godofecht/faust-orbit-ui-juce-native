#include "faust_core_ui.hpp"
#include "faust_orbit_ui.hpp"
#include "faust_ui_parse.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

struct TestFailure : std::runtime_error {
  using std::runtime_error::runtime_error;
};

void require(bool cond, const std::string& message) {
  if (!cond) throw TestFailure(message);
}

struct ProbeCore final : faust_orbit::FaustUICore {
  explicit ProbeCore(faust_orbit::ParamChangeByUI cb) : FaustUICore(std::move(cb)) {}
  int renderCount {0};
  int stateCount {0};
  void fireRender() { requestRender(); }
  void fireState() { requestStateEmit(); }
  void flushRender() override { ++renderCount; }
  void emitState() override { ++stateCount; }
};

void testCoreBatching() {
  ProbeCore core([](const faust_orbit::Path&, faust_orbit::ParamValue) {});
  core.beginUpdate();
  core.fireRender();
  core.fireState();
  require(core.renderCount == 0, "render should be deferred during update");
  require(core.stateCount == 0, "state emit should be deferred during update");
  core.endUpdate();
  require(core.renderCount == 1, "render should flush after update");
  require(core.stateCount == 1, "state should flush after update");
}

void testParseHelpers() {
  require(faust_orbit::isFaustInputWidgetType("hslider"), "hslider should be input");
  require(faust_orbit::isFaustWidgetType("vbargraph"), "vbargraph should be widget");
  require(faust_orbit::isFaustGroupType("tgroup"), "tgroup should be group");
  const auto wt = faust_orbit::parseFaustWidgetType("checkbox");
  require(wt.kind == faust_orbit::FaustWidgetType::Kind::Input, "checkbox should parse as input");
  require(wt.input == faust_orbit::FaustInputWidgetType::Checkbox, "checkbox enum should match");
  require(faust_orbit::toString(wt) == "checkbox", "toString should roundtrip");
}

void testBuildControlsAndParamProjection() {
  std::unordered_map<std::string, double> seen;
  faust_orbit::FaustOrbitUIOptions options;
  options.viewportWidth = 400.0;
  options.viewportHeight = 300.0;
  faust_orbit::FaustOrbitUI orbit(
      [&](const faust_orbit::Path& path, faust_orbit::ParamValue value) { seen[path] = value; },
      options);

  const std::vector<faust_orbit::FaustUIItem> items {
      {"/synth/frequency", faust_orbit::parseFaustWidgetType("hslider"), "frequency", 20.0, 2000.0, 1.0},
      {"/synth/gate", faust_orbit::parseFaustWidgetType("button"), "gate", 0.0, 1.0, 1.0},
  };
  auto state = orbit.buildControls(items);
  orbit.setOrbitState(state);

  const auto before = orbit.getOrbitState();
  const auto& freqBefore = before.controls.at("/synth/frequency");
  const double distBefore =
      std::hypot(freqBefore.x - before.center.x, freqBefore.y - before.center.y);

  orbit.setParamValue("/synth/frequency", 2000.0);
  const auto after = orbit.getOrbitState();
  const auto& freqAfter = after.controls.at("/synth/frequency");
  const double distAfter =
      std::hypot(freqAfter.x - after.center.x, freqAfter.y - after.center.y);
  require(distAfter <= distBefore, "max value should move control inward");
  require(freqAfter.x >= 0.0 && freqAfter.x <= 400.0, "x should remain in bounds");
  require(freqAfter.y >= 0.0 && freqAfter.y <= 300.0, "y should remain in bounds");
}

void testRandomEmitsValuesInRange() {
  int callbackCount = 0;
  std::unordered_map<std::string, double> lastValues;
  faust_orbit::FaustOrbitUIOptions options;
  options.viewportWidth = 360.0;
  options.viewportHeight = 260.0;
  faust_orbit::FaustOrbitUI orbit(
      [&](const faust_orbit::Path& path, faust_orbit::ParamValue value) {
        ++callbackCount;
        lastValues[path] = value;
      },
      options);

  const std::vector<faust_orbit::FaustUIItem> items {
      {"/a", faust_orbit::parseFaustWidgetType("hslider"), "a", 0.0, 1.0, 0.01},
      {"/b", faust_orbit::parseFaustWidgetType("nentry"), "b", -10.0, 10.0, 0.5},
  };
  orbit.setOrbitState(orbit.buildControls(items));
  orbit.random(1.0);
  require(callbackCount >= 2, "random should emit one value per enabled control");

  const auto st = orbit.getOrbitState();
  for (const auto& [path, control] : st.controls) {
    const auto it = lastValues.find(path);
    require(it != lastValues.end(), "callback value missing for control");
    require(it->second >= control.min && it->second <= control.max, "random value out of range");
  }
}

void testHitAndDragApis() {
  faust_orbit::FaustOrbitUIOptions options;
  options.viewportWidth = 300.0;
  options.viewportHeight = 300.0;
  faust_orbit::FaustOrbitUI orbit(
      [](const faust_orbit::Path&, faust_orbit::ParamValue) {},
      options);
  const std::vector<faust_orbit::FaustUIItem> items {
      {"/x", faust_orbit::parseFaustWidgetType("hslider"), "x", 0.0, 1.0, 0.01},
  };
  orbit.setOrbitState(orbit.buildControls(items));
  auto st = orbit.getOrbitState();
  const auto c = st.controls.at("/x");
  const auto hit = orbit.hitTest(c.x, c.y);
  require(hit.has_value(), "control should hit-test");
  require(hit->mode == faust_orbit::OrbitPointerMode::Slider, "expected slider hit");
  require(hit->path.has_value() && *hit->path == "/x", "expected /x path");

  orbit.setCenterPosition(120.0, 80.0);
  st = orbit.getOrbitState();
  require(std::fabs(st.center.x - 120.0) < 1e-9, "center x should update");
  require(std::fabs(st.center.y - 80.0) < 1e-9, "center y should update");
}

void runAllTests() {
  testCoreBatching();
  testParseHelpers();
  testBuildControlsAndParamProjection();
  testRandomEmitsValuesInRange();
  testHitAndDragApis();
}

} // namespace

int main() {
  try {
    runAllTests();
    std::cout << "All tests passed\n";
    return 0;
  } catch (const TestFailure& e) {
    std::cerr << "Test failure: " << e.what() << "\n";
    return 1;
  } catch (const std::exception& e) {
    std::cerr << "Unexpected error: " << e.what() << "\n";
    return 1;
  }
}
