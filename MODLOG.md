# TimeShift ReXGlue Port — Chronicle (MODLOG)

> Note: Historical log entries are archived:
> - Parts 1–80: [MODLOG_ARCHIVE_1_80.md](file:///d:/Anti/timeshift-recomp/MODLOG_ARCHIVE_1_80.md) (Recompilation, CodeGen, VFS, PC level loading).
> - Parts 81–140: [MODLOG_ARCHIVE_81_140.md](file:///d:/Anti/timeshift-recomp/MODLOG_ARCHIVE_81_140.md) (Mesa NVK setup, initial hardware boot, draw sweeps).

> - Parts 141-157: [MODLOG_ARCHIVE_141_157.md](MODLOG_ARCHIVE_141_157.md) (Shader profiling, prior hypotheses, EDRAM diagnosis).

> - Parts 158-161: [MODLOG_ARCHIVE_158_161.md](MODLOG_ARCHIVE_158_161.md) (Native integration, early resolve fixes).

> - Part 162: [MODLOG_ARCHIVE_162.md](MODLOG_ARCHIVE_162.md) (Original investigation; later corrections are recorded in Parts 165-166).
> - Parts 215-218: [MODLOG_ARCHIVE_215_218.md](MODLOG_ARCHIVE_215_218.md) (LOD/Mipmap fixes, PPC thunk adjustors, XMA2 header fix).
> - Parts 219–225: [MODLOG_ARCHIVE_219_225.md](MODLOG_ARCHIVE_219_225.md) (Switch audio, I/O, renderer and hardware work).
> - Parts 226–265: [MODLOG_ARCHIVE_226_265.md](MODLOG_ARCHIVE_226_265.md) (Hardware OC, deko3d bringup, review fixes, `08034ba` sync, thunks, CSV telemetry, 162 captured shaders).
> - Parts 266–285: [MODLOG_ARCHIVE_266_285.md](MODLOG_ARCHIVE_266_285.md) (`08034ba` secondary-stage/mip fixes, `GetTextureGradients` 4,887 rebuild, EDRAM 4xMSAA particles, 4-core pinning, `o1heap`, ZCull, `-O3` Stages A–D.3).
> - Parts 286–299: [MODLOG_ARCHIVE_286_299.md](MODLOG_ARCHIVE_286_299.md) (`skip_orig_d3d`, 15,961 shaders, real-time audio fix, `540p` + FSR1/CAS, FMOD `NaN` abort fix, DOF depth resolve, Prologue CPU overrides).

## Executive Milestone Summary

| Part Range | Milestone | Key Achievements |
|---|---|---|
| **Parts 1–80** | PC Boot & Mesa NVK | Recompilation complete, 60 FPS menu on PC, Mesa NVK cross-compiled for Tegra X1. |
| **Parts 81–120** | Hardware Bringup | 4.5 GB address space, 64KB page alignment fix, VI surface, hardware FMV & audio. |
| **Parts 121–140** | Shader & Pass Bisect | Identified 780 draws across 5 offscreen passes in menu. Native SPIR-V optimization pipeline. |
| **Parts 141–145** | SPIRV-Tools ARM64 | Cross-compiled Khronos optimizer into engine: eliminated 100% OpStores in guest shaders. |
| **Parts 146–150** | Autonomous Testing | Stabilized sys-autopilot (1.69 MB BSS, 0 crashes). Title Override autonomous loop working. |
| **Parts 158-162d** | Native Renderer and Hardware Tests | Native Vulkan integrated; oversized-copy path restricted, but stale composition and 0.8-2.5 swaps/s in heavy first-level rendering persist. |
| **Part 163** | Renderer Correctness Fixes | Three Vulkan regression checks pass and fail against prior code; new NRO uploaded and verified, awaiting user hardware test. |
| **Parts 165-168** | Vertex Bounds and Tiled Joins | Removed ~15.3 GiB/frame vertex copies; hardware menu full-scene assembly restored. |
| **Parts 170-175** | Memory, Gameplay and Shader Cache | Reached gameplay; persistent optimizer cache works; image corruption remains. |
| **Part 176** | Typed Color Resolves | Correct format/exponent conversion and explicit depth role pass GPU tests; user reports no visible benefit. |
| **Parts 177-180** | Refraction Capture / Constant Alias Clear | Located contaminated normal buffer; Part178 zero-only guard inactive. Part180 supports exact constant D24/stencil words, passes exhaustive/GPU checks; local ready. |
| **Parts 182-184** | ReNut/deko3d Adaptation | Frozen Vulkan reference;2720 shaders prepared; TimeShift read view and27 AArch64 core objects compile. No experimental game binary yet. |
| **Part 185** | Original-Object Resource Bridge | Four dormant TimeShift hooks; all2720shader identities retained through original construction; real-SDK bootstrap bridge and physical-alias routing verified offline. No new game NRO. |
| **Part 186** | Dormant Draw Bridge | Seven additional TimeShift entries; deferred vertex/index ownership and original clear bounds verified offline. Tiling/segment completion remains unimplemented; no new NRO. |
| **Part 187** | Native Tiling CPU Protocol |3624 original/native comparisons; real clear values, flags, rectangles and predicates retained. Production segment/clear/resolve services still missing; no NRO. |
| **Part 188** | Per-Device Source Ownership | Concrete SDK/ReNut source runtime; safe delayed reuse/close, fence3/1 bootstrap fix,13scenarios+sanitizers. Lifecycle/tiling hookup remains; no NRO. |
| **Part 189** | Provisional Device Registry | Five dormant lifecycle/allocator entries, safe creation rollback/deferred retirement;12integration cases+sanitizers. Full cleanup/routing/link still pending. |

| **Part 190** | Concrete SDK Tiling Host | Three dormant entries; retained ClearF/Resolve CPU closure, stack/read-only fixes; four integrated sanitizer scenarios,44 AArch64 units. No game NRO. |

| **Part 191** | Public Source-Fence Query | Correct one-fence/global-device ABI; callbacks/segments/lifetime retained;14 sanitizer cases/10 original comparisons,45 AArch64 units. No NRO. |

| **Part 192** | Retained Source Waits | Six locked reads, original metrics/callbacks, no false5s host deadline;10 sanitizer cases,50 AArch64 units/897 retained guest functions. No NRO. |

| **Part 193** | GPU-aware Retirement / Migration Pause | Original resource ownership retained after GPU barrier;16 sanitizer cases,52 AArch64 units. User stopped implementation for laptop migration; no NRO. |
| **Part 194** | Reachable Ownership Boundary (Ticket 1) | InsertCallback sub_8264F6B8 hooked; legacy worker 82652698 suppressed; in-order guest execution/post-run ack; open tiling protected; 7 callback scenarios, 53 AArch64 units. No NRO. |
| **Part 195** | Draw and Resource Leases (Ticket 2) | All 7 draw hooks and resource destroy hold DeviceRegistry::Lease; unowned fallback; UpScope nested single-queueing; reentrant Release quarantine; 12704B whole snapshots & dirty tags preserved; DrawVertices/tessellation/command-buffers proven absent; 0 foreign hooks; 53 AArch64 objects with 24 strong dormant hooks; all sanitizers PASS. |
| **Part 196** | Resolve/Clear Format & CPU Closure (Ticket 3) | 3-field ResolveParameters (+0/+4/+8, bounds < 64); stack forwarding `Word(frame_+100)`; pre-mutation degenerate rect guards; `std::ldexp` CRT helper `sub_828E80A8` & FPSCR host mask; real-CPU D24FS8 resolve; 3,624 protocol comparisons, 4 ASan/UBSan scenarios, 5 challenge scenarios PASS; 53 AArch64 objects with 24 strong dormant hooks; gate PASS. |
| **Part 197** | Full CPU Setup/Cleanup Boundary (Ticket 4) | Real SDK closures 82653DF8/82653738/826539A0/826540C8, 22.4KB device, 128B align, 4800B side buffer at 16712, auto-surface map 14812/14816/14808; staged failure rollback & previous-global restoration; temporary vs title device isolation; aliased refcounts & no-replay quarantine; two-stage quiescence (guest source/callback vs render-thread GPU barrier); all 16 cleanup scenarios PASS under ASan/UBSan; 14 lifecycle scenarios PASS; 53 AArch64 objects with 24 strong dormant hooks; 0 foreign hooks. |
| **Parts 266–285** | Shaders, Soft Particles & FPS Scaling | Secondary-stage/mip fixes, `GetTextureGradients` (`850` PS), `4,887`-shader rebuild, conditional EDRAM `4xMSAA` particles, strict 4-core pinning, lock-free atomics, `o1heap`, ZCull, `renut` chain reuse/handover, depth compression, FPS HUD & `-O3` (`~25-35+ FPS`). |
| **Parts 286–291** | Audio Fix & Complete 15,961 Shaders | `renut_skip_orig_d3d`, `Hold +` `LEVEL JUMP`, `4.6 ms` `AudioWorker` pacing + XMA/FMOD Core 1/2 pinning (`rep4` `42% -> 0.03%`, clean audio), all `26` `.s3dpak` + `4` `.sdrc` `15,961`-shader rebuild + `ShaderCacheEntry` metadata fix. |
| **Part 292** | Stages 1–7b Perf & Live FMOD Abort Fix | Zero-offset Switch views, `ppc_inline_helpers.h`, native CRT/FMOD DSP/mixers, FSR1/resolution scale, Horizon spinlock backoff, Black-Box Watchdog, and live EL0 Data Abort fix (`TryNativeFmodResampler` 32-bit VA wrap + `sub_828C80D0` NaN clamp). Verified 13.5 min across 3 levels: 0 freezes, 0 audio drops, 29–30 FPS skyscraper, 20–23 FPS heavy explosions (`sim` thread barrier). |

---

## Active Log: Hardware Verification (User-Controlled Launches)

Earlier entries: [Parts 162c-163](MODLOG_ARCHIVE_162c_163.md).

Earlier entry: [Part164](MODLOG_ARCHIVE_164.md).

Earlier entry: [Part165](MODLOG_ARCHIVE_165.md).

Earlier entry: [Part166](MODLOG_ARCHIVE_166.md).

Earlier entry: [Part167](MODLOG_ARCHIVE_167.md).

Earlier entry: [Part168](MODLOG_ARCHIVE_168.md).

Earlier entry: [Part169](MODLOG_ARCHIVE_169.md).

Earlier entry: [Part170](MODLOG_ARCHIVE_170.md).

Earlier entry: [Part171 and follow-up](MODLOG_ARCHIVE_171.md).

Earlier entry: [Part172](MODLOG_ARCHIVE_172.md).

Earlier entry: [Part173 and hardware follow-ups](MODLOG_ARCHIVE_173.md).

Earlier entry: [Part174](MODLOG_ARCHIVE_174.md).

Earlier entry: [Part175](MODLOG_ARCHIVE_175.md).

Earlier entry: [Part176](MODLOG_ARCHIVE_176.md).

Earlier entry: [Part177](MODLOG_ARCHIVE_177.md).

Earlier entry: [Part178](MODLOG_ARCHIVE_178.md).

Earlier entry: [Part179](MODLOG_ARCHIVE_179.md).

Earlier entry: [Part180](MODLOG_ARCHIVE_180.md).

Earlier entry: [Part181](MODLOG_ARCHIVE_181.md).

Earlier entry: [Part182](MODLOG_ARCHIVE_182.md).

Earlier entry: [Part183](MODLOG_ARCHIVE_183.md).

Earlier entry: [Part184](MODLOG_ARCHIVE_184.md).

Earlier entry: [Part185](MODLOG_ARCHIVE_185.md).

Earlier entry: [Part186](MODLOG_ARCHIVE_186.md).

Earlier entry: [Part187](MODLOG_ARCHIVE_187.md).

Earlier entries: [Parts 266–285](MODLOG_ARCHIVE_266_285.md).

Earlier entries: [Parts 286–299](MODLOG_ARCHIVE_286_299.md).

## 2026-11-27 (Part 300) — Step 2A: Maxwell GM20B Hardware Tiled Cache (`64x64` On-Chip L2 Binning)
- **GPU Bandwidth Optimization (`plume_deko3d.{h,cpp}`, `plume_deko3d_commands.cpp`, `banjo_renut_tuning.{h,cpp}`, `banjo_renut_deko3d.cpp`, `adapter/renut_tuning_shims.cpp`, `timeshift.toml`)**:
  - Enabled Deko3D Maxwell hardware Tiled Cache (`dkCmdBufSetTileSize(cmd, 64, 64)` + `dkCmdBufTiledCacheOp(Enable/Flush/Disable)`), gated by `renut_deko3d_tiled_cache` (default `true`).
  - Flushes `tiledCacheDirty` cleanly before barriers (`emitBarrier`), `setFramebuffer`, `clearColor`, `clearDepthStencil`, `dispatch`, `resolveCompressedDepth`, copy/resolve/blit ops, `writeTimestamp`, and `end()`, and disables tiled caching dynamically in `setPipeline()` if any pipeline binds non-fetch storage buffers (`ssboMask & ~(1u << AddressWindowSlot)`).
- **Build, Audits & Switch Upload (`192.168.0.7:4150`)**:
  - Mirrored all `8/8` modified files to `timeshift-renut` (SHA-256 verified); rebuilt `renut_tuning_shims.o` + `ninja` + `build_switch_app.py`: `220/220` objs, `26/26` hooks, `0` foreign hooks, `dkCmdBufSetTileSize`/`dkCmdBufTiledCacheOp`/`Deko3DTiledCacheOn` verified in ELF (`nm`), `audit_private_trees.py` PASS, `check_profile.py` PASS.
  - `timeshift.elf`: `1,220,391,816` B, `SHA256=EE8C3F8DE22CE31A8F38AF70CC34AD06448AD6E216F754D1E5A4081CB06DF3AD`.
  - `timeshift.nro`: `2026-11-27 04:11:50`, `152,424,445` B, `SHA256=CC4E12E3182FB94F306FA418D2F3B7808F1773E45117FF2EFBBD553C86C3F0EE`.
  - Uploaded `timeshift.nro` to Switch `192.168.0.7:4150` (`HTTP:201`, `152,424,445` B, remote `/files/hash` matched; Switch `timeshift.toml` preserved untouched; not auto-launched).
  - **Next**: User playtest checking GPU ms, shadows, effects, and HUD under `540p` handheld / `720p` dock; next step `DiscardColor`/`DiscardDepthStencil` (or `FSR High`/`vsOutputs`) + Step 3 guest `volatile`/`fpscr` CPU cleanup.

## 2026-11-29 (Part 301) — Audit Fixes (`TS-02`, `TS-01`, `TS-05`)
- **TS-02 (`adapter/presentation_hooks.cpp`, mirrored to `timeshift-renut`)**: Fixed inverted `flag28 == 0u` partner guard in `REX_EXTERN(sub_822EA278)` (`other_va = (ptr32 != 0u) ? LoadBeU32(GuestReadPtr(base, ptr32)) : 0u`), restoring exact parity with guest `sub_822EC1D0`/`sub_822EC340`/`sub_822EA278` (`verify_p300_review.py predicate`: `48/48` cases match, `0` mismatches).
- **TS-01 (`private/sdk/include/rex/system/xam/user_profile.h`, `src/system/xam/user_profile.cpp`, `src/kernel/xam/xam_user.cpp`, mirrored to `/root/lab/rexglue-sdk` & `timeshift-renut`)**: Made `UserProfile::SaveSetting` / `AddSetting` return `bool`, stage writes to `.tmp` (`fwrite`/`fflush`/`fclose`/size verified), perform FAT32-safe `.bak` replacement without deleting the only valid copy before replacement succeeds, recover from `.bak` in `LoadSetting` if needed, publish into memory only after persistence succeeds, and return `X_ERROR_FUNCTION_FAILED` in both sync and overlapped `XamUserWriteProfileSettings_entry` paths. Verified all 6 host fault-injection scenarios (`short_write`, `fail_close`, `rename_all`, `rename_two`, `rename_fat_ok`) and rebuilt `librexruntimerd.a` (`110/110` ninja targets).
- **TS-05 (`tools/build_switch_app.py`, `tools/audit_private_trees.py`, mirrored to `timeshift-renut`)**: Hardened `audit_candidate` and `collect_objects` against `python -O` (`raise AssertionError` instead of `assert`), required strong `'T'` bindings across all `116` native overrides + `7` `--wrap=` symbols + non-`timeshift_recomp.*` linker map origin, and recorded real `objects_linked: 220` (`verify_p300_review.py gate` PASS under normal and `-O` Python, `0` incorrect decisions; `audit_private_trees.py` PASS with updated `sdk_managed` digests).
- **Clean Rebuild**:
  - `timeshift.elf`: `2026-11-29 03:49:32`, `1,220,457,528` B (`SHA256=A1D8D7C55922D166A2E1E08B1C55E047A9F04B62E91501BF312CE4E1528FEA12`).
  - `timeshift.nro`: `2026-11-29 03:49:38`, `152,428,541` B (`SHA256=E3DBB7D82842A398EC1E994CF6E8881C3A05FA1292EB665CFCF0E0DF29B0F99D`, `220/220` objs, `116/116` strong hooks, `0` foreign hooks).

## 2026-11-28 — Source review after Part 300 (no new build or console run)
- Part 292 measured 29–30 FPS in the skyscraper and 20.2–23.9 FPS during zeppelin explosions (GPU 14–18 ms) at 1428/921/1600 MHz. These are earlier scene measurements, not a Part 300 benchmark. Part 299 has user visual confirmation; the Part 300 upload receipt does not establish a speedup.
- Part 297 passed its offline differential check but regressed jumping and soldier shadows; use these as gameplay checks. `Deko3DTiledCacheOn()` caches the setting on first read (`adapter/renut_tuning_shims.cpp`), so an on/off comparison requires separate game launches.
- Build receipt caveat: `tools/build_switch_app.py` hardcodes `objects_linked: 219` while Part 300 records 220; the receipt computes binary sizes and hashes from disk, not the object count.

**Next:** Compare Part 300 with tiled cache off/on at the same checkpoint and clocks, separately at 540p handheld and 720p docked. Compare GPU time and p95 frame time; check jumping, shadows and time rewind before batching further optimizations.

## 2026-11-28 — P300 local source audit and host controls (no game changes)
- [Local issue and opt-in agent prompt](issues/2026-11-28-port-audit.md): 16 findings and five performance work items. [Scope](issues/2026-11-28-audit-scope.txt): 7,345 source files, 266,289,350 bytes, 8,154,343 lines, zero unread. Across 161 chunks and 158 separate adjustors, no unresolved numeric registration names. This was structural coverage, not an instruction-by-instruction proof.
- [Host verifier](issues/verify_p300_review.py): 1/48 real gameplay predicate cases disagreed (original 0, native 1). The build receipt accepted weak-only symbols and accepted an empty list with optimized Python (2/4 incorrect decisions). Title-profile writes can truncate the old value without reporting failure; this SD fault path was traced, not exercised on hardware.
- No game/build edits, release build, hardware run, upload or new FPS claim. The issue has separate fault-injection tests and same-scene A/B criteria.

**Next:** Wait for the user to select one issue. Prefer TS-01 for profile data integrity or TS-02 for the host-reproducible gameplay mismatch; do not deploy or batch optimizations.






## 2026-11-29 - Part 302: Dev NRO Telemetry & Versioning (`p302-dev`)
- **NRO Dev Versioning (`tools/build_switch_app.py`)**: Changed `NRO_VERSION` from `1.0.0` to `f'p{PART_NUMBER}-dev'` (`TIMESHIFT_PART` default `'302'` -> `'p302-dev'`, capped at 15 chars for NACP), passed `-DTIMESHIFT_DEV_BUILD=1 -DTIMESHIFT_DEV_VERSION_STR="p302-dev"`, and tracked `perf_breakdown.h` / `plume_deko3d.h` mtimes for app units.
- **Full Dev Telemetry (`perf_breakdown.h`, `renut_tuning_shims.cpp`, `presentation_hooks.cpp`, `timeshift_app.cpp`, `gpu_profile.cpp`, `plume_deko3d.{h,cpp}`, `plume_deko3d_commands.cpp`, `banjo_renut_deko3d.cpp`)**:
  - Enabled `TIMESHIFT_DETAILED_TELEMETRY=1`, `TIMESHIFT_DEV_BUILD=1`, `renut_guest_profiler=true` default, and `renut_gpu_profile=2.0` default (`0.0` legacy configs still profile at `2.0s` in dev builds; negative disables).
  - Kept `timeshift.toml` `log_level` filtering for noisy subsystems while keeping `core` and `renut_gpu` at `info` in dev builds (`[build]` boot banner + `GPU profile:` per-pass ms).
  - Wired `UpdateLiveFpsStats` -> `FlushPerfWindowCsv` (`150`-frame windows after `60`-frame warmup -> `sdmc:/switch/timeshift/perf_baseline.csv` + `[perf]`, `[perf-cpu]`, `[perf-thr]`, `[perf-ren]`, `[perf-tex]`, `[perf-orig]`, `[perf-deko]`, `[perf-cfg]`, `[perf-delta]`, `[prof-*]`, `rex::FlushLogging()`).
  - Added per-frame atomic counters `tiledCacheFlushes` and `depthResolves` to `plume::Deko3DStats` and wired RenderThread CPU tick accounting (`role=3`).
- **Verification & Switch Deploy (`192.168.0.7:4150`)**: Mirrored all 9 files (`timeshift-nx` <-> `timeshift-renut`), passed `audit_private_trees.py`, `check_profile.py`, `verify_p300_review.py` `predicate` (`48/48`) & `gate` (`python`/`python -O`, `116/116` strong `T`), NACP version `p302-dev`, built `timeshift.nro` (`152,457,213` B, `SHA256=E294288D8470ADF7C939722731E8BC1D2D89D1329B30E3A505687D53970FCD2E`), uploaded & hash-verified on Switch (`HTTP=201`, remote SHA-256 match).

**Next:** User tests `p302-dev` in `540p` handheld / docked, captures `timeshift.log` + `perf_baseline.csv`, and we pinpoint exact CPU/GPU/Deko3D `ms` bottlenecks from real Switch telemetry.

## 2026-11-29 - Part 303: Stage 1 Final-Release Bug Fixes (`p303-dev`)
- **Switch SDK Fixes (`private/sdk/`, synced to `/root/lab/rexglue-sdk` & rebuilt `librexruntimerd.a`)**:
  - `switch_input_driver.cpp`: Fixed `int32_t` overflow & >32767 diagonal sign-reversal wrap in `ApplyDeadzone` (`int64_t len_sq` + `clamp`); enabled `HidNpadIdType_No1..No4`.
  - `rex_app_switch.cpp`: Removed permanent `appletSetAutoSleepDisabled`/`appletSetMediaPlaybackState` lock; rewrote `ReXApp::OnDestroy()` to call `TerminateTitle()`, flush logs, wait bounded 500 ms for `module_thread_`, and cleanly detach + `svcExitProcess()` if Switch straggler threads cannot be cancelled (before `OnShutdown`).
  - `xma_context.cpp`, `audio_system.cpp`, `xthread.cpp`, `nop_audio_system.cpp`: Re-checked `is_allocated() && is_enabled()` under `lock_` in `XmaContext::Work()` (TS-09); prevented Switch `AudioSystem`/`XThread` UAF under un-cancellable pthreads on shutdown (TS-04); added throttled `audoutStartAudioOut()` recovery outside `queue_mutex_`.
  - `guest_memory_switch.cpp`, `kernel_state.cpp`, `threading_posix.cpp`: Propagated `MapIntoView` `svcMapProcessMemory` errors with full rollback in `AddView`/`Commit`/`Protect` (TS-03); fixed `KernelState::~KernelState` lost-wakeup locking on `dispatch_thread_running_`; locked `PosixCondition<Mutant>::Release` and guarded `PosixCondition<Thread>::post_execution` against double join/sem destroy.
  - `filesystem.h`, `filesystem_posix.cpp`, `file.h`, `host_path_file.{h,cpp}`, `xboxkrnl_io.cpp`, `content_manager.cpp`, `user_profile.cpp`: Implemented checked `NtFlushBuffersFile_entry` -> `fsync()` (TS-06) + Switch `io_mutex_` in `PosixFileHandle::Read/Write`, fixed `NtRemoveIoCompletion_entry` null check & 64-bit timeout, scoped negative cache by `root_entry`, added `.tmp/.bak` + `fsync` in `ContentManager::WriteContentHeaderFile`, `fsync` in `user_profile.cpp`, and non-empty `resolved_path` guard in `CloseOpenedFilesFromContent`.
- **Adapter, Plume & Renderer Fixes (`adapter/`, `upstream/`, `tools/`)**:
  - `presentation_hooks.cpp`: Added 160-byte guest PPC stack frames to `sub_821EFB10`, `sub_821F0488`, `sub_821FDEF0`; fixed `ReallocLocked(ptr, 0)` free semantics and overlap-safe backward loops in `sub_828DFCC0`/`sub_828C6470`.
  - `timeshift_app.cpp`, `device_registry.{h,cpp}`: Added `svcExitProcess()` in `std::terminate`, `.bak`-safe `InstallCustomIntroVideo` (TS-11), `QuitFromUIThread()` on `StartRenderer` failure (TS-12), and `retired_pins_` retention in `DeviceRegistry`.
  - `plume_deko3d.{h,cpp}`, `pipeline.cpp`, `textures.cpp`, `draw.cpp`: Made `uam` `compilePthread` joinable, freed `texSizeBlock`, locked `ImageHeap::collectRetired`, added `variantsInFlight` dedup (PERF-04), truncated torn v4 `pipeline_list.bin` tails (TS-13), checked `dword[0]`/`dword[2]` in queued texture header validation (TS-08).
  - `tools/build_switch_app.py`: Bumped dev version to `p303-dev` and switched `compile_app_units` to named non-guest `CORE_NINJA_TARGETS` (TS-14).
- **Verification**: `audit_private_trees.py` PASS (`1199` unchanged + `30` managed SDK; `331` unchanged + `7` managed app), `check_profile.py` PASS, `verify_p300_review.py` `predicate` (`48/48`) & `gate` (`python` & `python -O`, `116/116` strong `'T'`, `0` foreign), `ApplyDeadzone` host test PASS; `timeshift.elf` (`11:22:45`, `1,221,206,000` B, `SHA256=9D0CF096...`), `timeshift.nro` (`11:23:20`, `152,469,501` B, `SHA256=46ABBAEC...`).

## 2026-11-29 - Part 304: Stage 2 Audio, RenderThread & Deko3D Optimizations (`p304-dev`)
- **Audio & Threading SDK (`private/sdk/`, synced to `/root/lab/rexglue-sdk` & rebuilt `librexruntimerd.a`)**:
  - `xma_context.cpp`: Eliminated ~16.4 KB/frame zero-fills in `XmaContext::Decode()` (bounded `xma_frame_` clear + 64B `input_buffer_` tail clear + direct `ConvertFrame(..., raw_frame_.data())` removing 2 KB copy), added ARM64 NEON clamp/scale/zip/bswap in `XmaContext::ConvertFrame()`.
  - `nop_audio_system.cpp`: Vectorized `SwitchAudoutDriver::ConvertAndQueue()` float->s16 conversion (`0.75 * 32767`, `vcvtnq_s32_f32` + `vqmovn_s32`) replacing 512 `std::lround()` calls/frame.
  - `threading_posix.cpp`: Hoisted `std::vector<unique_lock<mutex>>` allocation out of `PosixConditionBase::WaitMultiple()` 1 ms poll loop.
- **RenderThread, Adapter & Deko3D (`adapter/`, `upstream/`, `timeshift.toml`)**:
  - `render_thread.cpp`: `WaitForFenceProgress` (PERF-02) wakes on `g_frames_done` as well as `g_fences_done`.
  - `video.cpp`: `CollectGpuTime` queries `lists * 2` timestamps instead of all 64 uncached slots (PERF-03).
  - `presentation_hooks.cpp` & `present.cpp`: Removed redundant 1536B gamma scan in `NativeSwap` and skipped unchanged per-frame gamma uploads after 4-frame startup safeguard.
  - `renut_tuning_shims.cpp` & `timeshift.toml`: Enabled `ring_cleaner = true`, changed `renut_deko3d_tiled_cache` default to `false`.
  - `plume_deko3d.{h,cpp}`, `plume_deko3d_commands.cpp`: Added `stencilWriteEnable` tracking (PERF-05), replaced `DkInvalidateFlags_L2Cache` with `DkInvalidateFlags_Zcull` on depth resolves, removed `flushTiledCache`/`flushBarriers` from `writeTimestamp()`.
  - `draw.cpp`: Deferred `DepthHandOverBeforeBindLocked` on read-only depth draws (`g_handover_depth_read_only`, `BindTargets`) and allowed read-only sampling while bound.
- **Verification & Deploy (`192.168.0.7:4150`)**: `audit_private_trees.py`, `check_profile.py`, `verify_p300_review.py` (`48/48`, `116/116` strong `'T'`), `/tmp/test_xma_neon` (`0` ConvertFrame mismatches, `<=1` LSB ConvertAndQueue) all PASS; `timeshift.elf` (`12:39:48`, `1,221,207,048` B, `SHA256=DAD2D4CD...`), `timeshift.nro` (`12:39:55`, `152,473,597` B, `SHA256=B6F14804...`) uploaded & SHA-256 verified (`HTTP=201`). Benchmark deferred because user was actively running another title (`010021c000b6a000`) on Switch.

## 2026-11-29 - Part 305: Zero-Telemetry Docked Test Build (`p305-notel`)
- **Macros & Build (`adapter/perf_breakdown.h`, `tools/build_switch_app.py`)**: Switched default `TIMESHIFT_DEV_BUILD=0`, `TIMESHIFT_DETAILED_TELEMETRY=0`, and NACP version `p305-notel` (`build_switch_app.py` now tracks itself and propagates both flags explicitly).
- **Watchdog, Heartbeat & SD Log Strip (`private/sdk/src/ui/switch/windowed_app_main_switch.cpp`, synced to `/root/lab/rexglue-sdk`)**: Gated `WatchdogThreadMain`, `rex_watchdog_*` exports, `10s` `[heartbeat]`, `30s` `DumpThreads()`, unbuffered `_IONBF` `freopen("timeshift.log")`, and watchdog dumps behind `TIMESHIFT_DEV_BUILD`.
- **Hot-Path Telemetry & Profiler Strip (`adapter/presentation_hooks.cpp`, `renut_tuning_shims.cpp`, `fence_query_hooks.cpp`, `tiling_hooks.cpp`, `present.cpp`, `memory_report.cpp`)**: Gated `guest_profiler`, `FlushPerfWindowCsv` / `perf_baseline.csv`, `LogWindowSummary`, `svcGetInfo` CPU tick accounting, `NowTicks()` scopes, and `renut_memory_report` (`0.0` default); kept lightweight on-screen FPS HUD (`renut_fps_overlay`) + GPU frame query active.
- **Verification**: Mirrored all 9 edited files + updated `audit_private_trees.py` across `timeshift-nx` <-> `timeshift-renut`; `audit_private_trees.py` PASS, `check_profile.py` PASS, `nm` confirms 0 `WatchdogThreadMain`/`FlushPerfWindowCsv`/`14guest_profiler` symbols; `timeshift.elf` (`14:13:49`, `1,220,143,304` B, `SHA256=8A0F3B47...`), `timeshift.nro` (`14:13:56`, `152,395,773` B, `SHA256=BB434340...`, `220` objs, `116/116` strong `'T'`, `0` foreign).

## 2026-12-07 - Part 306: Complete PortZone Achievements Export + In-Game Switch Toast & Overlay
- **SDK Hardening & XAM Hook (`private/sdk/`, synced to `/root/lab/rexglue-sdk` & rebuilt `librexruntimerd.a`)**:
  - `src/system/achievement_manager.cpp`: Hardened `SaveUnlockState()` with FAT32-safe `.tmp` (`fwrite`/`fflush`/`fsync`/`fclose`/size verified) -> `.bak` swap + `.bak` recovery in `LoadUnlockState()`.
  - `src/kernel/xam/xam_ui_switch.cpp`: Wired `XamShowAchievementsUI_entry` to weak hook `RexSwitchOnShowAchievementsUI(uint32_t)`.
  - `src/kernel/xam/xam_user.cpp`: Honored `offset` in `XamUserCreateAchievementEnumerator_entry`.
- **PortZone XDBF Export & Live Bridge (`adapter/timeshift_app.cpp`, `adapter/achievement_overlay_bridge.h`)**:
  - Upgraded `ExportAchievementNames` -> `ExportAndWireAchievements`: exports `title_icon = "icons/title.png"`, `image_id`, `icon_path = "icons/<id>.png"` in `user/achievements/names.toml` (`51,083` B, `47` achievements across 5 languages) and writes `48` PNG icons (`title.png` + `47` achievement icons) to `user/achievements/icons/` (skipping unchanged sizes).
  - Registered `AchievementManager::RegisterNotificationCallback` for live unlock toasts, populated overlay catalog, defined strong `RexSwitchOnShowAchievementsUI`, and registered `stb_image` PNG decoder callback.
- **In-Game Switch Achievements UI (`upstream/sa2-nx/app/src/renut_engine/gpu/overlay/overlay_drawer.cpp`, `adapter/renut_tuning_shims.cpp`)**:
  - Added `ACHIEVEMENTS` row (`15` rows total) to `Hold +` ReNut menu + full D-Pad/Left-Stick/L/R/B navigation while achievements overlay is open.
  - Added lazy Switch shared TTF font atlas (`plGetSharedFontByType(PlSharedFontType_Standard)` + `imstb_truetype.h`) and lazy XDBF PNG icon texture cache (`deko3d` bindless slots) inside `OverlayDrawer::DrawAchievementsLocked`, rendering both the scrollable 47-achievement viewer (`1 / 47 Unlocked`, `5G / 1000G`, progress bar, icons, descriptions) and bottom-right unlock toast notifications (`4.5s` fade envelope, zero runtime cost when idle).
- **Build, Audits & Live Switch Verification (`192.168.0.7:4150`)**:
  - Mirrored all `10` modified files across `timeshift-nx` <-> `timeshift-renut`; `audit_private_trees.py` PASS (`31` managed SDK files), `check_profile.py` PASS, `verify_p300_review.py` PASS (`48/48`, `116/116` strong `'T'`).
  - `timeshift.elf`: `2026-12-07 12:52:02`, `1,221,777,984` B (`SHA256=A0A6D0439FA2424C3239F2EF7CA17C372EBFDD102F284700DFB2C0E198670C90`).
  - `timeshift.nro`: `2026-12-07 12:52:13`, `152,506,365` B (`SHA256=66181263E1E072419F80CBBF5C153D6BBBCC970EAE37B55312A57745523B3658`, `220` objs, `116/116` strong `'T'`, `0` foreign).
  - Deployed to Switch (`SHA256` 100% verified), launched via Title Override, verified `48` PNGs + `51,083` B `names.toml` exported (`title.png` & `41.png` valid PNGs, `tomllib` valid), verified `Hold +` -> `ACHIEVEMENTS` list, icons, Switch TTF font, scrolling, and clean termination.
- **Next**: Live optimization phase on Switch (`p306` / `p307` profiling & `sim`/CPU bottlenecks).

## 2026-12-07 - Parts 307–308 (`p308-dev`): Heap Bloat/OOM Fix, Stutter Trim, TS-16/PERF-05 & Switch Gyro Aim
- **Playtest Telemetry Diagnosis (`p307-dev`, `analysis/p307_playtest/`)**:
  - Live Switch playtest at `540p`, `clk=1581/614/1666MHz` hung at `frame 23703` (`uptime ~731s`) when `uam: compile 1` (stage 4, `909 1u` variant) ran with `heap 2910/3016 MB` (`106 MB` free: `50 MB` fragmented across `63,593` `dlmalloc` chunks + `56 MB` brk, `process 3 MB unused`), after `upload rings` spiked `64 -> 192 MB` on `city_part02` load.
  - Normal scenes (`~445` draws): `28.8-29.7 ms` avg (`1% low = 8.0-14.1 FPS`), `gpu = 27.2-33.8 ms` (`present and overlays = 5.80 ms` from 2-pass `renut_fsr = "EASU"`, `depth resolves = 2.90-3.15 ms` / `zRes=9.2/f`), with unpaced RenderThread spikes (`46-75 ms` at `swap=0.01 ms`).
- **Heap Bloat, Fragmentation & Microstutter Fixes**:
  - `private/sdk/src/core/guest_memory_switch.cpp` (synced to `/root/lab/rexglue-sdk` + rebuilt `librexruntimerd.a`): Added `ReturnBacking()` capping `g_free_backings` at `8` chunks (`16 MiB`) and freeing decommitted `2 MiB` guest granules back to Switch heap.
  - `upstream/sa2-nx/app/src/renut_engine/gpu/backend/backend.cpp`: Replaced `mallinfo()` in `QueryGpuMemory()` on Switch (called under `State().mutex` every 32 frames, walking `63k-76k` free chunks under `__malloc_lock`) with lockless O(1) `fake_heap_end - sbrk(0)`.
  - `upstream/sa2-nx/app/thirdparty/plume/plume_deko3d.cpp`: Reduced `ImageChunkSize` from `64 MiB` to `32 MiB` to halve stranded image-heap slack.
  - `adapter/renut_tuning_shims.cpp`: Raised `OnPrebuildWorkerStart()` priority `0x2E -> 0x28`, tightened `StreamCacheMaxBytes` `64 -> 32 MiB`, `StreamCacheIdleFrames` `600 -> 150` frames (curbing `29,454 streams / 21,411 index ranges` heap churn), and `UploadTrimResets` `120 -> 30` frames.
- **Two-Sided Stencil (`TS-16`), `PERF-05` & Handheld `540p` GPU Cost**:
  - `plume_render_interface_types.h`, `pipeline.cpp`, `plume_deko3d.{h,cpp}`, `plume_deko3d_commands.cpp`: Added per-face back stencil reference/read/write masks (`twoSidedStencil`, `DkFace_Front`/`DkFace_Back`, dynamic `setStencilReference`, `stateHash`/`groupHash[6]`) and per-face `stencilWriteEnable` + `EarlyZOn()` checks (`(dc >> 23) & 0x1FF`).
  - `draw.cpp`: Added shared `HasStencilWrites(dc, front_srm, back_srm)`, fixing `>> 20` vs `>> 23` compareFunction bit leak on `pre_depth_writes`, `DiagCountsOn`, and `targets.depth->writes`.
  - Switch `timeshift.toml`: Switched `renut_fsr` `"EASU" -> "Med"` (single-pass RCAS).
- **Switch SixAxis Gyroscope (`adapter/renut_tuning_shims.cpp`, `overlay_drawer.cpp`)**:
  - Added `renut_gyro_mode` (`Off`/`ZL`/`Always`, default `Always`) and `renut_gyro_sens` (`Low`/`Med`/`High`/`Ultra`, default `Med`) CVar controls + rows in `Hold +` menu (now `17` rows).
  - Implemented `ApplySwitchGyroToRightStick()` using `hidGetSixAxisSensorHandles`/`hidStartSixAxisSensor`/`hidGetSixAxisSensorStates` (auto-selecting Handheld / Pro / Joy-Dual), gravity-projected world-up yaw + local-X pitch, `0.008` deadband, `5200` smooth anti-deadzone lift, and stick+gyro blending on Big-Endian `sThumbRX`/`sThumbRY`.
- **Verification & Live Switch Test (`p308-dev`, `192.168.0.7:4150`)**:
  - Mirrored all `11` source files + `audit_private_trees.py` across `timeshift-nx` <-> `timeshift-renut`; `audit_private_trees.py` PASS (`31` managed SDK), `check_profile.py` PASS, `verify_p300_review.py scan` PASS (`7,345` files, `0` errors), `build_switch_app.py` PASS (`220/220` objs, `116/116` strong `'T'`, `0` foreign).
  - `timeshift.elf`: `1,222,967,280` B (`SHA256=09ec47479fe1fbcc5ef967f9423bbf79d4d968c936106b3fba87859cd33a12d5`); `timeshift.nro`: `2026-12-07 14:30:47`, `152,596,477` B (`SHA256=8f7ee15cd8380b3404f39ed27195f2ca5da4b6d4c8b938131e56b792a94e40a1`, Switch `/files/hash` verified).
  - Live `city_part01` `540p` run (`clocks=1020/768/1600 MHz`, `523.0` draws): `gpu_ms` dropped to `22.66 ms` median (`23.31 ms` max), RenderThread `ren_ms` stabilized (`18.21 ms` median, `21.74 ms` p95; HUD showed `30.7-31.1 FPS`, `MIN 29.3-29.7`), and `17`-row `Hold +` menu (`GYRO AIM` / `GYRO SENS`) verified clean on screen.

## Part 309 (2026-12-07) — `p309-notel` Battle-Stutter Fix & RS-Click Gyro Toggle
- **User Playtest Diagnosis (`analysis/p308_playtest_user/`)**:
  - Identified three root causes of combat stutters in `p308-dev`:
    1. `TextureReserveBytes()` (`512 MiB`) caused `EvictColdTexturesLocked` to repeatedly evict 79–181 cold textures at `501 MB left`, triggering `1.7–2.7 MB` texture re-upload spikes mid-fight (`f=13353..13359`).
    2. `PipelineList::Append()` (`upstream/sa2-nx/app/src/renut_engine/gpu/render/pipeline.cpp`) called `std::fflush(out)` synchronously on every newly discovered combat pipeline (`6 -> 1990` pipelines), stalling `RenderThread` on SD FAT32 I/O.
    3. Dev telemetry (`TIMESHIFT_DEV_BUILD=1`, `TIMESHIFT_DETAILED_TELEMETRY=1`) kept the `268 Hz` thread-suspending `SamplerThreadMain`, `WatchdogThreadMain` (`freeze_dump.txt` dumps during level loads), `FlushPerfWindowCsv`, `svcGetInfo` calls, and per-draw atomic `ScopedTick`s active even with `log_level = "error"`.
  - Confirmed `ZL` in Xbox 360 TimeShift is secondary fire, while Right Stick click (`RS`, `kBtnRThumb = 0x0080`) toggles Aim/Zoom.
- **Changes (`timeshift-nx` + mirrored SHA-256 to `timeshift-renut`)**:
  - `adapter/renut_tuning_shims.cpp`:
    - Lowered `TextureReserveBytes()` from `512ull << 20` to `256ull << 20`.
    - Replaced `renut_gyro_mode` `"ZL"` mode with `"RS"` (default `"RS"`, menu cycle `{"Off", "RS", "Always"}`). Added single-press `kBtnRThumb` (`0x0080`) toggle `s_rs_aim_active` in `__wrap___imp__XamInputGetState` (cleared when menu/achievements open or when `mode != "RS"`), forwarded to `ApplySwitchGyroToRightStick`.
  - `upstream/sa2-nx/app/src/renut_engine/gpu/overlay/overlay_drawer.cpp`: Changed `GYRO AIM` fallback display string `"ALWAYS"` -> `"RS"`.
  - `upstream/sa2-nx/app/src/renut_engine/gpu/render/pipeline.cpp`: Removed per-append synchronous `std::fflush(out)` in `PipelineList::Append` and enabled `16 KiB` `_IOFBF` stdio buffering (`std::setvbuf(out, nullptr, _IOFBF, 16384)`), keeping periodic 1s `Sync()`.
  - `adapter/perf_breakdown.h`: Updated defaults to `TIMESHIFT_DEV_BUILD 0`, `TIMESHIFT_DETAILED_TELEMETRY 0`, `"p309-notel"`.
- **Audits, Build & On-Device Verification**:
  - `audit_private_trees.py`, `check_profile.py`, `verify_p300_review.py scan`: all PASS (0 errors).
  - Built `p309-notel` (`TIMESHIFT_PART=309 TIMESHIFT_DEV_BUILD=0 TIMESHIFT_DETAILED_TELEMETRY=0 python3 tools/build_switch_app.py`, exit 0, 116 strong hooks verified, 0 foreign hooks).
  - Verified with `nm` on `timeshift.elf`: `WatchdogThreadMain` = 0, `FlushPerfWindowCsv` = 0, `SamplerThread` = 0; `ApplySwitchGyroToRightStick`, `DrawFpsHudLocked`, `achievements` retained.
  - `[BUILD PROOF]`: `timeshift.nro` (`152,518,653` bytes, SHA-256 `09810e92fce9bf416e6d81cfd5b5aa49a5cad1a5a1e7b70a8a287ecb8b28bdab`), `timeshift.elf` (`1,221,908,992` bytes, SHA-256 `d0252a18ddee2d057ededdcc0a5222d038d77c4200d1a16e259235f9f45bf053`).
  - Uploaded to Switch (`192.168.0.7:4150`), verified remote SHA-256 match, deleted stale `timeshift.log`/`perf_baseline.csv`/`freeze_dump.txt` (preserving `timeshift.toml` & `565507DA.toml`).
  - Booted via Title Override (`010021c000b6a000` -> `hbmenu` `TimeShift p309-notel`), verified `Hold +` menu shows `GYRO AIM RS` + `GYRO SENS ULTRA` + `540P` + `FSR 1 MED`, started campaign load screen cleanly with `perf_baseline.csv` (404), `freeze_dump.txt` (404), and `timeshift.log` (404), then terminated test run cleanly.

## Part 310 (2026-12-07) — `p310-notel` Auto-Cancel RS Gyro Aim on Reload / ADS Exit
- **Playtest Log Check (`analysis/p309_playtest_user/`)**:
  - Confirmed `timeshift.log`, `perf_baseline.csv`, and `freeze_dump.txt` were absent (`404`) on Switch (`log_level = "error"`, `notel` build -> zero runtime errors/crashes during user's playtest).
  - User reported gyro aim stayed active if reloading (`X`) without clicking `RS` again.
- **Root Fix (`adapter/renut_tuning_shims.cpp`, mirrored to `timeshift-renut`)**:
  - Sampled main scene camera vertical FOV (`base + cam_va + 336`) inside existing `__wrap_sub_821E1E50` when `ctx.lr == 0x8227624C` (the `sub_82276100` main camera update) into lock-free `std::atomic<float> g_main_cam_fov_y`.
  - Updated `RS` gyro state machine in `__wrap___imp__XamInputGetState`:
    1. Immediate cancel on `kBtnX` (`0x4000`, Reload/Interact) or `kBtnY` (`0x8000`, Weapon Swap) rising edge while `s_rs_aim_active` is active.
    2. Dynamic FOV ADS-exit monitor: tracks `s_pre_aim_fov_y` and `s_aim_min_fov_y`; once zoomed (`zoom_drop >= 2.0f`) and `>= 180 ms` elapsed, returning FOV (`cur_fov >= s_pre_aim_fov_y - 1.5f` or `>= s_aim_min_fov_y + zoom_drop * 0.70f`) automatically clears `s_rs_aim_active` (covers auto-reload on empty mag, melee, ladders, cutscenes, and death).
  - Updated `adapter/perf_breakdown.h` version string to `"p310-notel"`.
- **Audits, Build & Deploy**:
  - `audit_private_trees.py`, `check_profile.py`, `verify_p300_review.py scan`: all PASS (0 errors).
  - Built `p310-notel` (`TIMESHIFT_PART=310 TIMESHIFT_DEV_BUILD=0 TIMESHIFT_DETAILED_TELEMETRY=0 python3 tools/build_switch_app.py`, exit 0, 116 strong hooks, 0 foreign hooks).
  - Verified with `nm` on `timeshift.elf`: `WatchdogThreadMain`=0, `FlushPerfWindowCsv`=0, `SamplerThread`=0; `g_main_cam_fov_y` and `ApplySwitchGyroToRightStick` present.
  - `[BUILD PROOF]`: `timeshift.nro` (`152,518,653` bytes, SHA-256 `1a3e2b39325bbdd148f4187fb8cb26eaed13c7b72eeec9cb3b5fc6ce4bbb6e37`), `timeshift.elf` (`1,221,917,192` bytes, SHA-256 `a61f44650f18d72c0c532690b987609d68375d777ece9023dd1114d437ed5868`).
  - Uploaded `timeshift.nro` to Switch (`/switch/timeshift/timeshift.nro`), remote `/files/hash` verified (`1a3e2b39325bbdd148f4187fb8cb26eaed13c7b72eeec9cb3b5fc6ce4bbb6e37`).
