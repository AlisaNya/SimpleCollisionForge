// Copyright 2026 UnrealEssence. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "SCFEditorUtils.h"

class UStaticMesh;
class USCFToolSettings;

/** Handling of LODs that are separate Static Mesh assets (Name_LOD0, Name_LOD1, ...). */
namespace SCFLODChain
{
	/** "SM_Tree_LOD2" -> Base "SM_Tree", LOD 2. Returns false if the name has no _LOD<number> suffix. */
	bool ParseLODName(const FString& Name, FString& OutBase, int32& OutLOD);

	/**
	 * Looks next to Mesh (same folder) for Base_LOD0, Base_LOD1, ... OutByLOD is indexed by LOD number, gaps are nullptr.
	 * If nothing is found, OutByLOD = { Mesh }.
	 */
	void FindChainByName(UStaticMesh* Mesh, TArray<UStaticMesh*>& OutByLOD);

	/** Collision for each distinct mesh (own analysis per mesh, using the current settings). */
	FSCFResult GenerateForMeshes(const TArray<UStaticMesh*>& Meshes, const USCFToolSettings& S);

	/** Static meshes directly inside a package path such as /Game/Props. */
	void GetMeshesInFolder(const FString& PackagePath, TArray<UStaticMesh*>& Out);

	/** Folders and meshes currently selected in the Content Browser. */
	void GetContentBrowserSelection(TArray<FString>& OutFolders, TArray<UStaticMesh*>& OutMeshes);

	/**
	 * Applies Settings.BatchMode to folders and/or loose meshes.
	 *  ProcessEachMesh: every mesh gets its own collision.
	 *  FolderIsLODChain_*: each folder is ordered by triangle count (most detailed = LOD0), written into
	 *  Settings.LODMeshes, optionally renamed to Name_LODn (asks for confirmation), then collision is built for each.
	 *  Loose meshes (no folder) are always processed separately.
	 */
	FSCFResult RunOnFolders(const TArray<FString>& Folders, const TArray<UStaticMesh*>& LooseMeshes, USCFToolSettings& Settings);
}
