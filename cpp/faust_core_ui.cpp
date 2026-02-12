#include "faust_core_ui.hpp"

#include <stdexcept>

namespace faust_orbit {

FaustUICore::FaustUICore(ParamChangeByUI paramChangeByUI)
    : paramChangeByUI_(std::move(paramChangeByUI)) {
  if (!paramChangeByUI_) {
    throw std::invalid_argument("FaustUICore: missing paramChangeByUI");
  }
}

void FaustUICore::beginUpdate() {
  if (destroyed_) return;
  ++updateDepth_;
}

void FaustUICore::endUpdate() {
  if (destroyed_) return;
  if (updateDepth_ > 0) --updateDepth_;
  if (updateDepth_ == 0) flushPending();
}

void FaustUICore::transaction(const std::function<void()>& fn) {
  beginUpdate();
  try {
    fn();
  } catch (...) {
    endUpdate();
    throw;
  }
  endUpdate();
}

void FaustUICore::destroy() {
  destroyed_ = true;
  renderPending_ = false;
  statePending_ = false;
}

void FaustUICore::requestRender() {
  if (destroyed_) return;
  if (updateDepth_ > 0) {
    renderPending_ = true;
    return;
  }
  flushRender();
}

void FaustUICore::requestStateEmit() {
  if (destroyed_) return;
  if (updateDepth_ > 0) {
    statePending_ = true;
    return;
  }
  emitState();
}

void FaustUICore::flushPending() {
  if (destroyed_) return;
  const bool doRender = renderPending_;
  const bool doState = statePending_;
  renderPending_ = false;
  statePending_ = false;
  if (doRender) flushRender();
  if (doState) emitState();
}

} // namespace faust_orbit
