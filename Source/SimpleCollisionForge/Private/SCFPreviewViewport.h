#pragma once

#include "CoreMinimal.h"
#include "EditorViewportClient.h"
#include "SEditorViewport.h"
#include "Core/SCFCore.h"

class FPreviewScene;
class FEditorModeTools;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Viewport client of the tool window's own 3D preview.
 *
 *  Click (no drag)        pick the vertex under the cursor (orange marker; 3+ markers -> one box)
 *  Shift + click          pick / unpick the whole plane under the cursor
 *  Ctrl + click           exclude / include a previewed plane for 'Create all'
 *  Drag / Alt+drag / RMB  camera (orbit around the mesh, standard viewport controls)
 *  Enter, A, Backspace, C, P, R  = Create picked, Create all, Undo, Clear, Preview on/off, Refresh
 *
 * Markers and the preview are drawn lines and points, not meshes or actors.
 */
class FSCFPreviewClient : public FEditorViewportClient
{
public:
	FSCFPreviewClient(FEditorModeTools* InModeTools, FPreviewScene* InScene, const TWeakPtr<SEditorViewport>& InWidget);
	virtual ~FSCFPreviewClient() override;

	void SetMesh(UStaticMesh* InMesh);
	void Cleanup();

	// toolbar / key actions
	void Rebuild();
	void CommitPicks();
	void AutoAll();
	void UndoLast();
	void ClearPicks();
	void TogglePreview();
	void ToggleCollisionView();
	void FocusMesh();

	/** Orbit around the mesh centre by the given angles (degrees). Positive yaw turns the camera to the left around the mesh. */
	void OrbitBy(float YawDeg, float PitchDeg);
	/** 0 Front(+X) 1 Back(-X) 2 Right(+Y) 3 Left(-Y) 4 Top 5 Bottom: camera looks at the mesh from that side. */
	void ViewFromSide(int32 Side);
	void OrbitYawLeft()   { OrbitBy(-20.f, 0.f); }
	void OrbitYawRight()  { OrbitBy(20.f, 0.f); }
	void OrbitPitchUp()   { OrbitBy(0.f, 15.f); }
	void OrbitPitchDown() { OrbitBy(0.f, -15.f); }
	void OrbitFlip()      { OrbitBy(180.f, 0.f); }
	void ViewFront()  { ViewFromSide(0); }
	void ViewBack()   { ViewFromSide(1); }
	void ViewRight()  { ViewFromSide(2); }
	void ViewLeft()   { ViewFromSide(3); }
	void ViewTop()    { ViewFromSide(4); }
	void ViewBottom() { ViewFromSide(5); }

	/** 3+ picked vertices -> a zone box (mesh-local) around them, added to the settings' Zones. */
	void ZoneFromPicks();

	virtual void Tick(float DeltaSeconds) override;
	virtual bool InputKey(const FInputKeyEventArgs& EventArgs) override;
	virtual void Draw(const FSceneView* View, FPrimitiveDrawInterface* PDI) override;
	virtual void DrawCanvas(FViewport& InViewport, FSceneView& View, FCanvas& Canvas) override;

private:
	struct FAutoEntry
	{
		int32 Cluster = -1;
		SCF::FParams Params;      // global or zone parameters of this plane
		int32 ZoneIndex = -1;
		TArray<SCF::FPlaneRect> Rects;
		TArray<SCF::FPlanePoly> Polys;
	};

	void UpdateHover();
	void HandleClick(bool bShift, bool bCtrl);
	const TArray<SCF::FPlaneRect>& GetPickRects(int32 Cluster);
	const FAutoEntry* FindAutoEntry(int32 Cluster) const;
	void DrawRect(FPrimitiveDrawInterface* PDI, const SCF::FPlaneRect& R, const FLinearColor& Color, float Thickness) const;
	void RefreshCollisionDisplay();

	FPreviewScene* Scene = nullptr;
	UStaticMeshComponent* MeshComp = nullptr;   // rooted manually, removed in Cleanup()
	TWeakObjectPtr<UStaticMesh> Mesh;
	bool bValid = false;
	bool bShowPreview = true;
	bool bShowCollision = false;

	TArray<FVector> Pos;
	TArray<int32> Idx;
	SCF::FPlaneSet Set;                  // relaxed analysis: every plane, even tiny ones
	SCF::FParams AutoParams;             // what 'Create all' uses
	TArray<FAutoEntry> Auto;
	TMap<int32, TArray<SCF::FPlaneRect>> PickRectCache;

	TArray<FVector> PickedLocal;         // markers: picked vertices (mesh space)
	TArray<int32> PickedPlanes;
	TSet<int32> Excluded;
	TArray<int32> PickOrder;             // -1 = vertex, >=0 = plane cluster

	bool bHoverVertex = false;
	FVector HoverLocal = FVector::ZeroVector;
	int32 HoverCluster = -1;

	bool bPressTracking = false;
	int32 PressX = 0;
	int32 PressY = 0;
	FString LevelSelKey;
	FString BrowserSelKey;
	double NextSelectionPoll = 0.0;

	int32 LastHoverX = -1;
	int32 LastHoverY = -1;
};

/** Slate widget hosting the preview viewport. */
class SSCFPreviewViewport : public SEditorViewport
{
public:
	SLATE_BEGIN_ARGS(SSCFPreviewViewport) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SSCFPreviewViewport() override;

	TSharedPtr<FSCFPreviewClient> GetPreviewClient() const { return PreviewClient; }

protected:
	virtual TSharedRef<FEditorViewportClient> MakeEditorViewportClient() override;

private:
	TSharedPtr<FPreviewScene> Scene;
	TSharedPtr<FEditorModeTools> ModeTools;
	TSharedPtr<FSCFPreviewClient> PreviewClient;
};

// todo : jkjkjlnljnl 

// #pragma once
//
// #include "CoreMinimal.h"
// #include "EditorViewportClient.h"
// #include "SEditorViewport.h"
// #include "Core/SCFCore.h"
//
// class FPreviewScene;
// class FEditorModeTools;
// class UStaticMesh;
// class UStaticMeshComponent;
//
// /**
//  * Viewport client of the tool window's own 3D preview.
//  *
//  *  Click (no drag)        pick the vertex under the cursor (orange marker; 3+ markers -> one box)
//  *  Shift + click          pick / unpick the whole plane under the cursor
//  *  Ctrl + click           exclude / include a previewed plane for 'Create all'
//  *  Drag / Alt+drag / RMB  camera (orbit around the mesh, standard viewport controls)
//  *  Enter, A, Backspace, C, P, R  = Create picked, Create all, Undo, Clear, Preview on/off, Refresh
//  *
//  * Markers and the preview are drawn lines and points, not meshes or actors.
//  */
// class FSCFPreviewClient : public FEditorViewportClient
// {
// public:
// 	FSCFPreviewClient(FEditorModeTools* InModeTools, FPreviewScene* InScene, const TWeakPtr<SEditorViewport>& InWidget);
// 	virtual ~FSCFPreviewClient() override;
//
// 	void SetMesh(UStaticMesh* InMesh);
// 	void Cleanup();
//
// 	// toolbar / key actions
// 	void Rebuild();
// 	void CommitPicks();
// 	void AutoAll();
// 	void UndoLast();
// 	void ClearPicks();
// 	void TogglePreview();
// 	void ToggleCollisionView();
// 	void FocusMesh();
//
// 	virtual void Tick(float DeltaSeconds) override;
// 	virtual bool InputKey(const FInputKeyEventArgs& EventArgs) override;
// 	virtual void Draw(const FSceneView* View, FPrimitiveDrawInterface* PDI) override;
// 	virtual void DrawCanvas(FViewport& InViewport, FSceneView& View, FCanvas& Canvas) override;
//
// private:
// 	struct FAutoEntry
// 	{
// 		int32 Cluster = -1;
// 		TArray<SCF::FPlaneRect> Rects;
// 		TArray<SCF::FPlanePoly> Polys;
// 	};
//
// 	void UpdateHover();
// 	void HandleClick(bool bShift, bool bCtrl);
// 	const TArray<SCF::FPlaneRect>& GetPickRects(int32 Cluster);
// 	const FAutoEntry* FindAutoEntry(int32 Cluster) const;
// 	void DrawRect(FPrimitiveDrawInterface* PDI, const SCF::FPlaneRect& R, const FLinearColor& Color, float Thickness) const;
// 	void RefreshCollisionDisplay();
//
// 	FPreviewScene* Scene = nullptr;
// 	UStaticMeshComponent* MeshComp = nullptr;   // rooted manually, removed in Cleanup()
// 	TWeakObjectPtr<UStaticMesh> Mesh;
// 	bool bValid = false;
// 	bool bShowPreview = true;
// 	bool bShowCollision = false;
//
// 	TArray<FVector> Pos;
// 	TArray<int32> Idx;
// 	SCF::FPlaneSet Set;                  // relaxed analysis: every plane, even tiny ones
// 	SCF::FParams AutoParams;             // what 'Create all' uses
// 	TArray<FAutoEntry> Auto;
// 	TMap<int32, TArray<SCF::FPlaneRect>> PickRectCache;
//
// 	TArray<FVector> PickedLocal;         // markers: picked vertices (mesh space)
// 	TArray<int32> PickedPlanes;
// 	TSet<int32> Excluded;
// 	TArray<int32> PickOrder;             // -1 = vertex, >=0 = plane cluster
//
// 	bool bHoverVertex = false;
// 	FVector HoverLocal = FVector::ZeroVector;
// 	int32 HoverCluster = -1;
//
// 	bool bPressTracking = false;
// 	int32 PressX = 0;
// 	int32 PressY = 0;
// 	int32 LastHoverX = -1;
// 	int32 LastHoverY = -1;
// };
//
// /** Slate widget hosting the preview viewport. */
// class SSCFPreviewViewport : public SEditorViewport
// {
// public:
// 	SLATE_BEGIN_ARGS(SSCFPreviewViewport) {}
// 	SLATE_END_ARGS()
//
// 	void Construct(const FArguments& InArgs);
// 	virtual ~SSCFPreviewViewport() override;
//
// 	TSharedPtr<FSCFPreviewClient> GetPreviewClient() const { return PreviewClient; }
//
// protected:
// 	virtual TSharedRef<FEditorViewportClient> MakeEditorViewportClient() override;
//
// private:
// 	TSharedPtr<FPreviewScene> Scene;
// 	TSharedPtr<FEditorModeTools> ModeTools;
// 	TSharedPtr<FSCFPreviewClient> PreviewClient;
// };
