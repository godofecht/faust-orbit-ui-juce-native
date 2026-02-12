#pragma once

#include <string>
#include <vector>

#if __has_include(<nlohmann/json.hpp>)
#include <nlohmann/json.hpp>
#define FAUST_ORBIT_HAS_JSON 1
#else
namespace nlohmann {
class json;
}
#define FAUST_ORBIT_HAS_JSON 0
#endif

namespace faust_orbit {

enum class FaustInputWidgetType { HSlider, VSlider, NEntry, Button, Checkbox };
enum class FaustPassiveWidgetType { HBargraph, VBargraph };
enum class FaustGroupType { VGroup, HGroup, TGroup };

struct FaustWidgetType {
  enum class Kind { Input, Passive };
  Kind kind {Kind::Input};
  FaustInputWidgetType input {FaustInputWidgetType::HSlider};
  FaustPassiveWidgetType passive {FaustPassiveWidgetType::HBargraph};
};

struct FaustUIItem {
  std::string path;
  FaustWidgetType type;
  std::string label;
  double min {0.0};
  double max {1.0};
  double step {0.0};
};

struct FaustUiAstNode {
  enum class Kind { Group, Control };
  Kind kind {Kind::Control};
  FaustGroupType groupType {FaustGroupType::VGroup};
  std::string groupLabel;
  std::vector<FaustUiAstNode> children;
  FaustUIItem item;
};

bool isFaustWidgetType(const std::string& type);
bool isFaustInputWidgetType(const std::string& type);
bool isFaustGroupType(const std::string& type);

FaustWidgetType parseFaustWidgetType(const std::string& type);
FaustInputWidgetType parseFaustInputWidgetType(const std::string& type);
FaustGroupType parseFaustGroupType(const std::string& type);

std::string toString(FaustInputWidgetType type);
std::string toString(FaustPassiveWidgetType type);
std::string toString(FaustGroupType type);
std::string toString(const FaustWidgetType& type);

std::vector<FaustUiAstNode> parseFaustUiAstFromJson(const nlohmann::json& input);
std::vector<FaustUIItem> flattenFaustUiAstToItems(const std::vector<FaustUiAstNode>& ast);
std::vector<FaustUIItem> parseFaustUiItemsFromJson(const nlohmann::json& input);
std::vector<FaustUIItem> parseFaustUiControlsFromJson(const nlohmann::json& input);

} // namespace faust_orbit
