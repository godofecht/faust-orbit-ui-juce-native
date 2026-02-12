#include "faust_ui_parse.hpp"

#include <algorithm>
#include <stdexcept>

namespace faust_orbit {

#if FAUST_ORBIT_HAS_JSON
namespace {

double asFiniteOr(const nlohmann::json& j, const char* key, double fallback) {
  if (!j.contains(key) || !j.at(key).is_number()) return fallback;
  return j.at(key).get<double>();
}

std::string fallbackLabel(const std::string& path) {
  if (path.empty()) return {};
  const auto pos = path.find_last_of('/');
  if (pos == std::string::npos || pos + 1 >= path.size()) return path;
  return path.substr(pos + 1);
}

FaustUiAstNode parseAstNode(const nlohmann::json& node);

FaustUiAstNode parseControlNode(const nlohmann::json& node, const FaustWidgetType& type) {
  std::string rawPath;
  if (node.contains("address") && node.at("address").is_string()) {
    rawPath = node.at("address").get<std::string>();
  } else if (node.contains("path") && node.at("path").is_string()) {
    rawPath = node.at("path").get<std::string>();
  }
  if (rawPath.empty()) {
    throw std::invalid_argument("Control node missing address/path");
  }

  double min = asFiniteOr(node, "min", 0.0);
  double max = asFiniteOr(node, "max", 1.0);
  double step = asFiniteOr(node, "step", 0.0);

  if (type.kind == FaustWidgetType::Kind::Input &&
      (type.input == FaustInputWidgetType::Button || type.input == FaustInputWidgetType::Checkbox)) {
    min = 0.0;
    max = 1.0;
    step = 1.0;
  }

  if (max <= min) {
    max = min + ((type.kind == FaustWidgetType::Kind::Input &&
                  (type.input == FaustInputWidgetType::Button || type.input == FaustInputWidgetType::Checkbox))
                     ? 1.0
                     : 0.0001);
  }

  std::string label;
  if (node.contains("label") && node.at("label").is_string()) {
    label = node.at("label").get<std::string>();
  }
  if (label.empty()) label = fallbackLabel(rawPath);
  if (label.empty()) label = rawPath;

  FaustUiAstNode out;
  out.kind = FaustUiAstNode::Kind::Control;
  out.item = FaustUIItem {
      rawPath, type, label, min, max, step};
  return out;
}

FaustUiAstNode parseAstNode(const nlohmann::json& node) {
  if (!node.is_object()) {
    throw std::invalid_argument("AST node must be object");
  }
  const std::string type = node.value("type", "");
  if (isFaustWidgetType(type)) {
    return parseControlNode(node, parseFaustWidgetType(type));
  }
  if (isFaustGroupType(type)) {
    FaustUiAstNode group;
    group.kind = FaustUiAstNode::Kind::Group;
    group.groupType = parseFaustGroupType(type);
    group.groupLabel = node.value("label", type);
    const auto& rawItems = node.contains("items") && node.at("items").is_array()
                               ? node.at("items")
                               : nlohmann::json::array();
    for (const auto& child : rawItems) {
      try {
        group.children.push_back(parseAstNode(child));
      } catch (...) {
      }
    }
    return group;
  }
  throw std::invalid_argument("Unknown Faust node type");
}

void flattenAstNode(const FaustUiAstNode& node, std::vector<FaustUIItem>& out) {
  if (node.kind == FaustUiAstNode::Kind::Control) {
    out.push_back(node.item);
    return;
  }
  for (const auto& child : node.children) flattenAstNode(child, out);
}

} // namespace

bool isFaustWidgetType(const std::string& type) {
  return type == "hslider" || type == "vslider" || type == "nentry" || type == "button" ||
         type == "checkbox" || type == "hbargraph" || type == "vbargraph";
}

bool isFaustInputWidgetType(const std::string& type) {
  return type == "hslider" || type == "vslider" || type == "nentry" || type == "button" ||
         type == "checkbox";
}

bool isFaustGroupType(const std::string& type) {
  return type == "vgroup" || type == "hgroup" || type == "tgroup";
}

FaustWidgetType parseFaustWidgetType(const std::string& type) {
  FaustWidgetType out;
  if (type == "hslider") out.input = FaustInputWidgetType::HSlider;
  else if (type == "vslider") out.input = FaustInputWidgetType::VSlider;
  else if (type == "nentry") out.input = FaustInputWidgetType::NEntry;
  else if (type == "button") out.input = FaustInputWidgetType::Button;
  else if (type == "checkbox") out.input = FaustInputWidgetType::Checkbox;
  else if (type == "hbargraph") {
    out.kind = FaustWidgetType::Kind::Passive;
    out.passive = FaustPassiveWidgetType::HBargraph;
  } else if (type == "vbargraph") {
    out.kind = FaustWidgetType::Kind::Passive;
    out.passive = FaustPassiveWidgetType::VBargraph;
  } else {
    throw std::invalid_argument("Invalid Faust widget type: " + type);
  }
  return out;
}

FaustInputWidgetType parseFaustInputWidgetType(const std::string& type) {
  const auto parsed = parseFaustWidgetType(type);
  if (parsed.kind != FaustWidgetType::Kind::Input) {
    throw std::invalid_argument("Not an input widget: " + type);
  }
  return parsed.input;
}

FaustGroupType parseFaustGroupType(const std::string& type) {
  if (type == "vgroup") return FaustGroupType::VGroup;
  if (type == "hgroup") return FaustGroupType::HGroup;
  if (type == "tgroup") return FaustGroupType::TGroup;
  throw std::invalid_argument("Invalid Faust group type: " + type);
}

std::string toString(FaustInputWidgetType type) {
  switch (type) {
    case FaustInputWidgetType::HSlider: return "hslider";
    case FaustInputWidgetType::VSlider: return "vslider";
    case FaustInputWidgetType::NEntry: return "nentry";
    case FaustInputWidgetType::Button: return "button";
    case FaustInputWidgetType::Checkbox: return "checkbox";
  }
  return "hslider";
}

std::string toString(FaustPassiveWidgetType type) {
  switch (type) {
    case FaustPassiveWidgetType::HBargraph: return "hbargraph";
    case FaustPassiveWidgetType::VBargraph: return "vbargraph";
  }
  return "hbargraph";
}

std::string toString(FaustGroupType type) {
  switch (type) {
    case FaustGroupType::VGroup: return "vgroup";
    case FaustGroupType::HGroup: return "hgroup";
    case FaustGroupType::TGroup: return "tgroup";
  }
  return "vgroup";
}

std::string toString(const FaustWidgetType& type) {
  if (type.kind == FaustWidgetType::Kind::Input) return toString(type.input);
  return toString(type.passive);
}

std::vector<FaustUiAstNode> parseFaustUiAstFromJson(const nlohmann::json& input) {
  if (!input.is_array()) {
    throw std::invalid_argument("Faust UI must be an array");
  }
  std::vector<FaustUiAstNode> ast;
  for (const auto& entry : input) {
    try {
      ast.push_back(parseAstNode(entry));
    } catch (...) {
    }
  }
  return ast;
}

std::vector<FaustUIItem> flattenFaustUiAstToItems(const std::vector<FaustUiAstNode>& ast) {
  std::vector<FaustUIItem> out;
  for (const auto& node : ast) flattenAstNode(node, out);
  return out;
}

std::vector<FaustUIItem> parseFaustUiItemsFromJson(const nlohmann::json& input) {
  return flattenFaustUiAstToItems(parseFaustUiAstFromJson(input));
}

std::vector<FaustUIItem> parseFaustUiControlsFromJson(const nlohmann::json& input) {
  return parseFaustUiItemsFromJson(input);
}

#else

bool isFaustWidgetType(const std::string& type) {
  return type == "hslider" || type == "vslider" || type == "nentry" || type == "button" ||
         type == "checkbox" || type == "hbargraph" || type == "vbargraph";
}

bool isFaustInputWidgetType(const std::string& type) {
  return type == "hslider" || type == "vslider" || type == "nentry" || type == "button" ||
         type == "checkbox";
}

bool isFaustGroupType(const std::string& type) {
  return type == "vgroup" || type == "hgroup" || type == "tgroup";
}

FaustWidgetType parseFaustWidgetType(const std::string& type) {
  FaustWidgetType out;
  if (type == "hslider") out.input = FaustInputWidgetType::HSlider;
  else if (type == "vslider") out.input = FaustInputWidgetType::VSlider;
  else if (type == "nentry") out.input = FaustInputWidgetType::NEntry;
  else if (type == "button") out.input = FaustInputWidgetType::Button;
  else if (type == "checkbox") out.input = FaustInputWidgetType::Checkbox;
  else if (type == "hbargraph") {
    out.kind = FaustWidgetType::Kind::Passive;
    out.passive = FaustPassiveWidgetType::HBargraph;
  } else if (type == "vbargraph") {
    out.kind = FaustWidgetType::Kind::Passive;
    out.passive = FaustPassiveWidgetType::VBargraph;
  } else {
    throw std::invalid_argument("Invalid Faust widget type: " + type);
  }
  return out;
}

FaustInputWidgetType parseFaustInputWidgetType(const std::string& type) {
  const auto parsed = parseFaustWidgetType(type);
  if (parsed.kind != FaustWidgetType::Kind::Input) {
    throw std::invalid_argument("Not an input widget: " + type);
  }
  return parsed.input;
}

FaustGroupType parseFaustGroupType(const std::string& type) {
  if (type == "vgroup") return FaustGroupType::VGroup;
  if (type == "hgroup") return FaustGroupType::HGroup;
  if (type == "tgroup") return FaustGroupType::TGroup;
  throw std::invalid_argument("Invalid Faust group type: " + type);
}

std::string toString(FaustInputWidgetType type) {
  switch (type) {
    case FaustInputWidgetType::HSlider: return "hslider";
    case FaustInputWidgetType::VSlider: return "vslider";
    case FaustInputWidgetType::NEntry: return "nentry";
    case FaustInputWidgetType::Button: return "button";
    case FaustInputWidgetType::Checkbox: return "checkbox";
  }
  return "hslider";
}

std::string toString(FaustPassiveWidgetType type) {
  switch (type) {
    case FaustPassiveWidgetType::HBargraph: return "hbargraph";
    case FaustPassiveWidgetType::VBargraph: return "vbargraph";
  }
  return "hbargraph";
}

std::string toString(FaustGroupType type) {
  switch (type) {
    case FaustGroupType::VGroup: return "vgroup";
    case FaustGroupType::HGroup: return "hgroup";
    case FaustGroupType::TGroup: return "tgroup";
  }
  return "vgroup";
}

std::string toString(const FaustWidgetType& type) {
  if (type.kind == FaustWidgetType::Kind::Input) return toString(type.input);
  return toString(type.passive);
}

std::vector<FaustUiAstNode> parseFaustUiAstFromJson(const nlohmann::json&) {
  throw std::runtime_error("JSON support is disabled. Install nlohmann/json.hpp.");
}

std::vector<FaustUIItem> flattenFaustUiAstToItems(const std::vector<FaustUiAstNode>& ast) {
  std::vector<FaustUIItem> out;
  for (const auto& node : ast) {
    if (node.kind == FaustUiAstNode::Kind::Control) out.push_back(node.item);
    for (const auto& child : node.children) {
      if (child.kind == FaustUiAstNode::Kind::Control) out.push_back(child.item);
    }
  }
  return out;
}

std::vector<FaustUIItem> parseFaustUiItemsFromJson(const nlohmann::json&) {
  throw std::runtime_error("JSON support is disabled. Install nlohmann/json.hpp.");
}

std::vector<FaustUIItem> parseFaustUiControlsFromJson(const nlohmann::json&) {
  throw std::runtime_error("JSON support is disabled. Install nlohmann/json.hpp.");
}

#endif

} // namespace faust_orbit
