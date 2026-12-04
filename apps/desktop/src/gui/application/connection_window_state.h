/*
 * @Author: DI JUNKUN
 * @Date: 2026-10-12
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef CROSSDESK_CONNECTION_WINDOW_STATE_H_
#define CROSSDESK_CONNECTION_WINDOW_STATE_H_

#include <slint.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace crossdesk {

struct ConnectionWindowState {
  std::optional<slint::PhysicalPosition> position;

  static slint::PhysicalSize RestoreSize(float scale, float height, float width) {
    scale = std::max(scale, 1.0f);
    return slint::PhysicalSize(slint::Size<uint32_t>{
        uint32_t(std::lround(width * scale)), uint32_t(std::lround(height * scale))});
  }

  void BeginRestore() {
    phase_ = Phase::Normal;
    target_.reset();
    last_size_.reset();
    matches_ = 0;
  }

  void PrepareForShow(slint::Window &window,
                      slint::PhysicalSize size,
                      std::optional<slint::PhysicalPosition> restored_position,
                      float initial_y_offset = 0) {
    const float scale = std::max(window.scale_factor(), 1.0f);
    // 原生窗口就绪前先使用逻辑坐标，避免首帧尺寸错误。
    window.set_size(slint::LogicalSize(
        slint::Size<float>{size.width / scale, size.height / scale}));
    if (restored_position) {
      position = restored_position;
      window.set_position(slint::LogicalPosition(slint::Point<float>{
          position->x / scale, position->y / scale + initial_y_offset}));
    }
  }
  bool Restoring() const { return phase_ != Phase::Idle; }
  bool RestoringNormal() const { return phase_ == Phase::Normal; }

  // 原生窗口异步更新尺寸，连续观察到目标尺寸后才确认。
  bool NormalSizeRestored(slint::PhysicalSize actual,
                          slint::PhysicalSize target) {
    if (!RestoringNormal())
      return false;
    if (target_ && SameSize(*target_, target) && SameSize(actual, target))
      ++matches_;
    else
      matches_ = 0;
    target_ = target;
    if (matches_ < 2)
      return false;
    phase_ = Phase::Presentation;
    matches_ = 0;
    last_size_.reset();
    return true;
  }

  void FinishRestore(slint::PhysicalSize actual, bool normal) {
    if (phase_ != Phase::Presentation) return;
    if (normal && target_ && !SameSize(actual, *target_)) {
      BeginRestore();
      return;
    }
    if (normal && target_ && last_size_ && SameSize(actual, *last_size_))
      ++matches_;
    else
      matches_ = 0;
    last_size_ = actual;
    if (matches_ >= 2) phase_ = Phase::Idle;
  }

  static bool SameSize(slint::PhysicalSize a, slint::PhysicalSize b) {
    return std::abs(double(a.width) - b.width) <= 1 &&
           std::abs(double(a.height) - b.height) <= 1;
  }

private:
  enum class Phase { Idle, Normal, Presentation };
  Phase phase_ = Phase::Idle;
  std::optional<slint::PhysicalSize> target_, last_size_;
  int matches_ = 0;
};

} // namespace crossdesk

#endif
