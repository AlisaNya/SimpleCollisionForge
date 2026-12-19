#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class USCFToolSettings;

struct FSCFResult
{
	bool bOk = false;
	int32 Planes = 0;
	int32 Boxes = 0;
	FString Message;
};

namespace SCFEditorUtils
{
	/** Auto mode: whole mesh -> boxes. */
	FSCFResult GenerateAuto(UStaticMesh* Mesh, const USCFToolSettings& S);

	/** Removes boxes named SCF_*; returns how many. */
	int32 RemoveGenerated(UStaticMesh* Mesh);

	// Marker workflow (operates on the selected mesh actor + SCF marker actors in the editor world).
	void SpawnMarker(USCFToolSettings& S);
	FSCFResult SnapMarkers(USCFToolSettings& S);
	FSCFResult BoxFromMarkers(USCFToolSettings& S);
	FSCFResult PlanesFromMarkers(USCFToolSettings& S);
	int32 DeleteAllMarkers();

	void Toast(const FString& Text, bool bSuccess);
}
