#pragma once

#include "CoreMinimal.h"

namespace TonemappingPluginV
{
	// Ini section written by UTonemappingPluginVSettings (in DefaultEngine.ini).
	inline const TCHAR* SettingsSection = TEXT("/Script/TonemappingPluginVEditor.TonemappingPluginVSettings");

	// Used when the project has no saved settings. Must match the UPROPERTY defaults.
	constexpr int32 DefaultTonemapMode = 1; // AgX
	constexpr int32 DefaultAgxLook = 3;     // Volker

	/**
	 * Serves the plugin shader, with CUSTOM_TONEMAP_MODE and AGX_LOOK defined at the top,
	 * whenever the engine reads Engine/Shaders/Private/PostProcessCombineLUTs.usf.
	 * The file on disk is never modified.
	 *
	 * Returns true if the served shader changed. The caller must recompile shaders
	 * ("RecompileShaders Changed") for an already-running editor to pick it up.
	 */
	TONEMAPPINGPLUGINV_API bool SetTonemapSettings(int32 TonemapMode, int32 AgxLook);
}
