/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2020 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 */

#include <cstdio>
#include <filesystem>
#include <sstream>

#if !defined(_WIN32)
#include <unistd.h>
#endif

#include <fmt/format.h>

#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xam/user_profile.h>

namespace rex {
namespace system {
namespace xam {

UserProfile::UserProfile() {
  // 58410A1F checks the user XUID against a mask of 0x00C0000000000000 (3<<54),
  // if non-zero, it prevents the user from playing the game.
  // "You do not have permissions to perform this operation."
  xuid_ = 0xB13EBABEBABEBABE;
  name_ = "User";

  // https://cs.rin.ru/forum/viewtopic.php?f=38&t=60668&hilit=gfwl+live&start=195
  // https://github.com/arkem/py360/blob/master/py360/constants.py
  // XPROFILE_GAMER_YAXIS_INVERSION
  AddSetting(std::make_unique<Int32Setting>(0x10040002, 0));
  // XPROFILE_OPTION_CONTROLLER_VIBRATION
  AddSetting(std::make_unique<Int32Setting>(0x10040003, 3));
  // XPROFILE_GAMERCARD_ZONE
  AddSetting(std::make_unique<Int32Setting>(0x10040004, 0));
  // XPROFILE_GAMERCARD_REGION
  AddSetting(std::make_unique<Int32Setting>(0x10040005, 0));
  // XPROFILE_GAMERCARD_CRED
  AddSetting(std::make_unique<Int32Setting>(0x10040006, 0xFA));
  // XPROFILE_GAMERCARD_REP
  AddSetting(std::make_unique<FloatSetting>(0x5004000B, 0.0f));
  // XPROFILE_OPTION_VOICE_MUTED
  AddSetting(std::make_unique<Int32Setting>(0x1004000C, 0));
  // XPROFILE_OPTION_VOICE_THRU_SPEAKERS
  AddSetting(std::make_unique<Int32Setting>(0x1004000D, 0));
  // XPROFILE_OPTION_VOICE_VOLUME
  AddSetting(std::make_unique<Int32Setting>(0x1004000E, 0x64));
  // XPROFILE_GAMERCARD_MOTTO
  AddSetting(std::make_unique<UnicodeSetting>(0x402C0011, u""));
  // XPROFILE_GAMERCARD_TITLES_PLAYED
  AddSetting(std::make_unique<Int32Setting>(0x10040012, 1));
  // XPROFILE_GAMERCARD_ACHIEVEMENTS_EARNED
  AddSetting(std::make_unique<Int32Setting>(0x10040013, 0));
  // XPROFILE_GAMER_DIFFICULTY
  AddSetting(std::make_unique<Int32Setting>(0x10040015, 0));
  // XPROFILE_GAMER_CONTROL_SENSITIVITY
  AddSetting(std::make_unique<Int32Setting>(0x10040018, 0));
  // Preferred color 1
  AddSetting(std::make_unique<Int32Setting>(0x1004001D, 0xFFFF0000u));
  // Preferred color 2
  AddSetting(std::make_unique<Int32Setting>(0x1004001E, 0xFF00FF00u));
  // XPROFILE_GAMER_ACTION_AUTO_AIM
  AddSetting(std::make_unique<Int32Setting>(0x10040022, 1));
  // XPROFILE_GAMER_ACTION_AUTO_CENTER
  AddSetting(std::make_unique<Int32Setting>(0x10040023, 0));
  // XPROFILE_GAMER_ACTION_MOVEMENT_CONTROL
  AddSetting(std::make_unique<Int32Setting>(0x10040024, 0));
  // XPROFILE_GAMER_RACE_TRANSMISSION
  AddSetting(std::make_unique<Int32Setting>(0x10040026, 0));
  // XPROFILE_GAMER_RACE_CAMERA_LOCATION
  AddSetting(std::make_unique<Int32Setting>(0x10040027, 0));
  // XPROFILE_GAMER_RACE_BRAKE_CONTROL
  AddSetting(std::make_unique<Int32Setting>(0x10040028, 0));
  // XPROFILE_GAMER_RACE_ACCELERATOR_CONTROL
  AddSetting(std::make_unique<Int32Setting>(0x10040029, 0));
  // XPROFILE_GAMERCARD_TITLE_CRED_EARNED
  AddSetting(std::make_unique<Int32Setting>(0x10040038, 0));
  // XPROFILE_GAMERCARD_TITLE_ACHIEVEMENTS_EARNED
  AddSetting(std::make_unique<Int32Setting>(0x10040039, 0));

  // If we set this, games will try to get it.
  // XPROFILE_GAMERCARD_PICTURE_KEY
  AddSetting(std::make_unique<UnicodeSetting>(0x4064000F, u"gamercard_picture_key"));

  // XPROFILE_TITLE_SPECIFIC1
  AddSetting(std::make_unique<BinarySetting>(0x63E83FFF));
  // XPROFILE_TITLE_SPECIFIC2
  AddSetting(std::make_unique<BinarySetting>(0x63E83FFE));
  // XPROFILE_TITLE_SPECIFIC3
  AddSetting(std::make_unique<BinarySetting>(0x63E83FFD));
}

bool UserProfile::AddSetting(std::unique_ptr<Setting> setting) {
  if (setting->is_set && setting->is_title_specific()) {
    if (!SaveSetting(setting.get())) {
      return false;
    }
  }

  Setting* previous_setting = setting.get();
  std::swap(settings_[setting->setting_id], previous_setting);

  if (previous_setting) {
    // replace: swap out the old setting from the owning list
    for (auto vec_it = setting_list_.begin(); vec_it != setting_list_.end(); ++vec_it) {
      if (vec_it->get() == previous_setting) {
        vec_it->swap(setting);
        break;
      }
    }
  } else {
    // new setting: add to the owning list
    setting_list_.push_back(std::move(setting));
  }
  return true;
}

UserProfile::Setting* UserProfile::GetSetting(uint32_t setting_id) {
  const auto& it = settings_.find(setting_id);
  if (it == settings_.end()) {
    return nullptr;
  }
  UserProfile::Setting* setting = it->second;
  if (setting->is_title_specific()) {
    // If what we have loaded in memory isn't for the title that is running
    // right now, then load it from disk.
    if (kernel_state_->title_id() != setting->loaded_title_id) {
      LoadSetting(setting);
    }
  }
  return setting;
}

void UserProfile::LoadSetting(UserProfile::Setting* setting) {
  if (setting->is_title_specific()) {
    if (!kernel_state_ || !kernel_state_->content_manager()) {
      return;
    }
    auto content_dir = kernel_state_->content_manager()->ResolveGameUserContentPath();
    auto setting_id = fmt::format("{:08X}", setting->setting_id);
    auto file_path = content_dir / setting_id;
    auto bak_path = content_dir / (setting_id + ".bak");
    auto file = rex::filesystem::OpenFile(file_path, "rb");
    if (!file) {
      std::error_code ec;
      if (std::filesystem::exists(bak_path, ec) && !ec) {
        file = rex::filesystem::OpenFile(bak_path, "rb");
      }
    }
    if (file) {
      if (fseek(file, 0, SEEK_END) == 0) {
        long raw_size = ftell(file);
        if (raw_size >= 0 && fseek(file, 0, SEEK_SET) == 0) {
          std::vector<uint8_t> serialized_data(static_cast<size_t>(raw_size));
          if (raw_size == 0 ||
              fread(serialized_data.data(), 1, serialized_data.size(), file) ==
                  serialized_data.size()) {
            fclose(file);
            setting->Deserialize(serialized_data);
            setting->loaded_title_id = kernel_state_->title_id();
            return;
          }
        }
      }
      fclose(file);
    }
  } else {
    // Unsupported for now.  Other settings aren't per-game and need to be
    // stored some other way.
    REXSYS_WARN("Attempting to load unsupported profile setting from disk");
  }
}

bool UserProfile::SaveSetting(UserProfile::Setting* setting) {
  if (!setting->is_title_specific()) {
    // Unsupported for now.  Other settings aren't per-game and need to be
    // stored some other way.
    REXSYS_WARN("Attempting to save unsupported profile setting to disk");
    return false;
  }
  if (!kernel_state_ || !kernel_state_->content_manager()) {
    return false;
  }

  auto serialized_setting = setting->Serialize();
  auto content_dir = kernel_state_->content_manager()->ResolveGameUserContentPath();
  std::error_code ec;
  std::filesystem::create_directories(content_dir, ec);
  if (ec) {
    return false;
  }

  auto setting_id = fmt::format("{:08X}", setting->setting_id);
  auto file_path = content_dir / setting_id;
  auto tmp_path = content_dir / (setting_id + ".tmp");
  auto bak_path = content_dir / (setting_id + ".bak");

  auto file = rex::filesystem::OpenFile(tmp_path, "wb");
  if (!file) {
    return false;
  }

  bool write_ok = true;
  if (!serialized_setting.empty()) {
    write_ok = std::fwrite(serialized_setting.data(), 1, serialized_setting.size(), file) ==
                   serialized_setting.size() &&
               !std::ferror(file);
  }
  if (write_ok && std::fflush(file) != 0) {
    write_ok = false;
  }
#if !defined(_WIN32)
  if (write_ok && ::fsync(::fileno(file)) != 0) {
    write_ok = false;
  }
#endif
  if (std::fclose(file) != 0) {
    write_ok = false;
  }
  if (!write_ok) {
    std::filesystem::remove(tmp_path, ec);
    return false;
  }

  auto staged_size = std::filesystem::file_size(tmp_path, ec);
  if (ec || staged_size != serialized_setting.size()) {
    std::filesystem::remove(tmp_path, ec);
    return false;
  }

  std::error_code rename_ec;
  std::filesystem::rename(tmp_path, file_path, rename_ec);
  if (rename_ec) {
    std::error_code exists_ec;
    if (!std::filesystem::exists(file_path, exists_ec) || exists_ec) {
      std::filesystem::remove(tmp_path, ec);
      return false;
    }
    std::filesystem::remove(bak_path, ec);
    std::error_code bak_ec;
    std::filesystem::rename(file_path, bak_path, bak_ec);
    if (bak_ec) {
      std::filesystem::remove(tmp_path, ec);
      return false;
    }
    std::error_code dst_ec;
    std::filesystem::rename(tmp_path, file_path, dst_ec);
    if (dst_ec) {
      std::error_code restore_ec;
      std::filesystem::rename(bak_path, file_path, restore_ec);
      std::filesystem::remove(tmp_path, ec);
      return false;
    }
    std::filesystem::remove(bak_path, ec);
  }
  return true;
}

}  // namespace xam
}  // namespace system
}  // namespace rex
