#include "TonemappingPluginVSettings.h"
#include "TonemappingPluginV.h"
#include "Engine/Engine.h"

UTonemappingPluginVSettings::UTonemappingPluginVSettings()
{
	CategoryName = TEXT("Plugins");
	SectionName = TEXT("Tonemapping Plugin V");
}

#if WITH_EDITOR
void UTonemappingPluginVSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// Pass the values directly rather than re-reading the ini, which may not be saved yet.
	if (TonemappingPluginV::SetTonemapSettings((int32)Tonemapper, (int32)AgxLook) && GEngine)
	{
		// Flushes the shader file cache so the new contents are read, then recompiles FLUTBlenderCS.
		GEngine->Exec(nullptr, TEXT("RecompileShaders Changed"));
	}
}
#endif
