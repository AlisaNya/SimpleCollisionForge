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

	virtual void Tick(float DeltaSeconds) override;
	virtual bool InputKey(const FInputKeyEventArgs& EventArgs) override;
	virtual void Draw(const FSceneView* View, FPrimitiveDrawInterface* PDI) override;
	virtual void DrawCanvas(FViewport& InViewport, FSceneView& View, FCanvas& Canvas) override;

private:
	struct FAutoEntry
	{
		int32 Cluster = -1;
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
