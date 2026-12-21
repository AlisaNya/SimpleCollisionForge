#include "SCFSettings.h"

#include "SCFEditorUtils.h"
// #include "SCFLODChain.h"
#include "Engine/StaticMesh.h"

void USCFToolSettings::ApplyPreset()
{
	switch (Preset)
	{
	case ESCFPreset::Rough:
		AngleTolerance = 8.0f; PlaneTolerance = 2.0f; MinPlaneArea = 2500.0f;
		SingleBoxFillRatio = 0.85f; MinOpeningSize = 20.0f; MinBoxSize = 20.0f; MaxBoxesPerPlane = 6;
		break;
	case ESCFPreset::Balanced:
		AngleTolerance = 3.0f; PlaneTolerance = 1.0f; MinPlaneArea = 400.0f;
		SingleBoxFillRatio = 0.92f; MinOpeningSize = 8.0f; MinBoxSize = 8.0f; MaxBoxesPerPlane = 12;
		break;
	case ESCFPreset::Precise:
		AngleTolerance = 1.5f; PlaneTolerance = 0.3f; MinPlaneArea = 50.0f;
		SingleBoxFillRatio = 0.97f; MinOpeningSize = 3.0f; MinBoxSize = 3.0f; MaxBoxesPerPlane = 24;
		break;
	default:
		break;
	}
}

#if WITH_EDITOR
void USCFToolSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	if (PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(USCFToolSettings, Preset))
	{
		ApplyPreset();
	}
}
#endif

SCF::FParams USCFToolSettings::MakeParams() const
{
	SCF::FParams P;
	P.AngleToleranceDeg = AngleTolerance;
	P.PlaneTolerance = PlaneTolerance;
	P.MinPlaneArea = MinPlaneArea;
	P.bMergeCoplanarClusters = bMergeCoplanarPatches;
	P.SingleBoxFillRatio = SingleBoxFillRatio;
	P.MinFeatureSize = MinOpeningSize;
	P.MinRectSize = MinBoxSize;
	P.MaxBoxesPerPlane = MaxBoxesPerPlane;
	P.MaxPlanes = MaxPlanes;
	switch (ShapeMode)
	{
	case ESCFShapeMode::BoxesOnly:    P.ShapeMode = SCF::EShapeMode::Boxes; break;
	case ESCFShapeMode::ConvexPieces: P.ShapeMode = SCF::EShapeMode::Convex; break;
	default:                          P.ShapeMode = SCF::EShapeMode::Triangles; break;
	}
	P.bMergeTrianglesToBoxes = bMergeTrianglesToBoxes;
	P.MaxShapesPerPlane = MaxShapesPerPlane;
	P.MaxShapeSize = bSplitLargeShapes ? MaxShapeSize : 0.0;
	P.MaxHullVertices = MaxHullVertices;
	return P;
}

SCF::EThicknessMode USCFToolSettings::GetThicknessMode(ESCFThicknessMode M) const
{
	switch (M)
	{
	case ESCFThicknessMode::Centered: return SCF::EThicknessMode::Centered;
	case ESCFThicknessMode::InFront:  return SCF::EThicknessMode::InFront;
	default:                          return SCF::EThicknessMode::Behind;
	}
}

void USCFToolSettings::GenerateAuto()
{
	if (!TargetMesh)
	{
		SCFEditorUtils::Toast(TEXT("Pick a Target Mesh first."), false);
		return;
	}
	const FSCFResult R = SCFEditorUtils::GenerateAuto(TargetMesh, *this);
	SCFEditorUtils::Toast(R.Message, R.bOk);
}

void USCFToolSettings::FindLODsByName()
{
	// if (!TargetMesh) { SCFEditorUtils::Toast(TEXT("Pick a Target Mesh first."), false); return; }
	// TArray<UStaticMesh*> Found;
	// SCFLODChain::FindChainByName(TargetMesh, Found);
	// LODMeshes.Reset();
	// int32 Count = 0;
	// for (UStaticMesh* M : Found) { LODMeshes.Add(M); if (M) { ++Count; } }
	// SCFEditorUtils::Toast(FString::Printf(TEXT("Found %d mesh(es) for the LOD chain of %s (by name Name_LODn)."), Count, *TargetMesh->GetName()), Count > 0);
}

void USCFToolSettings::GenerateForLODChain()
{
	// if (LODMeshes.Num() == 0)
	// {
	// 	if (!TargetMesh) { SCFEditorUtils::Toast(TEXT("Pick a Target Mesh or fill 'LOD Meshes'."), false); return; }
	// 	FindLODsByName();
	// }
	// TArray<UStaticMesh*> Meshes;
	// for (UStaticMesh* M : LODMeshes) { if (M) { Meshes.AddUnique(M); } }
	// if (Meshes.Num() == 0 && TargetMesh) { Meshes.Add(TargetMesh); } // no LOD meshes found: at least the one we have
	// const FSCFResult R = SCFLODChain::GenerateForMeshes(Meshes, *this);
	// SCFEditorUtils::Toast(R.Message, R.bOk);
}

void USCFToolSettings::RunOnFolder()
{
	// const FSCFResult R = SCFLODChain::RunOnFolders({ BatchFolder.Path }, {}, *this);
	// SCFEditorUtils::Toast(R.Message, R.bOk);
}

void USCFToolSettings::RunOnContentBrowserSelection()
{
	// TArray<FString> Folders;
	// TArray<UStaticMesh*> Meshes;
	// SCFLODChain::GetContentBrowserSelection(Folders, Meshes);
	// const FSCFResult R = SCFLODChain::RunOnFolders(Folders, Meshes, *this);
	// SCFEditorUtils::Toast(R.Message, R.bOk);
}

void USCFToolSettings::RemoveGeneratedBoxes()
{
	const int32 N = SCFEditorUtils::RemoveGenerated(TargetMesh);
	SCFEditorUtils::Toast(FString::Printf(TEXT("Removed %d generated box(es)."), N), N > 0);
}

void USCFToolSettings::SpawnMarker()
{
	SCFEditorUtils::SpawnMarker(*this);
}

void USCFToolSettings::SnapMarkersToVertices()
{
	const FSCFResult R = SCFEditorUtils::SnapMarkers(*this);
	SCFEditorUtils::Toast(R.Message, R.bOk);
}

void USCFToolSettings::CreateBoxFromMarkers()
{
	const FSCFResult R = SCFEditorUtils::BoxFromMarkers(*this);
	SCFEditorUtils::Toast(R.Message, R.bOk);
}

void USCFToolSettings::CreatePlanesFromMarkers()
{
	const FSCFResult R = SCFEditorUtils::PlanesFromMarkers(*this);
	SCFEditorUtils::Toast(R.Message, R.bOk);
}

void USCFToolSettings::DeleteAllMarkers()
{
	const int32 N = SCFEditorUtils::DeleteAllMarkers();
	SCFEditorUtils::Toast(FString::Printf(TEXT("Deleted %d marker(s)."), N), true);
}
