/**
 * @file    gpu/overlay/overlay_drawer.cpp
 */
#include "renut_engine/gpu/overlay/overlay_drawer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <utility>

#include <plume_render_interface.h>

#include "renut_engine/gpu/backend/backend.h"
#include "renut_engine/gpu/log.h"
#include "renut_engine/gpu/backend/video.h"
#if defined(TIMESHIFT_RECOMP)
#include <rex/cvar.h>
#include "achievement_overlay_bridge.h"
#include "perf_breakdown.h"
#include <deque>
#include <unordered_map>
#if defined(__SWITCH__)
#include <switch.h>
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "imstb_truetype.h"
#endif
#endif

#include "host_shaders/overlay_ps.spirv.h"
#include "host_shaders/overlay_vs.spirv.h"
#if defined(PLUME_DEKO3D)  // banjo-nx (2026-10-17): the deko3d back end's
#include "host_shaders/overlay_ps.deko3d.h"
#include "host_shaders/overlay_vs.deko3d.h"
#endif
#if defined(_WIN32)
#include "host_shaders/overlay_ps.dxil.h"
#include "host_shaders/overlay_vs.dxil.h"
#endif

#if defined(TIMESHIFT_RECOMP)
REXCVAR_DEFINE_BOOL(renut_fps_overlay, true, "Renut",
                    "Draw real-time FPS/frametime HUD overlay on screen");
REXCVAR_DECLARE(bool, renut_skip_shadows);
REXCVAR_DECLARE(int32_t, renut_far_plane_m);
REXCVAR_DECLARE(std::string, renut_fps_cap);
REXCVAR_DECLARE(std::string, renut_resolution);
REXCVAR_DECLARE(bool, renut_fxaa);
REXCVAR_DECLARE(std::string, renut_fsr);
REXCVAR_DECLARE(std::string, renut_anisotropic_filtering);
REXCVAR_DECLARE(bool, renut_skip_orig_d3d);
REXCVAR_DECLARE(bool, renut_deko3d_zcull);
REXCVAR_DECLARE(bool, renut_deko3d_depth_compression);
REXCVAR_DECLARE(bool, renut_audio_reverb);
REXCVAR_DECLARE(std::string, renut_gyro_mode);
REXCVAR_DECLARE(std::string, renut_gyro_sens);
REXCVAR_DECLARE(std::string, renut_force_level);
#endif

namespace renut::gpu {

// What the SDK drew in one ImGuiDrawer::Draw, in render target pixels of
// width x height.
struct OverlayDrawer::Frame {
  struct Batch {
    uint32_t first_vertex = 0;
    uint32_t vertex_count = 0;
    uint32_t first_index = 0;
    uint32_t index_count = 0;
  };
  struct DrawCall {
    uint32_t batch = 0;
    bool lines = false;
    uint32_t count = 0;
    uint32_t index_offset = 0;
    int32_t base_vertex = 0;
    plume::RenderRect scissor;
    std::shared_ptr<OverlayTextureData> texture;
  };

  uint32_t width = 0;
  uint32_t height = 0;
  float scale[2] = {};      // coordinate space -> clip space, y down
  float translate[2] = {};
  std::vector<rex::ui::ImmediateVertex> vertices;
  std::vector<uint16_t> indices;
  std::vector<Batch> batches;
  std::vector<DrawCall> draws;
};

namespace {

const plume::RenderInputSlot kVertexSlot(0, sizeof(rex::ui::ImmediateVertex),
                                         plume::RenderInputSlotClassification::PER_VERTEX_DATA);

// The latest recorded frame (UI thread writes, presenting thread reads).
std::mutex g_frame_mutex;
std::shared_ptr<const OverlayDrawer::Frame> g_latest;
uint64_t g_frames_recorded = 0;  // UI thread

// Host textures of textures gone, for the presenting thread to release.
struct Released {
  std::unique_ptr<plume::RenderTexture> texture;
  std::unique_ptr<plume::RenderTextureView> view;
  uint32_t slot = kInvalidDescriptor;
};
std::mutex g_release_mutex;
std::vector<Released> g_released;

// Pipelines and the white texel, made on the presenting thread on first use.
// Kept to the end of the process: the device outlives every frame drawn.
struct Resources {
  bool ready = false;
  bool failed = false;
  std::unique_ptr<plume::RenderShader> vs;
  std::unique_ptr<plume::RenderShader> ps;
  std::unique_ptr<plume::RenderPipeline> triangles;
  std::unique_ptr<plume::RenderPipeline> lines;
  std::unique_ptr<plume::RenderTexture> white;
  std::unique_ptr<plume::RenderTextureView> white_view;
  uint32_t white_slot = kInvalidDescriptor;
#if defined(TIMESHIFT_RECOMP)
  std::unique_ptr<plume::RenderTexture> font;
  std::unique_ptr<plume::RenderTextureView> font_view;
  uint32_t font_slot = kInvalidDescriptor;

  struct AchIconSlot {
    std::unique_ptr<plume::RenderTexture> tex;
    std::unique_ptr<plume::RenderTextureView> view;
    uint32_t slot = kInvalidDescriptor;
    bool failed = false;
  };
  std::unordered_map<uint32_t, AchIconSlot> ach_icons;

#if defined(__SWITCH__)
  bool ttf_attempted = false;
  bool ttf_ready = false;
  std::unique_ptr<plume::RenderTexture> ttf_tex;
  std::unique_ptr<plume::RenderTextureView> ttf_view;
  uint32_t ttf_slot = kInvalidDescriptor;
  float ttf_ascent = 17.0f;
  float ttf_line_h = 22.0f;
  stbtt_packedchar ttf_ascii[95]{};
  stbtt_packedchar ttf_latin1[96]{};
  stbtt_packedchar ttf_punct[6]{};
  stbtt_packedchar ttf_cyr[82]{};
#endif
#endif
};
Resources &GetResources() {
  static Resources *resources = new Resources;
  return *resources;
}

std::unique_ptr<plume::RenderPipeline> CreateOverlayPipeline(plume::RenderDevice *device,
                                                             plume::RenderShader *vs,
                                                             plume::RenderShader *ps,
                                                             plume::RenderPrimitiveTopology topology) {
  const plume::RenderInputElement elements[] = {
      plume::RenderInputElement("POSITION", 0, 0, plume::RenderFormat::R32G32_FLOAT, 0, 0),
      plume::RenderInputElement("TEXCOORD", 0, 1, plume::RenderFormat::R32G32_FLOAT, 0, 8),
      plume::RenderInputElement("COLOR", 0, 2, plume::RenderFormat::R8G8B8A8_UNORM, 0, 16),
  };
  plume::RenderGraphicsPipelineDesc desc;
  desc.pipelineLayout = State().utility_layout.get();
  desc.vertexShader = vs;
  desc.pixelShader = ps;
  desc.primitiveTopology = topology;
  desc.cullMode = plume::RenderCullMode::NONE;
  desc.renderTargetCount = 1;
  desc.renderTargetFormat[0] = plume::RenderFormat::B8G8R8A8_UNORM;
  desc.renderTargetBlend[0] = plume::RenderBlendDesc::AlphaBlend();
  desc.depthTargetFormat = plume::RenderFormat::UNKNOWN;
  desc.inputSlots = &kVertexSlot;
  desc.inputSlotsCount = 1;
  desc.inputElements = elements;
  desc.inputElementsCount = 3;
  return device->createGraphicsPipeline(desc);
}

// Creates a sampleable RGBA8 texture, records its upload and binds a slot.
bool CreateUploadedTexture(uint32_t width, uint32_t height, const uint8_t *rgba,
                           std::unique_ptr<plume::RenderTexture> &out_texture,
                           std::unique_ptr<plume::RenderTextureView> &out_view,
                           uint32_t &out_slot) {
  plume::RenderDevice *device = Video::Device();
  auto texture = device->createTexture(
      plume::RenderTextureDesc::Texture2D(width, height, 1, plume::RenderFormat::R8G8B8A8_UNORM));
  if (!texture)
    return false;
  texture->setName("renut overlay texture");
  auto view = texture->createTextureView(
      plume::RenderTextureViewDesc::Texture2D(plume::RenderFormat::R8G8B8A8_UNORM));
  if (!view)
    return false;
  if (!Video::UploadRGBA8Locked(texture.get(), width, height, rgba))
    return false;
  const uint32_t slot = Video::AllocateTextureSlotLocked();
  if (slot == kInvalidDescriptor)
    return false;
  Video::SetTextureSlotLocked(slot, texture.get(), view.get());
  out_texture = std::move(texture);
  out_view = std::move(view);
  out_slot = slot;
  return true;
}

#if defined(TIMESHIFT_RECOMP)
constexpr uint32_t kFontAtlasW = 128;
constexpr uint32_t kFontAtlasH = 64;
constexpr uint32_t kFontCellW = 8;
constexpr uint32_t kFontCellH = 16;

constexpr uint32_t PackRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  return uint32_t(r) | (uint32_t(g) << 8) | (uint32_t(b) << 16) | (uint32_t(a) << 24);
}

int FontGlyphIndex(char ch) {
  if (ch >= '0' && ch <= '9')
    return ch - '0';
  if (ch >= 'A' && ch <= 'Z')
    return 10 + (ch - 'A');
  if (ch >= 'a' && ch <= 'z')
    return 10 + (ch - 'a');
  switch (ch) {
  case '.': return 36;
  case ':': return 37;
  case '/': return 38;
  case '-': return 39;
  case '>': return 41;
  case '%': return 42;
  default: return 40;  // space
  }
}

void BuildFontAtlasRGBA8(std::vector<uint8_t> &rgba) {
  // 5x7 glyphs: 0-9, A-Z, '.', ':', '/', '-', ' ', '>', '%'
  static constexpr uint8_t kGlyphs[43][7] = {
      {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, // 0
      {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, // 1
      {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}, // 2
      {0x1F, 0x02, 0x04, 0x06, 0x01, 0x11, 0x0E}, // 3
      {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, // 4
      {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, // 5
      {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, // 6
      {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, // 7
      {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, // 8
      {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, // 9
      {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, // A
      {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, // B
      {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, // C
      {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}, // D
      {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, // E
      {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, // F
      {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, // G
      {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, // H
      {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, // I
      {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, // J
      {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, // K
      {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, // L
      {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, // M
      {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}, // N
      {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // O
      {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, // P
      {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, // Q
      {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, // R
      {0x0E, 0x11, 0x10, 0x0E, 0x01, 0x11, 0x0E}, // S
      {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, // T
      {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // U
      {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, // V
      {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}, // W
      {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, // X
      {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, // Y
      {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}, // Z
      {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}, // .
      {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}, // :
      {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10}, // /
      {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}, // -
      {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, // ' '
      {0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10}, // >
      {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}, // %
  };
  rgba.assign(size_t(kFontAtlasW) * kFontAtlasH * 4, 0);
  auto set_px = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (x < 0 || y < 0 || x >= int(kFontAtlasW) || y >= int(kFontAtlasH))
      return;
    const size_t off = (size_t(y) * kFontAtlasW + size_t(x)) * 4;
    if (rgba[off + 3] < a || r == 255) {
      rgba[off + 0] = r;
      rgba[off + 1] = g;
      rgba[off + 2] = b;
      rgba[off + 3] = a;
    }
  };
  for (int idx = 0; idx < 43; ++idx) {
    const int cx = (idx % 16) * int(kFontCellW);
    const int cy = (idx / 16) * int(kFontCellH);
    for (int gy = 0; gy < 7; ++gy) {
      for (int gx = 0; gx < 5; ++gx) {
        if (!(kGlyphs[idx][gy] & (1u << (4 - gx))))
          continue;
        const int px = cx + 1 + gx;
        const int py = cy + 1 + gy;
        for (int oy = -1; oy <= 1; ++oy) {
          for (int ox = -1; ox <= 1; ++ox) {
            if (ox || oy)
              set_px(px + ox, py + oy, 0, 0, 0, 220);
          }
        }
        set_px(px, py, 255, 255, 255, 255);
      }
    }
  }
}

void AppendQuad(std::vector<rex::ui::ImmediateVertex> &verts, float x0, float y0, float x1, float y1,
                float u0, float v0, float u1, float v1, uint32_t color) {
  verts.push_back({x0, y0, u0, v0, color});
  verts.push_back({x1, y0, u1, v0, color});
  verts.push_back({x1, y1, u1, v1, color});
  verts.push_back({x0, y0, u0, v0, color});
  verts.push_back({x1, y1, u1, v1, color});
  verts.push_back({x0, y1, u0, v1, color});
}

void DrawFpsHudLocked(plume::RenderCommandList *cmd, plume::RenderFramebuffer *framebuffer,
                      uint32_t width, uint32_t height) {
  const bool show_hud = REXCVAR_GET(renut_fps_overlay);
  const bool show_menu = timeshift::telemetry::g_menu_open.load(std::memory_order_relaxed);
  if (!show_hud && !show_menu)
    return;
  Resources &r = GetResources();
  if (r.font_slot == kInvalidDescriptor || r.white_slot == kInvalidDescriptor)
    return;

  static std::vector<rex::ui::ImmediateVertex> bg_verts;
  static std::vector<rex::ui::ImmediateVertex> text_verts;
  bg_verts.clear();
  text_verts.clear();

  const float scale = width >= 1200u ? 2.0f : 1.0f;
  const float adv = 6.0f * scale;
  const float glyph_w = 8.0f * scale;
  const float glyph_h = 10.0f * scale;

  auto emit_str_at = [&](float x, float y, const char *str, size_t len, uint32_t col) {
    for (size_t i = 0; i < len; ++i) {
      const int idx = FontGlyphIndex(str[i]);
      const float u0 = float((idx % 16) * kFontCellW) / float(kFontAtlasW);
      const float v0 = float((idx / 16) * kFontCellH) / float(kFontAtlasH);
      const float u1 = float((idx % 16) * kFontCellW + 8) / float(kFontAtlasW);
      const float v1 = float((idx / 16) * kFontCellH + 10) / float(kFontAtlasH);
      AppendQuad(text_verts, x, y, x + glyph_w, y + glyph_h, u0, v0, u1, v1, col);
      x += adv;
    }
  };

  if (show_hud) {
    const uint32_t fps_x10 = timeshift::telemetry::g_hud_fps_x10.load(std::memory_order_relaxed);
    const uint32_t min_x10 = timeshift::telemetry::g_hud_min_fps_x10.load(std::memory_order_relaxed);
    const uint32_t ms_x10 = timeshift::telemetry::g_hud_frame_ms_x10.load(std::memory_order_relaxed);
    const uint32_t gpu_x10 = timeshift::telemetry::g_hud_gpu_ms_x10.load(std::memory_order_relaxed);

    char fps_buf[24];
    char detail_buf[48];
    std::snprintf(fps_buf, sizeof(fps_buf), "FPS %u.%u", fps_x10 / 10u, fps_x10 % 10u);
    std::snprintf(detail_buf, sizeof(detail_buf), "  MIN %u.%u  %u.%uMS  GPU %u.%uMS",
                  min_x10 / 10u, min_x10 % 10u, ms_x10 / 10u, ms_x10 % 10u,
                  gpu_x10 / 10u, gpu_x10 % 10u);

    const uint32_t fps_color = fps_x10 >= 285u ? PackRGBA(95, 255, 115, 255)
                             : fps_x10 >= 220u ? PackRGBA(255, 212, 71, 255)
                                               : PackRGBA(255, 84, 84, 255);
    const uint32_t detail_color = PackRGBA(232, 238, 246, 255);
    const uint32_t bg_color = PackRGBA(8, 12, 18, 190);

    const float pad_x = 8.0f * scale;
    const float pad_y = 4.0f * scale;
    const size_t fps_len = std::strlen(fps_buf);
    const size_t detail_len = std::strlen(detail_buf);
    const float text_w = float(fps_len + detail_len) * adv;
    const float box_w = text_w + 2.0f * pad_x;
    const float box_h = glyph_h + 2.0f * pad_y;
    const float box_x = std::floor((float(width) - box_w) * 0.5f);
    const float box_y = 8.0f;

    AppendQuad(bg_verts, box_x, box_y, box_x + box_w, box_y + box_h, 0.0f, 0.0f, 1.0f, 1.0f, bg_color);
    AppendQuad(bg_verts, box_x, box_y, box_x + box_w, box_y + 2.0f * scale, 0.0f, 0.0f, 1.0f, 1.0f, fps_color);
    emit_str_at(box_x + pad_x, box_y + pad_y, fps_buf, fps_len, fps_color);
    emit_str_at(box_x + pad_x + float(fps_len) * adv, box_y + pad_y, detail_buf, detail_len, detail_color);
  }

  if (show_menu) {
    const int cursor = timeshift::telemetry::g_menu_cursor.load(std::memory_order_relaxed);
    const uint64_t now_ms = static_cast<uint64_t>(timeshift::telemetry::TicksToMs(timeshift::telemetry::NowTicks()));
    const bool just_saved = timeshift::telemetry::g_menu_saved_until_ms.load(std::memory_order_relaxed) > now_ms;

    const std::string &af = REXCVAR_GET(renut_anisotropic_filtering);
    char af_upper[8] = {};
    for (size_t i = 0; i < af.size() && i < 7; ++i)
      af_upper[i] = (af[i] >= 'a' && af[i] <= 'z') ? char(af[i] - 32) : af[i];

    char dist_buf[8];
    const int32_t far_m = REXCVAR_GET(renut_far_plane_m);
    if (far_m <= 0)
      std::snprintf(dist_buf, sizeof(dist_buf), "MAX");
    else
      std::snprintf(dist_buf, sizeof(dist_buf), "%dM", far_m);

    const std::string &force_lvl = REXCVAR_GET(renut_force_level);
    const char *lvl_label = "OFF";
    bool lvl_active = !force_lvl.empty();
    if (lvl_active) {
      lvl_label = "CUSTOM";
      for (int i = 1; i < timeshift::telemetry::kCampaignLevelCount; ++i) {
        if (force_lvl == timeshift::telemetry::kCampaignLevels[i].pak) {
          lvl_label = timeshift::telemetry::kCampaignLevels[i].label;
          break;
        }
      }
    }

    const std::string &fps_cap = REXCVAR_GET(renut_fps_cap);
    char cap_upper[8] = {};
    for (size_t i = 0; i < fps_cap.size() && i < 7; ++i)
      cap_upper[i] = (fps_cap[i] >= 'a' && fps_cap[i] <= 'z') ? char(fps_cap[i] - 32) : fps_cap[i];

    const std::string &res_cfg = REXCVAR_GET(renut_resolution);
    char res_buf[16] = {};
    if (res_cfg == "Auto" || res_cfg.empty()) {
      bool docked = true;
#if defined(__SWITCH__)
      docked = (appletGetOperationMode() == AppletOperationMode_Console);
#endif
      std::snprintf(res_buf, sizeof(res_buf), docked ? "AUTO 720P" : "AUTO 540P");
    } else if (res_cfg == "480p") {
      std::snprintf(res_buf, sizeof(res_buf), "540P");
    } else {
      for (size_t i = 0; i < res_cfg.size() && i < 15; ++i)
        res_buf[i] = (res_cfg[i] >= 'a' && res_cfg[i] <= 'z') ? char(res_cfg[i] - 32) : res_cfg[i];
    }

    struct Row { const char *label; const char *val; uint32_t vcol; };
    const uint32_t col_on = PackRGBA(95, 255, 115, 255);
    const uint32_t col_off = PackRGBA(255, 110, 110, 255);
    const uint32_t col_val = PackRGBA(120, 210, 255, 255);
    const uint32_t col_dim = PackRGBA(175, 185, 200, 255);
    const bool fxaa_on = REXCVAR_GET(renut_fxaa);
    const std::string &fsr_cfg = REXCVAR_GET(renut_fsr);
    char fsr_upper[8] = {};
    for (size_t i = 0; i < fsr_cfg.size() && i < 7; ++i)
      fsr_upper[i] = (fsr_cfg[i] >= 'a' && fsr_cfg[i] <= 'z') ? char(fsr_cfg[i] - 32) : fsr_cfg[i];
    const bool fsr_on = (fsr_cfg != "Off" && !fsr_cfg.empty());
    const bool cap_off = (fps_cap == "Off");
    const bool rev_on = REXCVAR_GET(renut_audio_reverb);
    const std::string &gyro_mode = REXCVAR_GET(renut_gyro_mode);
    char gyro_mode_upper[10] = {};
    for (size_t i = 0; i < gyro_mode.size() && i < 9; ++i)
      gyro_mode_upper[i] = (gyro_mode[i] >= 'a' && gyro_mode[i] <= 'z') ? char(gyro_mode[i] - 32) : gyro_mode[i];
    const bool gyro_on = (gyro_mode != "Off" && !gyro_mode.empty());
    const std::string &gyro_sens = REXCVAR_GET(renut_gyro_sens);
    char gyro_sens_upper[10] = {};
    for (size_t i = 0; i < gyro_sens.size() && i < 9; ++i)
      gyro_sens_upper[i] = (gyro_sens[i] >= 'a' && gyro_sens[i] <= 'z') ? char(gyro_sens[i] - 32) : gyro_sens[i];
    const Row rows[17] = {
        {"FPS HUD", REXCVAR_GET(renut_fps_overlay) ? "ON" : "OFF", REXCVAR_GET(renut_fps_overlay) ? col_on : col_off},
        {"FPS LOCK", cap_upper[0] ? cap_upper : "30", cap_off ? col_off : col_on},
        {"RESOLUTION", res_buf[0] ? res_buf : "AUTO", col_val},
        {"FXAA", fxaa_on ? "ON" : "OFF", fxaa_on ? col_on : col_off},
        {"FSR 1", fsr_upper[0] ? fsr_upper : "MED", fsr_on ? col_on : col_off},
        {"SHADOWS 1024", REXCVAR_GET(renut_skip_shadows) ? "OFF" : "ON", REXCVAR_GET(renut_skip_shadows) ? col_off : col_on},
        {"DRAW DIST", dist_buf, col_val},
        {"ANISO FILTER", af_upper[0] ? af_upper : "2X", col_val},
        {"SKIP D3D COPY", REXCVAR_GET(renut_skip_orig_d3d) ? "ON" : "OFF", REXCVAR_GET(renut_skip_orig_d3d) ? col_on : col_off},
        {"ZCULL RST", REXCVAR_GET(renut_deko3d_zcull) ? "ON" : "OFF", REXCVAR_GET(renut_deko3d_zcull) ? col_on : col_off},
        {"DEPTH CMP RST", REXCVAR_GET(renut_deko3d_depth_compression) ? "ON" : "OFF", REXCVAR_GET(renut_deko3d_depth_compression) ? col_on : col_off},
        {"AUDIO REVERB", rev_on ? "ON" : "OFF", rev_on ? col_on : col_off},
        {"GYRO AIM", gyro_mode_upper[0] ? gyro_mode_upper : "RS", gyro_on ? col_on : col_off},
        {"GYRO SENS", gyro_sens_upper[0] ? gyro_sens_upper : "MED", col_val},
        {"LEVEL JUMP", lvl_label, lvl_active ? col_on : col_dim},
        {"ACHIEVEMENTS", "VIEW", col_val},
        {"SAVE CONFIG", just_saved ? "SAVED" : "APPLY", just_saved ? col_on : col_val},
    };

    const float row_h = 15.0f * scale;
    const float pad_x = 12.0f * scale;
    const float pad_y = 10.0f * scale;
    const float box_w = 240.0f * scale;
    const float box_h = pad_y * 2.0f + row_h * 19.2f;
    const float box_x = std::floor((float(width) - box_w) * 0.5f);
    const float box_y = std::floor((float(height) - box_h) * 0.5f);

    const uint32_t panel_bg = PackRGBA(10, 14, 22, 225);
    const uint32_t accent = PackRGBA(80, 175, 255, 255);
    const uint32_t sel_bg = PackRGBA(45, 85, 145, 210);
    const uint32_t col_white = PackRGBA(240, 245, 255, 255);

    AppendQuad(bg_verts, box_x, box_y, box_x + box_w, box_y + box_h, 0.0f, 0.0f, 1.0f, 1.0f, panel_bg);
    AppendQuad(bg_verts, box_x, box_y, box_x + box_w, box_y + 2.5f * scale, 0.0f, 0.0f, 1.0f, 1.0f, accent);

    const char *title = "RENUT GRAPHICS MENU";
    emit_str_at(box_x + pad_x, box_y + pad_y, title, std::strlen(title), accent);

    for (int i = 0; i < 17; ++i) {
      const float ry = box_y + pad_y + float(i + 1) * row_h + 2.0f * scale;
      if (i == cursor)
        AppendQuad(bg_verts, box_x + 4.0f * scale, ry - 2.0f * scale, box_x + box_w - 4.0f * scale,
                   ry + glyph_h + 2.0f * scale, 0.0f, 0.0f, 1.0f, 1.0f, sel_bg);
      char line_l[32];
      std::snprintf(line_l, sizeof(line_l), "%c %s", (i == cursor) ? '>' : ' ', rows[i].label);
      emit_str_at(box_x + pad_x, ry, line_l, std::strlen(line_l), (i == cursor) ? col_white : col_dim);
      const size_t vlen = std::strlen(rows[i].val);
      emit_str_at(box_x + box_w - pad_x - float(vlen) * adv, ry, rows[i].val, vlen, rows[i].vcol);
    }

    const char *hint = "DPAD:NAV  L/R/A:SET  B/PLUS:EXIT";
    emit_str_at(box_x + pad_x, box_y + box_h - pad_y - glyph_h, hint, std::strlen(hint), col_dim);
  }

  UploadRing &uploads = Video::UploadsLocked();
  const UploadAllocation bg_alloc =
      uploads.Upload(bg_verts.data(), sizeof(rex::ui::ImmediateVertex) * bg_verts.size(), 16);
  const UploadAllocation text_alloc =
      uploads.Upload(text_verts.data(), sizeof(rex::ui::ImmediateVertex) * text_verts.size(), 16);
  if (!bg_alloc || !text_alloc)
    return;

  cmd->setFramebuffer(framebuffer);
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(width), float(height)));
  cmd->setScissors(plume::RenderRect(0, 0, int32_t(width), int32_t(height)));
  cmd->setGraphicsPipelineLayout(State().utility_layout.get());
  cmd->setGraphicsDescriptorSet(State().texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(State().sampler_set.get(), 1);
  cmd->setPipeline(r.triangles.get());

  UtilityPush push{};
  push.scale[0] = 2.0f / float(width);
  push.scale[1] = -2.0f / float(height);
  push.translate[0] = -1.0f;
  push.translate[1] = 1.0f;

  const plume::RenderVertexBufferView bg_view(bg_alloc.ref, bg_alloc.size);
  cmd->setVertexBuffers(0, &bg_view, 1, &kVertexSlot);
  push.texture_index = r.white_slot;
  push.sampler_index = kPointClampSamplerSlot;
  cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
  cmd->drawInstanced(uint32_t(bg_verts.size()), 1, 0, 0);

  const plume::RenderVertexBufferView text_view(text_alloc.ref, text_alloc.size);
  cmd->setVertexBuffers(0, &text_view, 1, &kVertexSlot);
  push.texture_index = r.font_slot;
  push.sampler_index = kPointClampSamplerSlot;
  cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
  cmd->drawInstanced(uint32_t(text_verts.size()), 1, 0, 0);
}

#if defined(__SWITCH__)
constexpr int kAchTtfAtlasW = 512;
constexpr int kAchTtfAtlasH = 512;
constexpr float kAchTtfBasePx = 22.0f;

bool EnsureAchTtfLocked() {
  Resources &r = GetResources();
  if (r.ttf_attempted)
    return r.ttf_ready;
  r.ttf_attempted = true;

  if (R_FAILED(plInitialize(PlServiceType_User)))
    return false;

  PlFontData font_data{};
  if (R_FAILED(plGetSharedFontByType(&font_data, PlSharedFontType_Standard)) ||
      !font_data.address || font_data.size == 0) {
    plExit();
    return false;
  }

  const unsigned char *ttf = static_cast<const unsigned char *>(font_data.address);
  std::vector<unsigned char> alpha(size_t(kAchTtfAtlasW) * kAchTtfAtlasH, 0);
  stbtt_pack_context pc{};
  if (!stbtt_PackBegin(&pc, alpha.data(), kAchTtfAtlasW, kAchTtfAtlasH, 0, 1, nullptr)) {
    plExit();
    return false;
  }
  stbtt_PackSetOversampling(&pc, 1, 1);
  stbtt_PackSetSkipMissingCodepoints(&pc, 1);

  stbtt_pack_range ranges[4]{};
  ranges[0].font_size = kAchTtfBasePx;
  ranges[0].first_unicode_codepoint_in_range = 0x20;
  ranges[0].num_chars = 95;
  ranges[0].chardata_for_range = r.ttf_ascii;

  ranges[1].font_size = kAchTtfBasePx;
  ranges[1].first_unicode_codepoint_in_range = 0xA0;
  ranges[1].num_chars = 96;
  ranges[1].chardata_for_range = r.ttf_latin1;

  ranges[2].font_size = kAchTtfBasePx;
  ranges[2].first_unicode_codepoint_in_range = 0x2018;
  ranges[2].num_chars = 6;
  ranges[2].chardata_for_range = r.ttf_punct;

  ranges[3].font_size = kAchTtfBasePx;
  ranges[3].first_unicode_codepoint_in_range = 0x0400;
  ranges[3].num_chars = 82;
  ranges[3].chardata_for_range = r.ttf_cyr;

  const int ok = stbtt_PackFontRanges(&pc, ttf, 0, ranges, 4);
  float asc = 0.0f, desc = 0.0f, gap = 0.0f;
  stbtt_GetScaledFontVMetrics(ttf, 0, kAchTtfBasePx, &asc, &desc, &gap);
  stbtt_PackEnd(&pc);
  plExit();

  if (!ok)
    return false;

  r.ttf_ascent = asc;
  r.ttf_line_h = (asc - desc + gap) > 1.0f ? (asc - desc + gap) : (kAchTtfBasePx * 1.15f);

  std::vector<uint8_t> rgba(size_t(kAchTtfAtlasW) * kAchTtfAtlasH * 4, 255);
  for (size_t i = 0; i < alpha.size(); ++i) {
    rgba[i * 4 + 3] = alpha[i];
  }
  if (!CreateUploadedTexture(kAchTtfAtlasW, kAchTtfAtlasH, rgba.data(), r.ttf_tex, r.ttf_view,
                             r.ttf_slot)) {
    return false;
  }
  r.ttf_ready = true;
  return true;
}

uint32_t NextUtf8Codepoint(const char *&p, const char *end) {
  const unsigned char c0 = static_cast<unsigned char>(*p++);
  if (c0 < 0x80)
    return c0;
  if ((c0 & 0xE0) == 0xC0 && p < end) {
    const unsigned char c1 = static_cast<unsigned char>(*p++);
    return ((uint32_t(c0 & 0x1F) << 6) | uint32_t(c1 & 0x3F));
  }
  if ((c0 & 0xF0) == 0xE0 && p + 1 < end) {
    const unsigned char c1 = static_cast<unsigned char>(*p++);
    const unsigned char c2 = static_cast<unsigned char>(*p++);
    return ((uint32_t(c0 & 0x0F) << 12) | (uint32_t(c1 & 0x3F) << 6) | uint32_t(c2 & 0x3F));
  }
  if ((c0 & 0xF8) == 0xF0 && p + 2 < end) {
    p += 3;
    return '?';
  }
  return '?';
}

const stbtt_packedchar *LookupPackedGlyph(const Resources &r, uint32_t cp, int &out_idx) {
  if (cp >= 0x20 && cp < 0x20 + 95) {
    out_idx = int(cp - 0x20);
    return r.ttf_ascii;
  }
  if (cp >= 0xA0 && cp < 0xA0 + 96) {
    out_idx = int(cp - 0xA0);
    return r.ttf_latin1;
  }
  if (cp >= 0x2018 && cp < 0x2018 + 6) {
    out_idx = int(cp - 0x2018);
    return r.ttf_punct;
  }
  if (cp >= 0x0400 && cp < 0x0400 + 82) {
    out_idx = int(cp - 0x0400);
    return r.ttf_cyr;
  }
  out_idx = int('?' - 0x20);
  return r.ttf_ascii;
}

float MeasureTtfWidth(const Resources &r, const char *str, size_t len, float font_scale) {
  float x = 0.0f;
  const char *p = str;
  const char *end = str + len;
  while (p < end) {
    const uint32_t cp = NextUtf8Codepoint(p, end);
    if (cp == '\n' || cp == '\r')
      continue;
    int idx = 0;
    const stbtt_packedchar *arr = LookupPackedGlyph(r, cp, idx);
    x += arr[idx].xadvance * font_scale;
  }
  return x;
}

void EmitTtfLine(std::vector<rex::ui::ImmediateVertex> &verts, const Resources &r, float x, float y,
                 const char *str, size_t len, float font_scale, uint32_t col) {
  float xpos = 0.0f;
  float ypos = 0.0f;
  const float base_y = y + r.ttf_ascent * font_scale;
  const char *p = str;
  const char *end = str + len;
  while (p < end) {
    const uint32_t cp = NextUtf8Codepoint(p, end);
    if (cp == '\n' || cp == '\r')
      continue;
    int idx = 0;
    const stbtt_packedchar *arr = LookupPackedGlyph(r, cp, idx);
    stbtt_aligned_quad q{};
    stbtt_GetPackedQuad(arr, kAchTtfAtlasW, kAchTtfAtlasH, idx, &xpos, &ypos, &q, 0);
    const float x0 = x + q.x0 * font_scale;
    const float y0 = base_y + q.y0 * font_scale;
    const float x1 = x + q.x1 * font_scale;
    const float y1 = base_y + q.y1 * font_scale;
    AppendQuad(verts, x0, y0, x1, y1, q.s0, q.t0, q.s1, q.t1, col);
  }
}

void EmitTtfWrapped(std::vector<rex::ui::ImmediateVertex> &verts, const Resources &r, float x,
                    float y, float max_w, int max_lines, const std::string &text, float font_scale,
                    uint32_t col) {
  if (text.empty() || max_lines <= 0)
    return;
  const float line_step = r.ttf_line_h * font_scale;
  size_t pos = 0;
  int line_idx = 0;
  while (pos < text.size() && line_idx < max_lines) {
    while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\n' || text[pos] == '\r'))
      ++pos;
    if (pos >= text.size())
      break;
    size_t best_end = pos;
    size_t scan = pos;
    while (scan < text.size()) {
      size_t word_end = text.find(' ', scan);
      if (word_end == std::string::npos)
        word_end = text.size();
      const float w = MeasureTtfWidth(r, text.data() + pos, word_end - pos, font_scale);
      if (w <= max_w || best_end == pos) {
        best_end = word_end;
        scan = (word_end < text.size()) ? (word_end + 1) : text.size();
      } else {
        break;
      }
    }
    EmitTtfLine(verts, r, x, y + float(line_idx) * line_step, text.data() + pos, best_end - pos,
                font_scale, col);
    pos = best_end;
    ++line_idx;
  }
}
#endif

uint32_t GetAchIconSlotLocked(uint32_t image_id) {
  if (image_id == 0)
    return kInvalidDescriptor;
  Resources &r = GetResources();
  auto it = r.ach_icons.find(image_id);
  if (it != r.ach_icons.end())
    return it->second.failed ? kInvalidDescriptor : it->second.slot;

  Resources::AchIconSlot entry;
  entry.failed = true;
  auto decode_fn = timeshift::achievements::g_decode_png_fn.load(std::memory_order_acquire);
  std::vector<uint8_t> png_bytes;
  if (decode_fn && timeshift::achievements::CopyIconBytes(image_id, png_bytes)) {
    uint32_t iw = 0, ih = 0;
    std::vector<uint8_t> rgba;
    if (decode_fn(png_bytes.data(), png_bytes.size(), &iw, &ih, &rgba) && iw > 0 && ih > 0 &&
        CreateUploadedTexture(iw, ih, rgba.data(), entry.tex, entry.view, entry.slot)) {
      entry.failed = false;
    }
  }
  const uint32_t slot = entry.failed ? kInvalidDescriptor : entry.slot;
  r.ach_icons.emplace(image_id, std::move(entry));
  return slot;
}

void DrawAchievementsLocked(plume::RenderCommandList *cmd, plume::RenderFramebuffer *framebuffer,
                            uint32_t width, uint32_t height) {
  struct ActiveToast {
    timeshift::achievements::AchievementToast data;
    uint64_t start_ms = 0;
  };
  static std::deque<ActiveToast> s_toasts;

  const bool overlay_open = timeshift::achievements::g_overlay_open.load(std::memory_order_acquire);
  const bool toast_pending = timeshift::achievements::g_toast_pending.load(std::memory_order_acquire);
  if (!overlay_open && !toast_pending && s_toasts.empty())
    return;

  Resources &r = GetResources();
  if (r.white_slot == kInvalidDescriptor)
    return;

  const uint64_t now_ms =
      static_cast<uint64_t>(timeshift::telemetry::TicksToMs(timeshift::telemetry::NowTicks()));

  if (toast_pending) {
    std::vector<timeshift::achievements::AchievementToast> incoming;
    timeshift::achievements::PopPendingToasts(incoming);
    for (auto &t : incoming) {
      s_toasts.push_back({std::move(t), 0});
    }
  }

  while (!s_toasts.empty()) {
    if (s_toasts.front().start_ms == 0)
      s_toasts.front().start_ms = now_ms;
    if (now_ms - s_toasts.front().start_ms >= 4500ull) {
      s_toasts.pop_front();
    } else {
      break;
    }
  }

  if (!overlay_open && s_toasts.empty())
    return;

#if defined(__SWITCH__)
  if (!EnsureAchTtfLocked())
    return;
#else
  return;
#endif

  static std::vector<rex::ui::ImmediateVertex> bg_verts;
  static std::vector<rex::ui::ImmediateVertex> text_verts;
  struct IconDraw {
    float x0, y0, x1, y1;
    uint32_t slot;
    uint32_t color;
    plume::RenderRect scissor;
  };
  static std::vector<IconDraw> icon_draws;
  static std::vector<rex::ui::ImmediateVertex> icon_verts;
  bg_verts.clear();
  text_verts.clear();
  icon_draws.clear();

  const float ui_scale = float(height) / 720.0f;
  const plume::RenderRect full_scissor(0, 0, int32_t(width), int32_t(height));

  if (overlay_open) {
    static uint64_t s_catalog_ver = 0;
    static std::vector<timeshift::achievements::AchievementEntry> s_catalog;
    timeshift::achievements::SnapshotCatalog(s_catalog_ver, s_catalog);

    const int total = int(s_catalog.size());
    int unlocked_cnt = 0;
    uint32_t earned_gs = 0;
    uint32_t total_gs = 0;
    for (const auto &it : s_catalog) {
      total_gs += it.gamerscore;
      if (it.unlocked) {
        ++unlocked_cnt;
        earned_gs += it.gamerscore;
      }
    }

    int cursor = timeshift::achievements::g_overlay_cursor.load(std::memory_order_relaxed);
    if (total > 0)
      cursor = std::clamp(cursor, 0, total - 1);
    else
      cursor = 0;

    const float panel_w = 880.0f * ui_scale;
    const float panel_h = 590.0f * ui_scale;
    const float panel_x = std::floor((float(width) - panel_w) * 0.5f);
    const float panel_y = std::floor((float(height) - panel_h) * 0.5f);
    const float pad = 20.0f * ui_scale;

    const uint32_t col_bg = PackRGBA(12, 16, 24, 238);
    const uint32_t col_hdr_bg = PackRGBA(18, 25, 38, 245);
    const uint32_t col_accent = PackRGBA(58, 196, 102, 255);
    const uint32_t col_gold = PackRGBA(255, 208, 72, 255);
    const uint32_t col_white = PackRGBA(240, 244, 252, 255);
    const uint32_t col_dim = PackRGBA(160, 172, 190, 255);
    const uint32_t col_row_sel = PackRGBA(42, 74, 122, 210);
    const uint32_t col_row_unl = PackRGBA(24, 48, 36, 155);
    const uint32_t col_row_lck = PackRGBA(20, 25, 35, 130);
    const uint32_t col_bar_bg = PackRGBA(34, 42, 56, 255);

    AppendQuad(bg_verts, panel_x, panel_y, panel_x + panel_w, panel_y + panel_h, 0, 0, 1, 1, col_bg);
    AppendQuad(bg_verts, panel_x, panel_y, panel_x + panel_w, panel_y + 84.0f * ui_scale, 0, 0, 1, 1,
               col_hdr_bg);
    AppendQuad(bg_verts, panel_x, panel_y, panel_x + panel_w, panel_y + 4.0f * ui_scale, 0, 0, 1, 1,
               col_accent);

    const float title_scale = 1.05f * ui_scale;
    const float sub_scale = 0.85f * ui_scale;
    const char *hdr_title = "ACHIEVEMENTS";
    EmitTtfLine(text_verts, r, panel_x + pad, panel_y + 14.0f * ui_scale, hdr_title,
                std::strlen(hdr_title), title_scale, col_white);

    char summary[96];
    std::snprintf(summary, sizeof(summary), "%d / %d Unlocked    %uG / %uG", unlocked_cnt, total,
                  earned_gs, total_gs);
    const float sum_w = MeasureTtfWidth(r, summary, std::strlen(summary), sub_scale);
    EmitTtfLine(text_verts, r, panel_x + panel_w - pad - sum_w, panel_y + 18.0f * ui_scale, summary,
                std::strlen(summary), sub_scale, col_gold);

    const float bar_x = panel_x + pad;
    const float bar_y = panel_y + 52.0f * ui_scale;
    const float bar_w = panel_w - 2.0f * pad;
    const float bar_h = 8.0f * ui_scale;
    AppendQuad(bg_verts, bar_x, bar_y, bar_x + bar_w, bar_y + bar_h, 0, 0, 1, 1, col_bar_bg);
    if (total > 0 && unlocked_cnt > 0) {
      const float frac = std::clamp(float(unlocked_cnt) / float(total), 0.0f, 1.0f);
      AppendQuad(bg_verts, bar_x, bar_y, bar_x + bar_w * frac, bar_y + bar_h, 0, 0, 1, 1,
                 col_accent);
    }

    const float list_y = panel_y + 94.0f * ui_scale;
    const float list_h = panel_h - 134.0f * ui_scale;
    constexpr int kVisibleRows = 6;
    const float row_gap = 6.0f * ui_scale;
    const float row_h = std::floor((list_h - row_gap * float(kVisibleRows - 1)) / float(kVisibleRows));

    int first_idx = 0;
    if (total > kVisibleRows) {
      first_idx = std::clamp(cursor - kVisibleRows / 2, 0, total - kVisibleRows);
    }

    const plume::RenderRect list_scissor(
        int32_t(panel_x + pad), int32_t(list_y), int32_t(panel_x + panel_w - pad),
        int32_t(list_y + list_h));

    const float icon_sz = row_h - 14.0f * ui_scale;
    const float row_title_scale = 0.88f * ui_scale;
    const float row_desc_scale = 0.72f * ui_scale;

    for (int vis = 0; vis < kVisibleRows && (first_idx + vis) < total; ++vis) {
      const int idx = first_idx + vis;
      const auto &item = s_catalog[size_t(idx)];
      const float ry = list_y + float(vis) * (row_h + row_gap);
      const float rx = panel_x + pad;
      const float rw = panel_w - 2.0f * pad;
      const bool selected = (idx == cursor);

      const uint32_t row_bg = selected ? col_row_sel : (item.unlocked ? col_row_unl : col_row_lck);
      AppendQuad(bg_verts, rx, ry, rx + rw, ry + row_h, 0, 0, 1, 1, row_bg);
      if (selected) {
        AppendQuad(bg_verts, rx, ry, rx + 4.0f * ui_scale, ry + row_h, 0, 0, 1, 1,
                   item.unlocked ? col_accent : col_gold);
      }

      const float ix = rx + 10.0f * ui_scale;
      const float iy = ry + std::floor((row_h - icon_sz) * 0.5f);
      const uint32_t islot = GetAchIconSlotLocked(item.image_id);
      if (islot != kInvalidDescriptor) {
        const uint32_t itint = item.unlocked ? PackRGBA(255, 255, 255, 255)
                                             : PackRGBA(110, 118, 130, 165);
        icon_draws.push_back({ix, iy, ix + icon_sz, iy + icon_sz, islot, itint, list_scissor});
      } else {
        AppendQuad(bg_verts, ix, iy, ix + icon_sz, iy + icon_sz, 0, 0, 1, 1, col_bar_bg);
      }

      const float tx = ix + icon_sz + 14.0f * ui_scale;
      const float right_pad = 130.0f * ui_scale;
      const float max_tw = std::max(80.0f * ui_scale, rw - (tx - rx) - right_pad);

      EmitTtfWrapped(text_verts, r, tx, ry + 7.0f * ui_scale, max_tw, 1, item.label,
                     row_title_scale, item.unlocked ? col_white : col_dim);

      const std::string &desc =
          item.unlocked ? item.description
                        : (item.locked_description.empty() ? item.description : item.locked_description);
      EmitTtfWrapped(text_verts, r, tx, ry + 31.0f * ui_scale, rw - (tx - rx) - 16.0f * ui_scale, 2,
                     desc, row_desc_scale, item.unlocked ? PackRGBA(210, 224, 215, 255) : col_dim);

      char badge[32];
      std::snprintf(badge, sizeof(badge), "%s  %uG", item.unlocked ? "[OK]" : "[--]",
                    item.gamerscore);
      const float bw = MeasureTtfWidth(r, badge, std::strlen(badge), row_title_scale);
      EmitTtfLine(text_verts, r, rx + rw - 12.0f * ui_scale - bw, ry + 7.0f * ui_scale, badge,
                  std::strlen(badge), row_title_scale, item.unlocked ? col_accent : col_gold);
    }

    const char *footer = "D-PAD / STICK: Scroll    L / R: Page    B / +: Close";
    EmitTtfLine(text_verts, r, panel_x + pad, panel_y + panel_h - 30.0f * ui_scale, footer,
                std::strlen(footer), 0.76f * ui_scale, col_dim);
  }

  if (!s_toasts.empty()) {
    const ActiveToast &t = s_toasts.front();
    const float age = float(now_ms - t.start_ms) * 0.001f;
    float alpha = 1.0f;
    if (age < 0.25f)
      alpha = age / 0.25f;
    else if (age > 4.0f)
      alpha = (4.5f - age) / 0.5f;
    alpha = std::clamp(alpha, 0.0f, 1.0f);
    const uint8_t a8 = static_cast<uint8_t>(alpha * 255.0f);
    const uint8_t bg_a = static_cast<uint8_t>(alpha * 232.0f);

    const float tw = 400.0f * ui_scale;
    const float th = 82.0f * ui_scale;
    const float tx = float(width) - tw - 24.0f * ui_scale;
    const float ty = float(height) - th - 24.0f * ui_scale;

    AppendQuad(bg_verts, tx, ty, tx + tw, ty + th, 0, 0, 1, 1, PackRGBA(14, 20, 30, bg_a));
    AppendQuad(bg_verts, tx, ty, tx + 5.0f * ui_scale, ty + th, 0, 0, 1, 1,
               PackRGBA(58, 196, 102, a8));

    const float icon_sz = 56.0f * ui_scale;
    const float ix = tx + 16.0f * ui_scale;
    const float iy = ty + std::floor((th - icon_sz) * 0.5f);
    const uint32_t islot = GetAchIconSlotLocked(t.data.image_id);
    if (islot != kInvalidDescriptor) {
      icon_draws.push_back(
          {ix, iy, ix + icon_sz, iy + icon_sz, islot, PackRGBA(255, 255, 255, a8), full_scissor});
    } else {
      AppendQuad(bg_verts, ix, iy, ix + icon_sz, iy + icon_sz, 0, 0, 1, 1,
                 PackRGBA(36, 48, 64, bg_a));
    }

    const float text_x = ix + icon_sz + 14.0f * ui_scale;
    const char *hdr = "Achievement Unlocked";
    EmitTtfLine(text_verts, r, text_x, ty + 11.0f * ui_scale, hdr, std::strlen(hdr),
                0.78f * ui_scale, PackRGBA(110, 240, 145, a8));

    char title_buf[128];
    std::snprintf(title_buf, sizeof(title_buf), "%s (%uG)", t.data.label.c_str(),
                  t.data.gamerscore);
    EmitTtfWrapped(text_verts, r, text_x, ty + 35.0f * ui_scale,
                   tw - (text_x - tx) - 12.0f * ui_scale, 2, std::string(title_buf),
                   0.80f * ui_scale, PackRGBA(244, 248, 255, a8));
  }

  UploadRing &uploads = Video::UploadsLocked();
  cmd->setFramebuffer(framebuffer);
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(width), float(height)));
  cmd->setScissors(full_scissor);
  cmd->setGraphicsPipelineLayout(State().utility_layout.get());
  cmd->setGraphicsDescriptorSet(State().texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(State().sampler_set.get(), 1);
  cmd->setPipeline(r.triangles.get());

  UtilityPush push{};
  push.scale[0] = 2.0f / float(width);
  push.scale[1] = -2.0f / float(height);
  push.translate[0] = -1.0f;
  push.translate[1] = 1.0f;

  if (!bg_verts.empty()) {
    const UploadAllocation bg_alloc =
        uploads.Upload(bg_verts.data(), sizeof(rex::ui::ImmediateVertex) * bg_verts.size(), 16);
    if (bg_alloc) {
      const plume::RenderVertexBufferView bg_view(bg_alloc.ref, bg_alloc.size);
      cmd->setVertexBuffers(0, &bg_view, 1, &kVertexSlot);
      push.texture_index = r.white_slot;
      push.sampler_index = kPointClampSamplerSlot;
      cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
      cmd->drawInstanced(uint32_t(bg_verts.size()), 1, 0, 0);
    }
  }

  if (!icon_draws.empty()) {
    icon_verts.clear();
    icon_verts.reserve(icon_draws.size() * 6);
    for (const auto &ic : icon_draws) {
      AppendQuad(icon_verts, ic.x0, ic.y0, ic.x1, ic.y1, 0.0f, 0.0f, 1.0f, 1.0f, ic.color);
    }
    const UploadAllocation ic_alloc =
        uploads.Upload(icon_verts.data(), sizeof(rex::ui::ImmediateVertex) * icon_verts.size(), 16);
    if (ic_alloc) {
      const plume::RenderVertexBufferView ic_view(ic_alloc.ref, ic_alloc.size);
      cmd->setVertexBuffers(0, &ic_view, 1, &kVertexSlot);
      push.sampler_index = kLinearClampSamplerSlot;
      for (size_t i = 0; i < icon_draws.size(); ++i) {
        cmd->setScissors(icon_draws[i].scissor);
        push.texture_index = icon_draws[i].slot;
        cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
        cmd->drawInstanced(6, 1, uint32_t(i * 6), 0);
      }
      cmd->setScissors(full_scissor);
    }
  }

  if (!text_verts.empty()) {
    const UploadAllocation txt_alloc =
        uploads.Upload(text_verts.data(), sizeof(rex::ui::ImmediateVertex) * text_verts.size(), 16);
    if (txt_alloc) {
      const plume::RenderVertexBufferView txt_view(txt_alloc.ref, txt_alloc.size);
      cmd->setVertexBuffers(0, &txt_view, 1, &kVertexSlot);
      push.texture_index = r.ttf_slot;
      push.sampler_index = kLinearClampSamplerSlot;
      cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
      cmd->drawInstanced(uint32_t(text_verts.size()), 1, 0, 0);
    }
  }
}
#endif

bool EnsureResourcesLocked() {
  Resources &r = GetResources();
  if (r.ready || r.failed)
    return r.ready;
  plume::RenderDevice *device = Video::Device();
  if (!device || !State().utility_layout)
    return false;
  r.failed = true;
  r.vs = CreateHostShader(device, RENUT_HOST_SHADER(overlay_vs), "overlay_vs");
  r.ps = CreateHostShader(device, RENUT_HOST_SHADER(overlay_ps), "overlay_ps");
  if (!r.vs || !r.ps)
    return false;
  r.triangles = CreateOverlayPipeline(device, r.vs.get(), r.ps.get(),
                                      plume::RenderPrimitiveTopology::TRIANGLE_LIST);
  r.lines = CreateOverlayPipeline(device, r.vs.get(), r.ps.get(),
                                  plume::RenderPrimitiveTopology::LINE_LIST);
  if (!r.triangles || !r.lines) {
    RGPU_ERROR("Overlay pipeline creation failed");
    return false;
  }
  // Untextured ImGui geometry samples a white texel.
  static const uint8_t kWhite[4] = {0xFF, 0xFF, 0xFF, 0xFF};
  if (!CreateUploadedTexture(1, 1, kWhite, r.white, r.white_view, r.white_slot)) {
    RGPU_ERROR("Overlay white texture creation failed");
    return false;
  }
#if defined(TIMESHIFT_RECOMP)
  std::vector<uint8_t> font_rgba;
  BuildFontAtlasRGBA8(font_rgba);
  if (!CreateUploadedTexture(kFontAtlasW, kFontAtlasH, font_rgba.data(), r.font, r.font_view, r.font_slot)) {
    RGPU_ERROR("Overlay FPS font texture creation failed");
    return false;
  }
#endif
  r.failed = false;
  r.ready = true;
  return true;
}

void ReleaseTexturesLocked() {
  std::vector<Released> released;
  {
    std::lock_guard lock(g_release_mutex);
    released.swap(g_released);
  }
  for (Released &r : released) {
    // Frame lists in flight may still sample it: retire rather than free.
    if (r.slot != kInvalidDescriptor)
      Video::FreeTextureSlotLocked(r.slot);
    Video::RetireLocked(std::move(r.view));
    Video::RetireLocked(std::move(r.texture));
  }
}

// The host texture of 'data', made from its pixels the first time; the
// white texel's slot when there is none.
uint32_t TextureSlotLocked(OverlayTextureData *data) {
  if (!data)
    return GetResources().white_slot;
  if (!data->texture && !data->failed) {
    data->failed = !CreateUploadedTexture(data->width, data->height, data->rgba.data(),
                                          data->texture, data->view, data->slot);
    data->rgba.clear();
    data->rgba.shrink_to_fit();
  }
  return data->failed ? GetResources().white_slot : data->slot;
}

} // namespace

OverlayTextureData::OverlayTextureData(uint32_t width, uint32_t height, uint32_t sampler_slot,
                                       const uint8_t *pixels)
    : width(width), height(height), sampler_slot(sampler_slot),
      rgba(pixels, pixels + size_t(width) * height * 4), slot(kInvalidDescriptor) {}

OverlayTextureData::~OverlayTextureData() {
  if (!texture && !view && slot == kInvalidDescriptor)
    return;
  std::lock_guard lock(g_release_mutex);
  g_released.push_back({std::move(texture), std::move(view), slot});
}

OverlayTexture::OverlayTexture(std::shared_ptr<OverlayTextureData> data)
    : rex::ui::ImmediateTexture(data->width, data->height), data_(std::move(data)) {}

OverlayDrawer::OverlayDrawer() = default;

OverlayDrawer::~OverlayDrawer() {
  std::lock_guard lock(g_frame_mutex);
  g_latest.reset();
}

std::unique_ptr<rex::ui::ImmediateTexture>
OverlayDrawer::CreateTexture(uint32_t width, uint32_t height, rex::ui::ImmediateTextureFilter filter,
                             bool is_repeated, const uint8_t *data) {
  (void)is_repeated;
  if (!data || width == 0 || height == 0)
    return nullptr;
  const uint32_t sampler = filter == rex::ui::ImmediateTextureFilter::kNearest
                               ? kPointClampSamplerSlot
                               : kLinearClampSamplerSlot;
  return std::make_unique<OverlayTexture>(
      std::make_shared<OverlayTextureData>(width, height, sampler, data));
}

void OverlayDrawer::Begin(rex::ui::UIDrawContext &ctx, float coord_width, float coord_height) {
  // The base resolves non-positive sizes; read them back through its accessors.
  rex::ui::ImmediateDrawer::Begin(ctx, coord_width, coord_height);
  recording_ = std::make_unique<Frame>();
  recording_->width = ctx.render_target_width();
  recording_->height = ctx.render_target_height();
  recording_->scale[0] = 2.0f / coordinate_space_width();
  recording_->scale[1] = -2.0f / coordinate_space_height();
  recording_->translate[0] = -1.0f;
  recording_->translate[1] = 1.0f;
}

void OverlayDrawer::BeginDrawBatch(const rex::ui::ImmediateDrawBatch &batch) {
  if (!recording_)
    return;
  Frame::Batch b;
  b.first_vertex = uint32_t(recording_->vertices.size());
  b.first_index = uint32_t(recording_->indices.size());
  if (batch.vertices && batch.vertex_count > 0) {
    recording_->vertices.insert(recording_->vertices.end(), batch.vertices,
                                batch.vertices + batch.vertex_count);
    b.vertex_count = uint32_t(batch.vertex_count);
  }
  if (batch.indices && batch.index_count > 0) {
    recording_->indices.insert(recording_->indices.end(), batch.indices,
                               batch.indices + batch.index_count);
    b.index_count = uint32_t(batch.index_count);
  }
  recording_->batches.push_back(b);
}

void OverlayDrawer::Draw(const rex::ui::ImmediateDraw &draw) {
  if (!recording_ || recording_->batches.empty() || draw.count <= 0 ||
      !recording_->batches.back().vertex_count)
    return;
  uint32_t left, top, width, height;
  if (!ScissorToRenderTarget(draw, left, top, width, height))
    return;
  Frame::DrawCall call;
  call.batch = uint32_t(recording_->batches.size() - 1);
  call.lines = draw.primitive_type == rex::ui::ImmediatePrimitiveType::kLines;
  call.count = uint32_t(draw.count);
  call.index_offset = uint32_t(draw.index_offset);
  call.base_vertex = draw.base_vertex;
  call.scissor = plume::RenderRect(int32_t(left), int32_t(top), int32_t(left + width),
                                   int32_t(top + height));
  if (draw.texture)
    call.texture = static_cast<OverlayTexture *>(draw.texture)->data();
  recording_->draws.push_back(std::move(call));
}

void OverlayDrawer::EndDrawBatch() {}

void OverlayDrawer::End() {
  std::shared_ptr<const Frame> frame(std::move(recording_));
  {
    std::lock_guard lock(g_frame_mutex);
    g_latest.swap(frame);
  }
  // The frame replaced (and any texture only it held) goes here, unlocked.
  frame.reset();
  ++g_frames_recorded;
  rex::ui::ImmediateDrawer::End();
}

uint64_t OverlayDrawer::FramesRecorded() {
  return g_frames_recorded;
}

bool OverlayDrawer::HasLatest() {
  std::lock_guard lock(g_frame_mutex);
  return g_latest && !g_latest->draws.empty();
}

void OverlayDrawer::ClearLatest() {
  std::shared_ptr<const Frame> frame;
  {
    std::lock_guard lock(g_frame_mutex);
    g_latest.swap(frame);
  }
}

void OverlayDrawer::DrawLatestLocked(plume::RenderCommandList *cmd,
                                     plume::RenderFramebuffer *framebuffer, uint32_t width,
                                     uint32_t height) {
  ReleaseTexturesLocked();
  std::shared_ptr<const Frame> frame;
  {
    std::lock_guard lock(g_frame_mutex);
    frame = g_latest;
  }
#if defined(TIMESHIFT_RECOMP)
  if (!cmd || !width || !height || !EnsureResourcesLocked())
    return;
  if (!frame || frame->draws.empty() || !frame->width || !frame->height) {
    DrawFpsHudLocked(cmd, framebuffer, width, height);
    DrawAchievementsLocked(cmd, framebuffer, width, height);
    return;
  }
#else
  if (!cmd || !frame || frame->draws.empty() || !frame->width || !frame->height || !width ||
      !height || !EnsureResourcesLocked())
    return;
#endif
  Resources &r = GetResources();

  cmd->setFramebuffer(framebuffer);
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(width), float(height)));
  cmd->setGraphicsPipelineLayout(State().utility_layout.get());
  cmd->setGraphicsDescriptorSet(State().texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(State().sampler_set.get(), 1);

  // Scissors are in the pixels of the size the frame was recorded at; the
  // window may have been resized since.
  const float to_x = float(width) / float(frame->width);
  const float to_y = float(height) / float(frame->height);
  UploadRing &uploads = Video::UploadsLocked();
  uint32_t bound_batch = UINT32_MAX;
  bool batch_ok = false;
  bool indexed = false;
  for (const Frame::DrawCall &call : frame->draws) {
    if (call.batch != bound_batch) {
      bound_batch = call.batch;
      const Frame::Batch &b = frame->batches[call.batch];
      batch_ok = false;
      indexed = b.index_count > 0;
      const UploadAllocation vertices =
          uploads.Upload(frame->vertices.data() + b.first_vertex,
                         sizeof(rex::ui::ImmediateVertex) * uint64_t(b.vertex_count), 16);
      if (!vertices)
        continue;
      const plume::RenderVertexBufferView vertex_view(vertices.ref, vertices.size);
      cmd->setVertexBuffers(0, &vertex_view, 1, &kVertexSlot);
      if (indexed) {
        const UploadAllocation indices = uploads.Upload(
            frame->indices.data() + b.first_index, sizeof(uint16_t) * uint64_t(b.index_count), 16);
        if (!indices)
          continue;
        const plume::RenderIndexBufferView index_view(indices.ref, indices.size,
                                                      plume::RenderFormat::R16_UINT);
        cmd->setIndexBuffer(&index_view);
      }
      batch_ok = true;
    }
    if (!batch_ok)
      continue;

    const int32_t left = std::clamp(int32_t(float(call.scissor.left) * to_x), 0, int32_t(width));
    const int32_t top = std::clamp(int32_t(float(call.scissor.top) * to_y), 0, int32_t(height));
    const int32_t right =
        std::clamp(int32_t(float(call.scissor.right) * to_x + 0.5f), left, int32_t(width));
    const int32_t bottom =
        std::clamp(int32_t(float(call.scissor.bottom) * to_y + 0.5f), top, int32_t(height));
    if (right <= left || bottom <= top)
      continue;
    cmd->setScissors(plume::RenderRect(left, top, right, bottom));
    cmd->setPipeline(call.lines ? r.lines.get() : r.triangles.get());

    UtilityPush push{};
    push.scale[0] = frame->scale[0];
    push.scale[1] = frame->scale[1];
    push.translate[0] = frame->translate[0];
    push.translate[1] = frame->translate[1];
    push.texture_index = TextureSlotLocked(call.texture.get());
    push.sampler_index = call.texture ? call.texture->sampler_slot : kLinearClampSamplerSlot;
    cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
    if (indexed)
      cmd->drawIndexedInstanced(call.count, 1, call.index_offset, call.base_vertex, 0);
    else
      cmd->drawInstanced(call.count, 1, uint32_t(call.base_vertex), 0);
  }
  cmd->setScissors(plume::RenderRect(0, 0, int32_t(width), int32_t(height)));
#if defined(TIMESHIFT_RECOMP)
  DrawFpsHudLocked(cmd, framebuffer, width, height);
  DrawAchievementsLocked(cmd, framebuffer, width, height);
#endif
}

} // namespace renut::gpu
