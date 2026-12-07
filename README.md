# timeshift-nx-installer

Browser-based WebAssembly installer for [TimeShift NX](https://github.com/Vasin228/timeshift-nx) (Xbox 360 static recompilation port to Nintendo Switch).

Based on [renut_nx_ultimate_installer](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base) and [Gears-NX web installer](https://github.com/StevensND/Gears-NX).

## How it works

No copyrighted game files or precompiled shaders are stored in this branch:

1. **Container extraction (`lib/sources.js`):** Reads the user's own Xbox 360 `.iso` (`lib/xiso.js`) or extracted `game/` folder locally in-browser and extracts all 15,959 unique Xenos shader containers via `raw` (`.sdrc`) and `ts_pak` (chunked zlib `.s3dpak` shader batches).
2. **Shader translation (`wasm/renut_hlsl`, `wasm/dxc_web`, `wasm/spirv_cross`, Pyodide):** Runs TimeShift's Xenos shader translator, early-alpha pass (`renut_early_alpha.py`), DXC, SPIRV-Cross, `deko3d_glsl.py`, and `deko3d_glsl_opt.py` on Web Worker threads to produce `deko3d_glsl.bin` (`BDKG` v1).
3. **Switch shader cache (`wasm/uam`):** Precompiles 14,847+ GPU pipeline variants from `release/variants.txt` using Switch `uam` in WebAssembly into `deko3d_shaders.bin` (`BDKC` v1).
4. **Streamed packaging (`lib/install.js`, `sw.js`):** Streams `timeshift.zip` directly to disk containing `switch/timeshift/` (`timeshift.nro`, `deko3d_glsl.bin`, `deko3d_shaders.bin`, `timeshift.toml`, `pipeline_list.bin`, and `game/`).

## Local testing

```bash
python tools/export_variants.py --list release/pipeline_list.bin --bdkg ../timeshift-nx/build/renut-switch/deko3d_glsl.bin --out release/variants.txt
python tools/timeshift_shader_files.py --game <path-to-game> --out records.json
python tools/build_ts_manifest.py --game <path-to-game> --records records.json --version p310-notel
node test/full_node.mjs <path-to-game> out.zip
python test/check_zip.py out.zip <path-to-game>
```
