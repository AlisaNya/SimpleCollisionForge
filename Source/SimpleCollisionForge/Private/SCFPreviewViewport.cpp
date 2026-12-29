#include "SCFPreviewViewport.h"

#include "SCFEditorUtils.h"
#include "SCFSettings.h"

#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Components/StaticMeshComponent.h"
#include "EditorModeManager.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "PreviewScene.h"
#include "SceneManagement.h"

namespace
{
	constexpr double GPickPixels = 12.0; // vertex pick tolerance in screen pixels
	constexpr int32 GClickSlop = 5;      // press/release distance (px) that still counts as a click

	FLinearColor ColorForCluster(int32 Cluster)
	{
		return FLinearColor::MakeFromHSV8(static_cast<uint8>((Cluster * 47) & 255), 170, 255);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Client
// ---------------------------------------------------------------------------------------------------------------------

FSCFPreviewClient::FSCFPreviewClient(FEditorModeTools* InModeTools, FPreviewScene* InScene, const TWeakPtr<SEditorViewport>& InWidget)
	: FEditorViewportClient(InModeTools, InScene, InWidget)
	, Scene(InScene)
{
	SetRealtime(true);
	SetViewMode(VMI_Lit);
	ViewFOV = 55.f;
	bSetListenerPosition = false;
	EngineShowFlags.SetSnap(0);
	DrawHelper.bDrawGrid = false;
	DrawHelper.bDrawPivot = false;
	SetViewLocation(FVector(-300.0, 0.0, 120.0));
	SetViewRotation(FRotator(-15.0, 0.0, 0.0));
}

FSCFPreviewClient::~FSCFPreviewClient()
{
	Cleanup();
}

void FSCFPreviewClient::Cleanup()
{
	if (MeshComp)
	{
		if (Scene) { Scene->RemoveComponent(MeshComp); }
		MeshComp->RemoveFromRoot();
		MeshComp = nullptr;
	}
}

void FSCFPreviewClient::SetMesh(UStaticMesh* InMesh)
{
	Cleanup();
	Mesh = InMesh;
	ClearPicks();
	Excluded.Reset();
	bValid = false;
	Auto.Reset();
	PickRectCache.Reset();
	Set = SCF::FPlaneSet();
	if (!InMesh || !Scene) { Invalidate(); return; }

	MeshComp = NewObject<UStaticMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient);
	MeshComp->SetStaticMesh(InMesh);
	MeshComp->AddToRoot();
	Scene->AddComponent(MeshComp, FTransform::Identity);
	RefreshCollisionDisplay();

	FocusMesh();
	Rebuild();
}

void FSCFPreviewClient::FocusMesh()
{
	if (UStaticMesh* M = Mesh.Get())
	{
		const FBox Box = M->GetBounds().GetBox();
		FocusViewportOnBox(Box, true);
	}
	Invalidate();
}

void FSCFPreviewClient::OrbitBy(float YawDeg, float PitchDeg)
{
	UStaticMesh* M = Mesh.Get();
	if (!M) { return; }
	const FVector Pivot = M->GetBounds().Origin;
	FVector Dir = GetViewLocation() - Pivot;
	double Dist = Dir.Size();
	if (Dist < 1.0)
	{
		Dist = FMath::Max(100.0, M->GetBounds().SphereRadius * 2.5);
		Dir = FVector(-1.0, 0.0, 0.3);
	}
	Dir /= Dir.Size();
	double Yaw = FMath::Atan2(Dir.Y, Dir.X) + FMath::DegreesToRadians((double)YawDeg);
	double Pitch = FMath::Asin(FMath::Clamp(Dir.Z, -1.0, 1.0)) + FMath::DegreesToRadians((double)PitchDeg);
	const double MaxPitch = FMath::DegreesToRadians(89.0);
	Pitch = FMath::Clamp(Pitch, -MaxPitch, MaxPitch);
	const FVector NewDir(FMath::Cos(Pitch) * FMath::Cos(Yaw), FMath::Cos(Pitch) * FMath::Sin(Yaw), FMath::Sin(Pitch));
	const FVector NewLoc = Pivot + NewDir * Dist;
	SetViewLocation(NewLoc);
	SetViewRotation((Pivot - NewLoc).Rotation());
	Invalidate();
}

void FSCFPreviewClient::ViewFromSide(int32 Side)
{
	UStaticMesh* M = Mesh.Get();
	if (!M) { return; }
	static const FVector Dirs[6] = {
		FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0), FVector(0, 0, 1), FVector(0, 0, -1) };
	const FBoxSphereBounds B = M->GetBounds();
	// keep the current distance if it is sensible, otherwise frame the mesh
	double Dist = (GetViewLocation() - B.Origin).Size();
	if (Dist < B.SphereRadius * 1.2 || Dist > B.SphereRadius * 8.0) { Dist = B.SphereRadius * 2.6; }
	FVector Dir = Dirs[FMath::Clamp(Side, 0, 5)];
	if (Side >= 4) { Dir += FVector(0.0001, 0.0, 0.0); } // avoid the degenerate look-straight-down rotation
	Dir.Normalize();
	const FVector NewLoc = B.Origin + Dir * Dist;
	SetViewLocation(NewLoc);
	SetViewRotation((B.Origin - NewLoc).Rotation());
	Invalidate();
}

void FSCFPreviewClient::ZoneFromPicks()
{
	if (PickedLocal.Num() < 2)
	{
		SCFEditorUtils::Toast(TEXT("Pick 2+ vertices (click them), then press 'Zone from picks' (Z)."), false);
		return;
	}
	FBox Box(ForceInit);
	for (const FVector& P : PickedLocal) { Box += P; }
	const FVector Pad = FVector(2.0);
	Box = Box.ExpandBy(Pad);
	USCFToolSettings* S = GetMutableDefault<USCFToolSettings>();
	FSCFZone Z;
	Z.Name = FString::Printf(TEXT("Zone %d"), S->Zones.Num() + 1);
	Z.Center = Box.GetCenter();
	Z.Extent = Box.GetExtent();
	S->Zones.Add(Z);
	PickedLocal.Reset();
	PickOrder.RemoveAll([](int32 V) { return V < 0; });
	SCFEditorUtils::Toast(FString::Printf(TEXT("%s added. Set its Detail Size in 'Zones'."), *Z.Name), true);
	Rebuild();
}

void FSCFPreviewClient::RefreshCollisionDisplay()
{
	EngineShowFlags.SetCollision(bShowCollision);
	if (MeshComp) { MeshComp->MarkRenderStateDirty(); }
	Invalidate();
}

void FSCFPreviewClient::ToggleCollisionView()
{
	bShowCollision = !bShowCollision;
	RefreshCollisionDisplay();
}

void FSCFPreviewClient::TogglePreview()
{
	bShowPreview = !bShowPreview;
	Invalidate();
}

void FSCFPreviewClient::Rebuild()
{
	bValid = false;
	Pos.Reset();
	Idx.Reset();
	Auto.Reset();
	PickRectCache.Reset();
	Set = SCF::FPlaneSet();

	USCFToolSettings* S = GetMutableDefault<USCFToolSettings>();
	UStaticMesh* M = Mesh.Get();
	if (!M) { Invalidate(); return; }

	FString Err;
	if (!SCFEditorUtils::ExtractMeshForTool(M, S->SourceLOD, Pos, Idx, Err))
	{
		SCFEditorUtils::Toast(Err, false);
		Invalidate();
		return;
	}

	AutoParams = S->MakeParams();
	SCF::FParams Relaxed = AutoParams;
	Relaxed.MinPlaneArea = 0.0;
	Relaxed.MinRectSize = 0.5;
	Relaxed.MaxPlanes = 1000000;
	SCF::Analyze(Pos, Idx, Relaxed, Set);

	// planes to build, each with the settings of the zone it touches (if any)
	TArray<FSCFPlaneJob> Jobs;
	SCFEditorUtils::PlanJobs(Set, *S, Jobs);
	for (const FSCFPlaneJob& J : Jobs)
	{
		FAutoEntry E;
		E.Cluster = J.Cluster;
		E.Params = J.Params;
		E.ZoneIndex = J.ZoneIndex;
		SCF::BuildShapes(Set, J.Cluster, J.Params, E.Rects, E.Polys);
		Auto.Add(MoveTemp(E));
	}

	// planes that other LODs do not confirm start out excluded (red); Ctrl+click brings them back
	Excluded.Reset();
	if (S->SourceLOD < 0)
	{
		TArray<int32> Ids;
		for (const FAutoEntry& E : Auto) { Ids.Add(E.Cluster); }
		TArray<int32> Rejected;
		SCFEditorUtils::FindLODDisagreements(M, SCFEditorUtils::ResolveSourceLOD(M, S->SourceLOD), Set, Ids, *S, Rejected);
		for (const int32 Id : Rejected) { Excluded.Add(Id); }
	}
	PickedPlanes.RemoveAll([this](int32 Cl) { return Cl >= Set.Clusters.Num(); });
	bValid = true;
	Invalidate();
}

const TArray<SCF::FPlaneRect>& FSCFPreviewClient::GetPickRects(int32 Cluster)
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

const FSCFPreviewClient::FAutoEntry* FSCFPreviewClient::FindAutoEntry(int32 Cluster) const
{
	for (const FAutoEntry& E : Auto)
	{
		if (E.Cluster == Cluster) { return &E; }
	}
	return nullptr;
}

void FSCFPreviewClient::UpdateHover()
{
	bHoverVertex = false;
	HoverCluster = -1;
	if (!bValid || !Viewport) { return; }

	const FViewportCursorLocation Cursor = GetCursorWorldLocationFromMousePos();
	const FVector Origin = Cursor.GetOrigin();
	const FVector Dir = Cursor.GetDirection().GetSafeNormal();

	// the preview mesh sits at the origin with an identity transform: world space == mesh space
	const double SizeX = FMath::Max(1.0, (double)Viewport->GetSizeXY().X);
	const double TolAngle = GPickPixels * FMath::DegreesToRadians((double)ViewFOV) / SizeX;
	const int32 Vi = SCF::PickVertexNearRay(Set.Positions, Origin, Dir, TolAngle);
	if (Vi >= 0)
	{
		bHoverVertex = true;
		HoverLocal = Set.Positions[Vi];
	}

	double T = 0.0;
	const int32 Tri = SCF::PickTriangle(Set, Origin, Dir, T);
	if (Tri >= 0)
	{
		HoverCluster = Set.TriCluster[Tri];
	}
}

void FSCFPreviewClient::Tick(float DeltaSeconds)
{
	FEditorViewportClient::Tick(DeltaSeconds);

	// follow the selection: actor in the level or mesh / folder in the Content Browser (polled a few times a second)
	{
		USCFToolSettings* Cfg = GetMutableDefault<USCFToolSettings>();
		const double Now = FPlatformTime::Seconds();
		if (Cfg->bFollowSelection && Now >= NextSelectionPoll)
		{
			NextSelectionPoll = Now + 0.25;
			UStaticMesh* Picked = nullptr;
			if (SCFEditorUtils::PollSelectedMesh(LevelSelKey, BrowserSelKey, Picked) && Picked && Picked != Cfg->TargetMesh)
			{
				Cfg->TargetMesh = Picked;
			}
		}
	}

	// follow the tool window's Target Mesh
	UStaticMesh* Target = GetDefault<USCFToolSettings>()->TargetMesh;
	if (Target != Mesh.Get())
	{
		SetMesh(Target);
	}

	if (bValid && Viewport)
	{
		const int32 X = Viewport->GetMouseX();
		const int32 Y = Viewport->GetMouseY();
		if (X != LastHoverX || Y != LastHoverY)
		{
			LastHoverX = X;
			LastHoverY = Y;
			UpdateHover();
		}
	}
}

void FSCFPreviewClient::HandleClick(bool bShift, bool bCtrl)
{
	UpdateHover();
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
	Invalidate();
}

bool FSCFPreviewClient::InputKey(const FInputKeyEventArgs& EventArgs)
{
	FViewport* VP = EventArgs.Viewport;
	if (!bValid || !VP) { return FEditorViewportClient::InputKey(EventArgs); }

	const FKey Key = EventArgs.Key;
	const EInputEvent Event = EventArgs.Event;
	const bool bAlt = VP->KeyState(EKeys::LeftAlt) || VP->KeyState(EKeys::RightAlt);
	const bool bShift = VP->KeyState(EKeys::LeftShift) || VP->KeyState(EKeys::RightShift);
	const bool bCtrl = VP->KeyState(EKeys::LeftControl) || VP->KeyState(EKeys::RightControl);
	const bool bRMB = VP->KeyState(EKeys::RightMouseButton);

	if (Key == EKeys::LeftMouseButton)
	{
		if (Event == IE_Pressed)
		{
			PressX = VP->GetMouseX();
			PressY = VP->GetMouseY();
			bPressTracking = !bAlt && !bRMB;
		}
		else if (Event == IE_Released && bPressTracking)
		{
			bPressTracking = false;
			if (FMath::Abs(VP->GetMouseX() - PressX) <= GClickSlop && FMath::Abs(VP->GetMouseY() - PressY) <= GClickSlop)
			{
				HandleClick(bShift, bCtrl);
			}
		}
		return FEditorViewportClient::InputKey(EventArgs); // camera keeps working on drags
	}

	if (Event == IE_Pressed && !bRMB && !bAlt && !bCtrl)
	{
		if (Key == EKeys::Enter)     { CommitPicks();   return true; }
		if (Key == EKeys::A)         { AutoAll();       return true; }
		if (Key == EKeys::BackSpace) { UndoLast();      return true; }
		if (Key == EKeys::C)         { ClearPicks();    return true; }
		if (Key == EKeys::P)         { TogglePreview(); return true; }
		if (Key == EKeys::R)         { Rebuild();       return true; }
		if (Key == EKeys::Z)         { ZoneFromPicks(); return true; }
	}
	return FEditorViewportClient::InputKey(EventArgs);
}

void FSCFPreviewClient::UndoLast()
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
	Invalidate();
}

void FSCFPreviewClient::ClearPicks()
{
	PickedLocal.Reset();
	PickedPlanes.Reset();
	PickOrder.Reset();
	Invalidate();
}

void FSCFPreviewClient::CommitPicks()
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
	RefreshCollisionDisplay();
}

void FSCFPreviewClient::AutoAll()
{
	UStaticMesh* M = Mesh.Get();
	if (!bValid || !M) { return; }
	const USCFToolSettings* S = GetDefault<USCFToolSettings>();

	TArray<FSCFPlaneJob> Jobs;
	for (const FAutoEntry& E : Auto)
	{
		if (Excluded.Contains(E.Cluster)) { continue; }
		FSCFPlaneJob J;
		J.Cluster = E.Cluster;
		J.Params = E.Params;
		J.ZoneIndex = E.ZoneIndex;
		Jobs.Add(J);
	}
	if (Jobs.Num() == 0)
	{
		SCFEditorUtils::Toast(TEXT("No planes to build (all excluded or filtered)."), false);
		return;
	}
	const FSCFResult R = SCFEditorUtils::AddBoxesFromJobs(M, Set, Jobs, *S, TEXT("SCF_Auto"), true);
	SCFEditorUtils::Toast(R.Message, R.bOk);
	RefreshCollisionDisplay();
}

void FSCFPreviewClient::DrawRect(FPrimitiveDrawInterface* PDI, const SCF::FPlaneRect& R, const FLinearColor& Color, float Thickness) const
{
	const FVector U = R.AxisU * R.HalfU;
	const FVector V = R.AxisV * R.HalfV;
	const FVector C[4] = { R.Center - U - V, R.Center + U - V, R.Center + U + V, R.Center - U + V };
	for (int32 i = 0; i < 4; ++i)
	{
		PDI->DrawLine(C[i], C[(i + 1) % 4], Color, SDPG_Foreground, Thickness);
	}
	// small normal tick so the 'Behind' direction is visible
	PDI->DrawLine(R.Center, R.Center + R.Normal * FMath::Min(R.HalfU, R.HalfV) * 0.25, Color, SDPG_Foreground, Thickness);
}

void FSCFPreviewClient::Draw(const FSceneView* View, FPrimitiveDrawInterface* PDI)
{
	FEditorViewportClient::Draw(View, PDI);
	if (!bValid || !PDI) { return; }

	if (bShowPreview)
	{
		for (const FAutoEntry& E : Auto)
		{
			const bool bExcluded = Excluded.Contains(E.Cluster);
			const bool bPicked = PickedPlanes.Contains(E.Cluster);
			const FLinearColor Col = bExcluded ? FLinearColor(1.f, 0.1f, 0.1f) : (bPicked ? FLinearColor(0.f, 1.f, 1.f) : ColorForCluster(E.Cluster));
			for (const SCF::FPlaneRect& R : E.Rects)
			{
				DrawRect(PDI, R, Col, bExcluded ? 0.5f : 1.0f);
			}
			for (const SCF::FPlanePoly& Poly : E.Polys)
			{
				const int32 N = Poly.Verts.Num();
				for (int32 i = 0; i < N; ++i)
				{
					PDI->DrawLine(Poly.Verts[i], Poly.Verts[(i + 1) % N], Col, SDPG_Foreground, bExcluded ? 0.5f : 1.0f);
				}
			}
		}
	}

	// zones (mesh-local boxes with their own settings)
	{
		const USCFToolSettings* Cfg = GetDefault<USCFToolSettings>();
		for (const FSCFZone& Z : Cfg->Zones)
		{
			DrawWireBox(PDI, FBox(Z.Center - Z.Extent, Z.Center + Z.Extent), Z.bEnabled ? FLinearColor(0.2f, 1.f, 0.2f) : FLinearColor(0.4f, 0.4f, 0.4f), SDPG_Foreground);
		}
	}

	// picked planes that are not part of the auto preview
	for (const int32 Cl : PickedPlanes)
	{
		if (FindAutoEntry(Cl) && bShowPreview) { continue; }
		for (const SCF::FPlaneRect& R : GetPickRects(Cl))
		{
			DrawRect(PDI, R, FLinearColor(0.f, 1.f, 1.f), 2.0f);
		}
	}

	if (HoverCluster >= 0)
	{
		for (const SCF::FPlaneRect& R : GetPickRects(HoverCluster))
		{
			DrawRect(PDI, R, FLinearColor::White, 2.5f);
		}
	}

	// markers: picked vertices and the rectangle they would produce
	for (const FVector& P : PickedLocal)
	{
		PDI->DrawPoint(P, FLinearColor(1.f, 0.5f, 0.f), 14.f, SDPG_Foreground);
	}
	if (PickedLocal.Num() >= 3)
	{
		SCF::FPlaneRect R;
		if (SCF::FitRectToPoints(PickedLocal, R))
		{
			DrawRect(PDI, R, FLinearColor(1.f, 0.f, 1.f), 2.5f);
		}
	}
	if (bHoverVertex)
	{
		PDI->DrawPoint(HoverLocal, FLinearColor::Yellow, 18.f, SDPG_Foreground);
	}
}

void FSCFPreviewClient::DrawCanvas(FViewport& InViewport, FSceneView& View, FCanvas& Canvas)
{
	FEditorViewportClient::DrawCanvas(InViewport, View, Canvas);
	if (!GEngine) { return; }
	const UFont* Font = GEngine->GetSmallFont();
	float Y = 8.f;
	auto Line = [&](const FString& Text, const FLinearColor& Color = FLinearColor::White)
	{
		FCanvasTextItem Item(FVector2D(8.f, Y), FText::FromString(Text), Font, Color);
		Item.EnableShadow(FLinearColor::Black);
		Canvas.DrawItem(Item);
		Y += 14.f;
	};

	if (!bValid)
	{
		Line(Mesh.IsValid() ? TEXT("Could not read this mesh (see the log).") : TEXT("Pick a Target Mesh in the settings."), FLinearColor::Red);
		return;
	}
	Line(TEXT("Click vertex = marker | Shift+click plane | Ctrl+click exclude plane | Enter create picked | A create all | Backspace undo | C clear | P preview | R refresh | Z zone from picks"));
	Line(FString::Printf(TEXT("Markers: %d   Picked planes: %d   Auto planes: %d (excluded %d)"), PickedLocal.Num(), PickedPlanes.Num(), Auto.Num(), Excluded.Num()), FLinearColor::Yellow);
}

// ---------------------------------------------------------------------------------------------------------------------
// Widget
// ---------------------------------------------------------------------------------------------------------------------

void SSCFPreviewViewport::Construct(const FArguments& InArgs)
{
	Scene = MakeShareable(new FPreviewScene(FPreviewScene::ConstructionValues()));
	ModeTools = MakeShareable(new FEditorModeTools());
	SEditorViewport::Construct(SEditorViewport::FArguments());
}

SSCFPreviewViewport::~SSCFPreviewViewport()
{
	if (PreviewClient.IsValid())
	{
		PreviewClient->Cleanup();
	}
}

TSharedRef<FEditorViewportClient> SSCFPreviewViewport::MakeEditorViewportClient()
{
	PreviewClient = MakeShareable(new FSCFPreviewClient(ModeTools.Get(), Scene.Get(), SharedThis(this)));
	return PreviewClient.ToSharedRef();
}

// todo : guikholuihiljl 

// #include "SCFPreviewViewport.h"
//
// #include "SCFEditorUtils.h"
// #include "SCFSettings.h"
//
// #include "CanvasItem.h"
// #include "CanvasTypes.h"
// #include "Components/StaticMeshComponent.h"
// #include "EditorModeManager.h"
// #include "Engine/Engine.h"
// #include "Engine/StaticMesh.h"
// #include "PreviewScene.h"
// #include "SceneManagement.h"
//
// namespace
// {
// 	constexpr double GPickPixels = 12.0; // vertex pick tolerance in screen pixels
// 	constexpr int32 GClickSlop = 5;      // press/release distance (px) that still counts as a click
//
// 	FLinearColor ColorForCluster(int32 Cluster)
// 	{
// 		return FLinearColor::MakeFromHSV8(static_cast<uint8>((Cluster * 47) & 255), 170, 255);
// 	}
// }
//
// // ---------------------------------------------------------------------------------------------------------------------
// // Client
// // ---------------------------------------------------------------------------------------------------------------------
//
// FSCFPreviewClient::FSCFPreviewClient(FEditorModeTools* InModeTools, FPreviewScene* InScene, const TWeakPtr<SEditorViewport>& InWidget)
// 	: FEditorViewportClient(InModeTools, InScene, InWidget)
// 	, Scene(InScene)
// {
// 	SetRealtime(true);
// 	SetViewMode(VMI_Lit);
// 	ViewFOV = 55.f;
// 	bSetListenerPosition = false;
// 	EngineShowFlags.SetSnap(0);
// 	DrawHelper.bDrawGrid = false;
// 	DrawHelper.bDrawPivot = false;
// 	SetViewLocation(FVector(-300.0, 0.0, 120.0));
// 	SetViewRotation(FRotator(-15.0, 0.0, 0.0));
// }
//
// FSCFPreviewClient::~FSCFPreviewClient()
// {
// 	Cleanup();
// }
//
// void FSCFPreviewClient::Cleanup()
// {
// 	if (MeshComp)
// 	{
// 		if (Scene) { Scene->RemoveComponent(MeshComp); }
// 		MeshComp->RemoveFromRoot();
// 		MeshComp = nullptr;
// 	}
// }
//
// void FSCFPreviewClient::SetMesh(UStaticMesh* InMesh)
// {
// 	Cleanup();
// 	Mesh = InMesh;
// 	ClearPicks();
// 	Excluded.Reset();
// 	bValid = false;
// 	Auto.Reset();
// 	PickRectCache.Reset();
// 	Set = SCF::FPlaneSet();
// 	if (!InMesh || !Scene) { Invalidate(); return; }
//
// 	MeshComp = NewObject<UStaticMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient);
// 	MeshComp->SetStaticMesh(InMesh);
// 	MeshComp->AddToRoot();
// 	Scene->AddComponent(MeshComp, FTransform::Identity);
// 	RefreshCollisionDisplay();
//
// 	FocusMesh();
// 	Rebuild();
// }
//
// void FSCFPreviewClient::FocusMesh()
// {
// 	if (UStaticMesh* M = Mesh.Get())
// 	{
// 		const FBox Box = M->GetBounds().GetBox();
// 		FocusViewportOnBox(Box, true);
// 	}
// 	Invalidate();
// }
//
// void FSCFPreviewClient::RefreshCollisionDisplay()
// {
// 	EngineShowFlags.SetCollision(bShowCollision);
// 	if (MeshComp) { MeshComp->MarkRenderStateDirty(); }
// 	Invalidate();
// }
//
// void FSCFPreviewClient::ToggleCollisionView()
// {
// 	bShowCollision = !bShowCollision;
// 	RefreshCollisionDisplay();
// }
//
// void FSCFPreviewClient::TogglePreview()
// {
// 	bShowPreview = !bShowPreview;
// 	Invalidate();
// }
//
// void FSCFPreviewClient::Rebuild()
// {
// 	bValid = false;
// 	Pos.Reset();
// 	Idx.Reset();
// 	Auto.Reset();
// 	PickRectCache.Reset();
// 	Set = SCF::FPlaneSet();
//
// 	USCFToolSettings* S = GetMutableDefault<USCFToolSettings>();
// 	UStaticMesh* M = Mesh.Get();
// 	if (!M) { Invalidate(); return; }
//
// 	FString Err;
// 	if (!SCFEditorUtils::ExtractMeshForTool(M, S->SourceLOD, Pos, Idx, Err))
// 	{
// 		SCFEditorUtils::Toast(Err, false);
// 		Invalidate();
// 		return;
// 	}
//
// 	AutoParams = S->MakeParams();
// 	SCF::FParams Relaxed = AutoParams;
// 	Relaxed.MinPlaneArea = 0.0;
// 	Relaxed.MinRectSize = 0.5;
// 	Relaxed.MaxPlanes = 1000000;
// 	SCF::Analyze(Pos, Idx, Relaxed, Set);
//
// 	// clusters are sorted by area (desc), so the auto-filter is a prefix
// 	for (int32 ci = 0; ci < Set.Clusters.Num(); ++ci)
// 	{
// 		if (Set.Clusters[ci].Area < AutoParams.MinPlaneArea) { break; }
// 		if (Auto.Num() >= AutoParams.MaxPlanes) { break; }
// 		if (S->bSkipDownFacingPlanes && Set.Clusters[ci].Normal.Z < -0.7) { continue; }
// 		FAutoEntry E;
// 		E.Cluster = ci;
// 		SCF::BuildShapes(Set, ci, AutoParams, E.Rects, E.Polys);
// 		Auto.Add(MoveTemp(E));
// 	}
//
// 	// planes that other LODs do not confirm start out excluded (red); Ctrl+click brings them back
// 	Excluded.Reset();
// 	if (S->SourceLOD < 0)
// 	{
// 		TArray<int32> Ids;
// 		for (const FAutoEntry& E : Auto) { Ids.Add(E.Cluster); }
// 		TArray<int32> Rejected;
// 		SCFEditorUtils::FindLODDisagreements(M, SCFEditorUtils::ResolveSourceLOD(M, S->SourceLOD), Set, Ids, *S, Rejected);
// 		for (const int32 Id : Rejected) { Excluded.Add(Id); }
// 	}
// 	PickedPlanes.RemoveAll([this](int32 Cl) { return Cl >= Set.Clusters.Num(); });
// 	bValid = true;
// 	Invalidate();
// }
//
// const TArray<SCF::FPlaneRect>& FSCFPreviewClient::GetPickRects(int32 Cluster)
// {
// 	if (TArray<SCF::FPlaneRect>* Found = PickRectCache.Find(Cluster))
// 	{
// 		return *Found;
// 	}
// 	SCF::FParams Relaxed = AutoParams;
// 	Relaxed.MinPlaneArea = 0.0;
// 	Relaxed.MinRectSize = 0.5;
// 	TArray<SCF::FPlaneRect> Rects;
// 	SCF::BuildRects(Set, Cluster, Relaxed, Rects);
// 	return PickRectCache.Add(Cluster, MoveTemp(Rects));
// }
//
// const FSCFPreviewClient::FAutoEntry* FSCFPreviewClient::FindAutoEntry(int32 Cluster) const
// {
// 	for (const FAutoEntry& E : Auto)
// 	{
// 		if (E.Cluster == Cluster) { return &E; }
// 	}
// 	return nullptr;
// }
//
// void FSCFPreviewClient::UpdateHover()
// {
// 	bHoverVertex = false;
// 	HoverCluster = -1;
// 	if (!bValid || !Viewport) { return; }
//
// 	const FViewportCursorLocation Cursor = GetCursorWorldLocationFromMousePos();
// 	const FVector Origin = Cursor.GetOrigin();
// 	const FVector Dir = Cursor.GetDirection().GetSafeNormal();
//
// 	// the preview mesh sits at the origin with an identity transform: world space == mesh space
// 	const double SizeX = FMath::Max(1.0, (double)Viewport->GetSizeXY().X);
// 	const double TolAngle = GPickPixels * FMath::DegreesToRadians((double)ViewFOV) / SizeX;
// 	const int32 Vi = SCF::PickVertexNearRay(Set.Positions, Origin, Dir, TolAngle);
// 	if (Vi >= 0)
// 	{
// 		bHoverVertex = true;
// 		HoverLocal = Set.Positions[Vi];
// 	}
//
// 	double T = 0.0;
// 	const int32 Tri = SCF::PickTriangle(Set, Origin, Dir, T);
// 	if (Tri >= 0)
// 	{
// 		HoverCluster = Set.TriCluster[Tri];
// 	}
// }
//
// void FSCFPreviewClient::Tick(float DeltaSeconds)
// {
// 	FEditorViewportClient::Tick(DeltaSeconds);
//
// 	// follow the tool window's Target Mesh
// 	UStaticMesh* Target = GetDefault<USCFToolSettings>()->TargetMesh;
// 	if (Target != Mesh.Get())
// 	{
// 		SetMesh(Target);
// 	}
//
// 	if (bValid && Viewport)
// 	{
// 		const int32 X = Viewport->GetMouseX();
// 		const int32 Y = Viewport->GetMouseY();
// 		if (X != LastHoverX || Y != LastHoverY)
// 		{
// 			LastHoverX = X;
// 			LastHoverY = Y;
// 			UpdateHover();
// 		}
// 	}
// }
//
// void FSCFPreviewClient::HandleClick(bool bShift, bool bCtrl)
// {
// 	UpdateHover();
// 	if (bCtrl)
// 	{
// 		if (HoverCluster >= 0 && FindAutoEntry(HoverCluster))
// 		{
// 			if (Excluded.Contains(HoverCluster)) { Excluded.Remove(HoverCluster); } else { Excluded.Add(HoverCluster); }
// 		}
// 	}
// 	else if (bShift)
// 	{
// 		if (HoverCluster >= 0)
// 		{
// 			if (PickedPlanes.Contains(HoverCluster))
// 			{
// 				PickedPlanes.Remove(HoverCluster);
// 				PickOrder.Remove(HoverCluster);
// 			}
// 			else
// 			{
// 				PickedPlanes.Add(HoverCluster);
// 				PickOrder.Add(HoverCluster);
// 			}
// 		}
// 	}
// 	else if (bHoverVertex)
// 	{
// 		PickedLocal.Add(HoverLocal);
// 		PickOrder.Add(-1);
// 	}
// 	Invalidate();
// }
//
// bool FSCFPreviewClient::InputKey(const FInputKeyEventArgs& EventArgs)
// {
// 	FViewport* VP = EventArgs.Viewport;
// 	if (!bValid || !VP) { return FEditorViewportClient::InputKey(EventArgs); }
//
// 	const FKey Key = EventArgs.Key;
// 	const EInputEvent Event = EventArgs.Event;
// 	const bool bAlt = VP->KeyState(EKeys::LeftAlt) || VP->KeyState(EKeys::RightAlt);
// 	const bool bShift = VP->KeyState(EKeys::LeftShift) || VP->KeyState(EKeys::RightShift);
// 	const bool bCtrl = VP->KeyState(EKeys::LeftControl) || VP->KeyState(EKeys::RightControl);
// 	const bool bRMB = VP->KeyState(EKeys::RightMouseButton);
//
// 	if (Key == EKeys::LeftMouseButton)
// 	{
// 		if (Event == IE_Pressed)
// 		{
// 			PressX = VP->GetMouseX();
// 			PressY = VP->GetMouseY();
// 			bPressTracking = !bAlt && !bRMB;
// 		}
// 		else if (Event == IE_Released && bPressTracking)
// 		{
// 			bPressTracking = false;
// 			if (FMath::Abs(VP->GetMouseX() - PressX) <= GClickSlop && FMath::Abs(VP->GetMouseY() - PressY) <= GClickSlop)
// 			{
// 				HandleClick(bShift, bCtrl);
// 			}
// 		}
// 		return FEditorViewportClient::InputKey(EventArgs); // camera keeps working on drags
// 	}
//
// 	if (Event == IE_Pressed && !bRMB && !bAlt && !bCtrl)
// 	{
// 		if (Key == EKeys::Enter)     { CommitPicks();   return true; }
// 		if (Key == EKeys::A)         { AutoAll();       return true; }
// 		if (Key == EKeys::BackSpace) { UndoLast();      return true; }
// 		if (Key == EKeys::C)         { ClearPicks();    return true; }
// 		if (Key == EKeys::P)         { TogglePreview(); return true; }
// 		if (Key == EKeys::R)         { Rebuild();       return true; }
// 	}
// 	return FEditorViewportClient::InputKey(EventArgs);
// }
//
// void FSCFPreviewClient::UndoLast()
// {
// 	if (PickOrder.Num() == 0) { return; }
// 	const int32 Last = PickOrder.Pop();
// 	if (Last < 0)
// 	{
// 		if (PickedLocal.Num() > 0) { PickedLocal.Pop(); }
// 	}
// 	else
// 	{
// 		PickedPlanes.Remove(Last);
// 	}
// 	Invalidate();
// }
//
// void FSCFPreviewClient::ClearPicks()
// {
// 	PickedLocal.Reset();
// 	PickedPlanes.Reset();
// 	PickOrder.Reset();
// 	Invalidate();
// }
//
// void FSCFPreviewClient::CommitPicks()
// {
// 	UStaticMesh* M = Mesh.Get();
// 	if (!bValid || !M) { return; }
// 	const USCFToolSettings* S = GetDefault<USCFToolSettings>();
//
// 	bool bAny = false;
// 	bool bAllOk = true;
// 	FString Msg;
//
// 	if (PickedLocal.Num() >= 3)
// 	{
// 		const FSCFResult R = SCFEditorUtils::AddBoxFromLocalPoints(M, PickedLocal, *S);
// 		Msg += R.Message + TEXT(" ");
// 		bAny = true;
// 		bAllOk &= R.bOk;
// 	}
// 	else if (PickedLocal.Num() > 0)
// 	{
// 		Msg += TEXT("Need 3+ vertices for a box. ");
// 		bAllOk = false;
// 	}
// 	if (PickedPlanes.Num() > 0)
// 	{
// 		SCF::FParams Relaxed = AutoParams;
// 		Relaxed.MinPlaneArea = 0.0;
// 		Relaxed.MinRectSize = 0.5;
// 		const FSCFResult R = SCFEditorUtils::AddBoxesFromPlanes(M, Set, PickedPlanes, Relaxed, *S, TEXT("SCF_Plane"), false);
// 		Msg += R.Message;
// 		bAny = true;
// 		bAllOk &= R.bOk;
// 	}
// 	if (!bAny && Msg.IsEmpty())
// 	{
// 		Msg = TEXT("Nothing picked.");
// 		bAllOk = false;
// 	}
// 	SCFEditorUtils::Toast(Msg, bAllOk);
// 	if (bAllOk && bAny) { ClearPicks(); }
// 	RefreshCollisionDisplay();
// }
//
// void FSCFPreviewClient::AutoAll()
// {
// 	UStaticMesh* M = Mesh.Get();
// 	if (!bValid || !M) { return; }
// 	const USCFToolSettings* S = GetDefault<USCFToolSettings>();
//
// 	TArray<int32> Ids;
// 	for (const FAutoEntry& E : Auto)
// 	{
// 		if (!Excluded.Contains(E.Cluster)) { Ids.Add(E.Cluster); }
// 	}
// 	if (Ids.Num() == 0)
// 	{
// 		SCFEditorUtils::Toast(TEXT("No planes to build (all excluded or filtered)."), false);
// 		return;
// 	}
// 	const FSCFResult R = SCFEditorUtils::AddBoxesFromPlanes(M, Set, Ids, AutoParams, *S, TEXT("SCF_Auto"), true);
// 	SCFEditorUtils::Toast(R.Message, R.bOk);
// 	RefreshCollisionDisplay();
// }
//
// void FSCFPreviewClient::DrawRect(FPrimitiveDrawInterface* PDI, const SCF::FPlaneRect& R, const FLinearColor& Color, float Thickness) const
// {
// 	const FVector U = R.AxisU * R.HalfU;
// 	const FVector V = R.AxisV * R.HalfV;
// 	const FVector C[4] = { R.Center - U - V, R.Center + U - V, R.Center + U + V, R.Center - U + V };
// 	for (int32 i = 0; i < 4; ++i)
// 	{
// 		PDI->DrawLine(C[i], C[(i + 1) % 4], Color, SDPG_Foreground, Thickness);
// 	}
// 	// small normal tick so the 'Behind' direction is visible
// 	PDI->DrawLine(R.Center, R.Center + R.Normal * FMath::Min(R.HalfU, R.HalfV) * 0.25, Color, SDPG_Foreground, Thickness);
// }
//
// void FSCFPreviewClient::Draw(const FSceneView* View, FPrimitiveDrawInterface* PDI)
// {
// 	FEditorViewportClient::Draw(View, PDI);
// 	if (!bValid || !PDI) { return; }
//
// 	if (bShowPreview)
// 	{
// 		for (const FAutoEntry& E : Auto)
// 		{
// 			const bool bExcluded = Excluded.Contains(E.Cluster);
// 			const bool bPicked = PickedPlanes.Contains(E.Cluster);
// 			const FLinearColor Col = bExcluded ? FLinearColor(1.f, 0.1f, 0.1f) : (bPicked ? FLinearColor(0.f, 1.f, 1.f) : ColorForCluster(E.Cluster));
// 			for (const SCF::FPlaneRect& R : E.Rects)
// 			{
// 				DrawRect(PDI, R, Col, bExcluded ? 0.5f : 1.0f);
// 			}
// 			for (const SCF::FPlanePoly& Poly : E.Polys)
// 			{
// 				const int32 N = Poly.Verts.Num();
// 				for (int32 i = 0; i < N; ++i)
// 				{
// 					PDI->DrawLine(Poly.Verts[i], Poly.Verts[(i + 1) % N], Col, SDPG_Foreground, bExcluded ? 0.5f : 1.0f);
// 				}
// 			}
// 		}
// 	}
//
// 	// picked planes that are not part of the auto preview
// 	for (const int32 Cl : PickedPlanes)
// 	{
// 		if (FindAutoEntry(Cl) && bShowPreview) { continue; }
// 		for (const SCF::FPlaneRect& R : GetPickRects(Cl))
// 		{
// 			DrawRect(PDI, R, FLinearColor(0.f, 1.f, 1.f), 2.0f);
// 		}
// 	}
//
// 	if (HoverCluster >= 0)
// 	{
// 		for (const SCF::FPlaneRect& R : GetPickRects(HoverCluster))
// 		{
// 			DrawRect(PDI, R, FLinearColor::White, 2.5f);
// 		}
// 	}
//
// 	// markers: picked vertices and the rectangle they would produce
// 	for (const FVector& P : PickedLocal)
// 	{
// 		PDI->DrawPoint(P, FLinearColor(1.f, 0.5f, 0.f), 14.f, SDPG_Foreground);
// 	}
// 	if (PickedLocal.Num() >= 3)
// 	{
// 		SCF::FPlaneRect R;
// 		if (SCF::FitRectToPoints(PickedLocal, R))
// 		{
// 			DrawRect(PDI, R, FLinearColor(1.f, 0.f, 1.f), 2.5f);
// 		}
// 	}
// 	if (bHoverVertex)
// 	{
// 		PDI->DrawPoint(HoverLocal, FLinearColor::Yellow, 18.f, SDPG_Foreground);
// 	}
// }
//
// void FSCFPreviewClient::DrawCanvas(FViewport& InViewport, FSceneView& View, FCanvas& Canvas)
// {
// 	FEditorViewportClient::DrawCanvas(InViewport, View, Canvas);
// 	if (!GEngine) { return; }
// 	const UFont* Font = GEngine->GetSmallFont();
// 	float Y = 8.f;
// 	auto Line = [&](const FString& Text, const FLinearColor& Color = FLinearColor::White)
// 	{
// 		FCanvasTextItem Item(FVector2D(8.f, Y), FText::FromString(Text), Font, Color);
// 		Item.EnableShadow(FLinearColor::Black);
// 		Canvas.DrawItem(Item);
// 		Y += 14.f;
// 	};
//
// 	if (!bValid)
// 	{
// 		Line(Mesh.IsValid() ? TEXT("Could not read this mesh (see the log).") : TEXT("Pick a Target Mesh in the settings."), FLinearColor::Red);
// 		return;
// 	}
// 	Line(TEXT("Click vertex = marker | Shift+click plane | Ctrl+click exclude plane | Enter create picked | A create all | Backspace undo | C clear | P preview | R refresh"));
// 	Line(FString::Printf(TEXT("Markers: %d   Picked planes: %d   Auto planes: %d (excluded %d)"), PickedLocal.Num(), PickedPlanes.Num(), Auto.Num(), Excluded.Num()), FLinearColor::Yellow);
// }
//
// // ---------------------------------------------------------------------------------------------------------------------
// // Widget
// // ---------------------------------------------------------------------------------------------------------------------
//
// void SSCFPreviewViewport::Construct(const FArguments& InArgs)
// {
// 	Scene = MakeShareable(new FPreviewScene(FPreviewScene::ConstructionValues()));
// 	ModeTools = MakeShareable(new FEditorModeTools());
// 	SEditorViewport::Construct(SEditorViewport::FArguments());
// }
//
// SSCFPreviewViewport::~SSCFPreviewViewport()
// {
// 	if (PreviewClient.IsValid())
// 	{
// 		PreviewClient->Cleanup();
// 	}
// }
//
// TSharedRef<FEditorViewportClient> SSCFPreviewViewport::MakeEditorViewportClient()
// {
// 	PreviewClient = MakeShareable(new FSCFPreviewClient(ModeTools.Get(), Scene.Get(), SharedThis(this)));
// 	return PreviewClient.ToSharedRef();
// }
