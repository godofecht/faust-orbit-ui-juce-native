#pragma once

#include <functional>
#include <string>
#include <utility>

namespace faust_orbit {

using Path = std::string;
using ParamValue = double;
using ParamChangeByUI = std::function<void(const Path&, ParamValue)>;

class FaustUICore {
public:
  explicit FaustUICore(ParamChangeByUI paramChangeByUI);
  virtual ~FaustUICore() = default;

  void beginUpdate();
  void endUpdate();
  void transaction(const std::function<void()>& fn);
  void destroy();

protected:
  void requestRender();
  void requestStateEmit();

  virtual void flushRender() {}
  virtual void emitState() {}

private:
  void flushPending();

protected:
  ParamChangeByUI paramChangeByUI_;

private:
  int updateDepth_ {0};
  bool renderPending_ {false};
  bool statePending_ {false};
  bool destroyed_ {false};
};

} // namespace faust_orbit
