// gears-nx-installer: the page. The player chooses their Xbox 360 disc (an image, lib/xiso.js, or the folder it was
// extracted to) and title update 5 (game.json "update"); worker.js makes the Switch package from them (the shaders,
// lib/install.js) and sw.js serves it as a download: the whole package (gears-nx.zip) or only the update
// (gears-nx-update.zip: the program, its shaders and the release files, without the game's files).
// The logic is renut_nx_ultimate_installer's app.js (rr6-nx-installer's, kameo-nx-installer's, blur-nx-installer's;
// ChanseyIsTheBest; nfsmw-nx-installer's download flow, StevensND; GPL-3.0); the side menu, the pages and the
// languages follow lm-nx-installer (StevensND).
import { listXiso } from './lib/xiso.js';
import { checkGameFiles, describeProblems, optionalPaths } from './lib/game_check.js';
import { checkUpdate, updateFromPackage } from './lib/update.js';
import { FLAGS } from './ui/flags.js?v=1';
import { LANGUAGES, formatSize, getLanguage, preferredLanguage, setLanguage, t } from './ui/i18n.js?v=1';

const $ = (id) => document.getElementById(id);
const folderInput = $('folder'), isoInput = $('iso');
const updateInput = $('update'), updateFolderInput = $('update-folder');
const create = $('create'), createUpdate = $('create-update');
const work = $('work'), what = $('what'), fill = $('fill'), percent = $('percent'), logBox = $('log');
const languages = $('languages');
const menu = $('menu'), menuButton = $('menuButton'), menuClose = $('menuClose'), menuBackdrop = $('menuBackdrop');
const LANGUAGE_KEY = 'timeshift-nx.language';

// no-cache (blur-nx-installer, 2026-11-19): the browser asks the server whether its copy is current
const manifest = fetch('./release/manifest.json', { cache: 'no-cache' }).then((r) => r.json());
const game = fetch('./game.json', { cache: 'no-cache' }).then((r) => r.json());
manifest.catch(() => {});
let entries = null;  // the game's files: [{ path, size, file, offset (in a disc image) }]
let update = null;  // the title update's files: [{ path, size, file }]
let needsUpdate = true;
let busy = false;
let downloadFrame = null;

// ---- the side menu (lm-nx-installer): the three-line button opens it; the cross, the backdrop, Escape or a link close it
function setMenuOpen(open) {
  document.body.classList.toggle('menu-open', open);
  menuButton.setAttribute('aria-expanded', String(open));
  if (open) menuClose.focus();
  else if (menu.contains(document.activeElement)) menuButton.focus();
}
menuButton.addEventListener('click', () => setMenuOpen(true));
menuClose.addEventListener('click', () => setMenuOpen(false));
menuBackdrop.addEventListener('click', () => setMenuOpen(false));
menu.addEventListener('click', (event) => { if (event.target.closest('a')) setMenuOpen(false); });
document.addEventListener('keydown', (event) => {
  if (event.key === 'Escape' && document.body.classList.contains('menu-open')) setMenuOpen(false);
});
// the button sits at the left edge of the steps, not of the window (on narrow screens, 12px from the edge)
function placeMenuButton() {
  const shown = document.querySelector('main > section:not([hidden])');
  if (shown) menuButton.style.left = Math.max(12, Math.round(shown.getBoundingClientRect().left)) + 'px';
}
window.addEventListener('resize', placeMenuButton);
window.addEventListener('load', placeMenuButton);
new ResizeObserver(placeMenuButton).observe(document.querySelector('main'));

// ---- the menu's pages take the place of the three steps; a step's address brings them back
const steps = [...document.querySelectorAll('main > section[id^="step"]')];
const pages = [...document.querySelectorAll('main > section.page')];
function showPage() {
  const hash = location.hash;
  const page = pages.find((p) => hash === `#${p.id}`);
  if (!page && hash !== '' && !hash.startsWith('#step')) return;
  for (const p of pages) p.hidden = p !== page;
  for (const step of steps) step.hidden = Boolean(page);
  const current = page ? `#${page.id}` : '#step1';
  for (const a of menu.querySelectorAll('a[href^="#"]')) {
    if (a.getAttribute('href') === current) a.setAttribute('aria-current', 'page');
    else a.removeAttribute('aria-current');
  }
  placeMenuButton();
  if (page) window.scrollTo(0, 0);
  else if (hash.startsWith('#step')) document.querySelector(hash)?.scrollIntoView();
}
window.addEventListener('hashchange', showPage);
for (const button of document.querySelectorAll('.back-to-steps')) {
  button.addEventListener('click', () => { location.hash = '#step1'; });
}
showPage();

// ---- the ash falling and the embers rising behind the page (none for people who ask for less motion)
function startParticles() {
  if (window.matchMedia('(prefers-reduced-motion: reduce)').matches) return;
  const box = $('particles');
  const narrow = window.innerWidth < 700;
  const make = (cls, n, size, duration) => {
    for (let i = 0; i < n; i++) {
      const p = document.createElement('span');
      p.className = cls;
      const s = size[0] + Math.random() * (size[1] - size[0]);
      p.style.width = p.style.height = `${s.toFixed(1)}px`;
      p.style.left = `${(Math.random() * 100).toFixed(2)}%`;
      p.style.setProperty('--sway', `${Math.round(Math.random() * 120 - 60)}px`);
      const d = duration[0] + Math.random() * (duration[1] - duration[0]);
      p.style.animationDuration = `${d.toFixed(1)}s`;
      p.style.animationDelay = `${(-Math.random() * d).toFixed(1)}s`;
      if (cls === 'ash') p.style.opacity = (0.25 + Math.random() * 0.5).toFixed(2);
      box.appendChild(p);
    }
  };
  make('ash', narrow ? 22 : 48, [1.5, 4], [14, 30]);
  make('ember', narrow ? 8 : 18, [1.5, 3], [7, 15]);
}
startParticles();

// ---- the log and the bar
function log(text, error = false) {
  const line = document.createElement('div');
  line.textContent = text;
  if (error) line.className = 'error';
  logBox.appendChild(line);
  logBox.scrollTop = logBox.scrollHeight;
}

function showWork(text, fraction = null) {
  work.hidden = false;
  what.textContent = text;
  if (fraction !== null) {
    fill.style.width = `${Math.min(1, fraction) * 100}%`;
    percent.textContent = `${Math.floor(Math.min(1, fraction) * 100)} %`;
  }
}

async function sha256(blob) {
  const d = new Uint8Array(await crypto.subtle.digest('SHA-256', await blob.arrayBuffer()));
  return Array.from(d, (b) => b.toString(16).padStart(2, '0')).join('');
}

// ---- the two rows of step 1: what each shows is kept as a text key, so it can be drawn again in another language.
// A text from lib/ (the files missing, an update that is not the right one) is kept as it is: { raw }.
const rows = { game: { state: '', key: 'gameNotChosen' }, update: { state: '', key: 'updateNotChosen' } };
const rowIds = { game: 'game-row', update: 'update-row' };

function showRow(slot, state, key, params = {}, chosen = '') {
  rows[slot] = { state, key, params, chosen, hashes: [] };
  renderRow(slot);
}

// 2026-12-02 (the user: "when the files are chosen, show the SHAs"): under a row, the SHA-256 of what was chosen:
// [{ label (a text key), hash, percent (while it is being made), check ('good' | 'bad': against the right one) }]
function showHashes(slot, hashes) {
  rows[slot].hashes = hashes;
  renderRow(slot);
}

function renderHashes(row, hashes) {
  let box = row.querySelector('.hashes');
  if (!hashes?.length) {
    box?.remove();
    return;
  }
  if (!box) {
    box = document.createElement('div');
    box.className = 'hashes';
    row.querySelector('.info').appendChild(box);
  }
  box.innerHTML = hashes.map(({ label, hash, percent, check, offer }) => {
    const value = hash ? `<code class="hash">${hash}</code>`
      : offer ? `<button type="button" class="sha-make">${t('shaMake')}</button>` : t('shaWorking', { percent: percent ?? 0 });
    const verdict = check ? ` <span class="${check}">${t(check === 'good' ? 'shaRight' : 'shaOther')}</span>` : '';
    return `<div>${t(label)}: ${value}${verdict}</div>`;
  }).join('');
}

// the disc image's own SHA-256, off the page's thread (hash_worker.js): it reads the whole image. On a phone (a touch
// screen) only when asked: reading several GB from its storage held up the title update's own reading (the user: "on a
// phone ... the title update never finishes loading"). Making the package stops it, so the image is not read twice.
const PHONE = matchMedia('(pointer: coarse)').matches;
let isoHashing = null;
let isoPending = null;  // { file, expected, xexHash } until its SHA-256 is made

function offerIsoHash() {
  if (isoPending) showHashes('game', [{ label: 'shaXex', hash: isoPending.xexHash }, { label: 'shaIso', offer: true }]);
}

function stopIsoHash() {
  if (!isoHashing) return;
  isoHashing.terminate();
  isoHashing = null;
  offerIsoHash();
}

// iPhones and iPads cannot choose a folder (their browsers take one file at a time): no "Extracted folder" there
if (/iPad|iPhone|iPod/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1)) {
  for (const id of ['folder', 'update-folder']) document.querySelector(`label[for="${id}"]`).hidden = true;
}

// the row's "work it out" button (a phone's, or after a stop): the image's SHA-256 now
$('game-row').addEventListener('click', (event) => {
  if (!event.target.closest('button.sha-make') || !isoPending || busy) return;
  hashIso(isoPending.file, isoPending.expected, isoPending.xexHash);
});

function hashIso(file, expected, xexHash) {
  isoHashing?.terminate();
  isoPending = { file, expected, xexHash };
  const worker = new Worker('./hash_worker.js', { type: 'module' });
  isoHashing = worker;
  const show = (iso) => showHashes('game', [{ label: 'shaXex', hash: xexHash }, { label: 'shaIso', ...iso }]);
  show({ percent: 0 });
  worker.onmessage = ({ data }) => {
    if (isoHashing !== worker) return;
    if (data.progress !== undefined) {
      show({ percent: Math.floor(data.progress * 100) });
    } else {
      worker.terminate();
      isoHashing = null;
      if (data.hash) {
        isoPending = null;
        show({ hash: data.hash, check: expected ? (data.hash === expected ? 'good' : 'bad') : undefined });
      } else {
        offerIsoHash();  // it could not be read to the end: the player can try again
      }
    }
  };
  worker.postMessage({ file });
}

function renderRow(slot) {
  const { state, key, params, chosen } = rows[slot];
  const row = $(rowIds[slot]);
  row.className = `disc ${state}`;
  row.querySelector('.mark').textContent = state === 'good' ? '✓' : state === 'bad' ? '!' : slot === 'game' ? '1' : '2';
  const box = row.querySelector('.state');
  renderHashes(row, rows[slot].hashes);
  if (!state && !chosen) {
    box.innerHTML = t(key);  // our own texts, with <code>
    return;
  }
  // with a file chosen, its name and the result go in as plain text
  const text = key === 'raw' ? params.raw : t(key, params);
  box.textContent = chosen ? `${chosen} · ${text}` : text;
}

function setButtons() {
  const ready = !busy && entries && (!needsUpdate || update);
  create.disabled = !ready;
  createUpdate.disabled = !ready;
}

game.then((g) => {
  needsUpdate = !!g.update;
  if ($('update-row')) $('update-row').hidden = !g.update;
  setButtons();
}, () => {});

// ---- the game: a disc image or an extracted folder
async function choose(list, name) {
  entries = null;
  setButtons();
  isoHashing?.terminate();  // another game chosen: the last image's SHA-256 is not wanted any more
  isoHashing = null;
  isoPending = null;
  const g = await game;
  const total = list.reduce((n, e) => n + e.size, 0);
  const chosen = t('filesChosen', { what: name, count: list.length, size: formatSize(total) });
  const xex = list.find((e) => e.path.toLowerCase() === 'default.xex');
  if (!xex) return showRow('game', 'bad', 'noXex', {}, chosen);
  showRow('game', '', 'checkingXex', {}, chosen);
  const blob = xex.offset === undefined ? xex.file : xex.file.slice(xex.offset, xex.offset + xex.size);
  const hash = await sha256(blob);
  const build = (await manifest).builds.find((b) => b.xex_sha256 === hash);
  if (!build) return showRow('game', 'bad', 'unsupportedXex', { hash }, chosen);
  // every file of the copy the release was made from (lib/game_check.js), with what is missing named
  const problems = describeProblems(checkGameFiles(list, build.game_files, optionalPaths(g)));
  if (problems) return showRow('game', 'bad', 'raw', { raw: problems }, chosen);
  const missing = (g.needs || []).filter((p) => !list.some((e) => new RegExp(`^(?:${p})$`, 'i').test(e.path)));
  if (missing.length) {
    return showRow('game', 'bad', 'missingFiles', { list: missing.map((p) => p.replace(/\\/g, '')).join(', ') }, chosen);
  }
  showRow('game', 'good', 'gameSupported', { edition: build.edition }, chosen);
  // the SHA-256s: default.xex's (just made), and a disc image's own, made in the background (on a phone, when asked)
  if (xex.offset !== undefined) {
    isoPending = { file: xex.file, expected: g.iso_sha256, xexHash: hash };
    if (PHONE) offerIsoHash();
    else hashIso(xex.file, g.iso_sha256, hash);
  } else {
    showHashes('game', [{ label: 'shaXex', hash }]);
  }
  entries = list;
  setButtons();
}

folderInput.addEventListener('change', async (event) => {
  const files = [...event.target.files];
  event.target.value = '';
  if (!files.length || busy) return;
  // the paths inside the chosen folder (its own name dropped)
  await choose(files.map((file) => ({ path: file.webkitRelativePath.split('/').slice(1).join('/'), size: file.size, file })),
               files[0].webkitRelativePath.split('/')[0]);
});

isoInput.addEventListener('change', async (event) => {
  const [file] = event.target.files;
  event.target.value = '';
  if (!file || busy) return;
  const read = async (offset, length) => new Uint8Array(await file.slice(offset, offset + length).arrayBuffer());
  try {
    const files = await listXiso(read, file.size);
    if (!files) {
      entries = null;
      setButtons();
      showRow('game', 'bad', 'notIso', { name: file.name });
      return;
    }
    await choose(files.map((f) => ({ path: f.path, size: f.size, file, offset: f.offset })), file.name);
  } catch (error) {
    showRow('game', 'bad', 'raw', { raw: error.message }, file.name);
  }
});

// ---- title update 5: the Xbox 360 package (lib/stfs.js reads it here) or the folder it was extracted to
const readerOf = (file) => async (offset, length) => new Uint8Array(await file.slice(offset, offset + length).arrayBuffer());
const readable = (list) => list.map((e) => ({ ...e, read: readerOf(e.file) }));

// the files of a package, as Blobs the worker can take; null when the file is not an Xbox 360 package
async function packageFiles(file) {
  const pkg = await updateFromPackage(readerOf(file), file.size);
  if (!pkg) return null;
  const out = [];
  for (const f of pkg.files) out.push({ path: f.path, size: f.size, file: new Blob([await f.read(0, f.size)]) });
  return out;
}

async function chooseUpdate(list, name) {
  update = null;
  setButtons();
  const g = await game;
  const total = list.reduce((n, e) => n + e.size, 0);
  const chosen = t('filesChosen', { what: name, count: list.length, size: formatSize(total) });
  showRow('update', '', 'checkingUpdate', {}, chosen);
  let problem = 'noUpdateRelease';
  for (const b of (await manifest).builds.filter((x) => x.update)) {
    problem = await checkUpdate(b, readable(list), g.update?.title || 'the title update');
    if (!problem) break;
  }
  if (problem) {
    showRow('update', 'bad', problem === 'noUpdateRelease' ? problem : 'raw', { raw: problem }, chosen);
    return;
  }
  showRow('update', 'good', 'updateSupported', {}, chosen);
  const xexp = list.find((e) => e.path.replace(/\\/g, '/').toLowerCase() === 'default.xexp');
  if (xexp) showHashes('update', [{ label: 'shaXexp', hash: await sha256(xexp.file), check: 'good' }]);
  update = list;
  setButtons();
}

updateInput.addEventListener('change', async (event) => {
  const [file] = event.target.files;
  event.target.value = '';
  if (!file || busy) return;
  try {
    const files = await packageFiles(file);
    if (!files) return showRow('update', 'bad', 'notPackage', { name: file.name }, file.name);
    await chooseUpdate(files, file.name);
  } catch (error) {
    showRow('update', 'bad', 'raw', { raw: error.message }, file.name);
  }
});

updateFolderInput.addEventListener('change', async (event) => {
  const files = [...event.target.files];
  event.target.value = '';
  if (!files.length || busy) return;
  const top = files[0].webkitRelativePath.split('/')[0];
  try {
    // an extracted update: its files from the folder that holds default.xexp (the chosen one or one inside it)
    const xexp = files.find((f) => /(^|\/)default\.xexp$/i.test(f.webkitRelativePath));
    if (xexp) {
      const base = xexp.webkitRelativePath.slice(0, -'default.xexp'.length);
      const inside = files.filter((f) => f.webkitRelativePath.startsWith(base));
      await chooseUpdate(inside.map((file) => ({ path: file.webkitRelativePath.slice(base.length), size: file.size, file })), top);
      return;
    }
    // a folder with the package in it (as the console keeps it): the first package of the folder that is the update
    for (const f of files.filter((x) => x.size >= 0x1000).slice(0, 64)) {
      const inside = await packageFiles(f);
      if (inside && inside.some((x) => x.path.toLowerCase() === 'default.xexp')) {
        await chooseUpdate(inside, `${top}: ${f.name}`);
        return;
      }
    }
    showRow('update', 'bad', 'noXexp', {}, top);
  } catch (error) {
    showRow('update', 'bad', 'raw', { raw: error.message }, top);
  }
});

// ---- the download: sw.js serves the zip as a normal browser download, streamed while it is being made
async function downloadHelper() {
  if (!('serviceWorker' in navigator)) throw new Error('noStreaming');
  await navigator.serviceWorker.register('./sw.js', { updateViaCache: 'none' });
  const registration = await navigator.serviceWorker.ready;
  if (!navigator.serviceWorker.controller) {
    const claimed = new Promise((resolve) => navigator.serviceWorker.addEventListener('controllerchange', resolve, { once: true }));
    registration.active.postMessage({ type: 'claim' });
    await claimed;
  }
  return navigator.serviceWorker.controller;
}
const helper = downloadHelper();
helper.catch(() => {});

// full: gears-nx.zip; otherwise gears-nx-update.zip (lib/install.js "updateOnly")
async function makePackage(full) {
  if (busy || !entries || (needsUpdate && !update)) return;
  let controller;
  try {
    controller = await helper;
  } catch (error) {
    log(t('error', { message: error.message === 'noStreaming' ? t('noStreaming') : error.message }), true);
    return;
  }
  const g = await game;
  const zipName = full ? `${g.package}.zip` : `${g.package}-update.zip`;
  busy = true;
  setButtons();
  stopIsoHash();  // the package reads the image now: its SHA-256 can be made again afterwards
  logBox.textContent = '';
  showWork(t('preparing'), 0);
  const channel = new MessageChannel();
  const keepAlive = setInterval(() => controller.postMessage({ type: 'ping' }), 10000);
  const worker = new Worker('./worker.js', { type: 'module' });
  const finish = () => {
    clearInterval(keepAlive);
    worker.terminate();
    busy = false;
    setButtons();
  };
  worker.onmessage = async ({ data }) => {
    if (data.type === 'log') {
      log(data.text);
    } else if (data.type === 'progress') {
      showWork(t('working', { name: zipName }), data.fraction);
    } else if (data.type === 'start') {
      const id = `${Date.now()}-${Math.random().toString(36).slice(2)}`;
      const ack = new MessageChannel();
      const registered = new Promise((resolve) => (ack.port1.onmessage = resolve));
      controller.postMessage({ type: 'download', id, filename: zipName, size: null }, [channel.port2, ack.port2]);
      await registered;
      // a hidden frame opens the download: its request is a navigation, which always reaches the service worker
      downloadFrame?.remove();
      downloadFrame = document.createElement('iframe');
      downloadFrame.hidden = true;
      downloadFrame.src = `./download/${id}/${zipName}`;
      document.body.appendChild(downloadFrame);
      log(t('downloadStarted', { name: zipName, size: formatSize(data.estimate) }));
    } else if (data.type === 'done') {
      showWork(t('ready', { name: zipName }), 1);
      log(t('finished', { seconds: data.seconds, name: zipName, size: formatSize(data.size) }));
      finish();
    } else if (data.type === 'error') {
      what.textContent = t('failed');
      log(t('error', { message: data.message }), true);
      finish();
    }
  };
  worker.onerror = (event) => {
    what.textContent = t('failed');
    log(t('error', { message: event.message }), true);
    finish();
  };
  const settings = {};
  worker.postMessage({ entries, dlc: [], update: update || [], compile: true, updateOnly: !full, settings,
                       port: channel.port1 }, [channel.port1]);
}

create.addEventListener('click', () => makePackage(true));
createUpdate.addEventListener('click', () => makePackage(false));

// ---- the languages: one flag each; the saved choice, else the browser's language, else English
function applyLanguage(code) {
  setLanguage(code);
  document.documentElement.lang = getLanguage();
  for (const el of document.querySelectorAll('[data-i18n]')) el.textContent = t(el.dataset.i18n);
  for (const el of document.querySelectorAll('[data-i18n-html]')) el.innerHTML = t(el.dataset.i18nHtml);
  for (const el of document.querySelectorAll('[data-i18n-alt]')) el.alt = t(el.dataset.i18nAlt);
  languages.setAttribute('aria-label', t('languageBar'));
  menuButton.setAttribute('aria-label', t('menuOpen'));
  menuClose.setAttribute('aria-label', t('menuClose'));
  menu.setAttribute('aria-label', t('menuTitle'));
  for (const button of languages.querySelectorAll('button')) {
    button.setAttribute('aria-pressed', String(button.dataset.lang === getLanguage()));
  }
  renderRow('game');
}

for (const { code, name, flag } of LANGUAGES) {
  const button = document.createElement('button');
  button.type = 'button';
  button.dataset.lang = code;
  button.title = name;
  button.setAttribute('aria-label', name);
  button.setAttribute('lang', code);
  button.innerHTML = FLAGS[flag];
  button.addEventListener('click', () => {
    applyLanguage(code);
    try {
      localStorage.setItem(LANGUAGE_KEY, code);
    } catch {
      // private windows and blocked storage: the choice just lasts for this visit
    }
  });
  languages.appendChild(button);
}
let saved = null;
try {
  saved = localStorage.getItem(LANGUAGE_KEY);
} catch {
  saved = null;
}
applyLanguage(preferredLanguage(saved));
setButtons();
