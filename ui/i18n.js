// TimeShift-NX web installer strings (English & Russian).

export const LANGUAGES = [
  { code: 'en', name: 'English', flag: 'uk' },
  { code: 'ru', name: 'Русский', flag: 'russia' },
];

const link = (url, text) => `<a href="${url}" target="_blank" rel="noopener">${text}</a>`;
const REPO = 'https://github.com/Vasin228/timeshift-nx';
const ISSUES = `${REPO}/issues`;
const BASE = 'https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base';
const GEARS_WEB = 'https://github.com/StevensND/Gears-NX';
const RENUT = 'https://github.com/masterspike52/reNut';
const SPHAIRA = link('https://github.com/NaGaa95/sphaira/releases', 'Sphaira');
const XEX_SHA = '<code class="hash">0eb9b13de4b44b14f89907b91973209112bca8f229cf7b55e26cc5daa0841050</code>';
const DK = link('https://github.com/devkitPro/deko3d', 'Deko3D');
const RX = '<strong>ReXGlue</strong>';
const B = link(BASE, 'renut_nx_ultimate_base');
const RN = link(RENUT, 'reNut');

const TEXTS = {
  en: {
    menuTitle: 'Menu',
    menuOpen: 'Open menu',
    menuClose: 'Close menu',
    menuInstaller: 'Installer',
    menuHelp: 'Help',
    menuAbout: 'About',
    menuDisclaimer: 'Disclaimer',
    menuCredits: 'Credits',
    navHowto: 'How to use',
    navRequirements: 'Requirements',
    navControls: 'Controls & Menu',
    navFaq: 'FAQ',
    navTrouble: 'Troubleshooting',
    navReport: 'Report a bug',
    navNews: 'Release Notes',
    helpButton: 'Help',
    languageBar: 'Language',
    backToSteps: 'Back to installer',
    lead:
      'Builds the <strong>Nintendo Switch</strong> package of <strong>TimeShift</strong> directly from your own ' +
      '<strong>Xbox 360</strong> copy. <span class="line">Everything runs locally in <strong>this browser</strong>: nothing is uploaded.</span><br>' +
      `Native port by <strong>Vasin228</strong> on ${RX}, ${RN} shader recompilation, and ${DK}.`,
    step1: '1. Choose your game files',
    gameName: 'TimeShift · Xbox 360 disc',
    chooseIso: 'Disc image (.iso)',
    chooseFolder: 'Extracted folder',
    gameNotChosen: 'Not chosen yet. Select your TimeShift Xbox 360 <code>.iso</code> or extracted folder (with <code>default.xex</code> and <code>paks360/</code>).',
    ownCopy:
      '<span class="own"><strong>Important:</strong> use your own legal Xbox 360 dump of TimeShift. No copyrighted files are hosted here.</span>' +
      `<span class="shas"><span class="sha">Supported <code>default.xex</code> SHA-256: ${XEX_SHA}</span></span>`,
    step2: '2. Create the package',
    step2First: 'For a fresh installation on your Switch SD card:',
    create: 'Create timeshift.zip',
    step2Update: 'If <code>switch/timeshift/game/</code> is already on your SD card and you only need the updated NRO, config, and compiled shaders:',
    createUpdate: 'Create timeshift-update.zip',
    step2Needs: 'Both options compile all 15,959 game shaders and 29,157 Switch GPU variants right in your browser (takes ~20–30 minutes depending on CPU cores).',
    step3: '3. Copy to your Switch',
    step3Extract:
      'Extract <code>timeshift.zip</code> to the <strong>root of your SD card</strong> (creates <code>sdmc:/switch/timeshift/</code> with <code>timeshift.nro</code>, <code>deko3d_glsl.bin</code>, <code>deko3d_shaders.bin</code>, <code>timeshift.toml</code>, and <code>game/</code>).',
    step3Start:
      `Launch via <strong>Title Override</strong> (hold <strong>R</strong> while opening any title from HOME to enter hbmenu in 39-bit applet-free mode) or install a forwarder in ${SPHAIRA} with <strong>39-bit Address Space</strong>.`,
    step3Shaders: 'All 29,157 DKSH shader variants are precompiled during packaging — the Switch loads cleanly without runtime shader compile freezes.',
    filesChosen: '{what}: {count} files, {size}',
    checkingXex: 'Checking default.xex...',
    noXex: 'No default.xex found: select the extracted TimeShift folder or Xbox 360 .iso image.',
    unsupportedXex: 'This default.xex revision is not supported by build p310-notel. Its SHA-256: {hash}',
    missingFiles: 'Missing required files ({list}): please select the complete game dump.',
    gameSupported: 'TimeShift ({edition}), verified.',
    notIso: '{name} is not a recognized Xbox 360 ISO image.',
    shaXex: 'default.xex SHA-256',
    shaIso: '.iso SHA-256',
    shaWorking: 'hashing… {percent} %',
    shaRight: '✓ verified',
    shaOther: 'custom/different dump hash (still valid because default.xex matches)',
    shaMake: 'calculate',
    noStreaming: 'Streaming downloads require Service Workers. Use a modern desktop Chrome, Edge, or Firefox.',
    preparing: 'Preparing tools...',
    working: 'Building {name}...',
    downloadStarted: 'Download started: {name} (approx. {size}). Keep this tab open until completion.',
    ready: '{name} complete.',
    finished: 'Done in {seconds} s — {name} ({size}).',
    failed: 'Build failed.',
    error: 'Error: {message}',
    sourceCode: 'GitHub Repository (Vasin228/timeshift-nx)',
    signature: 'TimeShift NX · Vasin228',
    legal:
      'TimeShift is a trademark of Activision Publishing, Inc. Xbox 360 is a trademark of Microsoft Corporation. Nintendo Switch is a trademark of Nintendo. ' +
      'TimeShift NX is an unofficial community static recompilation project with no affiliation to Saber Interactive, Activision, Microsoft, or Nintendo. ' +
      'No game assets or shaders are hosted or distributed; your files stay entirely on your device.',
    pageHowto:
      '<h3>Before you start</h3><ul><li>Dump your own Xbox 360 copy of TimeShift as an <code>.iso</code> or extracted folder containing <code>default.xex</code> and <code>paks360/</code>.</li>' +
      '<li>Use a modern desktop browser (Chrome, Edge, or Firefox). Multi-threaded WASM compilation uses your CPU cores to build the shader cache locally.</li></ul>' +
      '<h3>Steps</h3><ol><li>Select your <code>.iso</code> or extracted folder in Step 1. Once verified, the row turns green.</li>' +
      '<li>Click <strong>Create timeshift.zip</strong> (first install) or <strong>Create timeshift-update.zip</strong> (only NRO + shaders + <code>timeshift.toml</code>). Keep the tab open while the streamed download finishes.</li>' +
      '<li>Extract to your SD card root (<code>sdmc:/switch/timeshift/</code>) and launch via Title Override (hold R on a game) or a 39-bit forwarder.</li></ol>',
    pageRequirements:
      '<h3>Requirements</h3><ul><li>Nintendo Switch running custom firmware (Atmosphère).</li><li>Your own Xbox 360 TimeShift dump (<code>default.xex</code> SHA-256 <code>0eb9b13de4...050</code>).</li>' +
      '<li>~4.2 GB free SD card space and ~4.2 GB temporary browser download space.</li><li>Launch via <strong>Title Override</strong> or a <strong>39-bit Address Space</strong> forwarder (full RAM required, do not run in album applet mode).</li></ul>',
    pageControls:
      '<h3>In-Game Graphics, Gyro &amp; Achievements Menu</h3>' +
      '<p>Hold <strong>+</strong> for ~0.5 seconds at any time to open the <strong>RENUT GRAPHICS MENU</strong> (quick tap still pauses normally).</p>' +
      '<ul><li><strong>Default Tuning (<code>timeshift.toml</code>):</strong> <code>540p</code> internal resolution, <code>FSR 1 Med</code> + <code>FXAA</code>, <code>60 FPS</code> cap, <code>RS</code> SixAxis gyro aim, Nintendo Switch button layout (<code>switch_nintendo_layout = true</code>).</li>' +
      '<li><strong>RS Gyro Aim:</strong> Clicking the Right Stick toggles gyro aiming (syncs with ADS zoom) and automatically cancels on <code>X</code> (reload), <code>Y</code> (weapon swap), or exiting ADS zoom.</li>' +
      '<li><strong>Achievements &amp; PortZone:</strong> Unlocks show native popup toasts and save to <code>user/achievements/565507DA.toml</code>, with automatic <code>names.toml</code> + PNG icon export for PortZone.</li></ul>',
    pageFaq:
      '<h3>Why do I need my own Xbox 360 copy?</h3><p>This installer contains zero copyrighted game code, textures, or precompiled shaders. Everything is extracted from your own dump inside your browser.</p>' +
      '<h3>Are any files uploaded?</h3><p>Never. All WASM tools (<code>renut_hlsl</code>, DXC, SPIRV-Cross, Pyodide, <code>uam</code>) execute 100% client-side.</p>' +
      '<h3>How do I update an existing SD install?</h3><p>Click <strong>Create timeshift-update.zip</strong> and extract it over <code>sdmc:/switch/timeshift/</code> so you do not have to re-copy the 3.9 GB <code>game/</code> folder.</p>',
    pageTrouble:
      '<h3>Unsupported default.xex</h3><p>Build <code>p310-notel</code> targets the standard Xbox 360 disc revision (<code>0eb9b13de4...050</code>).</p>' +
      '<h3>Missing shader containers or crash on boot</h3><p>Always launch via <strong>Title Override</strong> (hold R on a retail title) or a 39-bit forwarder — applet mode does not have enough RAM. Ensure <code>deko3d_glsl.bin</code> and <code>deko3d_shaders.bin</code> sit directly inside <code>sdmc:/switch/timeshift/</code> next to <code>timeshift.nro</code>.</p>',
    pageReport:
      `<p>Found an issue in TimeShift NX or the web installer? Report it on ${link(ISSUES, 'GitHub Issues')} with your build tag (<code>p310-notel</code>), docked/handheld mode, and steps to reproduce.</p>`,
    pageNews:
      '<h3>p310-notel</h3><ul><li>Added Web Installer support (browser WASM shader + DKSH cache builder).</li>' +
      '<li>Fixed <code>RS</code> gyro aim auto-cancel on <code>X</code> (reload), <code>Y</code> (weapon switch), and camera ADS zoom exit.</li>' +
      '<li>Defaulted handheld tuning: <code>540p</code> + <code>FSR 1 Med</code> + <code>FXAA</code> + <code>60 FPS</code>.</li>' +
      '<li>Full Xbox 360 achievement unlock overlay + PortZone <code>names.toml</code> &amp; PNG icon export.</li>' +
      '<li>Bounded guest memory pool (16 MiB) and tuned 256 MiB texture reserve to eliminate long-session OOM and eviction hitches.</li></ul>',
    pageDisclaimer:
      `<ul><li><strong>TimeShift NX</strong> is a free, open-source community port created by <strong>Vasin228</strong> built on ${RX}, ${RN}, and ${DK}.</li>` +
      '<li>No copyrighted game assets or proprietary binaries are distributed here — supply your own legal Xbox 360 dump.</li>' +
      `<li>Source code: ${link(REPO, 'github.com/Vasin228/timeshift-nx')}.</li></ul>`,
    crAuthor: '<strong>Vasin228</strong>: TimeShift NX Xbox 360 static recompilation port, Switch tuning, gyro, achievements, and web adaptation.',
    crWeb: `<strong>StevensND</strong> (${link(GEARS_WEB, 'Gears-NX')}) &amp; <strong>ChanseyIsTheBest</strong> (${B}): browser WASM shader-installer architecture.`,
    crRexglue: `${RX}: Xbox 360 static recompilation SDK.`,
    crRenut: `<strong>masterspike52</strong>: ${RN}, Xbox 360 D3D shader translator &amp; deko3d backend.`,
    crDevkit: `<strong>fincs</strong> &amp; ${link('https://devkitpro.org', 'devkitPro')}: deko3d, uam, libnx, and Switch toolchain.`,
    crLibs: '<strong>XenosRecomp</strong>, <strong>DirectXShaderCompiler</strong>, <strong>SPIRV-Cross</strong>, <strong>Pyodide</strong>, and <strong>libmspack</strong>: running in WebAssembly inside your browser.',
  },

  ru: {
    menuTitle: 'Меню',
    menuOpen: 'Открыть меню',
    menuClose: 'Закрыть меню',
    menuInstaller: 'Установщик',
    menuHelp: 'Справка',
    menuAbout: 'О проекте',
    menuDisclaimer: 'Отказ от ответственности',
    menuCredits: 'Благодарности',
    navHowto: 'Как пользоваться',
    navRequirements: 'Требования',
    navControls: 'Управление и меню',
    navFaq: 'Частые вопросы',
    navTrouble: 'Решение проблем',
    navReport: 'Сообщить об ошибке',
    navNews: 'Список изменений',
    helpButton: 'Помощь',
    languageBar: 'Язык',
    backToSteps: 'Назад к сборке',
    lead:
      'Собирает готовый пакет <strong>TimeShift</strong> для <strong>Nintendo Switch</strong> прямо из вашей копии для <strong>Xbox 360</strong>. ' +
      '<span class="line">Всё работает локально в <strong>этом браузере</strong> — файлы никуда не загружаются.</span><br>' +
      `Порт от <strong>Vasin228</strong> на базе ${RX}, компиляции шейдеров ${RN} и ${DK}.`,
    step1: '1. Выберите файлы игры',
    gameName: 'TimeShift · образ или папка Xbox 360',
    chooseIso: 'Образ диска (.iso)',
    chooseFolder: 'Распакованная папка',
    gameNotChosen: 'Не выбрано. Укажите <code>.iso</code> образ Xbox 360 или распакованную папку с игрой (внутри должны быть <code>default.xex</code> и <code>paks360/</code>).',
    ownCopy:
      '<span class="own"><strong>Важно:</strong> нужна ваша собственная копия игры для Xbox 360. Сайт не хранит и не раздаёт игровые ресурсы.</span>' +
      `<span class="shas"><span class="sha">Поддерживаемый <code>default.xex</code> SHA-256: ${XEX_SHA}</span></span>`,
    step2: '2. Сборка архива',
    step2First: 'Для полной установки с нуля на карту памяти Switch:',
    create: 'Собрать timeshift.zip',
    step2Update: 'Если папка <code>switch/timeshift/game/</code> уже есть на карте и нужно обновить только NRO, конфиг и шейдеры:',
    createUpdate: 'Собрать timeshift-update.zip',
    step2Needs: 'Оба варианта извлекают 15 959 шейдеров и компилируют 29 157 GPU-вариантов для Switch прямо в браузере (занимает ~20–30 минут в зависимости от процессора).',
    step3: '3. Скопируйте на Nintendo Switch',
    step3Extract:
      'Распакуйте <code>timeshift.zip</code> в <strong>корень SD-карты</strong> (создастся папка <code>sdmc:/switch/timeshift/</code> с <code>timeshift.nro</code>, <code>deko3d_glsl.bin</code>, <code>deko3d_shaders.bin</code>, <code>timeshift.toml</code> и <code>game/</code>).',
    step3Start:
      `Запускайте через <strong>Title Override</strong> (удерживайте <strong>R</strong> при запуске любой игры в меню Switch для входа в hbmenu с полной памятью) либо сделайте форвардер через ${SPHAIRA} с режимом <strong>39-bit Address Space</strong>.`,
    step3Shaders: 'Все 29 157 вариантов шейдеров DKSH заранее скомпилированы — игра не будет фризить при первой встрече новых эффектов.',
    filesChosen: '{what}: {count} файлов, {size}',
    checkingXex: 'Проверка default.xex...',
    noXex: 'Не найден default.xex: выберите папку с игрой или .iso образ Xbox 360.',
    unsupportedXex: 'Эта ревизия default.xex не поддерживается билдом p310-notel. SHA-256: {hash}',
    missingFiles: 'Не хватает обязательных файлов ({list}): выберите полный дамп игры.',
    gameSupported: 'TimeShift ({edition}), проверено.',
    notIso: '{name} — не распознан как Xbox 360 ISO.',
    shaXex: 'SHA-256 default.xex',
    shaIso: 'SHA-256 .iso',
    shaWorking: 'подсчёт… {percent} %',
    shaRight: '✓ совпадает',
    shaOther: 'хэш образа отличается (но default.xex верный — сборка пройдёт)',
    shaMake: 'посчитать',
    noStreaming: 'Потоковое скачивание требует Service Workers. Используйте актуальный Chrome, Edge или Firefox.',
    preparing: 'Подготовка WASM-модулей...',
    working: 'Собираем {name}...',
    downloadStarted: 'Загрузка началась: {name} (примерно {size}). Не закрывайте вкладку до окончания.',
    ready: '{name} готов.',
    finished: 'Готово за {seconds} с — {name} ({size}).',
    failed: 'Сборка завершилась с ошибкой.',
    error: 'Ошибка: {message}',
    sourceCode: 'Репозиторий GitHub (Vasin228/timeshift-nx)',
    signature: 'TimeShift NX · Vasin228',
    legal:
      'TimeShift — торговая марка Activision Publishing, Inc. Xbox 360 — торговая марка Microsoft Corporation. Nintendo Switch — торговая марка Nintendo. ' +
      'TimeShift NX — неофициальный некоммерческий порт энтузиастов, не связанный с Saber Interactive, Activision, Microsoft или Nintendo. ' +
      'Файлы игры читаются только локально на вашем ПК в браузере и никуда не передаются.',
    pageHowto:
      '<h3>Перед началом</h3><ul><li>Подготовьте свой дамп Xbox 360 версии TimeShift в виде <code>.iso</code> или распакованной папки с <code>default.xex</code> и <code>paks360/</code>.</li>' +
      '<li>Откройте страницу в актуальном Chrome, Edge или Firefox на ПК. Компиляция шейдеров задействует все ядра процессора.</li></ul>' +
      '<h3>По шагам</h3><ol><li>В шаге 1 выберите <code>.iso</code> или папку с игрой. После проверки строка станет зелёной.</li>' +
      '<li>Нажмите <strong>Собрать timeshift.zip</strong> (первая установка) или <strong>Собрать timeshift-update.zip</strong> (только программа, конфиг и шейдеры). Не закрывайте вкладку до конца загрузки.</li>' +
      '<li>Распакуйте архив в корень SD-карты (<code>sdmc:/switch/timeshift/</code>) и запускайте через Title Override (удерживая R) или 39-bit форвардер.</li></ol>',
    pageRequirements:
      '<h3>Что понадобится</h3><ul><li>Nintendo Switch с прошивкой Atmosphère.</li><li>Ваш дамп TimeShift для Xbox 360 (<code>default.xex</code> SHA-256 <code>0eb9b13de4...050</code>).</li>' +
      '<li>Около 4.2 ГБ свободного места на SD-карте и столько же на диске ПК для скачивания архива.</li><li>Запуск только с полной памятью (<strong>Title Override</strong> или <strong>39-bit Address Space</strong> форвардер — не из альбома!).</li></ul>',
    pageControls:
      '<h3>Меню настроек графики, гироскопа и достижений</h3>' +
      '<p>Удерживайте кнопку <strong>+</strong> ~0.5 секунды в любой момент игры, чтобы открыть меню <strong>RENUT GRAPHICS MENU</strong> (короткое нажатие + открывает обычную паузу).</p>' +
      '<ul><li><strong>Настройки по умолчанию (<code>timeshift.toml</code>):</strong> разрешение <code>540p</code>, <code>FSR 1 Med</code> + <code>FXAA</code>, лок <code>60 FPS</code>, гироскоп по нажатию <code>RS</code>, раскладка Nintendo Switch (<code>switch_nintendo_layout = true</code>).</li>' +
      '<li><strong>Гироскоп (RS):</strong> нажатие на правый стик включает гироскоп в прицеливании и автоматически отключает его при перезарядке (<code>X</code>), смене оружия (<code>Y</code>) или выходе из прицела.</li>' +
      '<li><strong>Достижения и PortZone:</strong> нативные всплывающие тосты, прогресс сохраняется в <code>user/achievements/565507DA.toml</code>, плюс автоэкспорт <code>names.toml</code> и иконок для PortZone.</li></ul>',
    pageFaq:
      '<h3>Зачем указывать свои файлы игры?</h3><p>На GitHub не хранится ни байта игровых ресурсов или готовых шейдеров. Всё извлекается из вашей копии локально прямо в браузере.</p>' +
      '<h3>Уходят ли файлы в интернет?</h3><p>Нет. Все компиляторы (<code>renut_hlsl</code>, DXC, SPIRV-Cross, Pyodide, <code>uam</code>) работают в WebAssembly на вашем компьютере.</p>' +
      '<h3>Как обновиться без повторного копирования 4 ГБ?</h3><p>Нажмите <strong>Собрать timeshift-update.zip</strong> и распакуйте поверх <code>sdmc:/switch/timeshift/</code> — папка <code>game/</code> останется на месте.</p>',
    pageTrouble:
      '<h3>Страница пишет Unsupported default.xex</h3><p>Поддерживается стандартная дисковая ревизия TimeShift для Xbox 360 (<code>0eb9b13de4...050</code>).</p>' +
      '<h3>Игра вылетает при запуске или жалуется на шейдеры</h3><p>Убедитесь, что запускаете игру через <strong>Title Override</strong> (держать R на любой игре), а файлы <code>deko3d_glsl.bin</code> и <code>deko3d_shaders.bin</code> лежат в <code>sdmc:/switch/timeshift/</code> рядом с <code>timeshift.nro</code>.</p>',
    pageReport:
      `<p>Нашли баг в TimeShift NX или веб-установщике? Откройте тикет в ${link(ISSUES, 'GitHub Issues')} с указанием версии (<code>p310-notel</code>), режима (док/портатив) и шагов воспроизведения.</p>`,
    pageNews:
      '<h3>p310-notel</h3><ul><li>Добавлен веб-установщик для сборки готового пакета и шейдер-кэша в браузере.</li>' +
      '<li>Доработан гироскоп по нажатию <code>RS</code>: авто-сброс при перезарядке (<code>X</code>), смене оружия (<code>Y</code>) и выходе из прицела.</li>' +
      '<li>Тюнинг по умолчанию под Switch: <code>540p</code> + <code>FSR 1 Med</code> + <code>FXAA</code> + <code>60 FPS</code>.</li>' +
      '<li>Оверлей достижений Xbox 360 + экспорт иконок и <code>names.toml</code> для PortZone.</li>' +
      '<li>Ограничен гостевой пул памяти (16 МБ) и настроен резерв текстур (256 МБ) для стабильности без вылетов и статтеров.</li></ul>',
    pageDisclaimer:
      `<ul><li><strong>TimeShift NX</strong> — бесплатный open-source порт от <strong>Vasin228</strong> на базе ${RX}, ${RN} и ${DK}.</li>` +
      '<li>Ресурсы игры здесь не распространяются — используйте собственный дамп Xbox 360 диска.</li>' +
      `<li>Исходный код: ${link(REPO, 'github.com/Vasin228/timeshift-nx')}.</li></ul>`,
    crAuthor: '<strong>Vasin228</strong>: порт TimeShift NX для Nintendo Switch, оптимизация под Switch, гироскоп, достижения и адаптация установщика.',
    crWeb: `<strong>StevensND</strong> (${link(GEARS_WEB, 'Gears-NX')}) и <strong>ChanseyIsTheBest</strong> (${B}): архитектура браузерного WASM-установщика.`,
    crRexglue: `${RX}: SDK статической рекомпиляции игр Xbox 360.`,
    crRenut: `<strong>masterspike52</strong>: ${RN}, транслятор шейдеров Xbox 360 и рендерер deko3d.`,
    crDevkit: `<strong>fincs</strong> и ${link('https://devkitpro.org', 'devkitPro')}: deko3d, uam, libnx и тулчейн Switch.`,
    crLibs: '<strong>XenosRecomp</strong>, <strong>DirectXShaderCompiler</strong>, <strong>SPIRV-Cross</strong>, <strong>Pyodide</strong> и <strong>libmspack</strong>: скомпилированы в WebAssembly и работают локально в браузере.',
  },
};

let current = 'en';

export function setLanguage(code) {
  current = TEXTS[code] ? code : 'en';
}

export function getLanguage() {
  return current;
}

export function preferredLanguage(saved) {
  if (saved && TEXTS[saved]) return saved;
  for (const tag of navigator.languages || [navigator.language || 'en']) {
    const [lang] = String(tag).toLowerCase().split('-');
    if (TEXTS[lang]) return lang;
  }
  return 'en';
}

export function t(key, params = {}) {
  const text = TEXTS[current][key] ?? TEXTS.en[key] ?? key;
  return text.replace(/\{(\w+)\}/g, (m, name) => (name in params ? String(params[name]) : m));
}

export function formatSize(bytes) {
  return bytes >= 1 << 30 ? `${(bytes / (1 << 30)).toFixed(2)} GB` : `${(bytes / (1 << 20)).toFixed(0)} MB`;
}
