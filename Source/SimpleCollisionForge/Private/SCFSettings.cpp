#include "SCFSettings.h"

#include "SCFEditorUtils.h"
#include "Engine/StaticMesh.h"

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
