# Подготовка ресурсов для Wii U · Wii U asset preparation

[Русский](#ru) · [English](#en) · [README](README.md)

<a id="ru"></a>

## Русский

Кэш ускоряет воспроизведение видео и музыки, а также загрузку текстур.
Он необязателен. Игра по-прежнему читает исходные файлы с SD-карты.
Используйте собственную распакованную копию диска Xbox. Не публикуйте ни
игровые файлы, ни полученный кэш.

### 1. Подготовьте ПК

- Установите Python 3.10 или новее. Скрипту достаточно стандартной библиотеки Python.
- Для видео и музыки нужен FFmpeg с поддержкой чтения XMV и ASF, декодерами
  WMV2 и WMAv2 и кодировщиком `libx264`. Для одних текстур FFmpeg не требуется.
- Оставьте на ПК и SD-карте около 2 ГБ под кэш сверх размера игры.
  На ПК понадобится и место для временных файлов.
- Откройте PowerShell в папке `takedown-weewoou`. В примерах `..\game` —
  папка с `default.xbe` и каталогами `Data`, `Tracks`, `ovid`. Если игра
  находится в другом месте, подставьте свой путь в кавычках.

### 2. Создайте кэш

```powershell
python tools/prepare_wiiu_assets.py ..\game --output ..\build-takedown\wiiu_cache
```

Если команда `ffmpeg` недоступна из PowerShell, добавьте к команде
`--ffmpeg "C:\ffmpeg\bin\ffmpeg.exe"`, указав путь к своему файлу.
Параметр `--jobs 2` задаёт число одновременно обрабатываемых роликов
(от 1 до 8, по умолчанию 2).

Для обновления одной категории добавьте нужный параметр из таблицы.

| Параметр | Исходные файлы | Результат внутри `wiiu_cache` |
| --- | --- | --- |
| `--only video` | Все `.xmv` во всех подкаталогах | `video/` со связками `.264` и `.idx`, а также `variants.bin` |
| `--only audio` | `Tracks/_EATrax0.xwb` и `Tracks/_EATrax1.xwb` | `audio/` со стерео PCM 44,1 кГц и индексами |
| `--only textures` | Поддерживаемые DXT1/3/5 в `.txd` | `textures/textures.rgba` и `textures/textures.idx` |

Дождитесь завершения без ошибок. Для проверенной копии диска скрипт
нашёл 109 роликов, 44 музыкальные дорожки и 362 уникальных уровня текстур.
У других изданий число файлов может отличаться. Если скрипт сообщает
`No supported DXT levels found`, он оставил прежний кэш текстур без изменений.

### 3. Восстановите оригинал TrD_ENG.xmv, если заменяли его коротким роликом

Верните исходный `ovid/TrD_ENG.xmv` со своего диска **на ПК и на SD-карту**.
В примере на ПК это `..\game\ovid\TrD_ENG.xmv`, на консоли —
`sd:/wiiu/apps/takedown_weewoou/game/ovid/TrD_ENG.xmv`.
Оставьте `cri_rw30.xmv` под собственным именем.

В обычной сборке нажмите **+ (Start)** на GamePad или Pro Controller,
когда начнётся ролик. Без нажатия его можно посмотреть целиком.
В LAN-сборке автопилот сам нажмёт Start, если вы ещё не перехватили
управление. Для пропуска кэш не нужен.

Чтобы заново перекодировать только оригинальный ролик, даже если он уже
есть в кэше, выполните команду в той же папке с прежним путём `--output`.

```powershell
python tools/prepare_wiiu_assets.py ..\game --only video --reencode-video TrD_ENG.xmv --output ..\build-takedown\wiiu_cache
```

Для обычного обновления всех видео уберите `--reencode-video TrD_ENG.xmv`.
Скрипт проверит существующие пары и пропустит совпадающие. Для разных
версий одного ролика он сохраняет отдельные пары. После обновления
перенесите **всю папку `video` вместе с `variants.bin`**. Музыку и текстуры
при этом можно оставить на SD-карте без изменений.

### 4. Скопируйте файлы и проверьте запуск

Закройте игру. Скопируйте папку `..\build-takedown\wiiu_cache` с ПК
в `sd:/wiiu/apps/takedown_weewoou/`. Проверьте структуру папки приложения.
В Cemu используйте тот же путь внутри виртуальной SD-карты.

| Путь относительно папки приложения | Содержимое |
| --- | --- |
| `takedown_weewoou.wuhb` | Обычная сборка для запуска через Aroma |
| `game/` | Полная копия диска с `game/default.xbe` |
| `wiiu_cache/` | Папка с ПК, в которой сразу лежат `video/`, `audio/` и `textures/` |

Wiiload передаёт только приложение. Игру и кэш копируйте отдельно.
После запуска ищите в `xr-default-main.log` или сетевом логе события
`td_video_cache`, `td_pcm_cache` и `td_texture_cache`. Они подтверждают
использование соответствующих данных. Для проверки без кэша закройте игру
и временно переименуйте нужную подпапку. При отсутствии подходящего
кэша игра использует исходные данные.

<a id="en"></a>

## English

The optional cache speeds up video, music and texture loading. The game
still reads the original files from SD. Use your own extracted Xbox disc.
Keep the game files and the generated cache private.

### 1. Prepare your PC

- Install Python 3.10 or newer. The script uses only the Python standard library.
- For video and music, use an FFmpeg build with XMV and ASF demuxers,
  WMV2 and WMAv2 decoders and the `libx264` encoder. Textures alone require no FFmpeg.
- Allow about 2 GB for the cache on both the PC and SD card in addition
  to the game. Leave extra room for temporary files on the PC.
- Open PowerShell in `takedown-weewoou`. The examples use `..\game` for
  the directory containing `default.xbe`, `Data`, `Tracks` and `ovid`.
  Substitute your own quoted path if necessary.

### 2. Build the cache

```powershell
python tools/prepare_wiiu_assets.py ..\game --output ..\build-takedown\wiiu_cache
```

If PowerShell cannot find `ffmpeg`, append `--ffmpeg "C:\ffmpeg\bin\ffmpeg.exe"`
using your actual executable path. Set `--jobs 2` to control how many
movies to process in parallel (1–8, default 2).

To update one category, append the corresponding option.

| Option | Inputs | Output inside `wiiu_cache` |
| --- | --- | --- |
| `--only video` | All `.xmv` files in the entire disc tree | `video/` with `.264` and `.idx` pairs and `variants.bin` |
| `--only audio` | `Tracks/_EATrax0.xwb` and `Tracks/_EATrax1.xwb` | `audio/` with 44.1 kHz stereo PCM and indices |
| `--only textures` | Supported DXT1/3/5 levels in `.txd` files | `textures/textures.rgba` and `textures/textures.idx` |

Wait for the command to finish without errors. The tested disc yielded
109 movies, 44 music tracks and 362 unique texture levels. Counts can
vary by edition. If the tool prints `No supported DXT levels found`,
it kept any existing texture cache unchanged.

### 3. Restore the original TrD_ENG.xmv if you substituted a short clip

Restore `ovid/TrD_ENG.xmv` from your disc **on both PC and SD**.
The example uses `..\game\ovid\TrD_ENG.xmv` on the PC and
`sd:/wiiu/apps/takedown_weewoou/game/ovid/TrD_ENG.xmv` on the console.
Keep `cri_rw30.xmv` under its own name.

In the standard build, press **+ (Start)** on the GamePad or Pro
Controller once playback starts. Leave the controls alone to watch
the whole tutorial. In the LAN build the pilot presses Start unless
you have taken over. Skipping works without a cache.

To force a fresh encode of just the tutorial, run this command in the
same folder with the same `--output` path, even if a cached pair exists.

```powershell
python tools/prepare_wiiu_assets.py ..\game --only video --reencode-video TrD_ENG.xmv --output ..\build-takedown\wiiu_cache
```

For a regular update of all videos, omit `--reencode-video TrD_ENG.xmv`.
The tool verifies existing pairs and skips matching files. It keeps
separate pairs for different versions of a movie. Copy **the whole
`video` folder including `variants.bin`** after the update. Your audio
and texture caches on SD can stay in place.

### 4. Copy to SD and verify

Close the game. Copy `..\build-takedown\wiiu_cache` from the PC into
`sd:/wiiu/apps/takedown_weewoou/`. Check the layout below.
Use the same layout on Cemu's virtual SD card.

| Path relative to the app folder | Contents |
| --- | --- |
| `takedown_weewoou.wuhb` | Standard build for launching from Aroma |
| `game/` | Complete extracted disc with `game/default.xbe` |
| `wiiu_cache/` | Cache from the PC containing `video/`, `audio/` and `textures/` directly |

Wiiload sends only the app. Copy the game and cache separately.
After launch, look for `td_video_cache`, `td_pcm_cache` and
`td_texture_cache` in `xr-default-main.log` or the LAN log. These events
confirm cache hits. To test without one category, close the game and
temporarily rename that subfolder. The game uses original data when
a matching cache is unavailable.
