// Copyright 2026 UnrealEssence. All Rights Reserved.

#include "SCFPickMode.h"

#include "SCFEditorUtils.h"
#include "SCFSettings.h"

#include "CanvasTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "EditorModeManager.h"
#include "EditorViewportClient.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "SceneManagement.h"

const FEditorModeID USCFPickMode::EM_ID = TEXT("EM_SCFPickMode");

namespace
{
	constexpr double GPickPixels = 12.0; // vertex pick tolerance in screen pixels

	FLinearColor ColorForCluster(int32 Cluster)
	{
		return FLinearColor::MakeFromHSV8(static_cast<uint8>((Cluster * 47) & 255), 170, 255);
	}
}

USCFPickMode::USCFPickMode()
{
	// UEdMode subclasses are discovered by the engine; Info is what registers this one (hidden from the Modes toolbar).
	Info = FEditorModeInfo(EM_ID, NSLOCTEXT("SimpleCollisionForge", "PickMode", "SCF Pick"), FSlateIcon(), false);
}

void USCFPickMode::Enter()
{
	Super::Enter();
	Comp = SCFEditorUtils::GetSelectedMeshComponent();
	Mesh = Comp.IsValid() ? Comp->GetStaticMesh() : nullptr;
	ClearPicks();
	Excluded.Reset();
	bShowPreview = true;
	Rebuild();
	if (bValid)
	{
		SCFEditorUtils::Toast(TEXT("SCF pick mode: LMB vertex, Shift+LMB plane, Enter = create, A = auto, Esc = exit."), true);
	}
	else
	{
		SCFEditorUtils::Toast(TEXT("SCF pick mode: select a Static Mesh actor first."), false);
	}
}

void USCFPickMode::Exit()
{
	bValid = false;
	Pos.Reset();
	Idx.Reset();
	Auto.Reset();
	PickRectCache.Reset();
	ClearPicks();
	Excluded.Reset();
	Set = SCF::FPlaneSet();
	if (GEditor) { GEditor->RedrawAllViewports(); }
	Super::Exit();
}

void USCFPickMode::Rebuild()
{
	bValid = false;
	Pos.Reset();
	Idx.Reset();
	Auto.Reset();
	PickRectCache.Reset();
	Set = SCF::FPlaneSet();

	USCFToolSettings* S = GetMutableDefault<USCFToolSettings>();
	UStaticMesh* M = Mesh.Get();
	if (!M || !Comp.IsValid()) { return; }

	FString Err;
	if (!SCFEditorUtils::ExtractMeshForTool(M, S->SourceLOD, Pos, Idx, Err))
	{
		SCFEditorUtils::Toast(Err, false);
		return;
	}

	AutoParams = S->MakeParams();
	SCF::FParams Relaxed = AutoParams;
	Relaxed.MinPlaneArea = 0.0;
	Relaxed.MinRectSize = 0.5;
	Relaxed.MaxPlanes = 1000000;
	SCF::Analyze(Pos, Idx, Relaxed, Set);

	// clusters are sorted by area (desc), so the auto-filter is a prefix
	for (int32 ci = 0; ci < Set.Clusters.Num(); ++ci)
	{
		if (Set.Clusters[ci].Area < AutoParams.MinPlaneArea) { break; }
		if (Auto.Num() >= AutoParams.MaxPlanes) { break; }
		if (S->bSkipDownFacingPlanes && Set.Clusters[ci].Normal.Z < -0.7) { continue; }
		FAutoEntry E;
		E.Cluster = ci;
		SCF::BuildShapes(Set, ci, AutoParams, E.Rects, E.Polys);
		Auto.Add(MoveTemp(E));
	}

	// LOD agreement: planes that other LODs do not confirm start out excluded (red). Ctrl+LMB brings them back.
	Excluded.Reset();
	if (S->SourceLOD < 0)
	{
		TArray<int32> Ids;
		for (const FAutoEntry& E : Auto) { Ids.Add(E.Cluster); }
		TArray<int32> Rejected;
		SCFEditorUtils::FindLODDisagreements(M, SCFEditorUtils::ResolveSourceLOD(M, S->SourceLOD), Set, Ids, *S, Rejected);
		for (const int32 Id : Rejected) { Excluded.Add(Id); }
		if (Rejected.Num() > 0)
		{
			SCFEditorUtils::Toast(FString::Printf(TEXT("%d plane(s) not present in all LODs are excluded (red)."), Rejected.Num()), true);
		}
	}
	bValid = true;
}

const TArray<SCF::FPlaneRect>& USCFPickMode::GetPickRects(int32 Cluster)
{
	if (TArray<SCF::FPlaneRect>* Found = PickRectCache.Find(Cluster))
	{
		return *Found;
	}
	SCF::FParams Relaxed = AutoParams;
	Relaxed.MinPlaneArea = 0.0;
	Relaxed.MinRectSize = 0.5;
	TArray<SCF::FPlaneRect> Rects;
	SCF::BuildRects(Set, Cluster, Relaxed, Rects);
	return PickRectCache.Add(Cluster, MoveTemp(Rects));
}

const USCFPickMode::FAutoEntry* USCFPickMode::FindAutoEntry(int32 Cluster) const
{
	for (const FAutoEntry& E : Auto)
	{
		if (E.Cluster == Cluster) { return &E; }
	}
	return nullptr;
}

void USCFPickMode::Redraw(FEditorViewportClient* VC)
{
	if (VC) { VC->Invalidate(false, false); }
	else if (GEditor) { GEditor->RedrawAllViewports(); }
}

void USCFPickMode::UpdateHover(FEditorViewportClient* VC)
{
	bHoverVertex = false;
	HoverCluster = -1;
	if (!bValid || !VC || !VC->Viewport || VC->IsOrtho() || !Comp.IsValid()) { return; }

	const FViewportCursorLocation Cursor = VC->GetCursorWorldLocationFromMousePos();
	const FVector Origin = Cursor.GetOrigin();
	const FVector Dir = Cursor.GetDirection().GetSafeNormal();

	const FTransform& XF = Comp->GetComponentTransform();

	// vertex (world space, angular tolerance = GPickPixels screen pixels)
	const double SizeX = FMath::Max(1.0, (double)VC->Viewport->GetSizeXY().X);
	const double TolAngle = GPickPixels * FMath::DegreesToRadians((double)VC->ViewFOV) / SizeX;
	TArray<FVector> World;
	World.Reserve(Set.Positions.Num());
	for (const FVector& P : Set.Positions) { World.Add(XF.TransformPosition(P)); }
	const int32 Vi = SCF::PickVertexNearRay(World, Origin, Dir, TolAngle);
	if (Vi >= 0)
	{
		bHoverVertex = true;
		HoverLocal = Set.Positions[Vi];
	}

	// plane (ray in mesh space)
	const FVector OL = XF.InverseTransformPosition(Origin);
	const FVector DL = XF.InverseTransformVector(Dir);
	double T = 0.0;
	const int32 Tri = SCF::PickTriangle(Set, OL, DL, T);
	if (Tri >= 0)
	{
		HoverCluster = Set.TriCluster[Tri];
	}
}

bool USCFPickMode::MouseMove(FEditorViewportClient* VC, FViewport* Viewport, int32 X, int32 Y)
{
	if (bValid)
	{
		UpdateHover(VC);
		Redraw(VC);
	}
	return false;
}

bool USCFPickMode::InputKey(FEditorViewportClient* VC, FViewport* Viewport, FKey Key, EInputEvent Event)
{
	if (!bValid || !Viewport) { return false; }

	const bool bAlt = Viewport->KeyState(EKeys::LeftAlt) || Viewport->KeyState(EKeys::RightAlt);
	const bool bShift = Viewport->KeyState(EKeys::LeftShift) || Viewport->KeyState(EKeys::RightShift);
	const bool bCtrl = Viewport->KeyState(EKeys::LeftControl) || Viewport->KeyState(EKeys::RightControl);
	const bool bRMB = Viewport->KeyState(EKeys::RightMouseButton);

	if (Key == EKeys::LeftMouseButton)
	{
		if (Event == IE_Released && bConsumedLMB)
		{
			bConsumedLMB = false;
			return true;
		}
		if (Event != IE_Pressed || bAlt || bRMB || !VC || VC->IsOrtho()) { return false; }

		UpdateHover(VC);
		if (bCtrl)
		{
			if (HoverCluster >= 0 && FindAutoEntry(HoverCluster))
			{
				if (Excluded.Contains(HoverCluster)) { Excluded.Remove(HoverCluster); } else { Excluded.Add(HoverCluster); }
			}
		}
		else if (bShift)
		{
			if (HoverCluster >= 0)
			{
				if (PickedPlanes.Contains(HoverCluster))
				{
					PickedPlanes.Remove(HoverCluster);
					PickOrder.Remove(HoverCluster);
				}
				else
				{
					PickedPlanes.Add(HoverCluster);
					PickOrder.Add(HoverCluster);
				}
			}
		}
		else if (bHoverVertex)
		{
			PickedLocal.Add(HoverLocal);
			PickOrder.Add(-1);
		}
		bConsumedLMB = true;
		Redraw(VC);
		return true;
	}

	if (Event != IE_Pressed || bRMB || bAlt) { return false; }

	if (Key == EKeys::Enter)      { CommitPicks(); Redraw(VC); return true; }
	if (Key == EKeys::A && !bCtrl) { AutoAll(); Redraw(VC); return true; }
	if (Key == EKeys::BackSpace)  { UndoLast(); Redraw(VC); return true; }
	if (Key == EKeys::C && !bCtrl) { ClearPicks(); Redraw(VC); return true; }
	if (Key == EKeys::P && !bCtrl) { bShowPreview = !bShowPreview; Redraw(VC); return true; }
	if (Key == EKeys::R && !bCtrl) { Rebuild(); Redraw(VC); return true; }
	if (Key == EKeys::Escape)
	{
		GLevelEditorModeTools().DeactivateMode(EM_ID);
		return true;
	}
	return false;
}

void USCFPickMode::UndoLast()
{
	if (PickOrder.Num() == 0) { return; }
	const int32 Last = PickOrder.Pop();
	if (Last < 0)
	{
		if (PickedLocal.Num() > 0) { PickedLocal.Pop(); }
	}
	else
	{
		PickedPlanes.Remove(Last);
	}
}

void USCFPickMode::ClearPicks()
{
	PickedLocal.Reset();
	PickedPlanes.Reset();
	PickOrder.Reset();
}

void USCFPickMode::CommitPicks()
{
	UStaticMesh* M = Mesh.Get();
	if (!bValid || !M) { return; }
	const USCFToolSettings* S = GetDefault<USCFToolSettings>();

	bool bAny = false;
	bool bAllOk = true;
	FString Msg;

	if (PickedLocal.Num() >= 3)
	{
		const FSCFResult R = SCFEditorUtils::AddBoxFromLocalPoints(M, PickedLocal, *S);
		Msg += R.Message + TEXT(" ");
		bAny = true;
		bAllOk &= R.bOk;
	}
	else if (PickedLocal.Num() > 0)
	{
		Msg += TEXT("Need 3+ vertices for a box. ");
		bAllOk = false;
	}
	if (PickedPlanes.Num() > 0)
	{
		SCF::FParams Relaxed = AutoParams;
		Relaxed.MinPlaneArea = 0.0;
		Relaxed.MinRectSize = 0.5;
		const FSCFResult R = SCFEditorUtils::AddBoxesFromPlanes(M, Set, PickedPlanes, Relaxed, *S, TEXT("SCF_Plane"), false);
		Msg += R.Message;
		bAny = true;
		bAllOk &= R.bOk;
	}
	if (!bAny && Msg.IsEmpty())
	{
		Msg = TEXT("Nothing picked.");
		bAllOk = false;
	}
	SCFEditorUtils::Toast(Msg, bAllOk);
	if (bAllOk && bAny) { ClearPicks(); }
}

void USCFPickMode::AutoAll()
{
	UStaticMesh* M = Mesh.Get();
	if (!bValid || !M) { return; }
	const USCFToolSettings* S = GetDefault<USCFToolSettings>();

	TArray<int32> Ids;
	for (const FAutoEntry& E : Auto)
	{
		if (!Excluded.Contains(E.Cluster)) { Ids.Add(E.Cluster); }
	}
	if (Ids.Num() == 0)
	{
		SCFEditorUtils::Toast(TEXT("No planes to build (all excluded or filtered)."), false);
		return;
	}
	const FSCFResult R = SCFEditorUtils::AddBoxesFromPlanes(M, Set, Ids, AutoParams, *S, TEXT("SCF_Auto"), true);
	SCFEditorUtils::Toast(R.Message, R.bOk);
}

void USCFPickMode::DrawRectWorld(FPrimitiveDrawInterface* PDI, const SCF::FPlaneRect& R, const FLinearColor& Color, float Thickness) const
{
	if (!Comp.IsValid()) { return; }
	const FTransform& XF = Comp->GetComponentTransform();
	const FVector U = R.AxisU * R.HalfU;
	const FVector V = R.AxisV * R.HalfV;
	const FVector C[4] =
	{
		XF.TransformPosition(R.Center - U - V),
		XF.TransformPosition(R.Center + U - V),
		XF.TransformPosition(R.Center + U + V),
		XF.TransformPosition(R.Center - U + V)
	};
	for (int32 i = 0; i < 4; ++i)
	{
		PDI->DrawLine(C[i], C[(i + 1) % 4], Color, SDPG_Foreground, Thickness);
	}
	// small normal tick so the 'Behind' direction is visible
	const FVector Mid = XF.TransformPosition(R.Center);
	const FVector Tip = XF.TransformPosition(R.Center + R.Normal * FMath::Min(R.HalfU, R.HalfV) * 0.25);
	PDI->DrawLine(Mid, Tip, Color, SDPG_Foreground, Thickness);
}

void USCFPickMode::Render(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI)
{
	if (!bValid || !PDI || !Comp.IsValid()) { return; }
	const FTransform& XF = Comp->GetComponentTransform();

	if (bShowPreview)
	{
		for (const FAutoEntry& E : Auto)
		{
			const bool bExcluded = Excluded.Contains(E.Cluster);
			const bool bPicked = PickedPlanes.Contains(E.Cluster);
			const FLinearColor Col = bExcluded ? FLinearColor(1.f, 0.1f, 0.1f) : (bPicked ? FLinearColor(0.f, 1.f, 1.f) : ColorForCluster(E.Cluster));
			for (const SCF::FPlaneRect& R : E.Rects)
			{
				DrawRectWorld(PDI, R, Col, bExcluded ? 0.5f : 1.0f);
			}
			for (const SCF::FPlanePoly& Poly : E.Polys)
			{
				const int32 N = Poly.Verts.Num();
				for (int32 i = 0; i < N; ++i)
				{
					PDI->DrawLine(XF.TransformPosition(Poly.Verts[i]), XF.TransformPosition(Poly.Verts[(i + 1) % N]), Col, SDPG_Foreground, bExcluded ? 0.5f : 1.0f);
				}
			}
		}
	}

	// picked planes that are not part of the auto preview
	for (const int32 Cl : PickedPlanes)
	{
		if (FindAutoEntry(Cl) && bShowPreview) { continue; }
		for (const SCF::FPlaneRect& R : GetPickRects(Cl))
		{
			DrawRectWorld(PDI, R, FLinearColor(0.f, 1.f, 1.f), 2.0f);
		}
	}

	// hovered plane
	if (HoverCluster >= 0)
	{
		for (const SCF::FPlaneRect& R : GetPickRects(HoverCluster))
		{
			DrawRectWorld(PDI, R, FLinearColor::White, 2.5f);
		}
	}

	// picked vertices + the rectangle they would produce
	for (const FVector& P : PickedLocal)
	{
		PDI->DrawPoint(XF.TransformPosition(P), FLinearColor(1.f, 0.5f, 0.f), 14.f, SDPG_Foreground);
	}
	if (PickedLocal.Num() >= 3)
	{
		SCF::FPlaneRect R;
		if (SCF::FitRectToPoints(PickedLocal, R))
		{
			DrawRectWorld(PDI, R, FLinearColor(1.f, 0.f, 1.f), 2.5f);
		}
	}

	if (bHoverVertex)
	{
		PDI->DrawPoint(XF.TransformPosition(HoverLocal), FLinearColor::Yellow, 18.f, SDPG_Foreground);
	}
}

void USCFPickMode::DrawHUD(FEditorViewportClient* VC, FViewport* Viewport, const FSceneView* View, FCanvas* Canvas)
{
	if (!Canvas || !GEngine) { return; }
	const UFont* Font = GEngine->GetSmallFont();
	float Y = 70.f;
	auto Line = [&](const FString& Text, const FLinearColor& Color = FLinearColor::White)
	{
		Canvas->DrawShadowedString(12.f, Y, *Text, Font, Color);
		Y += 14.f;
	};

	Line(TEXT("Simple Collision Forge - pick mode"), FLinearColor::Yellow);
	if (!bValid)
	{
		Line(TEXT("No mesh. Select a Static Mesh actor, leave (Esc) and enter again."), FLinearColor::Red);
		return;
	}
	if (VC && VC->IsOrtho())
	{
		Line(TEXT("Perspective viewport only."), FLinearColor::Red);
	}
	Line(TEXT("LMB vertex | Shift+LMB plane | Ctrl+LMB exclude plane | Enter create | A auto (all) | Backspace undo | C clear | P preview | R refresh | Esc exit"));
	Line(FString::Printf(TEXT("Vertices: %d   Picked planes: %d   Auto planes: %d (excluded %d)"),
		PickedLocal.Num(), PickedPlanes.Num(), Auto.Num(), Excluded.Num()));
}
