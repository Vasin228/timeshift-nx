<div align="center">

[English](README.md) | [Русский](README_RU.md)

<br />

<img src="assets/banner.jpg" alt="TimeShift for Nintendo Switch" width="100%" />

# TimeShift NX

**Нативный порт TimeShift (версия Xbox 360) для Nintendo Switch на базе статической рекомпиляции и `deko3d`**

<p align="center">
  <img src="https://img.shields.io/badge/Nintendo%20Switch-Horizon%20OS-E60012?style=for-the-badge&logo=nintendo-switch&logoColor=white" height="28" alt="Nintendo Switch" />
  <img src="https://img.shields.io/badge/Renderer-deko3d%20(Tegra%20X1)-76B900?style=for-the-badge&logo=nvidia&logoColor=white" height="28" alt="deko3d" />
  <img src="https://img.shields.io/badge/Arch-AArch64%20%7C%20C%2B%2B23-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" height="28" alt="AArch64 C++23" />
  <img src="https://img.shields.io/badge/License-GPL--3.0-4A5568?style=for-the-badge" height="28" alt="GPL-3.0" />
  <img src="https://img.shields.io/badge/%D0%A1%D1%82%D0%B0%D0%B1%D0%B8%D0%BB%D1%8C%D0%BD%D0%B0%D1%8F%20%D0%B2%D0%B5%D1%80%D1%81%D0%B8%D1%8F-p295-2EA44F?style=for-the-badge" height="28" alt="Стабильная версия p295" />
</p>

<p align="center">
  <a href="https://boosty.to/vasin228">
    <img src="https://img.shields.io/badge/Поддержать%20проект-Boosty%20Донат-F15F2C?style=for-the-badge&logo=boosty&logoColor=white" height="32" alt="Поддержать на Boosty" />
  </a>
</p>

</div>

---

> **Статус проекта (временно приостановлен):**
> Порт в целом готов на **95%**, но разработка временно приостанавливается — за 1.5 месяца ковыряния проекта я изрядно устал и беру перерыв. К проекту вернусь позже.
>
> - **Стабильная версия:** `p295` (на ресурсах, которые рифмуются со словом *крекер*, также лежит версия `p295`).
> - **Внутренняя сборка:** существует более свежая версия `p305-notel`, но она будет опубликована позже — когда именно, пока не ясно.
> - **Баг-репорты:** по всем найденным багам прошу создавать **Issue** на GitHub.

Проект доведён до рабочего состояния на реальной консоли Nintendo Switch: игра собирается в один файл `.nro`, запускается нативно через `deko3d` без эмуляторов, видеоролики играют, меню работает, сохранения и чекпоинты функционируют, уровни кампании загружаются, управление, физика, механики времени, чистый звук XMA2/FMOD и полная база шейдеров кампании (`15,961` GLSL / `16,827` вариантов `uam`) работают на реальной консоли (~25-35+ FPS в 720p).

По всем найденным ошибкам создавайте **Issue**; Pull Request'ы и предложения также приветствуются.

---

## Внутриигровое меню настроек и выбора уровня (`Hold +`)

Зажмите **`+`** примерно на полсекунды в главном меню или прямо в игре, чтобы открыть **RENUT GRAPHICS MENU**.  
*(Короткое нажатие `+` по-прежнему открывает обычную паузу игры.)*

- **Управление:** `Крестовина Вверх/Вниз` — выбор строки, `Влево/Вправо` или `A` — переключение, `B` или удержание `+` — закрыть меню.

| Пункт | Значения | Что делает |
|---|---|---|
| **FPS HUD** | `ON` / `OFF` | Включает/выключает счётчик FPS, минимального FPS, времени кадра и GPU сверху экрана |
| **SHADOWS 1024** | `ON` / `OFF` | Включает/отключает динамические тени 1024x1024 (отключение повышает FPS в тяжёлых сценах) |
| **DRAW DIST** | `MAX`, `200M`, `120M`, `80M`, `55M`, `40M` | Ограничивает дальность прорисовки камеры |
| **VSYNC** | `ON` / `OFF` | Включает/выключает вертикальную синхронизацию |
| **ANISO FILTER** | `Game`, `2x`, `4x`, `8x` | Уровень анизотропной фильтрации текстур |
| **SKIP D3D COPY** | `ON` / `OFF` | Пропуск лишних копирований в оригинальный D3D-буфер Xbox |
| **ZCULL RST** | `ON` / `OFF` | Аппаратная оптимизация ZCull *(нужен перезапуск игры)* |
| **DEPTH CMP RST** | `ON` / `OFF` | Аппаратное сжатие буфера глубины *(нужен перезапуск; держите `OFF`, если на тенях есть полосы)* |
| **LEVEL JUMP** | `OFF`, `01 CITY 1` .. `24 FINAL` | Подменяет следующую загрузку уровня на выбранную карту кампании (через Новую игру / Продолжить / Рестарт) |
| **SAVE CONFIG** | `APPLY` | Сохраняет текущие настройки в `sdmc:/switch/timeshift/timeshift.toml` |

---

## Сборка

### Что нужно:
- **devkitPro** (`dkp-pacman`) со следующими пакетами для Switch:
  - `devkitA64` (`aarch64-none-elf-g++`), `libnx`, `deko3d`, `devkitpro-pkgbuild-helpers`
  - Библиотеки (`portlibs`): `switch-ffmpeg`, `switch-dav1d`, `switch-zlib`
- **Linux или WSL2** (Ubuntu/Debian), **Python 3.10+**, **CMake 3.25+**, **Ninja**.
- **Поддерживаемый дамп Xbox 360 (`default.xex`)**:
  - `SHA-256`: `0EB9B13DE4B44B14F89907B91973209112BCA8F229CF7B55E26CC5DAA0841050`
  - *(Другие ревизии или Title Update имеют другие адреса функций и без перенастройки `private/app/timeshift_manifest.toml` несовместимы.)*

### Команды:

1. **Сгенерируйте C++-код игры локально** из вашего `default.xex` (`private/dump360/default.xex`) через кодогенератор ReXGlue (`private/app/timeshift_manifest.toml` -> `private/app/generated/`).
2. **Сконфигурируйте и соберите внутренний рантайм (`private/sdk`):**
   ```bash
   cmake -S private/sdk -B build/sdk-switch -G Ninja \
     -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake \
     -DCMAKE_BUILD_TYPE=RelWithDebInfo
   ninja -C build/sdk-switch rexaudio rexruntime
   ```
3. **Соберите файл для Switch (`timeshift.nro`):**
   ```bash
   REXGLUE_SDK_DIR=$PWD/private/sdk REXGLUE_SDK_OUT=$PWD/private/sdk/out/switch-arm64 \
     python3 tools/build_switch_app.py
   ```
   Готовый файл появится в `build/app-switch/timeshift.nro`.

---

## Запуск на консоли

> **Важно:** Файлы оригинальной игры защищены авторским правом и в репозиторий не входят. Нужна версия TimeShift для Xbox 360.

1. Создайте на SD-карте консоли папку:
   ```
   /switch/timeshift/
   ```
2. Скопируйте туда:
   - `timeshift.nro`
   - `timeshift.toml`
   - `deko3d_glsl.bin` (если пакет шейдеров собран отдельно из файлов игры)
   - `deko3d_shaders.bin`
   - Папку `game/` с распакованными файлами игры TimeShift.
3. **Запускать ТОЛЬКО через Title Override** (зажмите и удерживайте **R** при запуске любой установленной игры на консоли).  
   Через обычный "Альбом" (Applet Mode) игра не запустится из-за нехватки памяти.

---

## Как предложить свои исправления (Pull Request)

Если у вас получилось что-то улучшить или починить:
1. Сделайте **Fork** (копию) этого репозитория на свой аккаунт GitHub.
2. Внесите изменения в своей копии.
3. Отправьте запрос на слияние (**Pull Request**) в этот репозиторий.
4. Готовые доработки будут оперативно проверены и объединены с проектом.

---

## Благодарности и авторы доработок (Credits)

- **[@Oleksa126](https://github.com/Oleksa126) (Александр Базавляк):**  
  Огромная благодарность за форк ([Oleksa126/timeshift-nx](https://github.com/Oleksa126/timeshift-nx)) и ценные улучшения:
  - Динамическое расширение кучи через `__libnx_initheap` (~2.4 ГБ RAM процесса), предотвратившее вылеты по нехватке памяти (OOM).
  - Пул повторного использования страниц памяти (`g_free_backings`) в `guest_memory_switch.cpp`.
  - Исправление переполнения глубины в `depth_resolve.hlsli`, полностью убравшее эффект размытия (мыла) на весь экран.
  - Исправление отсечения света молний и погоды в помещениях (`pipeline.cpp`).
  - Защита заголовков текстур при динамическом стриминге Saber3D.
  - Телеметрия отсылки кадров и отслеживание истории отрисовки GPU.
- **Команда ReX / xenia:** За фундаментальные наработки по статической рекомпиляции Xbox 360.
- **Команда devkitPro и switchbrew:** За `libnx`, `deko3d` и инструментарий сборки.

---

## Лицензия и отказ от ответственности

TimeShift является зарегистрированной торговой маркой Saber Interactive / Sierra / Activision. Данный репозиторий представляет собой неофициальное некоммерческое исследование в области обратной разработки и статической рекомпиляции.

Исходный код в данном репозитории распространяется по лицензии **GNU General Public License v3.0** ([LICENSE](LICENSE)), компоненты ReXGlue SDK (`private/sdk/`) — по лицензии **BSD 3-Clause** ([private/sdk/LICENSE](private/sdk/LICENSE)), а сторонние библиотеки — по их собственным открытым лицензиям. Полный список проектов, библиотек, лицензий и ссылок приведён в [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Ассеты оригинальной игры (модели, текстуры, звук, скрипты), `default.xex`, сгенерированный рекомпилированный код (`private/app/generated/`) и предкомпилированные кэши шейдеров игры (`deko3d_shaders.bin`, `deko3d_glsl.bin`) защищены авторским правом их законных владельцев и **НЕ** входят в состав данного репозитория.
