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
