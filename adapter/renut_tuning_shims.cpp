/**
 * @file renut_tuning_shims.cpp
 * @brief Clean adapter stubs and definitions for ReNut tuning, metrics, and telemetry symbols.
 *
 * Provides neutral default tuning and profiling shims without pulling in any foreign game
 * hooks from SA2 or Banjo. Pure, portable, zero-foreign-hook adapter.
 */

#include "renut_engine/gpu/banjo_renut_tuning.h"
#include "renut_engine/gpu/banjo_renut_record.h"
#include "renut_engine/gpu/banjo_renut_checks.h"
#include "renut_engine/gpu/backend/queued.h"
#include "renut_engine/gpu/guest/widescreen.h"
#include "me/masseffect/banjo_pmull_fingerprint.h"
#include "achievement_overlay_bridge.h"
#include "perf_breakdown.h"
#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/frame_latency.h>
#include <rex/logging.h>
#include <rex/ppc.h>
#include <spdlog/sinks/sink.h>
#include <string_view>
#include <xxhash.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(PLUME_DEKO3D) || defined(__SWITCH__) || defined(REX_PLATFORM_SWITCH)
#include <plume_deko3d.h>
#endif
#if defined(__SWITCH__)
#include <switch.h>
#if TIMESHIFT_DEV_BUILD
extern "C" void rex_watchdog_note_render(uint64_t frames);
#endif
#endif

REXCVAR_DECLARE(bool, renut_fps_overlay);
REXCVAR_DECLARE(std::string, renut_fps_cap);
REXCVAR_DECLARE(std::string, renut_resolution);
REXCVAR_DECLARE(bool, renut_fxaa);
REXCVAR_DECLARE(std::string, renut_fsr);
REXCVAR_DECLARE(std::string, renut_anisotropic_filtering);
REXCVAR_DECLARE(bool, renut_vsync);
REXCVAR_DECLARE(bool, renut_skip_orig_d3d);
REXCVAR_DECLARE(bool, renut_skip_shadows);
REXCVAR_DECLARE(bool, renut_deko3d_zcull);
REXCVAR_DECLARE(bool, renut_deko3d_depth_compression);
REXCVAR_DECLARE(bool, renut_deko3d_tiled_cache);
REXCVAR_DECLARE(bool, renut_audio_reverb);
REXCVAR_DECLARE(bool, renut_guest_profiler);
REXCVAR_DECLARE(double, renut_gpu_profile);

namespace timeshift::telemetry {
extern std::atomic<uint32_t> g_telemetry_frame_draws;

namespace {
std::atomic<uint64_t> g_frame_gpu_us{0};
#if TIMESHIFT_DETAILED_TELEMETRY
constexpr uint32_t kWarmupFrames = 60;
constexpr uint32_t kWindowFrames = 150;
constexpr uint32_t kOnePctTailCount = 2;  // ~1.3% tail of 150 frames

std::atomic<uint32_t> g_frame_kicks{0};
std::atomic<uint32_t> g_frame_pipeline_binds{0};
std::atomic<uint64_t> g_frame_upload_bytes{0};
std::atomic<uint32_t> g_frame_resolves_drawn{0};
std::atomic<uint32_t> g_frame_resolves_skipped{0};
std::atomic<uint32_t> g_frame_depth_only{0};
std::atomic<uint64_t> g_frame_game_wait_us{0};

struct PerfSample {
  uint32_t frame_idx;
  double frame_ms;
  double render_busy_ms;
  double gpu_ms;
  double game_wait_ms;
  uint32_t draws;
  uint32_t pipeline_binds;
  uint32_t cmd_submits;
  uint64_t upload_bytes;
  uint32_t resolves_drawn;
  uint32_t resolves_skipped;
  uint32_t depth_only;
  double draw_adp_ms;
  double orig_d3d_ms;
  double fence_wait_ms;
  double fence_qry_ms;
  double tiling_ms;
  double swap_ms;
  double game_frame_ms;
  uint64_t fence_wait_cnt;
  uint64_t fence_qry_cnt;
  uint64_t tiling_cnt;
  double ren_dev_ms;
  double ren_tex_ms;
  double ren_geo_ms;
  double ren_const_ms;
  double ren_pipe_ms;
  double ren_res_ms;
  double ren_pres_ms;
  uint64_t tex_memo_hits;
  uint64_t tex_bind_calls;
  uint64_t tex_create_cnt;
  uint64_t tex_upload_cnt;
  uint64_t tex_upload_bytes;
  double tex_sample_ms;
  double tex_linear_ms;
  double tex_upload_ms;
  double tex_create_ms;
  double tex_handover_ms;
  double tex_sampler_ms;
  double orig_didx_ms;
  uint64_t orig_didx_cnt;
  double orig_up_ms;
  uint64_t orig_up_cnt;
  double orig_clr_ms;
  uint64_t orig_clr_cnt;
  double orig_res_ms;
  uint64_t orig_res_cnt;
};
#endif

void ResetPerFrameCounters() {
  g_telemetry_frame_draws.store(0, std::memory_order_relaxed);
  g_frame_gpu_us.store(0, std::memory_order_relaxed);
#if TIMESHIFT_DETAILED_TELEMETRY
  g_frame_kicks.store(0, std::memory_order_relaxed);
  g_frame_pipeline_binds.store(0, std::memory_order_relaxed);
  g_frame_upload_bytes.store(0, std::memory_order_relaxed);
  g_frame_resolves_drawn.store(0, std::memory_order_relaxed);
  g_frame_resolves_skipped.store(0, std::memory_order_relaxed);
  g_frame_depth_only.store(0, std::memory_order_relaxed);
  g_frame_game_wait_us.store(0, std::memory_order_relaxed);
  g_ticks_draw_adapter.store(0, std::memory_order_relaxed);
  g_ticks_orig_d3d.store(0, std::memory_order_relaxed);
  g_ticks_fence_wait.store(0, std::memory_order_relaxed);
  g_count_fence_wait.store(0, std::memory_order_relaxed);
  g_ticks_fence_query.store(0, std::memory_order_relaxed);
  g_count_fence_query.store(0, std::memory_order_relaxed);
  g_ticks_tiling.store(0, std::memory_order_relaxed);
  g_count_tiling.store(0, std::memory_order_relaxed);
  g_ticks_swap.store(0, std::memory_order_relaxed);
  g_ticks_game_frame.store(0, std::memory_order_relaxed);
  g_ren_ticks_dev.store(0, std::memory_order_relaxed);
  g_ren_ticks_tex.store(0, std::memory_order_relaxed);
  g_ren_ticks_geo.store(0, std::memory_order_relaxed);
  g_ren_ticks_const.store(0, std::memory_order_relaxed);
  g_ren_ticks_pipe.store(0, std::memory_order_relaxed);
  g_ren_ticks_res.store(0, std::memory_order_relaxed);
  g_ren_ticks_pres.store(0, std::memory_order_relaxed);
  g_tex_memo_hits.store(0, std::memory_order_relaxed);
  g_tex_bind_calls.store(0, std::memory_order_relaxed);
  g_tex_create_cnt.store(0, std::memory_order_relaxed);
  g_tex_upload_cnt.store(0, std::memory_order_relaxed);
  g_tex_upload_bytes.store(0, std::memory_order_relaxed);
  g_tex_ticks_sample.store(0, std::memory_order_relaxed);
  g_tex_ticks_linear.store(0, std::memory_order_relaxed);
  g_tex_ticks_upload.store(0, std::memory_order_relaxed);
  g_tex_ticks_create.store(0, std::memory_order_relaxed);
  g_tex_ticks_handover.store(0, std::memory_order_relaxed);
  g_tex_ticks_sampler.store(0, std::memory_order_relaxed);
  g_orig_ticks_didx.store(0, std::memory_order_relaxed);
  g_orig_cnt_didx.store(0, std::memory_order_relaxed);
  g_orig_ticks_up.store(0, std::memory_order_relaxed);
  g_orig_cnt_up.store(0, std::memory_order_relaxed);
  g_orig_ticks_clr.store(0, std::memory_order_relaxed);
  g_orig_cnt_clr.store(0, std::memory_order_relaxed);
  g_orig_ticks_res.store(0, std::memory_order_relaxed);
  g_orig_cnt_res.store(0, std::memory_order_relaxed);
#endif
}

#if TIMESHIFT_DETAILED_TELEMETRY
struct DekoSnap {
  uint64_t draws = 0;
  uint64_t windowDraws = 0;
  uint64_t pipelineBinds = 0;
  uint64_t stateBinds = 0;
  uint64_t barriersPrimitives = 0;
  uint64_t barriersFragments = 0;
  uint64_t barriersFull = 0;
  uint64_t barriersImageInvalidate = 0;
  uint64_t tiledCacheFlushes = 0;
  uint64_t depthResolves = 0;
  uint64_t copyUpload = 0;
  uint64_t copyReadback = 0;
  uint64_t copyImage = 0;
  uint64_t copyResolve = 0;
  uint64_t copyBlit = 0;
  uint64_t shaderCompiles = 0;
  uint64_t shaderCompileFailures = 0;
};

DekoSnap ReadDekoSnap() {
  DekoSnap snap{};
#if defined(PLUME_DEKO3D)
  const plume::Deko3DStats& st = plume::GetDeko3DStats();
  snap.draws = st.draws.load(std::memory_order_relaxed);
  snap.windowDraws = st.windowDraws.load(std::memory_order_relaxed);
  snap.pipelineBinds = st.pipelineBinds.load(std::memory_order_relaxed);
  snap.stateBinds = st.stateBinds.load(std::memory_order_relaxed);
  snap.barriersPrimitives = st.barriersPrimitives.load(std::memory_order_relaxed);
  snap.barriersFragments = st.barriersFragments.load(std::memory_order_relaxed);
  snap.barriersFull = st.barriersFull.load(std::memory_order_relaxed);
  snap.barriersImageInvalidate = st.barriersImageInvalidate.load(std::memory_order_relaxed);
  snap.tiledCacheFlushes = st.tiledCacheFlushes.load(std::memory_order_relaxed);
  snap.depthResolves = st.depthResolves.load(std::memory_order_relaxed);
  snap.copyUpload = st.copyUpload.load(std::memory_order_relaxed);
  snap.copyReadback = st.copyReadback.load(std::memory_order_relaxed);
  snap.copyImage = st.copyImage.load(std::memory_order_relaxed);
  snap.copyResolve = st.copyResolve.load(std::memory_order_relaxed);
  snap.copyBlit = st.copyBlit.load(std::memory_order_relaxed);
  snap.shaderCompiles = st.shaderCompiles.load(std::memory_order_relaxed);
  snap.shaderCompileFailures = st.shaderCompileFailures.load(std::memory_order_relaxed);
#endif
  return snap;
}

DekoSnap g_deko_prev{};
bool g_deko_primed = false;

void PrimeDekoBaseline() {
  g_deko_prev = ReadDekoSnap();
  g_deko_primed = true;
}

void FlushPerfWindowCsv(const PerfSample* samples, uint32_t count) {
  static char csv_buf[131072];
  size_t pos = 0;
  auto append = [&](int n) {
    if (n > 0 && pos + size_t(n) < sizeof(csv_buf)) {
      pos += size_t(n);
    } else if (n > 0) {
      pos = sizeof(csv_buf) - 1;
    }
  };

  append(std::snprintf(
      csv_buf + pos, sizeof(csv_buf) - pos,
      "frame_idx,frame_ms,render_busy_ms,gpu_ms,game_wait_ms,draws,pipeline_binds,"
      "cmd_submits,upload_bytes,resolves_drawn,resolves_skipped,depth_only,"
      "draw_adp_ms,orig_d3d_ms,fence_wait_ms,fence_qry_ms,tiling_ms,swap_ms\n"));

  double sum_frame_ms = 0.0;
  double sum_render_ms = 0.0;
  double sum_gpu_ms = 0.0;
  double sum_wait_ms = 0.0;
  double sum_adp_ms = 0.0;
  double sum_orig_d3d_ms = 0.0;
  double sum_fwait_ms = 0.0;
  double sum_fqry_ms = 0.0;
  double sum_tiling_ms = 0.0;
  double sum_swap_ms = 0.0;
  double sum_gframe_ms = 0.0;
  double sum_ren_dev_ms = 0.0;
  double sum_ren_tex_ms = 0.0;
  double sum_ren_geo_ms = 0.0;
  double sum_ren_const_ms = 0.0;
  double sum_ren_pipe_ms = 0.0;
  double sum_ren_res_ms = 0.0;
  double sum_ren_pres_ms = 0.0;
  uint64_t sum_tex_memo_hits = 0;
  uint64_t sum_tex_bind_calls = 0;
  uint64_t sum_tex_create_cnt = 0;
  uint64_t sum_tex_upload_cnt = 0;
  uint64_t sum_tex_upload_bytes = 0;
  double sum_tex_sample_ms = 0.0;
  double sum_tex_linear_ms = 0.0;
  double sum_tex_upload_ms = 0.0;
  double sum_tex_create_ms = 0.0;
  double sum_tex_handover_ms = 0.0;
  double sum_tex_sampler_ms = 0.0;
  double sum_orig_didx_ms = 0.0;
  uint64_t sum_orig_didx_cnt = 0;
  double sum_orig_up_ms = 0.0;
  uint64_t sum_orig_up_cnt = 0;
  double sum_orig_clr_ms = 0.0;
  uint64_t sum_orig_clr_cnt = 0;
  double sum_orig_res_ms = 0.0;
  uint64_t sum_orig_res_cnt = 0;
  uint64_t sum_draws = 0;
  uint64_t sum_binds = 0;
  uint64_t sum_submits = 0;
  uint64_t sum_upload_bytes = 0;
  uint64_t sum_fwait_cnt = 0;
  uint64_t sum_fqry_cnt = 0;
  uint64_t sum_tiling_cnt = 0;
  double sorted_frame_ms[kWindowFrames];

  for (uint32_t i = 0; i < count; ++i) {
    const PerfSample& s = samples[i];
    sum_frame_ms += s.frame_ms;
    sum_render_ms += s.render_busy_ms;
    sum_gpu_ms += s.gpu_ms;
    sum_wait_ms += s.game_wait_ms;
    sum_adp_ms += s.draw_adp_ms;
    sum_orig_d3d_ms += s.orig_d3d_ms;
    sum_fwait_ms += s.fence_wait_ms;
    sum_fqry_ms += s.fence_qry_ms;
    sum_tiling_ms += s.tiling_ms;
    sum_swap_ms += s.swap_ms;
    sum_gframe_ms += s.game_frame_ms;
    sum_ren_dev_ms += s.ren_dev_ms;
    sum_ren_tex_ms += s.ren_tex_ms;
    sum_ren_geo_ms += s.ren_geo_ms;
    sum_ren_const_ms += s.ren_const_ms;
    sum_ren_pipe_ms += s.ren_pipe_ms;
    sum_ren_res_ms += s.ren_res_ms;
    sum_ren_pres_ms += s.ren_pres_ms;
    sum_tex_memo_hits += s.tex_memo_hits;
    sum_tex_bind_calls += s.tex_bind_calls;
    sum_tex_create_cnt += s.tex_create_cnt;
    sum_tex_upload_cnt += s.tex_upload_cnt;
    sum_tex_upload_bytes += s.tex_upload_bytes;
    sum_tex_sample_ms += s.tex_sample_ms;
    sum_tex_linear_ms += s.tex_linear_ms;
    sum_tex_upload_ms += s.tex_upload_ms;
    sum_tex_create_ms += s.tex_create_ms;
    sum_tex_handover_ms += s.tex_handover_ms;
    sum_tex_sampler_ms += s.tex_sampler_ms;
    sum_orig_didx_ms += s.orig_didx_ms;
    sum_orig_didx_cnt += s.orig_didx_cnt;
    sum_orig_up_ms += s.orig_up_ms;
    sum_orig_up_cnt += s.orig_up_cnt;
    sum_orig_clr_ms += s.orig_clr_ms;
    sum_orig_clr_cnt += s.orig_clr_cnt;
    sum_orig_res_ms += s.orig_res_ms;
    sum_orig_res_cnt += s.orig_res_cnt;
    sum_draws += s.draws;
    sum_binds += s.pipeline_binds;
    sum_submits += s.cmd_submits;
    sum_upload_bytes += s.upload_bytes;
    sum_fwait_cnt += s.fence_wait_cnt;
    sum_fqry_cnt += s.fence_qry_cnt;
    sum_tiling_cnt += s.tiling_cnt;
    sorted_frame_ms[i] = s.frame_ms;

    if (pos + 256 < sizeof(csv_buf)) {
      append(std::snprintf(
          csv_buf + pos, sizeof(csv_buf) - pos,
          "%u,%.3f,%.3f,%.3f,%.3f,%u,%u,%u,%llu,%u,%u,%u,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",
          s.frame_idx, s.frame_ms, s.render_busy_ms, s.gpu_ms, s.game_wait_ms,
          s.draws, s.pipeline_binds, s.cmd_submits,
          static_cast<unsigned long long>(s.upload_bytes),
          s.resolves_drawn, s.resolves_skipped, s.depth_only,
          s.draw_adp_ms, s.orig_d3d_ms, s.fence_wait_ms, s.fence_qry_ms, s.tiling_ms, s.swap_ms));
    }
  }

  std::sort(sorted_frame_ms, sorted_frame_ms + count, [](double a, double b) { return a > b; });
  const uint32_t tail_n = std::min(kOnePctTailCount, count);
  double worst_sum = 0.0;
  for (uint32_t i = 0; i < tail_n; ++i) {
    worst_sum += sorted_frame_ms[i];
  }
  const double avg_frame_ms = sum_frame_ms / double(count);
  const double avg_fps = avg_frame_ms > 0.001 ? 1000.0 / avg_frame_ms : 0.0;
  const double worst_avg_ms = worst_sum / double(tail_n);
  const double low_1pct_fps = worst_avg_ms > 0.001 ? 1000.0 / worst_avg_ms : 0.0;
  const double avg_render_ms = sum_render_ms / double(count);
  const double avg_gpu_ms = sum_gpu_ms / double(count);
  const double avg_wait_ms = sum_wait_ms / double(count);
  const double avg_adp = sum_adp_ms / double(count);
  const double avg_orig_d3d = sum_orig_d3d_ms / double(count);
  const double avg_fwait = sum_fwait_ms / double(count);
  const double avg_fqry = sum_fqry_ms / double(count);
  const double avg_tiling = sum_tiling_ms / double(count);
  const double avg_swap = sum_swap_ms / double(count);
  const double avg_gframe = sum_gframe_ms / double(count);
  const double avg_game_logic =
      std::max(0.0, avg_gframe - (avg_adp + avg_orig_d3d + avg_fwait + avg_fqry + avg_tiling + avg_swap));
  const double avg_ren_dev = sum_ren_dev_ms / double(count);
  const double avg_ren_tex = sum_ren_tex_ms / double(count);
  const double avg_ren_geo = sum_ren_geo_ms / double(count);
  const double avg_ren_const = sum_ren_const_ms / double(count);
  const double avg_ren_pipe = sum_ren_pipe_ms / double(count);
  const double avg_ren_res = sum_ren_res_ms / double(count);
  const double avg_ren_pres = sum_ren_pres_ms / double(count);
  const double avg_ren_sum =
      avg_ren_dev + avg_ren_tex + avg_ren_geo + avg_ren_const + avg_ren_pipe + avg_ren_res + avg_ren_pres;
  const double avg_tex_memo = double(sum_tex_memo_hits) / double(count);
  const double avg_tex_bind = double(sum_tex_bind_calls) / double(count);
  const double avg_tex_sample = sum_tex_sample_ms / double(count);
  const double avg_tex_linear = sum_tex_linear_ms / double(count);
  const double avg_tex_upload = sum_tex_upload_ms / double(count);
  const double avg_tex_upload_cnt = double(sum_tex_upload_cnt) / double(count);
  const double avg_tex_upload_kb = (double(sum_tex_upload_bytes) / 1024.0) / double(count);
  const double avg_tex_create = sum_tex_create_ms / double(count);
  const double avg_tex_create_cnt = double(sum_tex_create_cnt) / double(count);
  const double avg_tex_handover = sum_tex_handover_ms / double(count);
  const double avg_tex_sampler = sum_tex_sampler_ms / double(count);
  const double avg_orig_didx = sum_orig_didx_ms / double(count);
  const double avg_orig_didx_cnt = double(sum_orig_didx_cnt) / double(count);
  const double avg_orig_up = sum_orig_up_ms / double(count);
  const double avg_orig_up_cnt = double(sum_orig_up_cnt) / double(count);
  const double avg_orig_clr = sum_orig_clr_ms / double(count);
  const double avg_orig_clr_cnt = double(sum_orig_clr_cnt) / double(count);
  const double avg_orig_res = sum_orig_res_ms / double(count);
  const double avg_orig_res_cnt = double(sum_orig_res_cnt) / double(count);
  const double avg_draws = double(sum_draws) / double(count);
  const double avg_binds = double(sum_binds) / double(count);
  const double avg_submits = double(sum_submits) / double(count);
  const double avg_upload_kb = (double(sum_upload_bytes) / 1024.0) / double(count);

  append(std::snprintf(
      csv_buf + pos, sizeof(csv_buf) - pos,
      "# summary,avg_frame_ms,avg_fps,one_pct_low_fps,avg_render_busy_ms,avg_gpu_ms,"
      "avg_game_wait_ms,avg_draws,avg_pipeline_binds,avg_cmd_submits,avg_upload_kb\n"
      "# summary_values,%.3f,%.2f,%.2f,%.3f,%.3f,%.3f,%.1f,%.1f,%.2f,%.1f\n",
      avg_frame_ms, avg_fps, low_1pct_fps, avg_render_ms, avg_gpu_ms,
      avg_wait_ms, avg_draws, avg_binds, avg_submits, avg_upload_kb));

#if defined(__SWITCH__)
  const char* path = "sdmc:/switch/timeshift/perf_baseline.csv";
#else
  const char* path = "perf_baseline.csv";
#endif
  if (FILE* f = std::fopen(path, "w")) {
    std::fwrite(csv_buf, 1, pos, f);
    std::fclose(f);
  }

  uint32_t cpu_mhz = 0, gpu_mhz = 0, emc_mhz = 0;
#if defined(__SWITCH__)
  if (R_SUCCEEDED(clkrstInitialize())) {
    ClkrstSession sess{};
    u32 hz = 0;
    if (R_SUCCEEDED(clkrstOpenSession(&sess, PcvModuleId_CpuBus, 3))) {
      if (R_SUCCEEDED(clkrstGetClockRate(&sess, &hz))) cpu_mhz = hz / 1000000u;
      clkrstCloseSession(&sess);
    }
    if (R_SUCCEEDED(clkrstOpenSession(&sess, PcvModuleId_GPU, 3))) {
      if (R_SUCCEEDED(clkrstGetClockRate(&sess, &hz))) gpu_mhz = hz / 1000000u;
      clkrstCloseSession(&sess);
    }
    if (R_SUCCEEDED(clkrstOpenSession(&sess, PcvModuleId_EMC, 3))) {
      if (R_SUCCEEDED(clkrstGetClockRate(&sess, &hz))) emc_mhz = hz / 1000000u;
      clkrstCloseSession(&sess);
    }
    clkrstExit();
  }
#endif
  const uint32_t core_mask = g_game_core_mask.exchange(0, std::memory_order_relaxed);
  const uint32_t allowed_mask = g_allowed_core_mask.load(std::memory_order_relaxed);
  double thr_ms[6]{};
  for (int i = 0; i < 6; ++i) {
    const uint64_t ticks = g_role_cpu_ticks[i].exchange(0, std::memory_order_relaxed);
    thr_ms[i] = TicksToMs(ticks) / double(count);
  }
  uint64_t ho[6]{};
  for (int i = 0; i < 6; ++i) {
    ho[i] = g_handover_counts[i].exchange(0, std::memory_order_relaxed);
  }
  const std::string delta_rep = renut::gpu::SnapshotDeltaReport();

  REXLOG_INFO(
      "[perf] {}f CSV: avg={:.2f}ms ({:.1f} FPS, 1%low={:.1f}), render={:.2f}ms, "
      "gpu={:.2f}ms, wait={:.2f}ms, draws={:.0f}, binds={:.0f}, submits={:.1f}, upload={:.1f}KB",
      count, avg_frame_ms, avg_fps, low_1pct_fps, avg_render_ms, avg_gpu_ms,
      avg_wait_ms, avg_draws, avg_binds, avg_submits, avg_upload_kb);
  REXLOG_INFO(
      "[perf-cpu] {}f: gframe={:.2f}ms (logic={:.2f}, adp={:.2f}, orig_d3d={:.2f}, "
      "fwait={:.2f}[{:.1f}/f], fqry={:.2f}[{:.1f}/f], tile={:.2f}[{:.1f}/f], swap={:.2f}) "
      "cores=0x{:X} clk={}/{}/{}MHz ho=[{},{},{},{},{},{}]",
      count, avg_gframe, avg_game_logic, avg_adp, avg_orig_d3d,
      avg_fwait, double(sum_fwait_cnt) / double(count),
      avg_fqry, double(sum_fqry_cnt) / double(count),
      avg_tiling, double(sum_tiling_cnt) / double(count),
      avg_swap, core_mask, cpu_mhz, gpu_mhz, emc_mhz,
      ho[0], ho[1], ho[2], ho[3], ho[4], ho[5]);
  REXLOG_INFO(
      "[perf-thr] {}f cpu_ms/f: sim={:.2f} draw={:.2f} wrk={:.2f} ren={:.2f} aud={:.2f} strm={:.2f} allowed=0x{:X}",
      count, thr_ms[0], thr_ms[1], thr_ms[2], thr_ms[3], thr_ms[4], thr_ms[5], allowed_mask);
  REXLOG_INFO(
      "[perf-ren] {}f: dev={:.2f} tex={:.2f} geo={:.2f} const={:.2f} "
      "pipe={:.2f} res={:.2f} pres={:.2f} (sum={:.2f}ms)",
      count, avg_ren_dev, avg_ren_tex, avg_ren_geo, avg_ren_const,
      avg_ren_pipe, avg_ren_res, avg_ren_pres, avg_ren_sum);
  REXLOG_INFO(
      "[perf-tex] {}f: memo={:.0f} bind={:.0f} sample={:.2f}ms linear={:.2f}ms "
      "upload={:.2f}ms[{:.1f}/f,{:.1f}KB] create={:.2f}ms[{:.1f}/f] ho={:.2f}ms samp={:.2f}ms",
      count, avg_tex_memo, avg_tex_bind, avg_tex_sample, avg_tex_linear,
      avg_tex_upload, avg_tex_upload_cnt, avg_tex_upload_kb,
      avg_tex_create, avg_tex_create_cnt, avg_tex_handover, avg_tex_sampler);
  REXLOG_INFO(
      "[perf-orig] {}f: didx={:.2f}ms[{:.0f}/f] up={:.2f}ms[{:.0f}/f] "
      "clr={:.2f}ms[{:.0f}/f] res={:.2f}ms[{:.0f}/f]",
      count, avg_orig_didx, avg_orig_didx_cnt, avg_orig_up, avg_orig_up_cnt,
      avg_orig_clr, avg_orig_clr_cnt, avg_orig_res, avg_orig_res_cnt);
  if (g_deko_primed) {
    const DekoSnap cur = ReadDekoSnap();
    const double inv = 1.0 / double(count);
    REXLOG_INFO(
        "[perf-deko] {}f/f: draws={:.1f}(win={:.1f}) pipe={:.1f} state={:.1f} "
        "B[prim={:.1f} frag={:.1f} full={:.1f} inv={:.1f}] tiledFl={:.1f} zRes={:.1f} "
        "cpy[up={:.1f} img={:.1f} res={:.1f} blit={:.1f} rd={:.1f}] uam={}(fail={})",
        count,
        double(cur.draws - g_deko_prev.draws) * inv,
        double(cur.windowDraws - g_deko_prev.windowDraws) * inv,
        double(cur.pipelineBinds - g_deko_prev.pipelineBinds) * inv,
        double(cur.stateBinds - g_deko_prev.stateBinds) * inv,
        double(cur.barriersPrimitives - g_deko_prev.barriersPrimitives) * inv,
        double(cur.barriersFragments - g_deko_prev.barriersFragments) * inv,
        double(cur.barriersFull - g_deko_prev.barriersFull) * inv,
        double(cur.barriersImageInvalidate - g_deko_prev.barriersImageInvalidate) * inv,
        double(cur.tiledCacheFlushes - g_deko_prev.tiledCacheFlushes) * inv,
        double(cur.depthResolves - g_deko_prev.depthResolves) * inv,
        double(cur.copyUpload - g_deko_prev.copyUpload) * inv,
        double(cur.copyImage - g_deko_prev.copyImage) * inv,
        double(cur.copyResolve - g_deko_prev.copyResolve) * inv,
        double(cur.copyBlit - g_deko_prev.copyBlit) * inv,
        double(cur.copyReadback - g_deko_prev.copyReadback) * inv,
        cur.shaderCompiles - g_deko_prev.shaderCompiles,
        cur.shaderCompileFailures - g_deko_prev.shaderCompileFailures);
    g_deko_prev = cur;
  }
  uint64_t sum_res_drawn = 0, sum_res_skip = 0, sum_depth_only = 0;
  for (uint32_t i = 0; i < count; ++i) {
    sum_res_drawn += samples[i].resolves_drawn;
    sum_res_skip += samples[i].resolves_skipped;
    sum_depth_only += samples[i].depth_only;
  }
  REXLOG_INFO(
      "[perf-cfg] {}f: ver={} res={} fsr={} fxaa={} af={} cap={} vsync={} "
      "zcull={} zcomp={} tiled={} skip_d3d={} shad_skip={} rev={} gprof={} gprof_s={:.1f} "
      "res_drawn={:.1f}/f res_skip={:.1f}/f zonly={:.1f}/f",
      count, TIMESHIFT_DEV_VERSION_STR,
      REXCVAR_GET(renut_resolution), REXCVAR_GET(renut_fsr),
      REXCVAR_GET(renut_fxaa) ? 1 : 0, REXCVAR_GET(renut_anisotropic_filtering),
      REXCVAR_GET(renut_fps_cap), REXCVAR_GET(renut_vsync) ? 1 : 0,
      REXCVAR_GET(renut_deko3d_zcull) ? 1 : 0,
      REXCVAR_GET(renut_deko3d_depth_compression) ? 1 : 0,
      REXCVAR_GET(renut_deko3d_tiled_cache) ? 1 : 0,
      REXCVAR_GET(renut_skip_orig_d3d) ? 1 : 0,
      REXCVAR_GET(renut_skip_shadows) ? 1 : 0,
      REXCVAR_GET(renut_audio_reverb) ? 1 : 0,
      REXCVAR_GET(renut_guest_profiler) ? 1 : 0,
      REXCVAR_GET(renut_gpu_profile),
      double(sum_res_drawn) / double(count),
      double(sum_res_skip) / double(count),
      double(sum_depth_only) / double(count));
  if (!delta_rep.empty()) {
    REXLOG_INFO("[perf-delta] {}", delta_rep);
  }
  FlushGuestProfilerWindow();
  rex::FlushLogging();
}
#endif
}  // namespace
}  // namespace timeshift::telemetry

// CVar for diagnostic shaders
REXCVAR_DEFINE_BOOL(banjo_renut_diag_gpu_shaders, false, "Renut", "Diagnostic shader logging");
REXCVAR_DEFINE_BOOL(renut_deko3d_zcull, true, "Renut", "Enable Deko3D hardware ZCull");
REXCVAR_DEFINE_BOOL(renut_deko3d_depth_compression, true, "Renut", "Enable Deko3D hardware depth compression");
REXCVAR_DEFINE_BOOL(renut_deko3d_tiled_cache, false, "Renut", "Enable Deko3D Maxwell hardware tiled cache");
REXCVAR_DEFINE_STRING(renut_gyro_mode, "RS", "Renut", "Switch gyroscope aim mode: Off, RS, Always");
REXCVAR_DEFINE_STRING(renut_gyro_sens, "Med", "Renut", "Switch gyroscope sensitivity: Low, Med, High, Ultra");

namespace {

class BenignNtCreateFileFilterSink final : public spdlog::sinks::sink {
public:
  explicit BenignNtCreateFileFilterSink(spdlog::sink_ptr inner) : inner_(std::move(inner)) {}

  void log(const spdlog::details::log_msg &msg) override {
    const std::string_view payload(msg.payload.data(), msg.payload.size());
    if (payload.find("[NtCreateFile] FAILED") != std::string_view::npos) {
      if (payload.find("SHADERS_cache") != std::string_view::npos ||
          payload.find(".sdc") != std::string_view::npos ||
          payload.find(".sdrc") != std::string_view::npos ||
          payload.find("dictionary.str") != std::string_view::npos ||
          payload.find("DATABASE") != std::string_view::npos ||
          payload.find("SCENES") != std::string_view::npos ||
          payload.find("VOSplines") != std::string_view::npos ||
          payload.find(".rain") != std::string_view::npos ||
          payload.find("0xc000000f") != std::string_view::npos) {
        return;  // Suppress benign optional file/shader-cache probes from the HUD
      }
    }
    inner_->log(msg);
  }

  void flush() override { inner_->flush(); }
  void set_pattern(const std::string &pattern) override { inner_->set_pattern(pattern); }
  void set_formatter(std::unique_ptr<spdlog::formatter> sink_formatter) override {
    inner_->set_formatter(std::move(sink_formatter));
  }

private:
  spdlog::sink_ptr inner_;
};

void InstallHudLogFilter() {
  static std::once_flag once;
  std::call_once(once, [] {
    std::vector<std::pair<spdlog::sinks::sink *, spdlog::sink_ptr>> wrapped;
    for (const auto &cat : rex::GetAllCategories()) {
      if (!cat.logger)
        continue;
      auto &sinks = cat.logger->sinks();
      for (auto &sink : sinks) {
        if (!sink || dynamic_cast<BenignNtCreateFileFilterSink *>(sink.get())) {
          continue;
        }
        spdlog::sink_ptr replacement;
        for (const auto &entry : wrapped) {
          if (entry.first == sink.get()) {
            replacement = entry.second;
            break;
          }
        }
        if (!replacement) {
          replacement = std::make_shared<BenignNtCreateFileFilterSink>(sink);
          wrapped.emplace_back(sink.get(), replacement);
        }
        sink = replacement;
      }
    }
  });
}

}  // namespace

namespace banjo::renut_gpu {

Latched g_latched = []() {
  Latched l;
  l.half_pixel_offset = true;   // D3D9 0.5f texel center: fixes blurriness and bottom/right border bleeding
  l.depth24 = false;            // Unified 32-bit float depth (ZF32_X24S8): prevents mid-frame D24S8/D24FS8 target split
  l.keep_gpu_written = true;    // Prevent evicting GPU resolve targets
  l.depth_words_stencil = false;// Do NOT inject stencil into low byte of depth words
  l.depth_words_view = true;    // Direct read from dest->words view without extra copy
  l.point_minmax_radius = true; // D3D9 point sizes are radii (8.0f divisor for bokeh/point sprites)
  l.alpha_to_mask_test = false; // Keep translucent smoke/fire particles with alpha < 0.5
  l.draw_resolves = true;       // Hardware-drawn color resolves on deko3d
  l.resolve_skip = true;        // Skip duplicate resolves of unchanged targets
  l.exact_streams = false;      // No CPU XXH3 hash on every kick
  l.depth_words_lazy = true;    // Skip redundant 8-bit dest->words writes unless read
  l.depth_handover = true;      // Zero-copy depth handover when whole target matches
  l.cpu_memos = true;           // Frame memo cache of texture slots and surfaces
  l.pipeline_memo = true;       // 512-set L1 pipeline cache
  l.push_constants = true;      // Fast deko3d push uniform constant lines
  l.shared_dedupe = true;
  l.neon_swap = true;           // NEON SIMD byte-swap of vertices on ARM64
  l.capture_pool = true;        // Pool for render command allocations without heap churn
  l.queue_notify_idle = true;   // Don't spam wake syscalls when render thread is running
  l.push_point_only = true;
  l.depth_only = true;          // Fast Z-prepass without pixel shader
  l.output_trim = false;        // Eliminate specialization 901 runtime compilation storms
  l.alpha_spec = false;         // Eliminate specialization 901 runtime compilation storms
  l.tess_spec = true;
  l.ring_cleaner = true;
  return l;
}();
std::atomic<bool> g_latched_ready{true};
std::atomic<int> g_ab_off{0};
bool g_pmull_hash = banjo::pmull_fingerprint::kAvailable;
std::atomic<bool> g_trace_frame{false};

void LatchTuning() {
  g_latched.half_pixel_offset = true;
  g_latched.depth24 = false;
  g_latched.keep_gpu_written = true;
  g_latched.depth_words_stencil = false;
  g_latched.depth_words_view = true;
  g_latched.point_minmax_radius = true;
  g_latched.alpha_to_mask_test = false;
  g_latched.draw_resolves = true;
  g_latched.resolve_skip = true;
  g_latched.exact_streams = false;
  g_latched.depth_words_lazy = true;
  g_latched.depth_handover = true;
  g_latched.cpu_memos = true;
  g_latched.pipeline_memo = true;
  g_latched.push_constants = true;
  g_latched.shared_dedupe = true;
  g_latched.neon_swap = true;
  g_latched.capture_pool = true;
  g_latched.queue_notify_idle = true;
  g_latched.push_point_only = true;
  g_latched.depth_only = true;
  g_latched.output_trim = false;
  g_latched.alpha_spec = false;
  g_latched.tess_spec = true;
  g_latched.ring_cleaner = true;
  g_latched.diag_gpu_shaders = REXCVAR_GET(banjo_renut_diag_gpu_shaders);
  g_latched_ready.store(true, std::memory_order_release);
}

uint64_t PmullHash(const void *data, size_t size, uint64_t seed) {
#if BANJO_PMULL_FINGERPRINT
  return banjo::pmull_fingerprint::Fingerprint(static_cast<const uint8_t *>(data), size, seed);
#else
  return XXH3_64bits_withSeed(data, size, seed);
#endif
}

std::filesystem::path NextToExecutable(const std::string &path) {
  const std::filesystem::path p(path);
  return p.is_relative() ? rex::filesystem::GetExecutableFolder() / p : p;
}

void StartLongLivedThread(void (*fn)(), size_t stack_bytes) {
#if defined(__SWITCH__) || defined(REX_PLATFORM_SWITCH)
  pthread_attr_t attr;
  pthread_attr_init(&attr);
  if (stack_bytes > 0) {
    pthread_attr_setstacksize(&attr, stack_bytes);
  }
  pthread_t thread;
  const int error = pthread_create(
      &thread, &attr, [](void *arg) -> void * {
        reinterpret_cast<void (*)()>(arg)();
        return nullptr;
      },
      reinterpret_cast<void *>(fn));
  pthread_attr_destroy(&attr);
  if (error) {
    std::fprintf(stderr, "[renut] pthread_create failed (%d), %zu KB stack: running as heap thread\n",
                 error, stack_bytes >> 10);
    std::fflush(stderr);
    new std::thread(fn);
  }
#else
  (void)stack_bytes;
  new std::thread(fn);
#endif
}

void OnRenderThreadStart() {
#if defined(__SWITCH__)
  svcSetThreadCoreMask(CUR_THREAD_HANDLE, 2, 1u << 2);
  svcSetThreadPriority(CUR_THREAD_HANDLE, 0x23);
#endif
}
void OnPrebuildWorkerStart() {
#if defined(__SWITCH__)
  svcSetThreadCoreMask(CUR_THREAD_HANDLE, 2, 1u << 2);
  svcSetThreadPriority(CUR_THREAD_HANDLE, 0x28);
#endif
}
void OnBackgroundThreadStart(const char *what) {
  (void)what;
#if defined(__SWITCH__)
  svcSetThreadCoreMask(CUR_THREAD_HANDLE, 2, 1u << 2);
  svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2E);
#endif
}
uint32_t PrebuildWorkers(uint32_t renut_count) { return renut_count; }
bool UploadCached() { return true; }
void CountCards(uint64_t bytes, bool clean) { (void)bytes; (void)clean; }
void CountCardsMissed(uint64_t bytes) { (void)bytes; }
void CountTextureCards(uint64_t bytes, int what) { (void)bytes; (void)what; }
void CountSharedConstants(bool reused) { (void)reused; }
void CountExactCheck(uint64_t bytes, bool stale, bool repeat_in_frame) {
  (void)bytes; (void)stale; (void)repeat_in_frame;
}
void CountKick() {}
void CountDrawKind(bool depth_only, bool depth_only_plain, bool writes_nothing, bool partial_mask) {
  (void)depth_only; (void)depth_only_plain; (void)writes_nothing; (void)partial_mask;
}
uint64_t TextureReserveBytes() { return 256ull << 20; }
uint64_t StreamCacheMaxBytes(uint64_t renut_max) { (void)renut_max; return 32ull << 20; }
uint64_t StreamCacheIdleFrames(uint64_t renut_frames) { (void)renut_frames; return 150u; }
uint32_t UploadTrimResets(uint32_t renut_resets, uint32_t frames_in_flight) {
  (void)renut_resets;
  (void)frames_in_flight;
  return 30u;
}
void CountReserveEviction(uint64_t textures) { (void)textures; }
void ControlNvkLocked() {}
bool RecordWorkerAbOn() { return false; }
void CountDepthWords(bool viewed) { (void)viewed; }
void CountDepthFloatSampled() {}
bool Deko3DDepthCompressionOn() {
  static const bool on = REXCVAR_GET(renut_deko3d_depth_compression);
  return on;
}
bool Deko3DZcullOn() {
  static const bool on = REXCVAR_GET(renut_deko3d_zcull);
  return on;
}
bool Deko3DBarrierMergeOn() { return true; }
bool Deko3DBarrierLeanOn() { return true; }
bool Deko3DTiledCacheOn() {
  static const bool on = REXCVAR_GET(renut_deko3d_tiled_cache);
  return on;
}
bool Deko3DVsOutputsOn() { return false; }
bool Deko3DUamPrmtOn() { return true; }
bool EarlyHoistOn() { return true; }
uint32_t TxqMode() { return 1; }
bool StallPresentOn() { return false; }
bool EarlyZOn() { return true; }
bool Gpr32On() { return false; }
bool LightBranchOn() { return false; }
bool SkinOnceOn() { return false; }
bool EagerKicksOn() { return false; }
void CountSkinOnce(uint32_t kind) { (void)kind; }
void CountExpAdjust(int adjust) { (void)adjust; }
void CountSkinMiss(uint32_t fields) { (void)fields; }
bool NullPsOn() { return false; }
bool DeviceSwizzleOn() { return true; }
bool LatencyTrimOn() { return false; }
uint32_t FurShellEvery() { return 1; }
uint32_t PortraitFurShellEvery() { return 1; }
void CountFurShell(bool drawn) { (void)drawn; }
unsigned Deko3DUamFlags() { return 1471u; }
int Deko3DCompileCore() { return 2; }
int Deko3DCompilePriority() { return 0x2C; }
void CountKickSubmit(int kicks) {
#if TIMESHIFT_DETAILED_TELEMETRY
  // Only kicks == 0 represents an actual GPU command list submit; 1 and 2 track RingCleaner flushes.
  if (kicks == 0) {
    timeshift::telemetry::g_frame_kicks.fetch_add(1, std::memory_order_relaxed);
  }
#else
  (void)kicks;
#endif
}
void CountExactMemoHit(uint64_t bytes) { (void)bytes; }
void CountRingPublished(uint64_t bytes) {
#if TIMESHIFT_DETAILED_TELEMETRY
  timeshift::telemetry::g_frame_upload_bytes.fetch_add(bytes, std::memory_order_relaxed);
#else
  (void)bytes;
#endif
}
void CountDeviceSwizzle(uint32_t frame) { (void)frame; }
void CountHeaderDescDiffer(uint32_t frame) { (void)frame; }
void CountDrawnResolve() {
#if TIMESHIFT_DETAILED_TELEMETRY
  timeshift::telemetry::g_frame_resolves_drawn.fetch_add(1, std::memory_order_relaxed);
#endif
}
void CountSkippedResolve(bool by_clear) {
  (void)by_clear;
#if TIMESHIFT_DETAILED_TELEMETRY
  timeshift::telemetry::g_frame_resolves_skipped.fetch_add(1, std::memory_order_relaxed);
#endif
}
void CountLazyWords(int what) { (void)what; }
void CountHandOver(int what) {
#if TIMESHIFT_DETAILED_TELEMETRY
  if (what >= 0 && what < 6) {
    timeshift::telemetry::g_handover_counts[what].fetch_add(1, std::memory_order_relaxed);
  }
#else
  (void)what;
#endif
}
void CountPushedConstants(uint64_t bytes, int what) { (void)bytes; (void)what; }
void CountFetchAlignment(bool aligned) { (void)aligned; }
void NotePipelineBuilt() {}
void CountTessGrid(uint64_t corners, uint64_t vertices) { (void)corners; (void)vertices; }
void CountBoolSpec(BoolSpecEvent event) { (void)event; }
void ReportNvk() {}
void BeforePipelineBind(plume::RenderPipeline *pipeline) {
  (void)pipeline;
#if TIMESHIFT_DETAILED_TELEMETRY
  timeshift::telemetry::g_frame_pipeline_binds.fetch_add(1, std::memory_order_relaxed);
#endif
}
int DiagBuildDelayMs() { return 0; }
void ResolveTraceFrameStart() {}
void BeforeDeviceCreated() {
  InstallHudLogFilter();
#if defined(PLUME_DEKO3D)
  plume::Deko3DOptions opts{};
  opts.zcull = Deko3DZcullOn();
  opts.depthCompression = Deko3DDepthCompressionOn();
  opts.vsOutputs = Deko3DVsOutputsOn();
  opts.uamFlags = Deko3DUamFlags();
  opts.compileCore = Deko3DCompileCore();
  opts.compilePriority = Deko3DCompilePriority();
  opts.mergeBarriers = Deko3DBarrierMergeOn();
  opts.leanBarriers = Deko3DBarrierLeanOn();
  opts.tiledCache = Deko3DTiledCacheOn();
  plume::Deko3DSetOptions(opts);
#endif
}
void OnDeviceCreated(plume::RenderDevice *device) { (void)device; }
void BeforeDeviceDestroyed() {}
void StatsGameFrame() {}
void StatsRenderThreadFrame(double busy_ms) { (void)busy_ms; }
void StatsGpuFrame(double ms) { (void)ms; }
void CountDepthOnly() {
#if TIMESHIFT_DETAILED_TELEMETRY
  timeshift::telemetry::g_frame_depth_only.fetch_add(1, std::memory_order_relaxed);
#endif
}
void CountLateStale(uint64_t copies) { (void)copies; }

}  // namespace banjo::renut_gpu

namespace banjo::renut_gpu::record {

plume::RenderCommandList *Wrap(plume::RenderCommandList *real) { return real; }
void Drain() {}
bool SetBlendConstants(plume::RenderCommandList *cmd, const float rgba[4]) {
  (void)cmd; (void)rgba;
  return false;
}
bool IsProxy(const plume::RenderCommandList *cmd) {
  (void)cmd;
  return false;
}
void Shutdown() {}
void Report(int seconds) { (void)seconds; }

}  // namespace banjo::renut_gpu::record

namespace banjo::renut_gpu::checks {

void QueueKickFlush() {}

}  // namespace banjo::renut_gpu::checks

namespace renut::gpu {

uint32_t GuestScreenWidth() {
  return 1280;
}

}  // namespace renut::gpu

namespace timeshift::telemetry {
namespace {

uint32_t QuantizeTenth(double val) {
  if (val <= 0.0) return 0u;
  const long long rounded = std::llround(val * 10.0);
  if (rounded <= 0) return 0u;
  if (rounded >= 999999LL) return 999999u;
  return static_cast<uint32_t>(rounded);
}

void UpdateLiveFpsStats(uint32_t frame_idx, double frame_ms, double ren_ms, double gpu_ms, uint32_t draws) {
  const double clamped_ms = std::max(0.01, frame_ms);

  // 0.25s rolling window for the in-game FPS HUD overlay.
  static double hud_ms = 0.0;
  static double hud_max_ms = 0.0;
  static double hud_gpu_ms = 0.0;
  static uint64_t hud_draws = 0;
  static uint32_t hud_frames = 0;
  static bool hud_primed = false;

  hud_ms += clamped_ms;
  hud_max_ms = std::max(hud_max_ms, clamped_ms);
  hud_gpu_ms += gpu_ms;
  hud_draws += draws;
  ++hud_frames;

  if (!hud_primed || hud_ms >= 250.0) {
    const double fps = (1000.0 * double(hud_frames)) / hud_ms;
    const double min_fps = hud_max_ms > 0.1 ? (1000.0 / hud_max_ms) : fps;
    const double avg_ms = hud_ms / double(hud_frames);
    const double avg_gpu = hud_gpu_ms / double(hud_frames);
    g_hud_fps_x10.store(QuantizeTenth(fps), std::memory_order_relaxed);
    g_hud_min_fps_x10.store(QuantizeTenth(min_fps), std::memory_order_relaxed);
    g_hud_frame_ms_x10.store(QuantizeTenth(avg_ms), std::memory_order_relaxed);
    g_hud_gpu_ms_x10.store(QuantizeTenth(avg_gpu), std::memory_order_relaxed);
    g_hud_draws.store(static_cast<uint32_t>(hud_draws / hud_frames), std::memory_order_relaxed);
    hud_primed = true;
    hud_ms = 0.0;
    hud_max_ms = 0.0;
    hud_gpu_ms = 0.0;
    hud_draws = 0;
    hud_frames = 0;
  }

#if TIMESHIFT_DETAILED_TELEMETRY
  if (frame_idx == kWarmupFrames && !g_deko_primed) {
    PrimeDekoBaseline();
  }
  if (frame_idx >= kWarmupFrames) {
    static PerfSample s_window[kWindowFrames]{};
    static uint32_t s_win_pos = 0;
    PerfSample& s = s_window[s_win_pos++];
    s.frame_idx = frame_idx;
    s.frame_ms = clamped_ms;
    s.render_busy_ms = ren_ms;
    s.gpu_ms = gpu_ms;
    s.game_wait_ms = double(g_frame_game_wait_us.exchange(0, std::memory_order_relaxed)) / 1000.0;
    s.draws = draws;
    s.pipeline_binds = g_frame_pipeline_binds.exchange(0, std::memory_order_relaxed);
    s.cmd_submits = g_frame_kicks.exchange(0, std::memory_order_relaxed);
    s.upload_bytes = g_frame_upload_bytes.exchange(0, std::memory_order_relaxed);
    s.resolves_drawn = g_frame_resolves_drawn.exchange(0, std::memory_order_relaxed);
    s.resolves_skipped = g_frame_resolves_skipped.exchange(0, std::memory_order_relaxed);
    s.depth_only = g_frame_depth_only.exchange(0, std::memory_order_relaxed);
    s.draw_adp_ms = TicksToMs(g_ticks_draw_adapter.exchange(0, std::memory_order_relaxed));
    s.orig_d3d_ms = TicksToMs(g_ticks_orig_d3d.exchange(0, std::memory_order_relaxed));
    s.fence_wait_ms = TicksToMs(g_ticks_fence_wait.exchange(0, std::memory_order_relaxed));
    s.fence_qry_ms = TicksToMs(g_ticks_fence_query.exchange(0, std::memory_order_relaxed));
    s.tiling_ms = TicksToMs(g_ticks_tiling.exchange(0, std::memory_order_relaxed));
    s.swap_ms = TicksToMs(g_ticks_swap.exchange(0, std::memory_order_relaxed));
    s.game_frame_ms = TicksToMs(g_ticks_game_frame.exchange(0, std::memory_order_relaxed));
    s.fence_wait_cnt = g_count_fence_wait.exchange(0, std::memory_order_relaxed);
    s.fence_qry_cnt = g_count_fence_query.exchange(0, std::memory_order_relaxed);
    s.tiling_cnt = g_count_tiling.exchange(0, std::memory_order_relaxed);
    s.ren_dev_ms = TicksToMs(g_ren_ticks_dev.exchange(0, std::memory_order_relaxed));
    s.ren_tex_ms = TicksToMs(g_ren_ticks_tex.exchange(0, std::memory_order_relaxed));
    s.ren_geo_ms = TicksToMs(g_ren_ticks_geo.exchange(0, std::memory_order_relaxed));
    s.ren_const_ms = TicksToMs(g_ren_ticks_const.exchange(0, std::memory_order_relaxed));
    s.ren_pipe_ms = TicksToMs(g_ren_ticks_pipe.exchange(0, std::memory_order_relaxed));
    s.ren_res_ms = TicksToMs(g_ren_ticks_res.exchange(0, std::memory_order_relaxed));
    s.ren_pres_ms = TicksToMs(g_ren_ticks_pres.exchange(0, std::memory_order_relaxed));
    s.tex_memo_hits = g_tex_memo_hits.exchange(0, std::memory_order_relaxed);
    s.tex_bind_calls = g_tex_bind_calls.exchange(0, std::memory_order_relaxed);
    s.tex_create_cnt = g_tex_create_cnt.exchange(0, std::memory_order_relaxed);
    s.tex_upload_cnt = g_tex_upload_cnt.exchange(0, std::memory_order_relaxed);
    s.tex_upload_bytes = g_tex_upload_bytes.exchange(0, std::memory_order_relaxed);
    s.tex_sample_ms = TicksToMs(g_tex_ticks_sample.exchange(0, std::memory_order_relaxed));
    s.tex_linear_ms = TicksToMs(g_tex_ticks_linear.exchange(0, std::memory_order_relaxed));
    s.tex_upload_ms = TicksToMs(g_tex_ticks_upload.exchange(0, std::memory_order_relaxed));
    s.tex_create_ms = TicksToMs(g_tex_ticks_create.exchange(0, std::memory_order_relaxed));
    s.tex_handover_ms = TicksToMs(g_tex_ticks_handover.exchange(0, std::memory_order_relaxed));
    s.tex_sampler_ms = TicksToMs(g_tex_ticks_sampler.exchange(0, std::memory_order_relaxed));
    s.orig_didx_ms = TicksToMs(g_orig_ticks_didx.exchange(0, std::memory_order_relaxed));
    s.orig_didx_cnt = g_orig_cnt_didx.exchange(0, std::memory_order_relaxed);
    s.orig_up_ms = TicksToMs(g_orig_ticks_up.exchange(0, std::memory_order_relaxed));
    s.orig_up_cnt = g_orig_cnt_up.exchange(0, std::memory_order_relaxed);
    s.orig_clr_ms = TicksToMs(g_orig_ticks_clr.exchange(0, std::memory_order_relaxed));
    s.orig_clr_cnt = g_orig_cnt_clr.exchange(0, std::memory_order_relaxed);
    s.orig_res_ms = TicksToMs(g_orig_ticks_res.exchange(0, std::memory_order_relaxed));
    s.orig_res_cnt = g_orig_cnt_res.exchange(0, std::memory_order_relaxed);
    if (s_win_pos >= kWindowFrames) {
      FlushPerfWindowCsv(s_window, kWindowFrames);
      s_win_pos = 0;
    }
  }
#else
  (void)frame_idx;
  (void)ren_ms;
#endif
}

}  // namespace
}  // namespace timeshift::telemetry

namespace renut::frame_stats {

void OnGameFrame() {}
void OnGpuFrame(double ms) {
  const uint64_t us = ms > 0.0 ? static_cast<uint64_t>(ms * 1000.0) : 0ULL;
  timeshift::telemetry::g_frame_gpu_us.fetch_add(us, std::memory_order_relaxed);
}
void OnRenderThreadFrame(double busy_ms) {
  using Clock = std::chrono::steady_clock;
  static uint32_t s_total_frames = 0;
  static bool s_has_prev = false;
  static Clock::time_point s_prev_tp{};

  const Clock::time_point now = Clock::now();
  const double frame_ms =
      s_has_prev ? std::chrono::duration<double, std::milli>(now - s_prev_tp).count()
                 : (busy_ms > 0.5 ? busy_ms : 16.67);
  s_prev_tp = now;
  s_has_prev = true;

  const uint32_t frame_idx = s_total_frames++;
#if defined(__SWITCH__) && TIMESHIFT_DEV_BUILD
  rex_watchdog_note_render(uint64_t(frame_idx) + 1u);
#endif
#if TIMESHIFT_DETAILED_TELEMETRY
  timeshift::telemetry::AccountThreadCpuTicks(3);
#endif
  const double cur_gpu_ms =
      double(timeshift::telemetry::g_frame_gpu_us.exchange(0, std::memory_order_relaxed)) / 1000.0;
  const uint32_t cur_draws =
      timeshift::telemetry::g_telemetry_frame_draws.exchange(0, std::memory_order_relaxed);
  timeshift::telemetry::UpdateLiveFpsStats(frame_idx, frame_ms, busy_ms, cur_gpu_ms, cur_draws);

  timeshift::telemetry::ResetPerFrameCounters();
}
void OnGameThreadWait(double ms) {
#if TIMESHIFT_DETAILED_TELEMETRY
  const uint64_t us = ms > 0.0 ? static_cast<uint64_t>(ms * 1000.0) : 0ULL;
  timeshift::telemetry::g_frame_game_wait_us.fetch_add(us, std::memory_order_relaxed);
#else
  (void)ms;
#endif
}

}  // namespace renut::frame_stats

namespace rex::latency {

void NoteGpuDone(unsigned long frame) {
  (void)frame;
}

}  // namespace rex::latency

namespace rex::system {
struct GpuCreateInfo;
class IGraphicsSystem;
}

REXCVAR_DEFINE_BOOL(renut_skip_shadows, false, "Renut",
                    "Skip 1024x1024 depth-only shadow map draws for higher FPS");
REXCVAR_DEFINE_INT32(renut_far_plane_m, 0, "Renut",
                     "Camera far-plane max distance in meters (0 = original 10000m)");
REXCVAR_DEFINE_STRING(renut_force_level, "", "Renut",
                      "Override level name for automated shader harvesting");

extern "C" {
void __real_sub_821EFB10(PPCContext& ctx, uint8_t* base);
void __wrap_sub_821EFB10(PPCContext& ctx, uint8_t* base) {
  if (ctx.r5.u32 == 1004u && ctx.r6.u32 >= 0x10000u && ctx.r6.u32 < 0xF0000000u) {
    const uint16_t msg_sz =
        __builtin_bswap16(*reinterpret_cast<const uint16_t*>(base + ctx.r6.u32 + 2));
    char* lvl = reinterpret_cast<char*>(base + ctx.r6.u32 + 4);
    char* sub = reinterpret_cast<char*>(base + ctx.r6.u32 + 264);
    const std::string force = REXCVAR_GET(renut_force_level);
    const bool is_menu = (std::strcmp(lvl, "menu") == 0 || std::strcmp(lvl, "menu.lg") == 0);
    if (!force.empty() && !is_menu && lvl[0] != '\0') {
      std::string target = force;
      const size_t lvl_len = std::strlen(lvl);
      if (lvl_len >= 3 && std::strcmp(lvl + lvl_len - 3, ".lg") == 0 &&
          (target.size() < 3 || target.compare(target.size() - 3, 3, ".lg") != 0)) {
        target += ".lg";
      }
      const size_t n = std::min<size_t>(target.size(), 255);
      std::memcpy(lvl, target.data(), n);
      lvl[n] = '\0';
      if (msg_sz >= 328) {
        sub[0] = '\0';
      }
    }
  }
  __real_sub_821EFB10(ctx, base);
}

void __real_sub_822720D8(PPCContext& ctx, uint8_t* base);
void __wrap_sub_822720D8(PPCContext& ctx, uint8_t* base) {
  __real_sub_822720D8(ctx, base);
}

std::atomic<float> g_main_cam_fov_y{0.0f};

void __real_sub_821E1E50(PPCContext& ctx, uint8_t* base);

void __wrap_sub_821E1E50(PPCContext& ctx, uint8_t* base) {
  const uint32_t cam_va = ctx.r4.u32;
  if (ctx.lr == 0x8227624C && cam_va >= 0x10000u && cam_va < 0xF0000000u) {
    const uint32_t fov_host = __builtin_bswap32(*reinterpret_cast<const uint32_t*>(base + cam_va + 336));
    float fov_y = 0.0f;
    std::memcpy(&fov_y, &fov_host, sizeof(fov_y));
    if (std::isfinite(fov_y) && fov_y > 1.0f && fov_y < 179.0f) {
      g_main_cam_fov_y.store(fov_y, std::memory_order_relaxed);
    }
  }
  const int32_t far_m = REXCVAR_GET(renut_far_plane_m);
  static std::atomic<bool> s_far_dirty{false};
  if (far_m <= 0 && !s_far_dirty.load(std::memory_order_relaxed)) {
    __real_sub_821E1E50(ctx, base);
    return;
  }
  if (cam_va != 0) {
    struct FarEntry { uint32_t last_written_be = 0; uint32_t orig_be = 0; };
    static std::mutex s_far_mtx;
    static std::unordered_map<uint32_t, FarEntry> s_far_map;
    std::lock_guard<std::mutex> lock(s_far_mtx);
    uint32_t cur_be = *reinterpret_cast<const uint32_t*>(base + cam_va + 132);
    FarEntry& ent = s_far_map[cam_va];
    if (cur_be != ent.last_written_be || ent.orig_be == 0) {
      ent.orig_be = cur_be;
    }
    const uint32_t orig_host = __builtin_bswap32(ent.orig_be);
    float orig_far = 0.0f;
    std::memcpy(&orig_far, &orig_host, sizeof(orig_far));
    if (std::isfinite(orig_far) && orig_far > 25.0f) {
      const float new_far = (far_m <= 0) ? orig_far : std::min(orig_far, float(far_m));
      if (far_m > 0) {
        s_far_dirty.store(true, std::memory_order_relaxed);
      }
      uint32_t new_host = 0;
      std::memcpy(&new_host, &new_far, sizeof(new_host));
      ent.last_written_be = __builtin_bswap32(new_host);
      *reinterpret_cast<uint32_t*>(base + cam_va + 132) = ent.last_written_be;
    }
  }
  __real_sub_821E1E50(ctx, base);
}

void __real_sub_82281840(PPCContext& ctx, uint8_t* base);

void __wrap_sub_82281840(PPCContext& ctx, uint8_t* base) {
  const uint32_t obj_va = ctx.r3.u32;
  __real_sub_82281840(ctx, base);
  if (REXCVAR_GET(renut_skip_shadows) && obj_va != 0) {
    base[obj_va + 1145] = 0;
  }
}

void __real___imp__XamInputGetState(PPCContext& ctx, uint8_t* base);

namespace {

void ApplySwitchGyroToRightStick(uint8_t* base, uint32_t state_va, bool rs_aim_active) {
#if defined(__SWITCH__)
  const std::string& mode = REXCVAR_GET(renut_gyro_mode);
  if (mode == "Off" || mode.empty())
    return;
  if (mode == "RS" && !rs_aim_active)
    return;

  static HidSixAxisSensorHandle s_handles[4]{};
  static std::once_flag s_init_once;
  std::call_once(s_init_once, [] {
    hidGetSixAxisSensorHandles(&s_handles[0], 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    hidGetSixAxisSensorHandles(&s_handles[1], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);
    hidGetSixAxisSensorHandles(&s_handles[2], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    HidSixAxisSensorHandle zero{};
    for (const auto& h : s_handles) {
      if (std::memcmp(&h, &zero, sizeof(h)) != 0) {
        hidStartSixAxisSensor(h);
      }
    }
  });

  // Order matches Handheld -> Pro Controller -> Right Joy-Con -> Left Joy-Con.
  static constexpr int kOrder[4] = {0, 1, 3, 2};
  HidSixAxisSensorState states[8]{};
  size_t n = 0;
  int active_idx = -1;
  HidSixAxisSensorHandle zero{};
  for (int idx : kOrder) {
    if (std::memcmp(&s_handles[idx], &zero, sizeof(zero)) == 0)
      continue;
    const size_t cnt = hidGetSixAxisSensorStates(s_handles[idx], states, 8);
    if (cnt > 0 && (states[0].attributes & HidSixAxisSensorAttribute_IsConnected) != 0) {
      n = cnt;
      active_idx = idx;
      break;
    }
  }
  if (active_idx < 0 || n == 0)
    return;

  static uint64_t s_last_sampling = 0;
  static int s_last_handle = -1;
  static float s_cached_yaw_right = 0.0f;
  static float s_cached_pitch_up = 0.0f;
  static float s_up_x = 0.0f;
  static float s_up_y = 0.7071f;
  static float s_up_z = 0.7071f;
  static bool s_logged_first = false;

  if (active_idx != s_last_handle) {
    s_last_handle = active_idx;
    s_last_sampling = 0;
    s_cached_yaw_right = 0.0f;
    s_cached_pitch_up = 0.0f;
  }

  if (!s_logged_first) {
    s_logged_first = true;
    REXLOG_INFO("[gyro] active={} attr=0x{:X} accel=({:.3f},{:.3f},{:.3f}) av=({:.4f},{:.4f},{:.4f})",
                active_idx, states[0].attributes,
                states[0].acceleration.x, states[0].acceleration.y, states[0].acceleration.z,
                states[0].angular_velocity.x, states[0].angular_velocity.y, states[0].angular_velocity.z);
  }

  if (states[0].sampling_number != s_last_sampling) {
    float avg_vx = 0.0f, avg_vy = 0.0f, avg_vz = 0.0f;
    float avg_ax = 0.0f, avg_ay = 0.0f, avg_az = 0.0f;
    size_t used = 0;
    const size_t limit = std::min<size_t>(n, 4);
    for (size_t i = 0; i < limit; ++i) {
      if (s_last_sampling != 0 && states[i].sampling_number <= s_last_sampling && used > 0)
        break;
      avg_vx += states[i].angular_velocity.x;
      avg_vy += states[i].angular_velocity.y;
      avg_vz += states[i].angular_velocity.z;
      avg_ax += states[i].acceleration.x;
      avg_ay += states[i].acceleration.y;
      avg_az += states[i].acceleration.z;
      ++used;
      if (s_last_sampling == 0)
        break;
    }
    s_last_sampling = states[0].sampling_number;
    if (used > 0) {
      const float inv = 1.0f / float(used);
      avg_vx *= inv;
      avg_vy *= inv;
      avg_vz *= inv;
      avg_ax *= inv;
      avg_ay *= inv;
      avg_az *= inv;

      // Horizon reports gravity pointing downward (~(0,0,-1) when lying face-up, ~(0,-1,0) when upright).
      // Negate accel to get world-up; ignore large linear shakes outside ~[0.4g..1.6g].
      const float a_mag2 = avg_ax * avg_ax + avg_ay * avg_ay + avg_az * avg_az;
      if (a_mag2 > 0.16f && a_mag2 < 2.56f) {
        const float inv_a = 1.0f / std::sqrt(a_mag2);
        const float ux = -avg_ax * inv_a;
        const float uy = -avg_ay * inv_a;
        const float uz = -avg_az * inv_a;
        s_up_x = s_up_x * 0.85f + ux * 0.15f;
        s_up_y = s_up_y * 0.85f + uy * 0.15f;
        s_up_z = s_up_z * 0.85f + uz * 0.15f;
        const float u_mag2 = s_up_x * s_up_x + s_up_y * s_up_y + s_up_z * s_up_z;
        if (u_mag2 > 0.01f) {
          const float inv_u = 1.0f / std::sqrt(u_mag2);
          s_up_x *= inv_u;
          s_up_y *= inv_u;
          s_up_z *= inv_u;
        }
      }

      // World-space yaw CCW = dot(av, up) -> negate for right turn (+sThumbRX).
      // Local X pitch: positive tilts screen back/up (+sThumbRY).
      s_cached_yaw_right = -(avg_vx * s_up_x + avg_vy * s_up_y + avg_vz * s_up_z);
      s_cached_pitch_up = avg_vx;
    }
  }

  const std::string& sens_cfg = REXCVAR_GET(renut_gyro_sens);
  float sens_mult = 1.0f;
  if (sens_cfg == "Low") sens_mult = 0.6f;
  else if (sens_cfg == "High") sens_mult = 1.5f;
  else if (sens_cfg == "Ultra") sens_mult = 2.2f;

  // Horizon angular_velocity is in turns/s (1.0 = 360 deg/s).
  constexpr float kDeadband = 0.008f;
  constexpr float kAntiDeadzone = 5200.0f;
  constexpr float kGyroGain = 52000.0f;

  const float gx = s_cached_yaw_right;
  const float gy = s_cached_pitch_up;
  const float gmag = std::sqrt(gx * gx + gy * gy);
  if (gmag <= kDeadband)
    return;

  const float eff = gmag - kDeadband;
  const float ramp = std::clamp(eff / 0.025f, 0.0f, 1.0f);
  const float mag_out = (kAntiDeadzone * ramp) + eff * kGyroGain * sens_mult;
  const float inv_g = 1.0f / gmag;
  const float add_x = gx * inv_g * mag_out;
  const float add_y = gy * inv_g * mag_out;

  const int16_t raw_rx =
      static_cast<int16_t>(__builtin_bswap16(*reinterpret_cast<const uint16_t*>(base + state_va + 12)));
  const int16_t raw_ry =
      static_cast<int16_t>(__builtin_bswap16(*reinterpret_cast<const uint16_t*>(base + state_va + 14)));
  const float stick_x = (std::abs(int(raw_rx)) > 4000) ? float(raw_rx) : 0.0f;
  const float stick_y = (std::abs(int(raw_ry)) > 4000) ? float(raw_ry) : 0.0f;

  const int32_t out_x = std::clamp(static_cast<int32_t>(std::lround(stick_x + add_x)), -32767, 32767);
  const int32_t out_y = std::clamp(static_cast<int32_t>(std::lround(stick_y + add_y)), -32767, 32767);
  *reinterpret_cast<uint16_t*>(base + state_va + 12) =
      __builtin_bswap16(static_cast<uint16_t>(static_cast<int16_t>(out_x)));
  *reinterpret_cast<uint16_t*>(base + state_va + 14) =
      __builtin_bswap16(static_cast<uint16_t>(static_cast<int16_t>(out_y)));
#else
  (void)base;
  (void)state_va;
  (void)left_trigger;
#endif
}

}  // namespace

void __wrap___imp__XamInputGetState(PPCContext& ctx, uint8_t* base) {
  const uint32_t user_index = ctx.r3.u32;
  const uint32_t flags = ctx.r4.u32;
  const uint32_t state_va = ctx.r5.u32;
  __real___imp__XamInputGetState(ctx, base);

  if (ctx.r3.u32 != 0 || state_va == 0)
    return;
  if ((user_index & 0xFFu) != 0 && (user_index & 0xFFu) != 0xFFu && (flags & (1u << 30)) == 0)
    return;

  static std::mutex s_input_mtx;
  static uint16_t s_prev_buttons = 0;
  static uint64_t s_start_down_ms = 0;
  static bool s_start_hold_fired = false;
  static uint64_t s_start_tap_until_ms = 0;
  static uint16_t s_repeat_btn = 0;
  static uint64_t s_repeat_next_ms = 0;
  static bool s_rs_aim_active = false;
  static uint64_t s_aim_enter_ms = 0;
  static float s_pre_aim_fov_y = 0.0f;
  static float s_aim_min_fov_y = 0.0f;
  static bool s_aim_saw_zoom = false;

  std::lock_guard<std::mutex> lock(s_input_mtx);
  const uint64_t now_ms =
      static_cast<uint64_t>(timeshift::telemetry::TicksToMs(timeshift::telemetry::NowTicks()));
  uint16_t raw_buttons = __builtin_bswap16(*reinterpret_cast<const uint16_t*>(base + state_va + 4));
  uint16_t buttons = raw_buttons;

  constexpr uint16_t kBtnUp = 0x0001;
  constexpr uint16_t kBtnDown = 0x0002;
  constexpr uint16_t kBtnLeft = 0x0004;
  constexpr uint16_t kBtnRight = 0x0008;
  constexpr uint16_t kBtnStart = 0x0010;
  constexpr uint16_t kBtnRThumb = 0x0080;
  constexpr uint16_t kBtnL = 0x0100;
  constexpr uint16_t kBtnR = 0x0200;
  constexpr uint16_t kBtnA = 0x1000;
  constexpr uint16_t kBtnB = 0x2000;
  constexpr uint16_t kBtnX = 0x4000;
  constexpr uint16_t kBtnY = 0x8000;

  // Map Left Stick Y into synthetic Up/Down for overlay scrolling.
  const int16_t raw_ly =
      static_cast<int16_t>(__builtin_bswap16(*reinterpret_cast<const uint16_t*>(base + state_va + 10)));
  uint16_t nav_buttons = buttons;
  if (raw_ly > 16000) nav_buttons |= kBtnUp;
  if (raw_ly < -16000) nav_buttons |= kBtnDown;
  static uint16_t s_prev_nav = 0;

  if (timeshift::achievements::g_overlay_open.load(std::memory_order_relaxed)) {
    s_rs_aim_active = false;
    s_aim_saw_zoom = false;
    auto step_ach = [&](uint16_t mask) -> bool {
      if ((nav_buttons & mask) == 0)
        return false;
      if ((s_prev_nav & mask) == 0) {
        s_repeat_btn = mask;
        s_repeat_next_ms = now_ms + 320;
        return true;
      }
      if (s_repeat_btn == mask && now_ms >= s_repeat_next_ms) {
        s_repeat_next_ms = now_ms + 90;
        return true;
      }
      return false;
    };

    const bool press_b = (buttons & kBtnB) != 0 && (s_prev_buttons & kBtnB) == 0;
    const bool press_start = (buttons & kBtnStart) != 0 && (s_prev_buttons & kBtnStart) == 0;
    if (press_b || press_start) {
      timeshift::achievements::g_overlay_open.store(false, std::memory_order_relaxed);
    } else {
      const int total = timeshift::achievements::ItemCount();
      if (total > 0) {
        int cur = timeshift::achievements::g_overlay_cursor.load(std::memory_order_relaxed);
        if (step_ach(kBtnUp)) {
          cur = (cur - 1 + total) % total;
        } else if (step_ach(kBtnDown)) {
          cur = (cur + 1) % total;
        } else if (step_ach(kBtnLeft) || step_ach(kBtnL)) {
          cur = std::max(0, cur - 6);
        } else if (step_ach(kBtnRight) || step_ach(kBtnR)) {
          cur = std::min(total - 1, cur + 6);
        }
        timeshift::achievements::g_overlay_cursor.store(cur, std::memory_order_relaxed);
      }
    }

    std::memset(base + state_va + 4, 0, 12);
    s_prev_buttons = raw_buttons;
    s_prev_nav = nav_buttons;
    return;
  }

  const bool start_now = (buttons & kBtnStart) != 0;
  const bool start_prev = (s_prev_buttons & kBtnStart) != 0;

  if (start_now && !start_prev) {
    s_start_down_ms = now_ms;
    s_start_hold_fired = false;
  } else if (start_now && !s_start_hold_fired && (now_ms - s_start_down_ms) >= 450) {
    const bool next_open = !timeshift::telemetry::g_menu_open.load(std::memory_order_relaxed);
    timeshift::telemetry::g_menu_open.store(next_open, std::memory_order_relaxed);
    s_start_hold_fired = true;
    s_repeat_btn = 0;
  } else if (!start_now && start_prev && !s_start_hold_fired &&
             !timeshift::telemetry::g_menu_open.load(std::memory_order_relaxed)) {
    // Quick '+' tap still pauses the game normally.
    s_start_tap_until_ms = now_ms + 80;
  }

  const bool menu_open = timeshift::telemetry::g_menu_open.load(std::memory_order_relaxed);
  if (menu_open) {
    auto step_dir = [&](uint16_t mask) -> bool {
      if ((buttons & mask) == 0)
        return false;
      if ((s_prev_buttons & mask) == 0) {
        s_repeat_btn = mask;
        s_repeat_next_ms = now_ms + 350;
        return true;
      }
      if (s_repeat_btn == mask && now_ms >= s_repeat_next_ms) {
        s_repeat_next_ms = now_ms + 120;
        return true;
      }
      return false;
    };

    int cur = timeshift::telemetry::g_menu_cursor.load(std::memory_order_relaxed);
    if (step_dir(kBtnUp)) {
      cur = (cur + 16) % 17;
      timeshift::telemetry::g_menu_cursor.store(cur, std::memory_order_relaxed);
    } else if (step_dir(kBtnDown)) {
      cur = (cur + 1) % 17;
      timeshift::telemetry::g_menu_cursor.store(cur, std::memory_order_relaxed);
    }

    const int delta = step_dir(kBtnRight) ? 1 : (step_dir(kBtnLeft) ? -1 : 0);
    const bool press_a = (buttons & kBtnA) != 0 && (s_prev_buttons & kBtnA) == 0;
    const bool press_b = (buttons & kBtnB) != 0 && (s_prev_buttons & kBtnB) == 0;

    if (press_b) {
      timeshift::telemetry::g_menu_open.store(false, std::memory_order_relaxed);
    } else if (delta != 0 || press_a) {
      const int dir = (delta != 0) ? delta : 1;
      switch (cur) {
        case 0: REXCVAR_SET(renut_fps_overlay, !REXCVAR_GET(renut_fps_overlay)); break;
        case 1: {
          static constexpr const char* kFpsCaps[] = {"30", "60", "Off"};
          const std::string cur_cap = REXCVAR_GET(renut_fps_cap);
          int idx = 0;
          for (int i = 0; i < 3; ++i) {
            if (cur_cap == kFpsCaps[i]) { idx = i; break; }
          }
          idx = (idx + dir + 3) % 3;
          REXCVAR_SET(renut_fps_cap, std::string(kFpsCaps[idx]));
          break;
        }
        case 2: {
          static constexpr const char* kResModes[] = {"Auto", "720p", "540p"};
          const std::string cur_res = REXCVAR_GET(renut_resolution);
          int idx = (cur_res == "480p") ? 2 : 0;
          for (int i = 0; i < 3; ++i) {
            if (cur_res == kResModes[i]) { idx = i; break; }
          }
          idx = (idx + dir + 3) % 3;
          REXCVAR_SET(renut_resolution, std::string(kResModes[idx]));
          break;
        }
        case 3: REXCVAR_SET(renut_fxaa, !REXCVAR_GET(renut_fxaa)); break;
        case 4: {
          static constexpr const char* kFsrModes[] = {"Off", "Low", "Med", "High", "EASU"};
          const std::string cur_fsr = REXCVAR_GET(renut_fsr);
          int idx = 2;
          for (int i = 0; i < 5; ++i) {
            if (cur_fsr == kFsrModes[i]) { idx = i; break; }
          }
          idx = (idx + dir + 5) % 5;
          REXCVAR_SET(renut_fsr, std::string(kFsrModes[idx]));
          break;
        }
        case 5: REXCVAR_SET(renut_skip_shadows, !REXCVAR_GET(renut_skip_shadows)); break;
        case 6: {
          static constexpr int32_t kFarModes[] = {0, 200, 120, 80, 55, 40};
          const int32_t cur_m = REXCVAR_GET(renut_far_plane_m);
          int idx = 0;
          for (int i = 0; i < 6; ++i) {
            if (cur_m == kFarModes[i]) { idx = i; break; }
          }
          idx = (idx + dir + 6) % 6;
          REXCVAR_SET(renut_far_plane_m, kFarModes[idx]);
          break;
        }
        case 7: {
          static constexpr const char* kAfModes[] = {"Game", "2x", "4x", "8x"};
          const std::string cur_af = REXCVAR_GET(renut_anisotropic_filtering);
          int idx = 1;
          for (int i = 0; i < 4; ++i) {
            if (cur_af == kAfModes[i]) { idx = i; break; }
          }
          idx = (idx + dir + 4) % 4;
          REXCVAR_SET(renut_anisotropic_filtering, std::string(kAfModes[idx]));
          break;
        }
        case 8: REXCVAR_SET(renut_skip_orig_d3d, !REXCVAR_GET(renut_skip_orig_d3d)); break;
        case 9: REXCVAR_SET(renut_deko3d_zcull, !REXCVAR_GET(renut_deko3d_zcull)); break;
        case 10: REXCVAR_SET(renut_deko3d_depth_compression, !REXCVAR_GET(renut_deko3d_depth_compression)); break;
        case 11: REXCVAR_SET(renut_audio_reverb, !REXCVAR_GET(renut_audio_reverb)); break;
        case 12: {
          static constexpr const char* kGyroModes[] = {"Off", "RS", "Always"};
          const std::string cur_gm = REXCVAR_GET(renut_gyro_mode);
          int idx = 1;
          for (int i = 0; i < 3; ++i) {
            if (cur_gm == kGyroModes[i]) { idx = i; break; }
          }
          idx = (idx + dir + 3) % 3;
          REXCVAR_SET(renut_gyro_mode, std::string(kGyroModes[idx]));
          break;
        }
        case 13: {
          static constexpr const char* kGyroSens[] = {"Low", "Med", "High", "Ultra"};
          const std::string cur_gs = REXCVAR_GET(renut_gyro_sens);
          int idx = 1;
          for (int i = 0; i < 4; ++i) {
            if (cur_gs == kGyroSens[i]) { idx = i; break; }
          }
          idx = (idx + dir + 4) % 4;
          REXCVAR_SET(renut_gyro_sens, std::string(kGyroSens[idx]));
          break;
        }
        case 14: {
          const std::string cur_lvl = REXCVAR_GET(renut_force_level);
          int idx = 0;
          for (int i = 0; i < timeshift::telemetry::kCampaignLevelCount; ++i) {
            if (cur_lvl == timeshift::telemetry::kCampaignLevels[i].pak) { idx = i; break; }
          }
          idx = (idx + dir + timeshift::telemetry::kCampaignLevelCount) %
                timeshift::telemetry::kCampaignLevelCount;
          REXCVAR_SET(renut_force_level,
                      std::string(timeshift::telemetry::kCampaignLevels[idx].pak));
          break;
        }
        case 15:
          if (press_a) {
            timeshift::telemetry::g_menu_open.store(false, std::memory_order_relaxed);
            timeshift::achievements::g_overlay_cursor.store(0, std::memory_order_relaxed);
            timeshift::achievements::g_overlay_open.store(true, std::memory_order_release);
          }
          break;
        case 16:
#if defined(__SWITCH__)
          rex::cvar::SaveConfig("sdmc:/switch/timeshift/timeshift.toml");
#else
          rex::cvar::SaveConfig("timeshift.toml");
#endif
          timeshift::telemetry::g_menu_saved_until_ms.store(now_ms + 1500, std::memory_order_relaxed);
          break;
      }
    }

    // Mask all gamepad input from the game while menu is open.
    s_rs_aim_active = false;
    s_aim_saw_zoom = false;
    std::memset(base + state_va + 4, 0, 12);
  } else {
    if (start_now && !s_start_hold_fired) {
      buttons &= static_cast<uint16_t>(~kBtnStart);
    } else if (now_ms < s_start_tap_until_ms) {
      buttons |= kBtnStart;
    }
    *reinterpret_cast<uint16_t*>(base + state_va + 4) = __builtin_bswap16(buttons);
    if (REXCVAR_GET(renut_gyro_mode) == "RS") {
      const float cur_fov = g_main_cam_fov_y.load(std::memory_order_relaxed);
      const bool press_rs = (raw_buttons & kBtnRThumb) != 0 && (s_prev_buttons & kBtnRThumb) == 0;
      const bool press_cancel =
          (raw_buttons & (kBtnX | kBtnY)) != 0 && (s_prev_buttons & (kBtnX | kBtnY)) == 0;
      if (press_rs) {
        if (!s_rs_aim_active) {
          s_rs_aim_active = true;
          s_aim_enter_ms = now_ms;
          s_pre_aim_fov_y = cur_fov;
          s_aim_min_fov_y = cur_fov;
          s_aim_saw_zoom = false;
        } else {
          s_rs_aim_active = false;
          s_aim_saw_zoom = false;
        }
      } else if (s_rs_aim_active) {
        if (press_cancel) {
          s_rs_aim_active = false;
          s_aim_saw_zoom = false;
        } else if (cur_fov > 1.0f && s_pre_aim_fov_y > 1.0f) {
          if (cur_fov < s_aim_min_fov_y) {
            s_aim_min_fov_y = cur_fov;
          }
          const float zoom_drop = s_pre_aim_fov_y - s_aim_min_fov_y;
          if (zoom_drop >= 2.0f) {
            s_aim_saw_zoom = true;
          }
          if (s_aim_saw_zoom && (now_ms - s_aim_enter_ms) >= 180 &&
              (cur_fov >= s_pre_aim_fov_y - 1.5f ||
               cur_fov >= s_aim_min_fov_y + zoom_drop * 0.70f)) {
            s_rs_aim_active = false;
            s_aim_saw_zoom = false;
          }
        }
      }
    } else {
      s_rs_aim_active = false;
      s_aim_saw_zoom = false;
    }
    ApplySwitchGyroToRightStick(base, state_va, s_rs_aim_active);
  }

  s_prev_buttons = raw_buttons;
  s_prev_nav = nav_buttons;
}

uint32_t rex_gpu_abi_version(void) {
  return 1;
}

rex::system::IGraphicsSystem* rex_gpu_create(uint32_t abi_version,
                                             const rex::system::GpuCreateInfo* info) {
  (void)abi_version;
  (void)info;
  return nullptr;
}
}

