/* SPDX-License-Identifier: MPL-2.0
 * Source form available with this repository. https://mozilla.org/MPL/2.0/
 */
#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

namespace kirimotion::display {
struct Rect { std::int64_t x, y, w, h; };
inline bool coordinate(std::int64_t v) {
    return v >= std::numeric_limits<std::int32_t>::min() &&
           v <= std::numeric_limits<std::int32_t>::max();
}
inline bool valid(Rect r) {
    return coordinate(r.x) && coordinate(r.y) && coordinate(r.w) &&
           coordinate(r.h) && r.w >= 0 && r.h >= 0;
}
inline bool contains(Rect screen, std::int64_t x, std::int64_t y) {
    return valid(screen) && coordinate(x) && coordinate(y) &&
           x >= screen.x && y >= screen.y &&
           x < screen.x + screen.w && y < screen.y + screen.h;
}
inline std::optional<Rect> intersect(Rect a, Rect b) {
    if (!valid(a) || !valid(b)) return {};
    const auto x = std::max(a.x, b.x), y = std::max(a.y, b.y);
    const auto right = std::min(a.x + a.w, b.x + b.w);
    const auto bottom = std::min(a.y + a.h, b.y + b.h);
    if (right <= x || bottom <= y) return {};
    return Rect{x, y, right - x, bottom - y};
}
inline bool point_monitor(Rect screen, std::int64_t x, std::int64_t y, bool nearest) {
    return valid(screen) && coordinate(x) && coordinate(y) &&
           (nearest || contains(screen, x, y));
}
inline bool rect_monitor(Rect screen, Rect area, bool nearest) {
    return valid(screen) && valid(area) && (nearest || intersect(screen, area).has_value());
}
// Only geometry that the existing one-display virtual desktop actually supplies.
// No fabricated Windows hardware, registry, network, or security metrics.
inline std::optional<std::int64_t> metric(std::string_view key, Rect screen, Rect work) {
    if (!valid(screen) || !valid(work)) return {};
    if (key == "CXSCREEN" || key == "CXVIRTUALSCREEN") return screen.w;
    if (key == "CYSCREEN" || key == "CYVIRTUALSCREEN") return screen.h;
    if (key == "XVIRTUALSCREEN") return screen.x;
    if (key == "YVIRTUALSCREEN") return screen.y;
    if (key == "CXFULLSCREEN") return work.w;
    if (key == "CYFULLSCREEN") return work.h;
    if (key == "CMONITORS") return 1;
    return {};
}
}
