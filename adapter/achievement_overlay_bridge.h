#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace timeshift::achievements {

struct AchievementEntry {
  uint32_t id = 0;
  uint32_t image_id = 0;
  uint32_t gamerscore = 0;
  uint32_t flags = 0;
  std::string label;
  std::string description;
  std::string locked_description;
  bool unlocked = false;
  uint64_t unlock_time = 0;
};

struct AchievementToast {
  uint32_t id = 0;
  uint32_t image_id = 0;
  uint32_t gamerscore = 0;
  std::string label;
  std::string description;
};

using DecodePngFn = bool (*)(const uint8_t* png_data, size_t png_size, uint32_t* out_w,
                             uint32_t* out_h, std::vector<uint8_t>* out_rgba);

inline std::atomic<bool> g_overlay_open{false};
inline std::atomic<int> g_overlay_cursor{0};
inline std::atomic<bool> g_toast_pending{false};
inline std::atomic<DecodePngFn> g_decode_png_fn{nullptr};

struct SharedState {
  std::mutex mtx;
  std::vector<AchievementEntry> items;
  std::unordered_map<uint32_t, std::vector<uint8_t>> icons;
  std::deque<AchievementToast> toasts;
  uint64_t catalog_version = 0;
};

inline SharedState& GetState() {
  static SharedState* state = new SharedState();
  return *state;
}

inline void SetCatalog(std::vector<AchievementEntry> items,
                       std::unordered_map<uint32_t, std::vector<uint8_t>> icons) {
  auto& s = GetState();
  std::lock_guard<std::mutex> lock(s.mtx);
  s.items = std::move(items);
  s.icons = std::move(icons);
  ++s.catalog_version;
}

inline void NotifyUnlocked(uint32_t id, uint32_t image_id, uint32_t gamerscore,
                           std::string label, std::string description, uint64_t filetime) {
  auto& s = GetState();
  {
    std::lock_guard<std::mutex> lock(s.mtx);
    for (auto& item : s.items) {
      if (item.id == id) {
        item.unlocked = true;
        if (filetime != 0) {
          item.unlock_time = filetime;
        }
        break;
      }
    }
    ++s.catalog_version;
    s.toasts.push_back(
        {id, image_id, gamerscore, std::move(label), std::move(description)});
  }
  g_toast_pending.store(true, std::memory_order_release);
}

inline void PopPendingToasts(std::vector<AchievementToast>& out) {
  auto& s = GetState();
  std::lock_guard<std::mutex> lock(s.mtx);
  while (!s.toasts.empty()) {
    out.push_back(std::move(s.toasts.front()));
    s.toasts.pop_front();
  }
  g_toast_pending.store(false, std::memory_order_release);
}

inline bool SnapshotCatalog(uint64_t& last_version, std::vector<AchievementEntry>& out) {
  auto& s = GetState();
  std::lock_guard<std::mutex> lock(s.mtx);
  if (s.catalog_version == last_version) {
    return false;
  }
  out = s.items;
  last_version = s.catalog_version;
  return true;
}

inline bool CopyIconBytes(uint32_t image_id, std::vector<uint8_t>& out) {
  if (image_id == 0) {
    return false;
  }
  auto& s = GetState();
  std::lock_guard<std::mutex> lock(s.mtx);
  auto it = s.icons.find(image_id);
  if (it == s.icons.end() || it->second.empty()) {
    return false;
  }
  out = it->second;
  return true;
}

inline int ItemCount() {
  auto& s = GetState();
  std::lock_guard<std::mutex> lock(s.mtx);
  return static_cast<int>(s.items.size());
}

}  // namespace timeshift::achievements
