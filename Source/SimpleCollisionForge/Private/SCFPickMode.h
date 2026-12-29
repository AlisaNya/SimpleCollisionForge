// Copyright 2026 UnrealEssence. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Tools/UEdMode.h"
#include "Tools/LegacyEdModeWidgetHelpers.h" // UBaseLegacyWidgetEdMode: InputKey/MouseMove/Render/DrawHUD live here since UE 5.5
#include "Core/SCFCore.h"
#include "SCFPickMode.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * Level-editor mode: click mesh vertices / planes directly in the viewport.
 *
 *  LMB             pick a vertex (3+ vertices -> one box)
 *  Shift+LMB       pick / unpick the whole plane under the cursor
 *  Ctrl+LMB        exclude / include a previewed plane from 'A' (auto for all)
 *  Enter           create boxes from picked vertices and picked planes
 *  A               create boxes for every previewed plane that is not excluded
 *  Backspace       undo last pick        C   clear picks
 *  P               toggle plane preview  R   re-analyse (after changing settings)
 *  Esc             leave the mode
 *
 * Perspective viewports only. Alt / RMB navigation is left alone.
 */
UCLASS()
class USCFPickMode : public UBaseLegacyWidgetEdMode
{
	GENERATED_BODY()

public:
	static const FEditorModeID EM_ID;

	USCFPickMode();

	virtual void Enter() override;
	virtual void Exit() override;
	virtual bool InputKey(FEditorViewportClient* VC, FViewport* Viewport, FKey Key, EInputEvent Event) override;
	virtual bool MouseMove(FEditorViewportClient* VC, FViewport* Viewport, int32 X, int32 Y) override;
	virtual void Render(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI) override;
	virtual void DrawHUD(FEditorViewportClient* VC, FViewport* Viewport, const FSceneView* View, FCanvas* Canvas) override;
	virtual bool UsesToolkits() const override { return false; }

private:
	struct FAutoEntry
	{
		int32 Cluster = -1;
		TArray<SCF::FPlaneRect> Rects;
		TArray<SCF::FPlanePoly> Polys; // convex outlines (triangles, arches), mesh-local
	};

	void Rebuild();
	void UpdateHover(FEditorViewportClient* VC);
	void CommitPicks();
	void AutoAll();
	void UndoLast();
	void ClearPicks();
	void Redraw(FEditorViewportClient* VC);

	const TArray<SCF::FPlaneRect>& GetPickRects(int32 Cluster);
	const FAutoEntry* FindAutoEntry(int32 Cluster) const;
	void DrawRectWorld(FPrimitiveDrawInterface* PDI, const SCF::FPlaneRect& R, const FLinearColor& Color, float Thickness) const;

	TWeakObjectPtr<UStaticMeshComponent> Comp;
	TWeakObjectPtr<UStaticMesh> Mesh;
	bool bValid = false;
	bool bShowPreview = true;

	TArray<FVector> Pos;
	TArray<int32> Idx;
	SCF::FPlaneSet Set;                 // relaxed analysis: every plane, even tiny ones
	SCF::FParams AutoParams;            // what 'A' would use
	TArray<FAutoEntry> Auto;            // planes that pass the auto filters, with their rectangles
	TMap<int32, TArray<SCF::FPlaneRect>> PickRectCache;

	TArray<FVector> PickedLocal;        // picked vertices (mesh space)
	TArray<int32> PickedPlanes;
	TSet<int32> Excluded;
	TArray<int32> PickOrder;            // -1 = vertex, >=0 = plane cluster (for undo)

	bool bHoverVertex = false;
	FVector HoverLocal = FVector::ZeroVector;
	int32 HoverCluster = -1;
	bool bConsumedLMB = false;
};
