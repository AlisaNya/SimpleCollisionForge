#pragma once

#include "CoreMinimal.h"
#include "Core/SCFCore.h"

class UStaticMesh;
class UStaticMeshComponent;
class USCFToolSettings;

struct FSCFResult
{
	bool bOk = false;
	int32 Planes = 0;
	int32 Boxes = 0;   // all shapes added (boxes + convex prisms)
	int32 Convex = 0;  // of which convex prisms
	FString Message;
};

namespace SCFEditorUtils
{
	/** Auto mode: whole mesh -> boxes. */
	FSCFResult GenerateAuto(UStaticMesh* Mesh, const USCFToolSettings& S);

	/** Removes boxes named SCF_*; returns how many. */
	int32 RemoveGenerated(UStaticMesh* Mesh);

	// ---- shared building blocks (used by the buttons and by the viewport pick mode) ----
	bool ExtractMeshForTool(UStaticMesh* Mesh, int32 LOD, TArray<FVector>& OutPos, TArray<int32>& OutIdx, FString& OutError);

	/** The LOD that will really be analysed for a requested Source LOD (-1 = mesh's LOD For Collision). */
	int32 ResolveSourceLOD(UStaticMesh* Mesh, int32 RequestedLOD);

	/**
	 * With SourceLOD = -1: planes of PrimaryLOD that are not confirmed by every other LOD.
	 * Writes a per-plane report to the log. Empty result when the mode is off or the mesh has one LOD.
	 */
	void FindLODDisagreements(UStaticMesh* Mesh, int32 PrimaryLOD, const SCF::FPlaneSet& Set, const TArray<int32>& ClusterIds,
		const USCFToolSettings& S, TArray<int32>& OutRejected);

	/** First selected (non-marker) actor's static mesh component, or null. */
	UStaticMeshComponent* GetSelectedMeshComponent();

	/** One box through 3+ points given in mesh-local space. */
	FSCFResult AddBoxFromLocalPoints(UStaticMesh* Mesh, const TArray<FVector>& LocalPoints, const USCFToolSettings& S);

	/** Boxes for the given planes of an already analysed set. */
	FSCFResult AddBoxesFromPlanes(UStaticMesh* Mesh, const SCF::FPlaneSet& Set, const TArray<int32>& ClusterIds,
		const SCF::FParams& Params, const USCFToolSettings& S, const TCHAR* NameTag, bool bAllowClean);

	// ---- marker workflow (selected mesh actor + SCF marker actors in the editor world) ----
	void SpawnMarker(USCFToolSettings& S);
	FSCFResult SnapMarkers(USCFToolSettings& S);
	FSCFResult BoxFromMarkers(USCFToolSettings& S);
	FSCFResult PlanesFromMarkers(USCFToolSettings& S);
	int32 DeleteAllMarkers();

	void Toast(const FString& Text, bool bSuccess);
}
