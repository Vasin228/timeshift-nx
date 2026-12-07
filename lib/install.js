// renut_nx_ultimate_installer: the whole package, from the player's game to the zip, for any port of the ultimate base.
// The page's worker (worker.js) and the Node test (test/full_node.mjs) both run this, so what the test checks is what
// the page does. What is the game's own comes from game.json (the port's settings for this page) and the build's entry
// in release/manifest.json (tools/make_release.py):
//   1. the build: default.xex's SHA-256 names it; the NRO and the release files are checked by theirs;
//   2. the shaders (game.json "shaders"): the containers (lib/sources.js), Renut's translator (wasm/renut_hlsl), the
//      GLSL chain on worker threads (lib/chain.js: early alpha, DXC, SPIRV-Cross and the base's own passes in Pyodide)
//      -> deko3d_glsl.bin (version 2, lib/package.js: the GLSL and the shader table, so the NRO carries no game shader);
//      with compile, every variant of release/variants.txt compiled by uam (wasm/uam) -> deko3d_shaders.bin, the
//      console's DKSH cache, and pipeline_list.bin from the release (without the cache the list would make the console
//      compile everything at start);
//   3. the zip: the NRO, the release files, the shader files, the game's files under game_root/ (those game.json "lz4"
//      names packed as NAME.lz4b, LZ4 HC in 256 KB blocks, which the base's SDK reads as NAME: lib/lz4b.js) and the DLC
//      packages under dlc/, streamed to `sink` as it is written (its size is known only at the end);
//   4. (blur-nx, 2026-11-18) the title update, when the build names one (its "update", lib/update.js): its default.xexp
//      to game_root/, its other files to update/.
import { compileVariants, makeGlsl, packageShaders, variantJobs } from './build.js';
import { checkGameFiles, describeProblems, optionalPaths } from './game_check.js';
import { pack, SUFFIX } from './lz4b.js';
import { nroShaders } from './nro.js';
import { gameContainers, sha256 } from './sources.js';
import { checkUpdate, updatePlacement } from './update.js';
import { parseVariants } from './variants.js';
import { ZipWriter } from './zip.js';

// The game.json patterns: case-insensitive regular expressions on a file's path in the game folder.
const patterns = (list) => (list || []).map((p) => new RegExp(`^(?:${p})$`, 'i'));
const matches = (res, path) => res.some((re) => re.test(path));

async function* chunks(file, size = 8 << 20) {
  for (let at = 0; at < file.size; at += size) yield await file.read(at, Math.min(size, file.size - at));
}

// The build of release/manifest.json this default.xex is, or throws. 2026-11-18: also throws when the copy is not
// whole (the build's "game_files", lib/game_check.js), as the page refuses it when it is chosen (app.js); game:
// game.json, for the files that may be absent (without it, only the disc's own extras may).
export async function findBuild(manifest, files, game = {}) {
  const xex = files.find((f) => f.path.toLowerCase() === 'default.xex');
  if (!xex) throw new Error('no default.xex in the folder: choose the folder the game was extracted to, or the disc image');
  const bytes = await xex.read(0, xex.size);
  const hash = await sha256(bytes);
  const build = manifest.builds.find((b) => b.xex_sha256 === hash);
  if (!build) throw new Error(`this default.xex is not one this release supports (SHA-256 ${hash})`);
  const problems = describeProblems(checkGameFiles(files, build.game_files, optionalPaths(game)));
  if (problems) throw new Error(problems);
  return { build, xex: bytes };
}

// game: game.json; manifest: release/manifest.json; files, dlc, update: [{ path, size, read(offset, length) }];
// fetchRelease(name, sha256) -> bytes (checked); sink: { write(bytes), close() }; compile: make the DKSH cache;
// tools: { translator, lzx, xexp (Emscripten modules; xexp when the build has a title update), cores, glslThreads, startGlsl(n), startUam(n), startLz4(n) }, each
// start returning { run, version?, stop() } over n workers (lib/pool.js): glsl run(name, hlsl) -> UTF-8 GLSL,
// uam run(stage, text) -> { dksh } | { error }, lz4 run(bytes, level) -> bytes.
// events: { log(text), progress(fraction), start(estimate of the zip's size) }. Returns what it did.
// updateOnly (gears-nx-installer): the update package for a game already installed: the NRO, the release files and
// the shaders only; the game's files (game_root/), the title update's (update/) and the DLC stay out, and saves and
// settings were never in the zip (the game writes them on the console).
// settings (gears-nx-installer, 2026-12-01, the user: the region chosen on the page "already set in the toml"):
// { key: value } for both packages' settings file (game.json "settings": its name and the first line of the NRO's
// built-in copy). The NRO's own text with those keys set, so the player gets every option's comment as the game writes
// it. The update package carries it too (the user, as NFSMW-NX's update does): the settings go back to the defaults.
export function settingsFile(nro, spec, values) {
  const first = new TextEncoder().encode(spec.starts);
  let at = -1;
  search: for (let i = 0; i + first.length <= nro.length; i++) {
    for (let j = 0; j < first.length; j++) if (nro[i + j] !== first[j]) continue search;
    at = i;
    break;
  }
  if (at < 0) throw new Error(`the program has no built-in ${spec.file}`);
  let end = at;
  while (end < nro.length && nro[end] !== 0) end++;
  let text = new TextDecoder().decode(nro.subarray(at, end));
  for (const [key, value] of Object.entries(values)) {
    const line = `${key} = ${value}`;
    const re = new RegExp(`^${key}\\s*=.*$`, 'm');
    if (re.test(text)) text = text.replace(re, line);
    else if (spec.after && new RegExp(`^${spec.after}\\s*=.*$`, 'm').test(text))  // a program from before the key
      text = text.replace(new RegExp(`^(${spec.after}\\s*=.*)$`, 'm'), `$1\n${line}`);
    else text += `\n${line}\n`;
  }
  return new TextEncoder().encode(text);
}

export async function buildPackage({ game, manifest, files, dlc = [], update = [], fetchRelease, tools, sink, compile = true,
                                     updateOnly = false, settings = null, events }) {
  const { log = () => {}, progress = () => {}, start = () => {} } = events || {};
  const began = performance.now();
  const seconds = () => Math.round((performance.now() - began) / 1000);
  const root = `switch/${game.package}`;
  const report = {};
  const running = [];
  const stopAll = () => { for (const r of running.splice(0)) r.stop(); };
  try {
    // gears-nx-installer (2026-12-01, the user: "if the player already has them, why make them again?"): the update
    // package leaves the shaders out unless the build says they changed (manifest "update_shaders",
    // make_release.py --update-shaders). deko3d_glsl.bin comes from the player's game and this page's chain alone, so a
    // new program does not change it; the console's deko3d_shaders.bin and pipeline_list.bin stay as they are, together
    // (pipeline_list.bin is with_cache, left out below), and the program compiles any variant it lacks when it meets it.
    // The disc and the title update are still chosen and checked first, as for the full package (the same steps on the
    // page); without shaders to make, the update package then takes seconds.
    const { build, xex } = await findBuild(manifest, files, game);
    const updateProblem = await checkUpdate(build, update, game.update?.title);
    if (updateProblem) throw new Error(updateProblem);
    const updateFiles = updatePlacement(build, update);
    const keepShaders = updateOnly && !build.update_shaders;
    // build.shaders itself (the lists gameContainers reads), or false: the && chain's last operand is its value, so
    // keepShaders goes first (issue #2: "&& !keepShaders" at the end made it true, and 0 shaders were made)
    const shaders = !keepShaders && game.shaders && build.shaders;
    if (!shaders) compile = false;
    if (keepShaders && game.shaders) log('Shaders: the ones already on the console stay (this version does not change them).');
    // the shares of the bar: the shaders take the time, the zip the bytes
    const steps = shaders ? (compile ? { glsl: [0, 0.45], uam: [0.45, 0.65], zip: [0.65, 1] } : { glsl: [0, 0.5], zip: [0.5, 1] })
      : { zip: [0, 1] };
    const step = (s) => (f) => progress(steps[s][0] + (steps[s][1] - steps[s][0]) * f);

    log('Downloading the program and its files...');
    const nro = await fetchRelease(build.nro, build.nro_sha256);
    const extras = [];
    for (const f of build.files || []) {
      if (f.with_cache && !compile) continue;  // pipeline_list.bin: only with deko3d_shaders.bin (see above)
      extras.push({ ...f, bytes: await fetchRelease(f.source, f.sha256) });
    }
    const made = [];  // [path, bytes] of the shader files
    if (shaders) {
      const shaderCommon = await fetchRelease('shader_common.h', manifest.shader_common_sha256);
      // a port of a title update's code: its shaders in the patched image (lib/xexp.js)
      const xexpFile = updateFiles.find((u) => u.to === 'game/default.xexp')?.file;
      const patch = xexpFile ? { xexp: await xexpFile.read(0, xexpFile.size), mod: tools.xexp } : null;
      if (patch && !patch.mod) throw new Error('this release needs wasm/xexp (for the title update patch)');
      // gears-nx-installer: the title update's packages hold shaders too; its records name them update/<path>
      const searched = files.concat(update.map((f) => ({ ...f, path: `update/${f.path}` })));
      const containers = await gameContainers(searched, xex, shaders, tools.lzx, log, patch);
      log(`Making the GLSL of ${containers.length} shaders on ${tools.glslThreads} threads...`);
      const glsl = await tools.startGlsl(tools.glslThreads);
      running.push(glsl);
      const errors = [];
      const { shaders: list, failed } = await makeGlsl(containers, tools.translator, glsl.run, shaderCommon, log,
                                                       step('glsl'), (e) => errors.push(e));
      glsl.stop();
      if (failed) throw new Error(`${failed} shaders could not be made: ${errors.slice(0, 3).join('; ')}`);
      const glslPackage = packageShaders(list);
      made.push(['deko3d_glsl.bin', glslPackage]);
      report.shaders = list.length;
      report.glslSha256 = await sha256(glslPackage);
      report.glsl = list;  // [{ name, glsl (UTF-8), numbers }]: for the tests' comparisons
      if (compile) {
        // every variant the game uses, and the NRO's own shaders' (the ones the game makes at runtime)
        // (a release without a pipeline list has no variants.txt: each shader is compiled as it is)
        const variants = build.variants_sha256
          ? parseVariants(new TextDecoder().decode(await fetchRelease('variants.txt', build.variants_sha256))) : [];
        const glslOf = new Map(list.map((s) => [s.name, s.glsl]));
        for (const [stem, text] of nroShaders(nro)) if (!glslOf.has(stem)) glslOf.set(stem, text);
        const { jobs } = variantJobs(variants, glslOf);
        log(`Compiling ${jobs.length} shader variants for the Switch on ${tools.cores} threads...`);
        const uam = await tools.startUam(tools.cores);
        running.push(uam);
        const compiled = await compileVariants(jobs, uam.run, tools.cores * 2, step('uam'));
        uam.stop();
        if (compiled.failures.length) {
          throw new Error(`${compiled.failures.length} shader variants did not compile: ${compiled.failures[0].error.slice(0, 200)}`);
        }
        made.push(['deko3d_shaders.bin', compiled.cache]);
        report.variants = jobs.length;
        report.cacheSha256 = await sha256(compiled.cache);
      }
      const reference = build.deko3d_glsl_sha256 === report.glslSha256 &&
                        (!compile || build.deko3d_shaders_sha256 === report.cacheSha256);
      log(`Shaders done in ${seconds()} s: ${report.shaders} shaders` + (compile ? `, ${report.variants} variants` : ', left for the Switch to compile') +
          (build.deko3d_glsl_sha256 ? (reference ? ', the same as the release\'s reference build' : ' (not the reference build\'s)') : ''));
    }

    // the zip
    const lz4 = patterns(game.lz4), skip = patterns(game.skip);
    const game_ = updateOnly ? [] : files.filter((f) => !matches(skip, f.path));
    if (updateOnly) { dlc = []; updateFiles.length = 0; }  // after the shaders, which read them
    const toPack = game_.filter((f) => matches(lz4, f.path));
    let lz4Pool = null;
    if (toPack.length) {
      lz4Pool = await tools.startLz4(tools.cores);
      running.push(lz4Pool);
      const v = lz4Pool.version;
      log(`LZ4 ${Math.floor(v / 10000)}.${Math.floor(v / 100) % 100}.${v % 100} on ${tools.cores} threads for ${toPack.length} file${toPack.length === 1 ? '' : 's'}.`);
    }
    const totalIn = nro.length + extras.reduce((n, f) => n + f.bytes.length, 0) + made.reduce((n, [, b]) => n + b.length, 0) +
                    game_.reduce((n, f) => n + f.size, 0) + dlc.reduce((n, f) => n + f.size, 0) +
                    updateFiles.reduce((n, u) => n + u.file.size, 0);
    let doneIn = 0;
    const zipStep = step('zip');
    const counted = (n) => { doneIn += n; zipStep(doneIn / totalIn); };
    start(totalIn - toPack.reduce((n, f) => n + f.size, 0) * 0.4);  // a guess: packing saves 20-65 %
    const zip = new ZipWriter(sink);
    // the update package: its files loose, no folders (the user: "just the .zip with the .nro and the .toml"); the
    // player copies them into switch/<package>/
    const dir = updateOnly ? '' : `${root}/`;
    await zip.addBytes(`${dir}${game.nro}`, nro); counted(nro.length);
    for (const f of extras) { await zip.addBytes(`${dir}${f.path}`, f.bytes); counted(f.bytes.length); }
    for (const [name, bytes] of made) { await zip.addBytes(`${dir}${name}`, bytes); counted(bytes.length); }
    if (settings && game.settings) {  // both packages (the user: the update carries it too, as NFSMW-NX's)
      await zip.addBytes(`${dir}${game.settings.file}`, settingsFile(nro, game.settings, settings));
      log(`${game.settings.file}: ${Object.entries(settings).map(([k, v]) => `${k} = ${v}`).join(', ')}.`);
    }
    let packedIn = 0, packedOut = 0;
    for (const f of game_) {
      if (lz4Pool && matches(lz4, f.path)) {
        const t0 = performance.now();
        log(`Packing ${f.path} (${(f.size / 1048576).toFixed(0)} MB)...`);
        const size = await zip.addStream(`${root}/game/${f.path}${SUFFIX}`,
                                         pack(f, lz4Pool.run, { inFlight: tools.cores * 4, onRaw: counted }));
        packedIn += f.size;
        packedOut += size;
        const s = (performance.now() - t0) / 1000;
        log(`  ${f.path}${SUFFIX}: ${(size / 1048576).toFixed(0)} MB (${(size / f.size * 100).toFixed(1)} %), ${s.toFixed(0)} s`);
      } else {
        await zip.addFile(`${root}/game/${f.path}`, f.size, chunks(f), (c) => counted(c.length));
      }
    }
    for (const u of updateFiles) await zip.addFile(`${root}/${u.to}`, u.file.size, chunks(u.file), (c) => counted(c.length));
    if (updateFiles.length) log(`${game.update?.title || 'The title update'}: ${updateFiles.length} files.`);
    for (const f of dlc) await zip.addFile(`${root}/dlc/${f.path}`, f.size, chunks(f), (c) => counted(c.length));
    report.size = await zip.finish();
    stopAll();
    if (packedIn) {
      log(`Packed ${(packedIn / 1048576).toFixed(0)} MB to ${(packedOut / 1048576).toFixed(0)} MB: ` +
          `${((packedIn - packedOut) / 1048576).toFixed(0)} MB smaller on the SD card.`);
    }
    Object.assign(report, { build: build.edition, packedIn, packedOut, seconds: seconds() });
    return report;
  } catch (error) {
    stopAll();
    throw error;
  }
}
