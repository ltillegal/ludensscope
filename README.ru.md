# LudensScope

[![build](https://github.com/ltillegal/ludensscope/actions/workflows/build.yml/badge.svg)](https://github.com/ltillegal/ludensscope/actions/workflows/build.yml)

[Сайт](https://ludensscope.com) · **Русский** · [English](README.md) · [❤ Donate](https://www.paypal.com/donate/?business=0eskimo0%40gmail.com&item_name=LudensScope&currency_code=USD)

Минималистичный стерео-анализатор в форматах **VST3, AU, AAX, CLAP** и
standalone: спектр и waterfall, громкость по ITU-R BS.1770-4, true-peak,
векторскоп, осциллограф, стерео-поле по полосам и референс. PRO дополнительно
пишет одностраничный PDF-отчёт по файлу, а standalone умеет анализировать звук
самого компьютера — браузер, плеер, стриминг — без DAW.

Бесплатный Lite — не пробник по времени. Праздничная цена: PRO — разовая
покупка за 19 € (было 29 €): референс, снапшоты, gain staging, стерео-поле по
полосам и PDF-отчёт, все 7 тем и продвинутые настройки FFT/дисплея.
Без подписок и телеметрии. В состоянии проекта сохраняются снапшоты FFT,
настройки анализатора, вид интерфейса и метаданные референса. Пользовательских
пресетов плагина нет — только именованные target-кривые.

## Lite и PRO

Один установщик, две редакции.

| Возможность | Lite | PRO (19 €, было 29 €) |
|---|:---:|:---:|
| Спектр, waterfall, LUFS/TP/LRA | да | да |
| VU, осциллограф, векторскоп | да | да |
| Guides и band solo | да | да |
| FFT size/window, speed, span, mono | да | да |
| PNG, проверка обновлений | да | да |
| Референс A-D, транспорт, MATCH/MIRROR | — | да |
| Снапшоты A-D | — | да |
| Стерео-поле по полосам | — | да |
| Отчёт по файлу в PDF | — | да |
| Захват системного звука (standalone, macOS 13+) | да | да |
| Gain staging (FFT + осциллограф) | — | да |
| Цветовые темы | Blue | все 7 |
| Tilt, smoothing, FFT overlap | — | да |
| Peak markers, side/difference/note grid | — | да |
| Target-кривые и пресеты | — | да |
| CSV export | — | да |

Нажмите **UNLOCK** в шапке (или `FFT → Unlock PRO`) и вставьте ключ.
Праздничная цена: PRO — разовая покупка через PayPal за 19 € (было 29 €).
После оплаты напишите на alek.ludens@gmail.com, придёт ключ. Лицензия офлайн,
хранится в каталоге конфигурации LudensScope, обновления 1.x включены.
Без аккаунта и телеметрии. Ключи, выданные с версии 1.0.4, активируются не более
чем на 2 машинах; более старые ключи остаются без ограничений.

[Купить PRO — 19 € (было 29 €)](https://www.paypal.com/ncp/payment/9LQYYZMR7TW7G)

**Пользователи 0.4.x сохраняют PRO бесплатно.** Плагин выдаёт
grandfathered-лицензию, если находит старые `theme.txt` / `curve-presets.json`
в каталоге конфигурации; если не нашёл — напишите на alek.ludens@gmail.com,
ключ бесплатный.

## Что внутри

| Модуль | Файлы |
|---|---|
| LUFS (M/S/I, гейтинг), K-weighting, LRA | `Source/dsp/LoudnessMeter.*` |
| Спектр: FFT 2048–16384, Hann / Blackman-Harris / flat-top, лог-шкала 20 Гц – 20 кГц, инспектор, усреднение, target-кривые | `Source/dsp/SpectrumAnalyzer.*`, `Source/ui/SpectrumView.h` |
| True-peak: 4x oversampling, polyphase FIR | `Source/dsp/TruePeakDetector.h` |
| PLR и счётчик клиппинга | `Source/PluginProcessor.*`, `Source/PluginEditor.cpp` |
| UI: спектр, водопад, метры, гониометр, осциллограф, guides | `Source/ui/*` |
| Референс: загрузка, анализ, четыре слота A–D, ORIG/REF, плеер, перетаскивание | `Source/dsp/ReferenceAnalysis.h`, `Source/PluginProcessor.*` |
| Стерео-поле: кросс-спектр, ширина, корреляция | `Source/dsp/StereoFieldAnalyzer.h`, `Source/ui/SpectrumView.h` |
| Отчёт по файлу: офлайн-анализ, векторный PDF | `Source/report/*` |
| Захват системного звука: ScreenCaptureKit (macOS) | `Source/capture/*` |
| Проверка обновлений | `Source/ui/UpdateChecker.h` |

Аудио-поток только фильтрует и считает энергию; FFT и отрисовка идут в
UI-потоке (данные передаются через lock-free `AbstractFifo`). Никаких
блокировок в `processBlock`.

## Сборка (Linux)

```bash
cmake --preset default
cmake --build --preset default -j$(nproc)
```

или без пресетов:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

JUCE (8.0.15) подтягивается автоматически через `FetchContent`. Собранные
плагины копируются в системные папки; `-DLUDENSCOPE_COPY_PLUGIN=OFF` оставляет
всё в дереве сборки — на macOS копирование AAX требует прав администратора.
Только приложение: `cmake --build build --target LudensScope_Standalone`.

Проверка калибровки (опционально):

```bash
cmake --preset dev
cmake --build --preset dev -j$(nproc)

# LUFS (BS.1770-4) + true-peak + LRA: 13 проверок
./build/LudensScopeLoudnessCalibration

# калибровка спектра: синус -6 dBFS должен читаться около -6 dBFS
./build/LudensScopeCalibration_artefacts/Release/LudensScopeCalibration

# рендер UI в PNG без DAW (проверка, что редактор не падает)
./build/LudensScopeUiSnapshot_artefacts/Release/LudensScopeUiSnapshot
# -> docs/ui-preview.png (или путь из первого аргумента)
```

## Использование

1. Поставь плагин на мастер-шину или на группу.
2. Спектр: лог-ось, шкала dBFS, жёлтая линия — peak hold. Колесо мыши над
   спектром — зум в октавах вокруг курсора, двойной клик — полный диапазон
   (20 Гц – 20 кГц). Кнопка `SPAN` переключает 10/8/6/4/2/1 октавы, водопад
   следует за выбранным диапазоном. Наведи курсор — под ним частота, нота,
   уровень, peak и добротность Q ближайшего пика (по ширине на −3 дБ). Ниже —
   водопад (история ~3/7/14 секунд), его останавливает `FREEZE`. Высоту
   водопада можно менять, перетаскивая разделитель; двойной клик возвращает
   норму. Вверху спектра — HUD-пилюли с балансом LOW/MID/HIGH в процентах
   энергии. `GUIDES` открывает меню — Off или жанровый набор зон (General /
   EDM / Hip-Hop / Rock / Acoustic / Pop / Metal / Jazz / Orchestral / Lo-Fi /
   R&B): подсказка, где обычно живут инструменты. Клик по зоне включает соло
   этой полосы — на выходе остаётся только она (анализаторы при этом
   по-прежнему видят полный микс); повторный клик выключает. Каждый набор —
   непрерывное разбиение 20 Гц – 20 кГц, поэтому соло всегда выделяет ровно
   один диапазон. `FULL` (или `E`) разворачивает спектр на всё окно; в PRO
   полоса референса при этом остаётся внизу, отключается в
   `OPTIONS → Display → Reference in fullscreen`.

   Кнопка `OPTIONS` открывает меню с разделами `FFT`, `Display`, `Reference` и
   `Export`: размер окна 2048–16384,
   оконная функция (Hann / Blackman-Harris / Flat-top), скорость сглаживания
   (Fast / Medium / Slow), наклон +3 или +4.5 дБ/окт, сглаживание 1/1, 1/3 или
   1/6 октавы, FFT-перекрытие 2x/4x, нотная сетка C1–C8. На спектре
   автоматически подписываются три самых сильных пика; маркеры отключаются
   пунктом Peak markers. Там же — разностная заливка с выбором второй кривой
   (следующий снапшот, REF FILE или живая), кривая сайд-канала M/S и экспорт
   вида в PNG. Пресеты кривых: `Save current curve` сохраняет усреднённый
   спектр как именованную target-кривую (глобально, в
   `~/.config/LudensScope/curve-presets.json`), `Load curve` рисует её янтарным
   пунктиром с подписью TARGET, `Delete curve` удаляет. Выбранная target-кривая
   сохраняется в проекте.
3. LOUDNESS: momentary (400 мс), short-term (3 с), integrated (с гейтингом
   −70 LUFS / −10 LU). Клик по `TGT` в шапке выбирает цель (−14/−16/−18/−23),
   на полосе integrated появляется метка, под ней — отклонение в LU. Ниже —
   история short-term за последние 60 секунд с линией цели.
4. TRUE PEAK — 4x передискретизация, dBTP. Красный при > −1 dBTP.
   LRA — диапазон громкости (EBU 3342), PLR — peak-to-loudness, CLIP — число
   сэмплов ≥ 0 dBFS и intersample-оверов.
5. STEREO IMAGE — гониометр со шлейфом. OSCILLOSCOPE — скользящее окно 3,2 с
   при любой частоте проекта: справа самый свежий звук, а триггер по переходу
   через ноль лишь чуть сдвигает начало, чтобы форма не «ползла». Колесо над
   осциллографом меняет окно времени, Shift+колесо — вертикальный масштаб,
   двойной клик — сброс. `MONO` — анализ суммы каналов для проверки
   моно-совместимости.
6. Снапшоты FFT: клик по букве `A`–`D` в шапке спектра выбирает слот, `CAPTURE`
   записывает в него усреднённый спектр. Заполненные слоты рисуются цветными
   пунктирами, инспектор показывает уровень и дельту к выбранному слоту.

   Референс: `REF FILE` — загрузить wav/aiff/flac (или перетащить файл на окно
   плагина). Усреднённая кривая рисуется в цвете кнопки `REF`; внизу —
   полноширинная полоса reference: waveform, loop-регион (тянуть по волне
   задаёт диапазон, края двигаются отдельно, двойной клик — весь файл),
   playhead, `PLAY`/`STOP`/`LOOP`/`MATCH`/`MIRROR`, время, имя и LUFS.
   Референсных слотов **четыре, A–D**, с переключателем рядом с полосой; у
   каждого свой файл, кривая, LUFS и петля. Отдельный переключатель **ORIG /
   REF** говорит, что анализируют метры: `ORIG` — звук и все индикаторы с DAW,
   `REF` — звук и все индикаторы (спектр, LUFS, true peak, VU, осциллограф,
   waterfall, корреляция) с reference-плеера. `MATCH` — непрерывный level
   match по LUFS, и нарисованная кривая сдвигается вместе с ним, чтобы формы
   совпадали; без `MATCH` кривая стоит на собственной громкости референса.
   `MIRROR` — референс следует за транспортом DAW. `PLAY` переключает
   play/pause; `STOP` останавливает и сохраняет позицию. Выбор `REF` не
   запускает воспроизведение: вручную запускает только `PLAY`, автоматически
   следует за хостом только `MIRROR`. Путь, кривая, LUFS и петля
   хранятся в проекте; при открытии файл подгружается заново, а если не найден
   — остаётся кривая для сравнения. Референс ограничен 10 минутами и 256 МиБ
   на слот (768 МиБ на четыре), что наступит раньше; более длинный файл
   обрезается, о чём сообщает диалог.

   `FREEZE` — стопор кадров, `RESET` — сброс пиков, громкости, выбранного
   снапшота и счётчиков; загруженный референс и его слот остаются. `UNDO`
   возвращает состояние до последнего сброса (интегрированную громкость, LRA,
   снапшот и счётчики).
   Маленькая `RESET` слева от `TGT` сбрасывает только Integrated LUFS/LRA.
   В меню `OPTIONS → Export` есть экспорт снапшотов в CSV (бин, частота, уровни A–D).

   В состоянии проекта сохраняются снапшоты, все настройки FFT, вид (жанр и
   включённость guides, M/S-кривая, маркеры пиков, разностная заливка, цель
   LUFS, SPAN/диапазон, скорость водопада, окно/усиление осциллографа,
   target-кривая) и метаданные референса.

Горячие клавиши: `A` — STOP референса, `F` — freeze, `E` — полноэкранный FFT, `Esc` — снять соло полосы или выйти из полноэкранного FFT.
Гайды: `Shift`/`Alt` + клик по зоне включает band solo; обычный клик по
графику выход хоста не фильтрует. Пробел не перехватывается — он принадлежит
транспорту хоста. Плагин работает и на моно-треках (bus mono/mono): LUFS и
метринг считаются по одному каналу, дублирование используется только для
спектра/вектороскопа.

Кнопка `THEME` в правом верхнем углу переключает семь тем интерфейса:
**Blue** (текущая), **Dark**, **Light**, **Magenta**, **Green**, **Red**,
**Orange**. Выбор глобальный: сохраняется в настройках LudensScope и применяется
ко всем открытым инстансам; в светлой теме логотип и кривые
автоматически перекрашиваются, водопад следует палитре. Кнопки правой
колонки, `THEME`, ORIG/REF и транспорт масштабируются вместе с окном
(примерно 0.9–1.35×). В меню `THEME` также есть **UI scale**: Auto / 100 % /
125 % / 150 % — масштабирует шрифты, контролы и окно целиком.

True peak измеряется приближённым детектором (12-отводный windowed-sinc),
возможны десятые доли дБ расхождения с эталонным фильтром BS.1770-4 Annex 2.

### Gain staging и VU

В меню `OPTIONS → Display → Gain staging` включаются горизонтальные опорные линии в
спектре и осциллографе: 0 dBFS, −6, −12 и 0 VU; линия 0 VU подсвечена.
Калибровка переключается: **0 VU = −18 dBFS (EBU)** или **−20 dBFS (SMPTE)**.
В нижнем ряду — стерео VU в стиле кассетных дек 80-х: два отдельных
стрелочных индикатора L/R в прямоугольном окне; в покое стрелки слева.

REF-кривая показывает среднее по мощности и полосу **p10–p90** (разброс
референса по времени); `OPTIONS → Reference → Suggested EQ (REF)` выводит до четырёх
широких подсказок `CUT/BOOST` по разнице средних спектров (только чтение,
без обработки).

Шкала и точка 0 VU — по IEC 60268-17 / ANSI C16.5: 0 VU = +4 dBu = 1.228 В
RMS на 1 кГц, шкала −20…+3 VU. Отклонение стрелки пропорционально **напряжению**,
поэтому шкала нелинейная: 0 VU стоит примерно на 68.5 % дуги, а зона 0…+3
красная. Баллистика — second-order в вольт-домене, критически задемпфированная
(ζ = 1.0, ωn ≈ 13.3 рад/с): ≈500 мс до 99 % шага, мягче стандартных 300 мс, без
overshoot. Входное сглаживание — 40/80/150 мс (`OPTIONS → VU input smoothing`,
по умолчанию 80 мс). В цифровой области 0 VU — это alignment level −18 dBFS
(EBU R68) или −20 dBFS (SMPTE RP 155); поэтому VU показывает среднюю громкость,
а не пики — для пиков смотрите TRUE PEAK.

## Установка из релиза

- Linux: `sudo apt install ./LudensScope-linux.deb` (на Raspberry Pi 5 и других
  arm64-машинах — `LudensScope-linux-arm64.deb`) — VST3 в `/usr/lib/vst3`,
  CLAP в `/usr/lib/clap`, standalone в меню приложений (`ludensscope`).
- macOS: `LudensScope-macos.pkg` — VST3/AU/CLAP в `/Library/Audio/Plug-Ins`,
  AAX в `/Library/Application Support/Avid/Audio/Plug-Ins`, приложение в `/Applications`.
- Windows: `LudensScope-windows.exe` — VST3 в `Common Files\VST3`, CLAP в
  `Common Files\CLAP`, AAX в `Common Files\Avid\Audio\Plug-Ins`, standalone в
  `Program Files\LudensScope`.
- [Komi Store](https://komistore.app/) подхватывает релиз по installable assets
  (`.deb` / `.pkg` / `.exe`) автоматически.

AAX собирается для macOS и Windows, но в релизе он **без PACE-подписи**:
Pro Tools загрузит только подписанный AAX (нужен Avid Developer/PACE); инструкция и скрипты — [docs/aax-signing.md](docs/aax-signing.md). CLAP —
свободный формат (MIT-обёртка clap-juce-extensions), standalone — обычное приложение
с тем же интерфейсом.

## Обновления

Плагин раз в сутки при старте проверяет GitHub. Если вышла новая версия,
появляется небольшая немодальная плашка: версия, до четырёх коротких пунктов
из release notes (самые вкусные — первыми) и прямая ссылка на установщик для
текущей ОС (`macOS` .pkg, `Windows` .exe, `Linux` .deb). `Download` открывает
этот файл, `Release notes` — страницу тега, `Later` скрывает плашку для этой
версии. Пункт меню `OPTIONS` → `Check for updates...` проверяет вручную.
Сам плагин не подменяет загруженный хостом файл: закройте DAW и запустите
скачанный установщик.

Релизы собирает `.github/workflows/release.yml` по тегу `vX.Y.Z`:
Linux — `.deb`, macOS — `.pkg` (VST3 + AU), Windows — `.exe`; плюс
`SHA256SUMS.txt`. Zip-архивов в ассетах нет. Версия сборки передаётся через
`-DLUDENSCOPE_VERSION`, поэтому тег и версия должны совпадать. Проверка
обновлений делает сетевой запрос при старте раз в сутки или по нажатию. Лицензия хранится вне
проекта и переживает обновления: Lite-пользователь, разблокировавший PRO,
остаётся PRO. Бинарники не подписаны и не нотаризованы — на macOS может
понадобиться снять quarantine.

## macOS + Cubase / Logic

VST3 подходит для Cubase, AU — для Logic и GarageBand; оба формата собираются
на Intel и Apple Silicon. Собрать плагин нужно **на macOS** — кросс-компиляция
с Linux не поддерживается. Исходники платформонезависимые (чистый C++ + JUCE),
Linux-специфичного кода нет.

```bash
xcode-select --install   # если ещё нет Command Line Tools

# всё сразу: configure + build + ad-hoc подпись + установка
./scripts/build-macos.sh
```

Вручную:

```bash
# только сборка, плагины остаются в дереве сборки (права администратора не нужны)
cmake --preset macos-local
cmake --build --preset macos-local -j$(sysctl -n hw.ncpu)

# или сборка с установкой в системные папки плагинов
cmake --preset macos-universal
cmake --build --preset macos-universal -j$(sysctl -n hw.ncpu)

# локальная ad-hoc подпись (обязательна для arm64)
codesign --force --deep --sign - \
  build/LudensScope_artefacts/Release/VST3/LudensScope.vst3
codesign --force --deep --sign - \
  build/LudensScope_artefacts/Release/AU/LudensScope.component
```

`COPY_PLUGIN_AFTER_BUILD` кладёт VST3 в `~/Library/Audio/Plug-Ins/VST3/`,
а AU — в `~/Library/Audio/Plug-Ins/Components/` (для всех пользователей —
`/Library/Audio/Plug-Ins/...`).

В Cubase: `Studio → VST Plug-in Manager → Rescan`, либо просто перезапустить
Cubase. Плагин появится в категории `Analyzer`. Для Logic/GarageBand перезапусти
приложение; проверить AU можно командой `auval -v aufx LDSC LDNS`.

Замечания:

- Универсальный бинарник (`arm64;x86_64`) нужен, чтобы работало и на M-чипах,
  и на Intel.
- Для раздачи другим людям — Developer ID + notarization. Для себя достаточно
  ad-hoc подписи.
- Собираются VST3 и AUv2; AAX и AUv3 (App Extension) — нет.
- CI собирает и прогоняет тесты macOS на pull request; тег релиза собирает и упаковывает его, но релизный workflow тесты не запускает. Повседневно плагин гоняется на macOS Sequoia в Cubase 16.

## Ограничения

- Только стерео (2 in / 2 out), форматы VST3 и AUv2.
- Пользовательских пресетов плагина нет; target-кривые — глобальные пресеты.
- AAX и AUv3 не собираются.
- Обновления проверяются только через опубликованный GitHub Release;
  автоматической установки нет — файл занят хостом до перезапуска DAW.

## Лицензия PRO

Праздничная цена: PRO — разовая покупка за 19 € (было 29 €) через PayPal.
После оплаты напишите на alek.ludens@gmail.com с чеком, придёт ключ.
Лицензия офлайн, обновления 1.x включены. Ключи с версии 1.0.4 активируются
не более чем на 2 машинах; старые ключи остаются без ограничений.

[Купить PRO — 19 € (было 29 €)](https://www.paypal.com/ncp/payment/9LQYYZMR7TW7G)

Пользователи 0.4.x получают PRO бесплатно: старый каталог конфигурации
грандфазерится автоматически, либо напишите за ключом.

## Поддержать проект

Если LudensScope экономит время — можно поддержать разработку через PayPal:

[![Donate](https://img.shields.io/badge/Donate-PayPal-00457C?logo=paypal&logoColor=white)](https://www.paypal.com/donate/?business=0eskimo0%40gmail.com&item_name=LudensScope&currency_code=USD)

PayPal: [Donate](https://www.paypal.com/donate/?business=0eskimo0%40gmail.com&item_name=LudensScope&currency_code=USD)

## Лицензия

LudensScope — проприетарное ПО. Исходный код опубликован только для
ознакомления, проверки и резервной копии; прав на использование, изменение
или распространение не предоставляется. См. [LICENSE](LICENSE) и
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
