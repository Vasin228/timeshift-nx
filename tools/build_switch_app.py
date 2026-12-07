#!/usr/bin/env python3
"""Build and audit the TimeShift Switch application candidate (timeshift.elf / timeshift.nro)."""

from pathlib import Path
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
BUILD_CORE = ROOT / 'build/core-switch'
BUILD_APP = ROOT / 'build/app-switch'
ANALYSIS = ROOT / 'analysis'

DEVKITPRO = Path(os.environ.get('DEVKITPRO', '/opt/devkitpro'))
os.environ['DEVKITPRO'] = str(DEVKITPRO)
os.environ['DEVKITA64'] = str(DEVKITPRO / 'devkitA64')
AARCH64_CXX = DEVKITPRO / 'devkitA64/bin/aarch64-none-elf-g++'
AARCH64_NM = DEVKITPRO / 'devkitA64/bin/aarch64-none-elf-nm'
ELF2NRO = DEVKITPRO / 'tools/bin/elf2nro'
NACPTOOL = DEVKITPRO / 'tools/bin/nacptool'

SDK_SRC = Path(os.environ.get('REXGLUE_SDK_DIR', '/root/lab/rexglue-sdk' if Path('/root/lab/rexglue-sdk').exists() else str(ROOT / 'private/sdk')))
SDK_OUT = Path(os.environ.get('REXGLUE_SDK_OUT', str(SDK_SRC / 'out/switch-arm64')))
SWITCH_APP_CACHE = Path(os.environ.get('SWITCH_BUILD_APP_DIR', '/root/lab/switch-build-app'))

DEFAULT_NACB = SWITCH_APP_CACHE / 'timeshift_nro.default.nacp'
DEFAULT_ICON = DEVKITPRO / 'libnx/default_icon.jpg'
APP_NACP = BUILD_APP / 'timeshift.nacp'
APP_ICON = ROOT / 'assets/icon.jpg'
NRO_TITLE = 'TimeShift'
NRO_AUTHOR = 'vasin228'
PART_NUMBER = os.environ.get('TIMESHIFT_PART', '305').strip()
DEV_BUILD = os.environ.get('TIMESHIFT_DEV_BUILD', '0').strip()
DETAILED_TELEMETRY = os.environ.get('TIMESHIFT_DETAILED_TELEMETRY', DEV_BUILD).strip()
DEFAULT_SUFFIX = 'dev' if DEV_BUILD != '0' else 'notel'
NRO_VERSION = os.environ.get('TIMESHIFT_NRO_VERSION', f'p{PART_NUMBER}-{DEFAULT_SUFFIX}')[:15]

def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while chunk := f.read(65536):
            h.update(chunk)
    return h.hexdigest()

CORE_NINJA_TARGETS = [
    'plume/libplume.a',
    'plume/uam/libuamlib.a',
    'plume/plume_uam_local',
    'libts_renut_zstd.a',
    'libts_renut_smolv.a',
    'libts_renut_xxhash.a',
    'timeshift_renut_core',
    'timeshift_renut_resource_hooks',
    'timeshift_renut_device_calls',
    'timeshift_renut_draw_hooks',
    'timeshift_renut_tiling',
    'timeshift_renut_sources',
    'timeshift_renut_lifecycle',
    'timeshift_renut_sdk_tiling',
    'timeshift_renut_fence_query',
    'timeshift_renut_fence_wait',
    'timeshift_renut_device_cleanup',
    'timeshift_renut_callback_hooks',
    'timeshift_renut_presentation_hooks',
]

def compile_app_units():
    # Ensure core-switch non-guest objects are up to date (never trigger full 161-chunk guest rebuild).
    print("Checking core-switch build with ninja...")
    core_res = subprocess.run(['ninja', '-C', str(BUILD_CORE), *CORE_NINJA_TARGETS], capture_output=True, text=True)
    if core_res.returncode != 0:
        print("Error building core-switch:", file=sys.stderr)
        print(core_res.stderr, file=sys.stderr)
        sys.exit(1)

    BUILD_APP.mkdir(parents=True, exist_ok=True)
    
    # Common flags from core-switch
    flags = [
        str(AARCH64_CXX),
        '-march=armv8-a+crc+crypto', '-mtune=cortex-a57', '-mtp=soft',
        '-ftls-model=local-exec', '-ffunction-sections', '-fdata-sections',
        '-D__SWITCH__', '-g', '-O3', '-DNDEBUG', '-std=gnu++23', '-fPIE',
        '-DFMT_HEADER_ONLY', '-DNX', '-DPLUME_DEKO3D=1', '-DRENUT_RECOMP',
        '-DREXGLUE_PLATFORM_SWITCH=1', '-DSA2_SWITCH_NO_NVK=1',
        '-DSPDLOG_FMT_EXTERNAL', '-DTIMESHIFT_RECOMP', '-DVK_USE_PLATFORM_VI_NN',
        f'-DTIMESHIFT_DEV_BUILD={DEV_BUILD}',
        f'-DTIMESHIFT_DETAILED_TELEMETRY={DETAILED_TELEMETRY}',
        f'-DTIMESHIFT_DEV_VERSION_STR="{NRO_VERSION}"',
        f'-I{ROOT}/upstream/sa2-nx/app/thirdparty/reblue-XenosRecomp/thirdparty/xxHash',
        f'-I{ROOT}/adapter',
        f'-I{ROOT}/upstream/sa2-nx/app/src',
        f'-I{ROOT}/upstream/sa2-nx/app/src/renut_engine/gpu/shaders',
        f'-I{ROOT}/build/renut-switch',
        f'-I{ROOT}/private/sdk/include',
        f'-I{ROOT}/upstream/sa2-nx/app/src/renut_engine/gpu/../sa2_compat',
        f'-I{ROOT}/private/sdk/src/core',
        f'-I{SDK_SRC}/thirdparty/simde',
        f'-I{SDK_SRC}/thirdparty/fmt/include',
        f'-I{SDK_SRC}/thirdparty/spdlog/include',
        f'-I{SDK_SRC}/thirdparty/stb',
        f'-I{SDK_SRC}/thirdparty/imgui',
        f'-I{SDK_SRC}/thirdparty/o1heap/o1heap',
        f'-I{ROOT}/upstream/sa2-nx/app/thirdparty/reblue-XenosRecomp/XenosRecomp',
        f'-I{ROOT}/upstream/sa2-nx/app/thirdparty/plume',
        f'-I{ROOT}/upstream/sa2-nx/app/thirdparty/plume/contrib/volk',
        f'-I{ROOT}/upstream/sa2-nx/app/thirdparty/plume/contrib/Vulkan-Headers/include',
        f'-I{ROOT}/upstream/sa2-nx/app/thirdparty/plume/contrib/VulkanMemoryAllocator/include',
        '-I/opt/nvk-switch/include',
        '-I/opt/devkitpro/portlibs/switch/include',
        f'-I{SDK_SRC}/include',
        f'-I{SWITCH_APP_CACHE}/rexglue-sdk/include',
        f'-I{ROOT}/private/app',
        f'-I{ROOT}/private/app/src',
        f'-I{ROOT}/private/app/generated/default',
        f'-Wa,-I,{ROOT}/assets',
        '-isystem', f'{DEVKITPRO}/libnx/include',
    ]

    units = [
        (ROOT / 'adapter/timeshift_app.cpp', BUILD_APP / 'timeshift_app.o'),
        (ROOT / 'adapter/renut_tuning_shims.cpp', BUILD_APP / 'renut_tuning_shims.o'),
        (ROOT / 'private/app/generated/default/timeshift_thunk_adjustors.cpp', BUILD_APP / 'timeshift_thunk_adjustors.o'),
        (ROOT / 'private/app/generated/default/timeshift_register.cpp', BUILD_APP / 'timeshift_register.o'),
        (ROOT / 'private/app/generated/default/timeshift_init.cpp', BUILD_APP / 'timeshift_init.o'),
        (ROOT / 'private/sdk/src/ui/switch/windowed_app_main_switch.cpp', BUILD_APP / 'windowed_app_main_switch.o'),
        (ROOT / 'private/sdk/src/ui/switch/rex_app_switch.cpp', BUILD_APP / 'rex_app_switch.o'),
    ]

    tracked_headers = [
        Path(__file__),
        ROOT / 'adapter/perf_breakdown.h',
        ROOT / 'upstream/sa2-nx/app/thirdparty/plume/plume_deko3d.h',
    ]
    newest_header_mtime = max(h.stat().st_mtime for h in tracked_headers if h.exists())

    for src, obj in units:
        if obj.exists() and obj.stat().st_mtime >= max(src.stat().st_mtime, newest_header_mtime):
            print(f"Up to date: {obj.name}")
            continue
        extra = ['-O1'] if src.name in ('timeshift_register.cpp', 'timeshift_init.cpp') else []
        cmd = [*flags, *extra, '-c', str(src), '-o', str(obj)]
        print(f"Compiling {src.name} -> {obj.name}...")
        res = subprocess.run(cmd, capture_output=True, text=True)
        if res.returncode != 0:
            print(f"Error compiling {src}:", file=sys.stderr)
            print(res.stderr, file=sys.stderr)
            sys.exit(1)
        if not obj.exists():
            raise AssertionError(f"Object {obj} not generated")

def collect_objects():
    # 1. All 161 guest recomp objects are compiled at -O3 in timeshift_renut_guest_wait
    retained_recomp = []

    # 2. Extract objects from compile_commands.json in core-switch
    compile_cmds = json.loads((BUILD_CORE / 'compile_commands.json').read_text())
    
    def get_objs_for_target(target: str, expected_count: int):
        entries = [e for e in compile_cmds if f'CMakeFiles/{target}.dir/' in e['command']]
        if len(entries) != expected_count:
            raise AssertionError(f"{target}: expected {expected_count}, got {len(entries)}")
        paths = []
        for e in entries:
            m = re.search(r' -o (\S+) -c ', e['command'])
            if not m:
                raise AssertionError(f"No -o in command: {e['command']}")
            p = Path(e['directory']) / m[1]
            if not p.exists():
                raise AssertionError(f"Missing object: {p}")
            paths.append(p)
        return paths

    # All 161 guest recomp objects compiled at -O3
    guest_wait_objs = get_objs_for_target('timeshift_renut_guest_wait', 161)
    
    # 27 core renderer objects
    core_objs = get_objs_for_target('timeshift_renut_core', 27)

    # 24 adapter objects
    adapter_targets = [
        ('timeshift_renut_resource_hooks', 4),
        ('timeshift_renut_device_calls', 2),
        ('timeshift_renut_draw_hooks', 2),
        ('timeshift_renut_tiling', 2),
        ('timeshift_renut_sources', 2),
        ('timeshift_renut_lifecycle', 3),
        ('timeshift_renut_sdk_tiling', 2),
        ('timeshift_renut_fence_query', 1),
        ('timeshift_renut_fence_wait', 2),
        ('timeshift_renut_device_cleanup', 2),
        ('timeshift_renut_callback_hooks', 1),
        ('timeshift_renut_presentation_hooks', 1),
    ]
    adapter_objs = []
    for tgt, count in adapter_targets:
        adapter_objs.extend(get_objs_for_target(tgt, count))
    if len(adapter_objs) != 24:
        raise AssertionError(f"Expected 24 adapter objects, got {len(adapter_objs)}")

    # 5 app objects
    app_objs = [
        BUILD_APP / 'timeshift_app.o',
        BUILD_APP / 'renut_tuning_shims.o',
        BUILD_APP / 'timeshift_register.o',
        BUILD_APP / 'timeshift_thunk_adjustors.o',
        BUILD_APP / 'timeshift_init.o',
    ]

    # 2 Switch platform UI objects
    switch_ui_objs = [
        BUILD_APP / 'windowed_app_main_switch.o',
        BUILD_APP / 'rex_app_switch.o',
    ]

    # 1 uam_local.o object
    uam_local_obj = BUILD_CORE / 'plume/uam_local.o'
    if not uam_local_obj.exists():
        raise AssertionError(f"Missing {uam_local_obj}")

    all_objs = (
        retained_recomp +
        guest_wait_objs +
        core_objs +
        adapter_objs +
        app_objs +
        switch_ui_objs +
        [uam_local_obj]
    )

    # Validate AArch64 ELF on all objects (fail-closed even under python -O)
    for p in all_objs:
        b = p.read_bytes()
        if b[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<H', b, 18)[0] != 183:
            raise AssertionError(f"Not AArch64 ELF: {p}")

    if len(all_objs) != 220:
        raise AssertionError(f"Expected 220 total objects, got {len(all_objs)}")
    print(f"Collected exactly {len(all_objs)} AArch64 objects:")
    print(f"    0 retained -O2 recomp objects")
    print(f"  161 managed -O3 guest objects")
    print(f"   27 core renderer objects")
    print(f"   24 adapter objects")
    print(f"    5 app / tuning / thunk / init objects")
    print(f"    2 Switch platform UI objects")
    print(f"    1 uam_local object")

    return all_objs

def link_candidate(objects):
    elf_path = BUILD_APP / 'timeshift.elf'
    map_path = BUILD_APP / 'timeshift.map'
    nro_path = BUILD_APP / 'timeshift.nro'

    link_cmd = [
        str(AARCH64_CXX),
        '-march=armv8-a+crc+crypto', '-mtune=cortex-a57', '-mtp=soft',
        '-ftls-model=local-exec', '-ffunction-sections', '-fdata-sections',
        '-D__SWITCH__', '-g', '-O2', '-DNDEBUG',
        '-L/opt/devkitpro/libnx/lib', '-L/opt/devkitpro/portlibs/switch/lib',
        '-fPIE', f'-specs={DEVKITPRO}/libnx/switch.specs',
        f'-Wl,-Map,{map_path}',
        '-Wl,--gc-sections',
        '-Wl,--wrap=nvGpuChannelKickoff',
        '-Wl,--wrap=nvioctlChannel_SubmitGpfifo',
        '-Wl,--wrap=__imp__XamInputGetState',
        '-Wl,--wrap=sub_82281840',
        '-Wl,--wrap=sub_821E1E50',
        '-Wl,--wrap=sub_821EFB10',
        '-Wl,--wrap=sub_822720D8',
        *map(str, objects),
        '-Wl,--start-group',
        str(BUILD_CORE / 'plume/libplume.a'),
        str(BUILD_CORE / 'plume/uam/libuamlib.a'),
        str(BUILD_CORE / 'libts_renut_zstd.a'),
        str(BUILD_CORE / 'libts_renut_smolv.a'),
        str(BUILD_CORE / 'libts_renut_xxhash.a'),
        str(SDK_OUT / 'librexruntimerd.a'),
        str(SDK_OUT / 'librexui_vk.a'),
        str(SDK_OUT / 'libaes128rd.a'),
        str(SDK_OUT / 'libmspackrd.a'),
        str(SDK_OUT / 'libo1heaprd.a'),
        str(SDK_OUT / 'libspdlogrd.a'),
        str(SDK_OUT / 'libfmtrd.a'),
        str(SDK_OUT / 'libxxhashrd.a'),
        os.environ.get('NVK_COMPAT_OBJ', '/root/lab/nvk_compat.o'),
        '/root/lab/xma_zero_delay.o' if Path('/root/lab/xma_zero_delay.o').exists() else str(ROOT / 'adapter/xma_zero_delay.o'),
        '-ldeko3d',
        '-lavcodec',
        '-ldav1d',
        '-lswresample',
        '-lavutil',
        '-lz',
        '-lnx',
        '-lm',
        '-Wl,--end-group',
        '-o', str(elf_path),
    ]

    print("Linking timeshift.elf...")
    t0 = time.time()
    res = subprocess.run(link_cmd, capture_output=True, text=True)
    if res.returncode != 0:
        print("Link failed!", file=sys.stderr)
        print(res.stderr, file=sys.stderr)
        sys.exit(1)
    print(f"Linked timeshift.elf in {time.time() - t0:.2f}s ({elf_path.stat().st_size:,} bytes)")

    # nacptool + elf2nro
    nacp_cmd = [str(NACPTOOL), '--create', NRO_TITLE, NRO_AUTHOR, NRO_VERSION, str(APP_NACP)]
    print(f"Generating {APP_NACP.name} (title={NRO_TITLE!r}, author={NRO_AUTHOR!r}, version={NRO_VERSION!r})...")
    nacp_res = subprocess.run(nacp_cmd, capture_output=True, text=True)
    if nacp_res.returncode != 0 or not APP_NACP.exists():
        print("nacptool failed!", file=sys.stderr)
        print(nacp_res.stderr, file=sys.stderr)
        sys.exit(1)

    icon_path = APP_ICON if APP_ICON.exists() else DEFAULT_ICON
    print(f"Packaging timeshift.nro via elf2nro (icon={icon_path})...")
    nro_cmd = [
        str(ELF2NRO),
        str(elf_path),
        str(nro_path),
        f'--nacp={APP_NACP}',
        f'--icon={icon_path}',
    ]
    res = subprocess.run(nro_cmd, capture_output=True, text=True)
    if res.returncode != 0:
        print("elf2nro failed!", file=sys.stderr)
        print(res.stderr, file=sys.stderr)
        sys.exit(1)
    print(f"Packaged timeshift.nro ({nro_path.stat().st_size:,} bytes)")

    return elf_path, map_path, nro_path

def audit_candidate(elf_path: Path, nro_path: Path, objects_linked: int | None = None):
    print("Auditing symbols in timeshift.elf...")
    res = subprocess.run(
        [str(AARCH64_NM), '--defined-only', str(elf_path)],
        capture_output=True, text=True, check=True
    )

    strong_subs = set()
    all_subs = set()
    for line in res.stdout.splitlines():
        parts = line.split()
        if len(parts) < 3:
            continue
        sym_type, sym_name = parts[1], parts[2]
        if re.fullmatch(r'(?:sub_|__imp__sub_|renut_native_sub_|__wrap_)[0-9A-Za-z_]+', sym_name):
            all_subs.add(sym_name)
            if sym_type == 'T':
                strong_subs.add(sym_name)

    # Approved manifest of all required strong native TimeShift hooks/overrides
    expected_ts_hooks = {
        'sub_8263F7C8', 'sub_82640FF0', 'sub_8263FB98', 'sub_8264D7C0', # Resource hooks
        'sub_826505F0', 'sub_8264FFD8', 'sub_82650550', 'sub_8264FB38', # Draw hooks
        'sub_82650020', 'sub_8264A810', 'sub_8264C8E8',
        'sub_8263B308', 'sub_8263BE48', 'sub_8263C858', 'sub_8263C958', # Draw mark hooks
        'sub_8263CA78', 'sub_8263CD90', 'sub_8263CFF8', 'sub_8263D140',
        'sub_8263D4A8', 'sub_8263F608', 'sub_8263F8C0', 'sub_82640710',
        'sub_82649548', 'sub_82652A28', 'sub_82652DB8', 'sub_82653738',
        'sub_82654730', 'sub_82655AB0', 'sub_82655CC0', 'sub_82655E00',
        'sub_826478E0', 'sub_82647600', 'sub_8264E6F0', 'sub_8264F3B8', 'sub_8264F5D8', # Lifecycle
        'sub_8264DCF0', # Device cleanup
        'sub_8264B8C0', 'sub_8264BD58', 'sub_8264B750', # Tiling
        'sub_8264F4F0', # Fence query
        'sub_8264ED40', 'sub_82647528', 'sub_82653648', # Fence wait
        'sub_8264F6B8', # Callback hook
        'sub_8264B1A8', 'sub_8264AD00', # Presentation hooks
        # Native ARM64 / CRT / FMOD / Prologue / spinlock overrides
        'sub_82144DA0', 'sub_82144E08', 'sub_82144E28', 'sub_82144E48',
        'sub_821455E8', 'sub_82145740', 'sub_82145820', 'sub_8214ED48',
        'sub_8214ED50', 'sub_8214ED58', 'sub_8214EEC0', 'sub_8214F008',
        'sub_82150CE0', 'sub_82151158', 'sub_82151A58', 'sub_82151D58',
        'sub_8218CA80', 'sub_821EFB10', 'sub_821F0488', 'sub_821F4168',
        'sub_821FD330', 'sub_821FDEF0', 'sub_82228410', 'sub_82290748',
        'sub_822EA278', 'sub_8233BD90', 'sub_82401388', 'sub_82401D20',
        'sub_82422970', 'sub_82424238', 'sub_82430090', 'sub_82436068',
        'sub_828172A8', 'sub_8281A8E8', 'sub_8281AE38', 'sub_8287F678',
        'sub_828C05A8', 'sub_828C6470', 'sub_828C80D0', 'sub_828D6248',
        'sub_828D6328', 'sub_828D6418', 'sub_828D65E0', 'sub_828D7818',
        'sub_828DA770', 'sub_828DC538', 'sub_828DEE18', 'sub_828DFCC0',
        'sub_828E0E90', 'sub_828E10C0', 'sub_828E1360', 'sub_828E1800',
        'sub_828E27E0', 'sub_828E2B48', 'sub_828E2C18', 'sub_828E2D08',
        'sub_828E3228', 'sub_828E3700', 'sub_828E3D10', 'sub_828E4CD8',
        'sub_828E5CD0', 'sub_828E5F70', 'sub_828E8360', 'sub_828E8420',
        'sub_829087E0', 'sub_82908A30', 'sub_82908B38', 'sub_829303D0',
        'sub_82B08E80',
    }

    # Verify all expected hooks are defined as strong text symbols ('T'), not weak ('W')
    missing_or_weak = sorted(h for h in expected_ts_hooks if h not in strong_subs)
    if missing_or_weak:
        raise AssertionError(f"Missing or non-strong TimeShift hooks: {missing_or_weak}")
    print(f"Verified all {len(expected_ts_hooks)} TimeShift hooks present as strong 'T' symbols in timeshift.elf")

    # Verify zero foreign SA2/Banjo hooks
    sa2_banjo_foreign = sorted(
        s for s in all_subs
        if s.startswith(('sub_00', 'sub_02', 'renut_native_sub_00', 'renut_native_sub_02'))
    )
    if sa2_banjo_foreign:
        raise AssertionError(f"Found foreign hooks: {sa2_banjo_foreign}")
    print("Verified 0 foreign title hooks in timeshift.elf")

    # When validating a full build with a linker map, verify --wrap symbols and non-guest origin
    map_path = elf_path.with_suffix('.map')
    if objects_linked is not None:
        wrap_expected = (
            '__wrap_nvGpuChannelKickoff',
            '__wrap_nvioctlChannel_SubmitGpfifo',
            '__wrap___imp__XamInputGetState',
            '__wrap_sub_82281840',
            '__wrap_sub_821E1E50',
            '__wrap_sub_821EFB10',
            '__wrap_sub_822720D8',
        )
        missing_wraps = [w for w in wrap_expected if w not in strong_subs]
        if missing_wraps:
            raise AssertionError(f"Missing strong linker wrap symbols: {missing_wraps}")
        if not map_path.exists():
            raise AssertionError(f"Missing linker map for origin check: {map_path}")
        map_text = map_path.read_text(encoding='utf-8', errors='replace')
        cur_obj = ''
        seen_origins = {}
        for ln in map_text.splitlines():
            m_obj = re.match(r'^(?:\s+|\s\S+\s+)0x[0-9a-fA-F]+\s+0x[0-9a-fA-F]+\s+(.+)$', ln)
            if m_obj:
                cur_obj = m_obj.group(1).strip()
                continue
            m_sym = re.match(r'^\s+0x[0-9a-fA-F]+\s+([^\s]+)$', ln)
            if m_sym:
                sym_name = m_sym.group(1)
                if sym_name in expected_ts_hooks or sym_name in wrap_expected:
                    seen_origins[sym_name] = cur_obj
        bad_origin = [(s, o) for s, o in seen_origins.items() if not o or 'timeshift_recomp.' in o]
        if bad_origin:
            raise AssertionError(f"Expected override resolved to guest recomp object: {bad_origin[:5]}")
        missing_from_map = sorted(s for s in expected_ts_hooks if s not in seen_origins)
        if missing_from_map:
            raise AssertionError(f"Expected overrides missing from linker map: {missing_from_map[:5]}")

    # Record hashes and metadata
    elf_size = elf_path.stat().st_size
    elf_sha = sha256_file(elf_path)
    nro_size = nro_path.stat().st_size
    nro_sha = sha256_file(nro_path)

    report = {
        "candidate": "timeshift-renut-ticket6",
        "timestamp": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "status": "PASS",
        "objects_linked": objects_linked if objects_linked is not None else len(expected_ts_hooks),
        "timeshift_hooks_count": len(expected_ts_hooks),
        "foreign_hooks_count": 0,
        "elf": {
            "path": str(elf_path),
            "size": elf_size,
            "sha256": elf_sha
        },
        "nro": {
            "path": str(nro_path),
            "size": nro_size,
            "sha256": nro_sha
        }
    }

    ANALYSIS.mkdir(parents=True, exist_ok=True)
    report_file = ANALYSIS / 'switch-candidate-ticket6.json'
    report_file.write_text(json.dumps(report, indent=2) + '\n')
    print(f"Report written to {report_file}")
    print(f"timeshift.elf: {elf_size:,} bytes, sha256={elf_sha}")
    print(f"timeshift.nro: {nro_size:,} bytes, sha256={nro_sha}")

def main():
    print("=== TimeShift Switch App Build & Link (Ticket 6) ===")
    compile_app_units()
    objects = collect_objects()
    elf_path, map_path, nro_path = link_candidate(objects)
    audit_candidate(elf_path, nro_path, objects_linked=len(objects))
    print("=== Switch App Build & Audit COMPLETED SUCCESSFULLY ===")

if __name__ == '__main__':
    main()
