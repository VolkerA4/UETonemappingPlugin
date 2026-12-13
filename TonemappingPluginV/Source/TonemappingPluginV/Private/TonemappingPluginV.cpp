#include "TonemappingPluginV.h"
#include "ShaderOverridePlatformFile.h"
#include "Modules/ModuleManager.h"
#include "Interfaces/IPluginManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogTonemappingPluginV, Log, All);

namespace TonemappingPluginV
{
	// Enum value names as saved in the ini. Must match ETonemappingPluginVTonemapper / ETonemappingPluginVAgxLook,
	// which live in the editor module and aren't available this early in startup.
	static const TCHAR* TonemapperNames[] = { TEXT("ACES"), TEXT("AgX"), TEXT("Reinhard"), TEXT("Linear") };
	static const TCHAR* AgxLookNames[] = { TEXT("Default"), TEXT("Golden"), TEXT("Punchy"), TEXT("Volker") };

	// Removed from the platform file chain at shutdown but never deleted, in case
	// another thread is still inside one of its calls.
	static FShaderOverridePlatformFile* GShaderOverride = nullptr;

	static int32 ReadEnumSetting(const TCHAR* Key, TArrayView<const TCHAR* const> Names, int32 Default)
	{
		FString Value;
		if (!GConfig || !GConfig->GetString(SettingsSection, Key, Value, GEngineIni))
		{
			return Default;
		}

		// Accept "AgX", "ETonemappingPluginVTonemapper::AgX" or "1".
		int32 ScopeIndex;
		if (Value.FindLastChar(TEXT(':'), ScopeIndex))
		{
			Value.RightChopInline(ScopeIndex + 1);
		}
		for (int32 Index = 0; Index < Names.Num(); ++Index)
		{
			if (Value.Equals(Names[Index], ESearchCase::IgnoreCase))
			{
				return Index;
			}
		}
		if (Value.IsNumeric())
		{
			const int32 Index = FCString::Atoi(*Value);
			if (Names.IsValidIndex(Index))
			{
				return Index;
			}
		}

		UE_LOG(LogTonemappingPluginV, Warning, TEXT("Unknown %s value '%s', using default."), Key, *Value);
		return Default;
	}

	static void InstallShaderOverride()
	{
		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("TonemappingPluginV"));
		if (!Plugin.IsValid())
		{
			return;
		}

		const FString Source = FPaths::ConvertRelativePathToFull(
			FPaths::Combine(Plugin->GetBaseDir(), TEXT("Shaders"), TEXT("PostProcessCombineLUTs.usf")));
		const FString Target = FPaths::ConvertRelativePathToFull(
			FPaths::Combine(FPaths::EngineDir(), TEXT("Shaders"), TEXT("Private"), TEXT("PostProcessCombineLUTs.usf")));

		IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
		if (!PlatformFile.FileExists(*Source))
		{
			UE_LOG(LogTonemappingPluginV, Error, TEXT("Could not find override shader: %s"), *Source);
			return;
		}

		GShaderOverride = new FShaderOverridePlatformFile(Target, Source);
		GShaderOverride->Initialize(&PlatformFile, TEXT(""));
		FPlatformFileManager::Get().SetPlatformFile(*GShaderOverride);

		UE_LOG(LogTonemappingPluginV, Log, TEXT("Serving %s in place of %s."), *Source, *Target);
	}

	bool SetTonemapSettings(int32 TonemapMode, int32 AgxLook)
	{
		if (!GShaderOverride)
		{
			return false;
		}

		const FString Prefix = FString::Printf(
			TEXT("// Served in memory by the TonemappingPluginV plugin; the engine file on disk is unchanged.\n")
			TEXT("// Settings: Project Settings > Plugins > Tonemapping Plugin V.\n")
			TEXT("#define CUSTOM_TONEMAP_MODE %d\n")
			TEXT("#define AGX_LOOK %d\n\n"),
			TonemapMode, AgxLook);

		const bool bChanged = GShaderOverride->SetPrefix(Prefix);
		if (bChanged)
		{
			UE_LOG(LogTonemappingPluginV, Log, TEXT("Tonemap mode %d, AgX look %d."), TonemapMode, AgxLook);
		}
		return bChanged;
	}
}

class FTonemappingPluginVModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Cooked builds never compile shaders, so there is nothing to override.
		if (FPlatformProperties::RequiresCookedData())
		{
			return;
		}

		// Runs at PostConfigInit: after the ini files are loaded, but before any
		// shader source is read or hashed.
		TonemappingPluginV::InstallShaderOverride();
		TonemappingPluginV::SetTonemapSettings(
			TonemappingPluginV::ReadEnumSetting(TEXT("Tonemapper"), TonemappingPluginV::TonemapperNames, TonemappingPluginV::DefaultTonemapMode),
			TonemappingPluginV::ReadEnumSetting(TEXT("AgxLook"), TonemappingPluginV::AgxLookNames, TonemappingPluginV::DefaultAgxLook));
	}

	virtual void ShutdownModule() override
	{
		if (TonemappingPluginV::GShaderOverride)
		{
			FPlatformFileManager::Get().RemovePlatformFile(TonemappingPluginV::GShaderOverride);
		}
	}
};

IMPLEMENT_MODULE(FTonemappingPluginVModule, TonemappingPluginV)
