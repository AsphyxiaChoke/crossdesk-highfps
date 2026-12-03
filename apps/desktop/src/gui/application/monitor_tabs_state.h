#ifndef CROSSDESK_MONITOR_TABS_STATE_H_
#define CROSSDESK_MONITOR_TABS_STATE_H_

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>
#include <vector>

namespace crossdesk::monitor_tabs {

inline bool Contains(const std::vector<int>& displays, int id) {
  return std::find(displays.begin(), displays.end(), id) != displays.end();
}

inline bool CanDetach(const std::vector<int>& available,
                      const std::set<int>& detached, int id) {
  return Contains(available, id) && !detached.count(id) &&
         available.size() > detached.size() + 1;
}

inline void ReconcileOnTopologyChange(const std::vector<int>& available,
                                      std::set<int>& detached, int& main) {
  std::erase_if(detached, [&](int id) { return !Contains(available, id); });
  if (Contains(available, main) && !detached.count(main)) return;
  for (int id : available) {
    if (detached.count(id)) continue;
    main = id;
    return;
  }
  main = available.empty() ? 0 : available.front();
  detached.erase(main);
}

inline bool Detach(const std::vector<int>& available, std::set<int>& detached,
                   int& main, int id) {
  if (!CanDetach(available, detached, id)) return false;
  detached.insert(id);
  ReconcileOnTopologyChange(available, detached, main);
  return true;
}

inline bool Dock(std::set<int>& detached, int& main, int id, bool activate) {
  if (!detached.erase(id)) return false;
  if (activate) main = id;
  return true;
}

inline bool DropZoneHitTest(int left, int top, int width, int height,
                            float scale, int x, int y) {
  const auto zone_height = std::min<long>(height, std::lround(72 * scale));
  return x >= left && x - left < width && y >= top && y - top < zone_height;
}

inline std::vector<int> VisibleSubscriptions(
    const std::vector<std::pair<int, bool>>& windows, bool pause_minimized,
    std::size_t limit) {
  std::vector<int> wanted;
  for (const auto& [display, visible] : windows) {
    if (wanted.size() == limit) break;
    if ((visible || !pause_minimized) && !Contains(wanted, display))
      wanted.push_back(display);
  }
  return wanted;
}

}  // namespace crossdesk::monitor_tabs

#endif
