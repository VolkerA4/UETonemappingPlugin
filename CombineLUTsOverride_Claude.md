# UE5 Plugin to Override PostProcessCombineLUTs.usf

## User

Hello Claude, can you help me make an Unreal Engine 5 plugin that replaces the existing engine file located at `UE_5.8\Engine\Shaders\Private\PostProcessCombineLUTs.usf` with my custom `PostProcessCombineLUTs.usf` file?

*(Attached: `PostProcessCombineLUTs.usf`)*

## Claude

I built the plugin and packaged it as **CombineLUTsOverride.zip**. It includes your `PostProcessCombineLUTs.usf` (746 lines, which includes `Common.ush`, `PostProcessCommon.ush` and `TonemapCommon.ush`). I haven't compiled it, so expect to fix small things on the first build.

**Why it copies the file instead of remapping it:** Unreal doesn't let a plugin remap the `/Engine/Private/` shader path. The engine already registers that virtual directory, and registering it a second time asserts. The CombineLUTs shader is also hard-wired to `/Engine/Private/PostProcessCombineLUTs.usf` in engine C++. So the plugin copies your file over the engine's file at startup.

**What the plugin does:**
- The module loads at `PostConfigInit`, before any shader file hashes are computed.
- It compares `Plugins/CombineLUTsOverride/Shaders/PostProcessCombineLUTs.usf` against `Engine/Shaders/Private/PostProcessCombineLUTs.usf`.
- If they differ, it saves a one-time backup as `PostProcessCombineLUTs.usf.orig`, clears the read-only flag, and overwrites the engine file.
- Unreal sees the new file contents and recompiles the affected shaders.

**To use it:**
1. Unzip it into `YourProject/Plugins/` and regenerate the project files.
2. Build the project.
3. Launch the editor. The first launch triggers a shader recompile and logs a `LogCombineLUTsOverride` warning when it replaces the file.

**Caveats:**
- **Permissions:** the engine folder must be writable. If it's under `Program Files`, run the editor once as admin, or the write will fail with an error in the log.
- **Shared engine:** this changes the engine install for every project that uses it, and removing the plugin does not restore anything. Delete the plugin and copy the `.orig` file back to undo it.
- **Engine upgrades:** if your custom file was based on one engine version and you move to another, merge your changes into the new engine's file rather than copying the old one over it. The plugin will overwrite whatever is there.
- **Packaged builds:** cooking uses the engine shader source on the machine doing the cook, so cook with the plugin enabled.
- **Source builds:** if you build the engine from source, editing the `.usf` directly in the engine (or a fork) is cleaner than a plugin.

If you'd rather not touch the engine folder at all, the alternative is a source-engine change that points the CombineLUTs shader at a plugin shader path.

### Plugin layout

```
CombineLUTsOverride/
├── CombineLUTsOverride.uplugin
├── Shaders/
│   └── PostProcessCombineLUTs.usf
└── Source/CombineLUTsOverride/
    ├── CombineLUTsOverride.Build.cs
    └── Private/CombineLUTsOverride.cpp
```

### CombineLUTsOverride.uplugin

```json
{
  "FileVersion": 3,
  "Version": 1,
  "VersionName": "1.0",
  "FriendlyName": "Combine LUTs Override",
  "Description": "Replaces Engine/Shaders/Private/PostProcessCombineLUTs.usf with a custom version.",
  "Category": "Rendering",
  "CanContainContent": false,
  "Modules": [
    {
      "Name": "CombineLUTsOverride",
      "Type": "Runtime",
      "LoadingPhase": "PostConfigInit"
    }
  ]
}
```

### CombineLUTsOverride.Build.cs

```csharp
using UnrealBuildTool;

public class CombineLUTsOverride : ModuleRules
{
	public CombineLUTsOverride(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "Projects" });
	}
}
```

### CombineLUTsOverride.cpp

```cpp
#include "Modules/ModuleManager.h"
#include "Interfaces/IPluginManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogCombineLUTsOverride, Log, All);

class FCombineLUTsOverrideModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Runs at PostConfigInit, i.e. before any shader source hashes are computed.
		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("CombineLUTsOverride"));
		if (!Plugin.IsValid())
		{
			return;
		}

		const FString Source = FPaths::ConvertRelativePathToFull(
			FPaths::Combine(Plugin->GetBaseDir(), TEXT("Shaders"), TEXT("PostProcessCombineLUTs.usf")));
		const FString Dest = FPaths::ConvertRelativePathToFull(
			FPaths::Combine(FPaths::EngineDir(), TEXT("Shaders"), TEXT("Private"), TEXT("PostProcessCombineLUTs.usf")));

		TArray<uint8> SourceData, DestData;
		if (!FFileHelper::LoadFileToArray(SourceData, *Source))
		{
			UE_LOG(LogCombineLUTsOverride, Error, TEXT("Could not read override shader: %s"), *Source);
			return;
		}

		// Already installed? Nothing to do.
		if (FFileHelper::LoadFileToArray(DestData, *Dest) && DestData == SourceData)
		{
			UE_LOG(LogCombineLUTsOverride, Log, TEXT("Engine shader already matches override."));
			return;
		}

		// Keep a one-time backup of the original engine file.
		const FString Backup = Dest + TEXT(".orig");
		IFileManager& FM = IFileManager::Get();
		if (!FM.FileExists(*Backup) && FM.FileExists(*Dest))
		{
			FM.Copy(*Backup, *Dest);
		}

		// Engine installs are often read-only.
		FPlatformFileManager::Get().GetPlatformFile().SetReadOnly(*Dest, false);

		if (FM.Copy(*Dest, *Source, /*bReplaceExisting*/ true) == COPY_OK)
		{
			UE_LOG(LogCombineLUTsOverride, Warning, TEXT("Replaced %s with plugin version."), *Dest);
		}
		else
		{
			UE_LOG(LogCombineLUTsOverride, Error, TEXT("Failed to write %s (permissions?)."), *Dest);
		}
	}
};

IMPLEMENT_MODULE(FCombineLUTsOverrideModule, CombineLUTsOverride)
```

## User

Awesome, could you write this conversation to a markdown file?
