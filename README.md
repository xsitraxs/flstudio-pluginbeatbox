# GrungeBox

Кроссплатформенный VST3-плагин **GrungeBox** (C++20 / JUCE 8 / CMake) с гибридным движком ударных, заточкой под гранж, альтернативный рок и битбокс, поддержкой Multi-Out в FL Studio и lock-free аудиопотоком.

## 1. Структура папок проекта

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

## Возможности

* **Гибридный движок ударных** — Body Sine/Triangle + Pitch Env + Noise/Transient + DJ LP/HP SVF + Grunge Drive + Sampler Layer + Choke Fade (полностью без аллокаций и блокировок в аудиопотоке).
* **8 пэдов**: KICK, SNARE, CLAP, CLOSED HAT, OPEN HAT, RIM / PERC, TOM / 808, FX / CRASH — с индивидуальными Tune / Decay / Punch / Tone / Drive / Blend / Pan / Volume / Mute / Solo.
* **88 параметров автоматизации** для FL Studio.
* **Multi-Out**: Master + Kick Out + Snare Out + Hats Out + Perc & FX.
* **Drag-and-Drop** WAV/AIFF сэмплов прямо на пэд (Sampler Layer + Blend).
* **Мастер-секция**: Transient Shaper → Analog Saturator → Glue Compressor (с индикатором Gain Reduction) → Soft Clipper.
* **5 фабричных пресетов** (Grunge / Alt-Rock / Beatbox / Lo-Fi Fuzz / Industrial) + пользовательские `.xml`-пресеты.
* Осциллограф и стерео VU/Peak-метр в реальном времени.

## 2. Сборка и установка в FL Studio

### Сборка на Windows (Visual Studio 2022 + CMake)

1. Установите **Visual Studio 2022** (рабочая нагрузка *«Разработка классических приложений на C++»*), **CMake** и **Git**.
2. Откройте терминал (`PowerShell` или `Developer Command Prompt`) в корневой папке `GrungeBox/` и выполните:
```bash
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target GrungeBox_VST3
```

3. Готовый бандл появится по пути:
`build\GrungeBox_artefacts\Release\VST3\GrungeBox.vst3`

### Сборка на macOS (Xcode / Clang + CMake)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target GrungeBox_VST3
```

Готовый плагин: `build/GrungeBox_artefacts/Release/VST3/GrungeBox.vst3`

### Установка и настройка Multi-Out в FL Studio

1. **Скопируйте `.vst3`**:
* **Windows**: `C:\Program Files\Common Files\VST3\GrungeBox.vst3`
* **macOS**: `/Library/Audio/Plug-Ins/VST3/GrungeBox.vst3`

2. **Просканируйте плагин**: в FL Studio откройте `Options → Manage Plugins → Find installed plugins`. Плагин появится в списке как **GrungeBox** (Synth).
3. **Активируйте Multi-Out на каналы микшера**:
* Назначьте GrungeBox на любой канал микшера (например, Insert 1).
* В окне плагина нажмите на значок шестерёнки (**Detailed settings**) → вкладка **VST Wrapper Settings** → **Processing** → нажмите **Auto map outputs**.
* Выходы автоматически распределятся по соседним каналам микшера: Master, Kick Out, Snare Out, Hats Out, Perc & FX.

4. **Играйте в Piano Roll**: ноты **C5–G5** (внутренние MIDI 60–67) запускают все 8 пэдов, поддерживают Velocity и Choke-группу (`D#5` Closed Hat глушит `E5` Open Hat).
