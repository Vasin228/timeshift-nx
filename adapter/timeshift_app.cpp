// timeshift_app.cpp - TimeShift ReNut/deko3d Application & Lifecycle
#include <rex/rex_app.h>
#include <rex/logging.h>
#include <rex/cvar.h>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <csignal>
#include <exception>
#include <filesystem>
#include <fstream>
#include <sstream>

#include <fmt/format.h>
#include <rex/system/achievement_manager.h>
#include <rex/system/kernel_state.h>
#include <rex/system/util/xdbf_utils.h>
#include <rex/system/xcontent.h>
#include <unordered_map>

#if defined(__SWITCH__)
#include <switch.h>
#endif

#include "timeshift_pch.h"
#include "achievement_overlay_bridge.h"
#include "renut_engine/gpu/overlay/app_integration.h"
#include "renut_engine/gpu/backend/video.h"
#include "shader_runtime_bridge.h"
#include "perf_breakdown.h"

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_FAILURE_STRINGS
#include <stb_image.h>

namespace rex {
REXCVAR_DECLARE(std::string, gpu_backend);
}
REXCVAR_DECLARE(std::string, log_level);

// Failing ICD entry points when NVK is not linked (PLUME_SWITCH_NO_NVK)
extern "C" {
void* vk_icdGetInstanceProcAddr(void* instance, const char* name) {
  (void)instance;
  (void)name;
  return nullptr;
}

int32_t vk_icdNegotiateLoaderICDInterfaceVersion(uint32_t* version) {
  (void)version;
  return -9; // VK_ERROR_INCOMPATIBLE_DRIVER
}
}

namespace {
void InstallCrashHandlers() {
  static bool s_installed = false;
  if (s_installed) return;
  s_installed = true;

  std::set_terminate([]() {
    std::fprintf(stderr, "\n[FATAL] std::terminate() called!\n");
    try {
      auto ex = std::current_exception();
      if (ex) {
        std::rethrow_exception(ex);
      } else {
        std::fprintf(stderr, "[FATAL] No active exception.\n");
      }
    } catch (const std::filesystem::filesystem_error& e) {
      std::fprintf(stderr, "[FATAL] std::filesystem::filesystem_error: what='%s', p1='%s', p2='%s', code=%d\n",
                   e.what(), e.path1().string().c_str(), e.path2().string().c_str(), e.code().value());
    } catch (const std::system_error& e) {
      std::fprintf(stderr, "[FATAL] std::system_error: what='%s', code=%d, cat='%s'\n",
                   e.what(), e.code().value(), e.code().category().name());
    } catch (const std::exception& e) {
      std::fprintf(stderr, "[FATAL] Uncaught std::exception: type='%s', what='%s'\n",
                   typeid(e).name(), e.what());
    } catch (...) {
      std::fprintf(stderr, "[FATAL] Uncaught non-standard exception!\n");
    }
    std::fflush(stderr);
#if defined(__SWITCH__)
    svcSleepThread(500000000ULL);
    svcExitProcess();
#else
    std::abort();
#endif
  });

  std::atexit([]() {
    std::fprintf(stderr, "[app] atexit() hook called: process terminating normally.\n");
    std::fflush(stderr);
  });

  auto sig_handler = [](int sig) {
    std::fprintf(stderr, "\n[FATAL] Caught signal: %d!\n", sig);
    std::fflush(stderr);
#if defined(__SWITCH__)
    svcSleepThread(500000000ULL);
    svcExitProcess();
#else
    std::abort();
#endif
  };

  signal(SIGSEGV, sig_handler);
  signal(SIGABRT, sig_handler);
  signal(SIGFPE, sig_handler);
  signal(SIGILL, sig_handler);
  signal(SIGBUS, sig_handler);
  signal(SIGINT, sig_handler);
  signal(SIGTERM, sig_handler);
}
#if defined(__SWITCH__)
}  // namespace

__asm__(
    ".section .rodata.timeshift_custom_intro,\"a\"\n"
    ".global g_customSierraIntroStart\n"
    ".global g_customSierraIntroEnd\n"
    ".balign 16\n"
    "g_customSierraIntroStart:\n"
    ".incbin \"sierra_logo.bik\"\n"
    "g_customSierraIntroEnd:\n"
    ".previous\n");
extern "C" {
extern const uint8_t g_customSierraIntroStart[];
extern const uint8_t g_customSierraIntroEnd[];
}

namespace {
void InstallCustomIntroVideo() {
  namespace fs = std::filesystem;
  const char* dir = "sdmc:/switch/timeshift/game/video";
  std::error_code ec;
  if (!fs::exists(dir, ec)) {
    return;
  }
  const size_t total = static_cast<size_t>(g_customSierraIntroEnd - g_customSierraIntroStart);
  const char* dst = "sdmc:/switch/timeshift/game/video/sierra_logo.bik";
  bool need_write = true;
  if (fs::exists(dst, ec) && fs::file_size(dst, ec) == total && total >= 16) {
    if (FILE* f = std::fopen(dst, "rb")) {
      uint8_t hdr[16] = {};
      if (std::fread(hdr, 1, sizeof(hdr), f) == sizeof(hdr) &&
          std::memcmp(hdr, g_customSierraIntroStart, sizeof(hdr)) == 0) {
        need_write = false;
      }
      std::fclose(f);
    }
  }
  if (!need_write) {
    return;
  }
  const char* tmp = "sdmc:/switch/timeshift/game/video/sierra_logo.bik.tmp";
  const char* bak = "sdmc:/switch/timeshift/game/video/sierra_logo.bik.bak";
  if (FILE* out = std::fopen(tmp, "wb")) {
    const size_t written = std::fwrite(g_customSierraIntroStart, 1, total, out);
    bool write_ok = (written == total) && !std::ferror(out);
    if (write_ok && std::fflush(out) != 0) {
      write_ok = false;
    }
    if (std::fclose(out) != 0) {
      write_ok = false;
    }
    if (!write_ok) {
      fs::remove(tmp, ec);
      return;
    }
    std::error_code rename_ec;
    fs::rename(tmp, dst, rename_ec);
    if (rename_ec) {
      std::error_code exists_ec;
      if (!fs::exists(dst, exists_ec) || exists_ec) {
        fs::remove(tmp, ec);
        return;
      }
      fs::remove(bak, ec);
      std::error_code bak_ec;
      fs::rename(dst, bak, bak_ec);
      if (bak_ec) {
        fs::remove(tmp, ec);
        return;
      }
      std::error_code dst_ec;
      fs::rename(tmp, dst, dst_ec);
      if (dst_ec) {
        std::error_code restore_ec;
        fs::rename(bak, dst, restore_ec);
        fs::remove(tmp, ec);
        return;
      }
      fs::remove(bak, ec);
    }
  }
}
#endif

void ApplyConfiguredLogLevel() {
  if (auto lvl = rex::ParseLogLevel(REXCVAR_GET(log_level))) {
    rex::SetAllLevels(*lvl);
  }
#if TIMESHIFT_DEV_BUILD
  // Dev NRO builds always emit core telemetry and GPU pass profiles into timeshift.log,
  // while leaving noisy subsystems (apu/krnl) at the configured level.
  rex::SetCategoryLevel(::rex::log::core(), spdlog::level::info);
  if (auto gpu_cat = rex::FindCategory("renut_gpu")) {
    rex::SetCategoryLevel(*gpu_cat, spdlog::level::info);
  }
#endif
  rex::RegisterLogLevelCallback();
}

std::string EscapeTomlString(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (char c : s) {
    const unsigned char uc = static_cast<unsigned char>(c);
    switch (c) {
      case '\\':
        out += "\\\\";
        break;
      case '"':
        out += "\\\"";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (uc < 0x20) {
          out += fmt::format("\\u{:04X}", static_cast<unsigned>(uc));
        } else {
          out += c;
        }
        break;
    }
  }
  return out;
}

bool WriteBytesIfChanged(const std::filesystem::path& path, const uint8_t* data, size_t size) {
  if (!data || size == 0) {
    return false;
  }
  std::error_code ec;
  if (std::filesystem::exists(path, ec) && !ec) {
    auto existing_size = std::filesystem::file_size(path, ec);
    if (!ec && existing_size == size) {
      return true;
    }
  }

  std::filesystem::create_directories(path.parent_path(), ec);
  if (ec) {
    return false;
  }

  std::filesystem::path tmp = path;
  tmp += ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) {
      return false;
    }
    out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
    out.flush();
    if (!out.good()) {
      out.close();
      std::filesystem::remove(tmp, ec);
      return false;
    }
  }

  std::filesystem::remove(path, ec);
  ec.clear();
  std::filesystem::rename(tmp, path, ec);
  if (ec) {
    std::filesystem::remove(tmp, ec);
    return false;
  }
  return true;
}

bool DecodePngForOverlay(const uint8_t* png_data, size_t png_size, uint32_t* out_w,
                         uint32_t* out_h, std::vector<uint8_t>* out_rgba) {
  if (!png_data || png_size == 0 || !out_w || !out_h || !out_rgba) {
    return false;
  }
  int w = 0, h = 0, ch = 0;
  stbi_uc* px = stbi_load_from_memory(png_data, static_cast<int>(png_size), &w, &h, &ch, 4);
  if (!px || w <= 0 || h <= 0) {
    if (px) stbi_image_free(px);
    return false;
  }
  const size_t bytes = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
  out_rgba->assign(px, px + bytes);
  stbi_image_free(px);
  *out_w = static_cast<uint32_t>(w);
  *out_h = static_cast<uint32_t>(h);
  return true;
}

void ExportAndWireAchievements(rex::system::KernelState* ks,
                               const std::filesystem::path& user_data_root) {
  timeshift::achievements::g_decode_png_fn.store(&DecodePngForOverlay, std::memory_order_release);
  if (!ks) {
    return;
  }

  const auto db = ks->title_xdbf();
  std::unordered_map<uint32_t, std::vector<uint8_t>> icon_blobs;
  if (db.is_valid()) {
    const auto entries = db.GetAchievements();
    for (const auto& e : entries) {
      const uint32_t img_id = static_cast<uint32_t>(e.image_id);
      if (img_id == 0 || icon_blobs.contains(img_id)) {
        continue;
      }
      const auto block = db.GetEntry(rex::system::util::XdbfSection::kImage, uint64_t(img_id));
      if (block && block.buffer && block.size > 0) {
        icon_blobs.emplace(img_id, std::vector<uint8_t>(block.buffer, block.buffer + block.size));
      }
    }

    if (!user_data_root.empty() && !entries.empty()) {
      const std::filesystem::path ach_dir = user_data_root / "achievements";
      const std::filesystem::path icons_dir = ach_dir / "icons";

      bool has_title_icon = false;
      const auto title_block = db.icon();
      if (title_block && title_block.buffer && title_block.size > 0) {
        has_title_icon = WriteBytesIfChanged(icons_dir / "title.png", title_block.buffer,
                                             title_block.size);
      }

      int icons_written = 0;
      for (const auto& [img_id, blob] : icon_blobs) {
        if (WriteBytesIfChanged(icons_dir / fmt::format("{}.png", img_id), blob.data(),
                                blob.size())) {
          ++icons_written;
        }
      }

      struct LangEntry {
        rex::system::XLanguage id;
        const char* key;
      };
      static constexpr LangEntry kLangs[] = {
          {rex::system::XLanguage::kEnglish, "english"},
          {rex::system::XLanguage::kJapanese, "japanese"},
          {rex::system::XLanguage::kGerman, "german"},
          {rex::system::XLanguage::kFrench, "french"},
          {rex::system::XLanguage::kSpanish, "spanish"},
          {rex::system::XLanguage::kItalian, "italian"},
          {rex::system::XLanguage::kKorean, "korean"},
          {rex::system::XLanguage::kTChinese, "tchinese"},
          {rex::system::XLanguage::kPortuguese, "portuguese"},
          {rex::system::XLanguage::kSChinese, "schinese"},
          {rex::system::XLanguage::kPolish, "polish"},
          {rex::system::XLanguage::kRussian, "russian"},
      };

      std::vector<LangEntry> active_langs;
      for (const auto& lang : kLangs) {
        if (!db.title(lang.id).empty()) {
          active_langs.push_back(lang);
        }
      }
      if (active_langs.empty()) {
        const auto def_lang = db.default_language();
        for (const auto& lang : kLangs) {
          if (lang.id == def_lang) {
            active_langs.push_back(lang);
            break;
          }
        }
      }

      std::string content;
      content.reserve(entries.size() * 300);
      content += "# Achievement names and icons exported from default.xex XDBF for PortZone.\n";
      content += fmt::format("title_id = \"{:08X}\"\n", ks->title_id());
      if (has_title_icon) {
        content += "title_icon = \"icons/title.png\"\n";
      }

      for (const auto& e : entries) {
        const uint32_t img_id = static_cast<uint32_t>(e.image_id);
        content += "\n[[achievements]]\n";
        content += fmt::format("id = {}\n", static_cast<uint16_t>(e.id));
        content += fmt::format("gamerscore = {}\n", static_cast<uint16_t>(e.gamerscore));
        content += fmt::format("flags = {}\n", static_cast<uint32_t>(e.flags));
        content += fmt::format("image_id = {}\n", img_id);
        if (icon_blobs.contains(img_id)) {
          content += fmt::format("icon_path = \"icons/{}.png\"\n", img_id);
        }
        for (const auto& lang : active_langs) {
          const std::string label =
              db.GetStringTableEntry(lang.id, static_cast<uint16_t>(e.label_id));
          const std::string desc =
              db.GetStringTableEntry(lang.id, static_cast<uint16_t>(e.description_id));
          const std::string locked =
              db.GetStringTableEntry(lang.id, static_cast<uint16_t>(e.unachieved_id));
          content += fmt::format("label_{} = \"{}\"\n", lang.key, EscapeTomlString(label));
          content += fmt::format("description_{} = \"{}\"\n", lang.key, EscapeTomlString(desc));
          content += fmt::format("locked_{} = \"{}\"\n", lang.key, EscapeTomlString(locked));
        }
      }

      const std::filesystem::path names_path = ach_dir / "names.toml";
      bool names_unchanged = false;
      {
        std::ifstream in(names_path, std::ios::binary);
        if (in) {
          std::ostringstream old;
          old << in.rdbuf();
          names_unchanged = (old.str() == content);
        }
      }
      if (!names_unchanged) {
        if (WriteBytesIfChanged(names_path, reinterpret_cast<const uint8_t*>(content.data()),
                                content.size())) {
          REXLOG_INFO("[achievements] exported {} entries + {} icons to {}", entries.size(),
                      icons_written, ach_dir.string());
        } else {
          REXLOG_WARN("[achievements] failed to write {}", names_path.string());
        }
      }
    }
  }

  // Populate live Switch overlay catalog + subscribe for unlock toasts.
  const auto loaded = ks->achievements().ListAchievements();
  std::vector<timeshift::achievements::AchievementEntry> catalog;
  catalog.reserve(loaded.size());
  for (const auto& info : loaded) {
    timeshift::achievements::AchievementEntry item;
    item.id = info.id;
    item.image_id = info.image_id;
    item.gamerscore = info.gamerscore;
    item.flags = info.flags;
    item.label = info.label;
    item.description = info.description;
    item.locked_description = info.unachieved_description;
    item.unlocked = ks->IsAchievementUnlocked(info.id);
    item.unlock_time = ks->GetAchievementUnlockTime(info.id);
    catalog.push_back(std::move(item));
  }
  timeshift::achievements::SetCatalog(std::move(catalog), std::move(icon_blobs));

  static rex::system::AchievementListenerHandle s_notif_listener = 0;
  if (s_notif_listener == 0) {
    s_notif_listener = ks->achievements().RegisterNotificationCallback(
        [](const rex::system::AchievementEvent& ev) {
          timeshift::achievements::NotifyUnlocked(
              ev.achievement.id, ev.achievement.image_id, ev.achievement.gamerscore,
              ev.achievement.label, ev.achievement.description, ev.unlocked_at_filetime);
        });
  }
}
}  // namespace

extern "C" void RexSwitchOnShowAchievementsUI(uint32_t user_index) {
  (void)user_index;
  timeshift::achievements::g_overlay_cursor.store(0, std::memory_order_relaxed);
  timeshift::achievements::g_overlay_open.store(true, std::memory_order_release);
}

namespace timeshift::app {

class TimeshiftRenutApp : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    InstallCrashHandlers();
#if defined(__SWITCH__)
    InstallCustomIntroVideo();
#endif
    std::fprintf(stderr, "[app] TimeshiftRenutApp::Create - crash boundaries & signal handlers active\n");
    std::fflush(stderr);
    return std::unique_ptr<TimeshiftRenutApp>(new TimeshiftRenutApp(ctx, "timeshift", PPCImageConfig));
  }

  static bool IsRenutBackendSelected() {
    // 1. Explicit backend selection file takes precedence if present
    if (FILE* f = std::fopen("sdmc:/switch/timeshift/backend.txt", "r")) {
      char buf[64] = {};
      if (std::fgets(buf, sizeof(buf) - 1, f)) {
        std::string s(buf);
        s.erase(0, s.find_first_not_of(" \t\r\n"));
        s.erase(s.find_last_not_of(" \t\r\n") + 1);
        std::fclose(f);
        if (s == "vulkan") {
          return false;
        }
        if (s == "renut" || s == "deko3d") {
          return true;
        }
      } else {
        std::fclose(f);
      }
    }

    // 2. CVar gpu_backend check
    std::string cvar_val = std::string(rex::FLAGS_gpu_backend_storage_());
    if (cvar_val == "renut" || cvar_val == "deko3d") {
      return true;
    }
    if (cvar_val == "vulkan") {
      // In this private ReNut executable target, the default backend is ReNut (dormant mode),
      // unless backend.txt explicitly specified "vulkan".
      return true;
    }
    return true;
  }

  protected:
  void OnPreSetup(rex::RuntimeConfig& config) override {
    ApplyConfiguredLogLevel();
#if TIMESHIFT_DEV_BUILD
    REXLOG_INFO("[build] TimeShift Dev Build {} (detailed_telemetry={}, gpu_profile_min=2.0s)",
                TIMESHIFT_DEV_VERSION_STR, TIMESHIFT_DETAILED_TELEMETRY);
#endif
    if (IsRenutBackendSelected()) {
      renut::gpu::ConfigureRuntime(config);
      timeshift::renderer::SetCoordinatedBackendActive(true);
      REXLOG_INFO("[renut] Backend: deko3d / UAM (Switch native Tegra X1)");
      REXLOG_INFO("[renut] Upstream revision: 32a81a83aafd83e25d3a3cccae34f567766402c6, XEX: 0eb9b13de4b44b14f89907b91973209112bca8f229cf7b55e26cc5daa0841050");
      REXLOG_INFO("[renut] Coordinated activation: ACTIVE (ResourceHooksEnabled == true)");
    } else {
      timeshift::renderer::SetCoordinatedBackendActive(false);
      REXLOG_INFO("[gpu] Fallback Vulkan reference backend selected");
    }
  }

  std::optional<rex::PathConfig> OnFinalizePaths(const rex::PathConfig& defaults,
                                                 std::function<void(rex::PathConfig)> resume) override {
    if (IsRenutBackendSelected()) {
      // Start renderer after the window has been created by SetupPresentation
      if (!renut::gpu::StartRenderer(app_context(), [] { return nullptr; })) {
        REXLOG_ERROR("[gpu] ReNut Video / renderer initialization failed: device creation or swapchain error");
        app_context().QuitFromUIThread();
        return std::nullopt;
      }
      REXLOG_INFO("[gpu] ReNut Video / renderer initialized successfully; presentation queue ready");
    }
    ApplyConfiguredLogLevel();
    return rex::ReXApp::OnFinalizePaths(defaults, std::move(resume));
  }

  void OnPostLoadXexImage() override {
    rex::ReXApp::OnPostLoadXexImage();
    ExportAndWireAchievements(runtime() ? runtime()->kernel_state() : nullptr, user_data_root());
  }

  void OnWindowPixelSizeChanged(uint32_t pixel_width, uint32_t pixel_height) override {
    rex::ReXApp::OnWindowPixelSizeChanged(pixel_width, pixel_height);
    if (IsRenutBackendSelected()) {
      renut::gpu::OnWindowResized();
    }
  }

  std::unique_ptr<rex::ui::ImmediateDrawer> OnCreateImmediateDrawer() override {
    // Optional immediate drawer absent on Switch platform
    return nullptr;
  }

  void OnShutdown() override {
    if (IsRenutBackendSelected()) {
      renut::gpu::ShutdownRenderer();
      REXLOG_INFO("[gpu] ReNut Video / renderer shut down cleanly");
    }
    rex::ReXApp::OnShutdown();
  }
};

} // namespace timeshift::app

REX_DEFINE_APP(timeshift, timeshift::app::TimeshiftRenutApp::Create)
