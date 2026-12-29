// Copyright 2026 UnrealEssence. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class USCFToolSettings;

/**
 * Detail presets stored as small text files:  <Project>/Config/SimpleCollisionForge/Presets/<Name>.scfpreset
 * (one 'Property=Value' line per tuning property). Edit them by hand, copy them between projects, or commit them to source control.
 * Five defaults are written the first time the folder does not exist yet.
 */
namespace SCFPresets
{
	FString GetFolder();

	/** Writes the five default presets if the folder does not exist yet. */
	void EnsureDefaults();

	/** Names of all preset files (without extension), default ones in detail order first. */
	TArray<FString> ListNames();

	bool Load(const FString& Name, USCFToolSettings& Settings, FString& OutError);
	bool Save(const FString& Name, const USCFToolSettings& Settings, FString& OutError);
	bool Delete(const FString& Name);

	/** Removes characters that are not allowed in a file name. */
	FString SanitizeName(const FString& Raw);
}