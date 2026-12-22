# GrungeBox

Кроссплатформенный VST3-плагин **GrungeBox** (C++20 / JUCE 8 / CMake) с гибридным движком ударных, заточкой под гранж, альтернативный рок и битбокс, поддержкой Multi-Out в FL Studio и lock-free аудиопотоком.

## Быстрый старт (FL Studio, 3 шага)

1. **Скачайте** `GrungeBox-win64.zip` из [Releases](../../releases) и распакуйте.
2. **Установите**: двойной клик по `install.bat`. Админ-права **не нужны** — плагин ставится в пользовательскую папку VST3 (`%LOCALAPPDATA%\Programs\Common Files\VST3`). Нужна установка «для всех» — запустите от имени администратора с ключом `-SystemWide`.
3. **В FL Studio**: `Options → Manage Plugins → Find installed plugins`, добавьте **GrungeBox** (Synth) на канал микшера, затем в окне плагина: шестерёнка → **VST Wrapper Settings → Processing → Auto map outputs**.

Готово! Ноты **C5–G5** в Piano Roll (MIDI 60–67) запускают 8 пэдов, velocity и choke-группа (`D#5` глушит `E5`) работают. Кнопка **?** в плагине открывает короткую справку, все ручки имеют тултипы, правый клик по пэду — меню загрузки/очистки сэмпла и рандомизации.

> Внутри zip также лежит `GrungeBox.exe` — standalone-версия для быстрого знакомства с китом вне DAW.

### Если Windows блокирует запуск установки

* **«Загрузка скриптов запрещена системной политикой выполнения скриптов»** — вы запустили `install.ps1` напрямую. Используйте `install.bat` (он сам обходит политику) или выполните в консоли из папки с распакованным архивом:
  ```powershell
  powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1
  ```
* **«Защита Windows запретила запуск» / SmartScreen** — нажмите «Дополнительные сведения» → «Выполнить всё равно». Файл можно проверить по хешу из описания релиза.
* **Файлы помечены как скачанные из интернета (Mark of the Web)** — `install.bat` снимает блокировку сам; вручную: `Unblock-File .\install.ps1`.
* **Bypass не помогает** — политика задана администратором домена (AllSigned/RemoteSigned): обратитесь к админу или соберите из исходников (`scripts\build.bat`).

## Структура папок проекта

```text
GrungeBox/
├── CMakeLists.txt
└── Source/
    ├── PluginParameters.h
    ├── PresetManager.h
    ├── PluginProcessor.h
    ├── PluginProcessor.cpp
    ├── PluginEditor.h
    ├── PluginEditor.cpp
    ├── DSP/
    │   ├── SampleData.h
    │   ├── DrumPadVoice.h
    │   └── MasterBusDSP.h
    └── UI/
        ├── GrungeLookAndFeel.h
        ├── Visualizers.h
        └── PadComponent.h
```

В корне репозитория дополнительно: `scripts/build.ps1` (сборка с нуля), `scripts/install.ps1` (установка), `.github/workflows/build-windows.yml` (CI-сборка Windows-бандла).

## Возможности

* **Гибридный движок ударных** — Body Sine/Triangle + Pitch Env + Noise/Transient + DJ LP/HP SVF + Grunge Drive + Sampler Layer + Choke Fade (полностью без аллокаций и блокировок в аудиопотоке).
* **8 пэдов**: KICK, SNARE, CLAP, CLOSED HAT, OPEN HAT, RIM / PERC, TOM / 808, FX / CRASH — с индивидуальными Tune / Decay / Punch / Tone / Drive / Blend / Pan / Volume / Mute / Solo.
* **88 параметров автоматизации** для FL Studio.
* **Multi-Out**: Master + Kick Out + Snare Out + Hats Out + Perc & FX.
* **Сэмплы**: drag-and-drop WAV/AIFF/FLAC на пэд или загрузка через меню правой кнопкой (Sampler Layer + Blend).
* **Мастер-секция**: Transient Shaper → Analog Saturator → Glue Compressor (с индикатором Gain Reduction) → Soft Clipper.
* **5 фабричных пресетов** (Grunge / Alt-Rock / Beatbox / Lo-Fi Fuzz / Industrial) + пользовательские `.xml`-пресеты (кнопка SAVE).
* Осциллограф и стерео VU/Peak-метр в реальном времени; тултипы на всех ручках и кнопка «?» со справкой.

## Сборка из исходников

### Windows (Visual Studio 2022 + CMake) — один скрипт

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

Либо просто двойной клик по `scripts\build.bat`. Скрипт соберёт `GrungeBox.vst3` + standalone и сразу установит плагин в FL Studio. Либо вручную:

```powershell
cmake -S GrungeBox -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target GrungeBox_VST3
```

Готовый бандл: `build\GrungeBox_artefacts\Release\VST3\GrungeBox.vst3`

### macOS (Xcode / Clang + CMake)

```bash
cmake -S GrungeBox -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target GrungeBox_VST3
```

Готовый плагин: `build/GrungeBox_artefacts/Release/VST3/GrungeBox.vst3` → скопируйте в `/Library/Audio/Plug-Ins/VST3/` (или `~/Library/Audio/Plug-Ins/VST3/`).

## Установка и настройка Multi-Out в FL Studio

1. **Скопируйте `.vst3`** (или воспользуйтесь `install.bat`):
* **Windows**: `C:\Program Files\Common Files\VST3\GrungeBox.vst3` (или `%LOCALAPPDATA%\Programs\Common Files\VST3` без админ-прав)
* **macOS**: `/Library/Audio/Plug-Ins/VST3/GrungeBox.vst3`

2. **Просканируйте плагин**: в FL Studio откройте `Options → Manage Plugins → Find installed plugins`. Плагин появится в списке как **GrungeBox** (Synth).
3. **Активируйте Multi-Out на каналы микшера**:
* Назначьте GrungeBox на любой канал микшера (например, Insert 1).
* В окне плагина нажмите на значок шестерёнки (**Detailed settings**) → вкладка **VST Wrapper Settings** → **Processing** → нажмите **Auto map outputs**.
* Выходы автоматически распределятся по соседним каналам микшера: Master, Kick Out, Snare Out, Hats Out, Perc & FX.

4. **Играйте в Piano Roll**: ноты **C5–G5** (внутренние MIDI 60–67) запускают все 8 пэдов, поддерживают Velocity и Choke-группу (`D#5` Closed Hat глушит `E5` Open Hat).

## Примечание о лицензии

Каркас JUCE 8 распространяется по лицензии AGPLv3 или коммерческой [JUCE EULA](https://juce.com/legal/juce-8-licence/). Выберите подходящую лицензию при распространении плагина.
