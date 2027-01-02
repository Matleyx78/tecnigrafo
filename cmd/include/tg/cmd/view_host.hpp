// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/vec2.hpp"

#include <cstddef>
#include <deque>
#include <optional>

namespace tg::cmd {

/// What the view of the active document shows.
struct ViewArea {
    core::Vec2 center;
    double unitsPerPixel{1.0};  ///< > 0
    double widthPixels{800};
    double heightPixels{600};
};

/// The view, for the commands that change it (ZOOM, PAN, REGEN). It is not
/// part of the drawing: nothing here is undone.
///
/// A change of the view changes the runner's pixel size
/// (CommandRunner::setPixelSize()), so setView() and restorePreviousView()
/// may call pointerMoved() of the command that calls them before returning.
class ViewHost {
public:
    ViewHost() = default;
    ViewHost(const ViewHost&) = delete;
    ViewHost& operator=(const ViewHost&) = delete;
    ViewHost(ViewHost&&) = delete;
    ViewHost& operator=(ViewHost&&) = delete;
    virtual ~ViewHost() = default;

    [[nodiscard]] virtual ViewArea view() const = 0;
    /// Keeps the current view for restorePreviousView(), then shows this one,
    /// even when they are equal. Precondition: unitsPerPixel > 0.
    virtual void setView(const core::Vec2& center, double unitsPerPixel) = 0;
    /// The view before the last change; false when there is none. Each call
    /// goes one change further back.
    virtual bool restorePreviousView() = 0;
    virtual void redraw() = 0;
};

/// The views a document showed before the current one, for the
/// implementations of ViewHost: the last kMaxViews.
class PreviousViews {
public:
    static constexpr std::size_t kMaxViews = 10;

    /// `view` is about to be replaced; the oldest is dropped when full.
    void keep(const ViewArea& view) {
        if (m_views.size() == kMaxViews) {
            m_views.pop_front();
        }
        m_views.push_back(view);
    }

    /// Takes the last view kept; std::nullopt when there is none.
    [[nodiscard]] std::optional<ViewArea> takeLast() {
        if (m_views.empty()) {
            return std::nullopt;
        }
        const ViewArea last = m_views.back();
        m_views.pop_back();
        return last;
    }

private:
    std::deque<ViewArea> m_views;  ///< oldest first
};

}  // namespace tg::cmd
