#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TonemappingPluginVSettings.generated.h"

// Values must match CUSTOM_TONEMAP_MODE in PostProcessCombineLUTs.usf.
// Names must match the tables in TonemappingPluginV.cpp, which reads them from the ini at startup.
UENUM()
enum class ETonemappingPluginVTonemapper : uint8
{
	ACES = 0     UMETA(DisplayName = "ACES (Engine Default)"),
	AgX = 1      UMETA(DisplayName = "AgX"),
	Reinhard = 2 UMETA(DisplayName = "Reinhard"),
	Linear = 3   UMETA(DisplayName = "Linear (No Tonemapping)"),
};

// Values must match AGX_LOOK in PostProcessCombineLUTs.usf.
UENUM()
enum class ETonemappingPluginVAgxLook : uint8
{
	Default = 0,
	Golden = 1,
	Punchy = 2,
	Volker = 3,
};

/**
 * Project Settings > Plugins > Tonemapping Plugin V.
 * Saved to DefaultEngine.ini. Changing a value updates the in-memory shader and recompiles it.
 */
UCLASS(config = Engine, defaultconfig, meta = (DisplayName = "Tonemapping Plugin V"))
class UTonemappingPluginVSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UTonemappingPluginVSettings();

	UPROPERTY(config, EditAnywhere, Category = "Tonemapping")
	ETonemappingPluginVTonemapper Tonemapper = ETonemappingPluginVTonemapper::AgX;

	UPROPERTY(config, EditAnywhere, Category = "Tonemapping",
		meta = (EditCondition = "Tonemapper == ETonemappingPluginVTonemapper::AgX", EditConditionHides))
	ETonemappingPluginVAgxLook AgxLook = ETonemappingPluginVAgxLook::Volker;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
