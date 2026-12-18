<p align="center"><img src="docs/images/banner.png" alt="Llama Slate" width="100%"></p>

**Llama Slate** is a small Windows control panel for a local [llama.cpp](https://github.com/ggml-org/llama.cpp)
server. It shows what is loaded, what each slot is doing, how fast, and how the GPU is holding up, in a
window you can leave in a corner of the screen.

<p align="center"><img src="docs/images/screens.png" alt="Dashboard, GPU and controls, settings check" width="100%"></p>

## Features
- **Model:** the loaded preset, its quant, slots × context, vision support and file.
- **Slots:** idle, reading a prompt (with progress) or writing; live tokens/s; context in use; the speeds
  of the last finished request. A slot that stays busy without new tokens for 60 s is flagged.
- **Graphs:** writing speed per slot, GPU load and VRAM over the last 5 minutes.
- **GPU:** VRAM, load, temperature, power, fan and clocks, read from the NVIDIA driver.
- **Processes:** memory and CPU of the llama.cpp processes only.
- **Controls:** unload, load a model, restart, stop and start, each with a confirm step that warns when a
  slot is busy.
- **Settings (view only):** every preset in plain language, plus a check that your clients use the same
  model, context, slot and reasoning level as the preset.
- Five colour themes, dark / light / system, always on top. One copy at a time, no pop-ups, logs to a file.

## Requirements
- Windows 10 or 11, 64-bit.
- llama.cpp `llama-server` in router mode (`--models-preset`), optionally a second server for embeddings.
- An NVIDIA GPU for the GPU readings (everything else works without one).

## Setup
Settings live in `%LOCALAPPDATA%\Llama Slate\settings.json`. The defaults match the author's setup; change
any of these keys to match yours:

| Key | Default | What it is |
|---|---|---|
| `routerUrl` | `http://127.0.0.1:22440` | The llama.cpp router |
| `embedUrl` | `http://127.0.0.1:22441` | The embedding server |
| `routerExe`, `embedExe` | `Tony_Shared_LlamaCpp.exe`, `Tony_Shared_LlamaEmbed.exe` | Process names, for memory, CPU and Stop |
| `routerLog` | `…\tony\logs\router.log` | Router log (`--log-file`), for live and last-request speeds |
| `presetsFile` | `…\tony\models.ini` | The `--models-preset` file |
| `startScript` | `…\tony\Start-LlamaCpp.ps1` | Script the Start button runs |
| `slotNames` | `["Tony", "Hindsight"]` | Who uses slot 0, 1, … |
| `hermesConfig`, `hindsightEnv` | Hermes Agent and Hindsight files | Read for the settings check |

## Build
Needs Visual Studio 2022 Build Tools and Qt 6.8 (MSVC 2022 64-bit); paths are in `scripts\env.bat`.
```
scripts\build.bat                      :: builds into build\release and checks every DLL is there
powershell -File scripts\selftest.ps1  :: hidden run against pretend servers; presses every button
powershell -File scripts\snapshot.ps1  :: hidden, read-only run against your real servers
powershell -File scripts\install.ps1   :: copies the tested build to dist\LlamaSlate
powershell -File scripts\make-shortcuts.ps1  :: Desktop and Start menu shortcuts
```

## License
MIT. Built with Qt (LGPL-3.0, linked dynamically).
