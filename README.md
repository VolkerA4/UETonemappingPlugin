# Tonemapping Plugin V

Unreal Engine 5 plugin that replaces the engine's `PostProcessCombineLUTs.usf` with a custom version that adds AgX, Reinhard and Linear tonemappers alongside the engine's ACES. The engine's files on disk are never modified.

## Install

1. Copy `TonemappingPluginV/` into `YourProject/Plugins/` and regenerate project files.
2. Build the project and launch the editor. The first launch recompiles the affected shaders.

## Choosing a tonemapper

Open **Project Settings > Plugins > Tonemapping Plugin V**:

| Setting | Options |
|---|---|
| Tonemapper | ACES (engine default), AgX, Reinhard, Linear (no tonemapping) |
| AgX Look (AgX only) | Default, Golden, Punchy, Volker |

![Tonemapping Plugin V in Project Settings, with Tonemapper set to AgX and Agx Look set to Volker](images/project-settings.png)

Changing a setting runs `RecompileShaders Changed`, so the result shows up in the viewport without restarting. The values are saved to `Config/DefaultEngine.ini`:

```ini
[/Script/TonemappingPluginVEditor.TonemappingPluginVSettings]
Tonemapper=AgX
AgxLook=Volker
```

## Comparison

The same scene at different times of day under different tonemapper settings:

![Grid comparing the same scene at different times of day under different tonemapper settings](images/tonemapper-comparison.webp)

## Editing the shader

Edit `TonemappingPluginV/Shaders/PostProcessCombineLUTs.usf`, then run `RecompileShaders Changed` in the editor console. The plugin re-reads the file whenever the engine loads it, so no restart is needed.

## How it works

Unreal doesn't let a plugin remap `/Engine/Private/`, and the CombineLUTs shader is hard-wired to `/Engine/Private/PostProcessCombineLUTs.usf`. So at `PostConfigInit` (before any shader source is read) the runtime module adds a thin layer on top of the engine's file system (`FShaderOverridePlatformFile`). When the engine reads `Engine/Shaders/Private/PostProcessCombineLUTs.usf`, that layer returns the plugin's shader instead, with `#define CUSTOM_TONEMAP_MODE` / `#define AGX_LOOK` added at the top from the ini. Every other file access passes straight through.

Shader preprocessing happens in the editor process, so the shader compile workers only ever see the plugin's version.

## Caveats

- **Engine upgrades:** the plugin shader is a modified copy of one engine version's file. When you move to a new engine version, merge your changes into that version's file.
- **Packaged builds:** shaders are compiled at cook time, so cook with the plugin enabled and the settings you want. Cooked games don't compile shaders, so the runtime module does nothing in them.
- **Earlier versions of this plugin** overwrote the engine file and kept a backup as `Engine/Shaders/Private/PostProcessCombineLUTs.usf.orig`. If that backup exists, copy it back over `PostProcessCombineLUTs.usf` to restore the engine.

`CombineLUTsOverride_Claude.md` holds the notes from the original design conversation, from when the plugin was called CombineLUTsOverride.
