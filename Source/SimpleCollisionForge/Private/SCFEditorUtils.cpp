#include "SCFEditorUtils.h"

#include "SCFSettings.h"
#include "SCFMarkerActor.h"
#include "Core/SCFCore.h"

#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Framework/Notifications/NotificationManager.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "ScopedTransaction.h"
#include "StaticMeshAttributes.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Notifications/SNotificationList.h"

DEFINE_LOG_CATEGORY_STATIC(LogSCF, Log, All);

#define LOCTEXT_NAMESPACE "SimpleCollisionForge"

namespace
{
	const TCHAR* GGeneratedPrefix = TEXT("SCF_");

	// Remembered so the marker buttons keep working while the markers (not the mesh) are selected.
	TWeakObjectPtr<UStaticMeshComponent> GLastTargetComp;

	bool ExtractMesh(UStaticMesh* Mesh, int32 LOD, TArray<FVector>& OutPos, TArray<int32>& OutIdx, FString& OutError)
	{
		if (!Mesh)
		{
			OutError = TEXT("No target static mesh.");
			return false;
		}
		const FMeshDescription* MD = Mesh->GetMeshDescription(LOD);
		if (!MD)
		{
			OutError = FString::Printf(TEXT("'%s' has no editable mesh description for LOD %d."), *Mesh->GetName(), LOD);
			return false;
		}

		FStaticMeshConstAttributes Attr(*MD);
		auto VertexPositions = Attr.GetVertexPositions();

		TMap<FVertexID, int32> Remap;
		for (const FVertexID V : MD->Vertices().GetElementIDs())
		{
			Remap.Add(V, OutPos.Num());
			OutPos.Add(FVector(VertexPositions[V]));
		}
		for (const FTriangleID T : MD->Triangles().GetElementIDs())
		{
			const auto TV = MD->GetTriangleVertices(T);
			// UE front faces are clockwise; the core expects counter-clockwise = outward normal, so swap 1 and 2.
			OutIdx.Add(Remap[TV[0]]);
			OutIdx.Add(Remap[TV[2]]);
			OutIdx.Add(Remap[TV[1]]);
		}
		return OutIdx.Num() >= 3;
	}

	UBodySetup* GetOrCreateBodySetup(UStaticMesh* Mesh)
	{
		UBodySetup* BS = Mesh->GetBodySetup();
		if (!BS)
		{
			Mesh->CreateBodySetup();
			BS = Mesh->GetBodySetup();
		}
		return BS;
	}

	void FinalizeCollision(UStaticMesh* Mesh, UBodySetup* BS, bool bSimpleAsComplex)
	{
		if (bSimpleAsComplex)
		{
			BS->CollisionTraceFlag = CTF_UseSimpleAsComplex;
		}
		BS->InvalidatePhysicsData();
		BS->CreatePhysicsMeshes();
		Mesh->MarkPackageDirty();

		for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
		{
			if (It->GetStaticMesh() == Mesh)
			{
				It->RecreatePhysicsState();
			}
		}
		if (GEditor)
		{
			GEditor->RedrawAllViewports();
		}
	}

	int32 RemoveGeneratedInternal(UBodySetup* BS)
	{
		return BS->AggGeom.BoxElems.RemoveAll([](const FKBoxElem& E)
		{
			return E.GetName().ToString().StartsWith(GGeneratedPrefix);
		});
	}

	int32 AddBoxes(UStaticMesh* Mesh, const TArray<SCF::FBoxResult>& Boxes, const TCHAR* NameTag, const USCFToolSettings& S, bool bAllowClean)
	{
		UBodySetup* BS = GetOrCreateBodySetup(Mesh);
		if (!BS)
		{
			return 0;
		}

		const FScopedTransaction Tx(LOCTEXT("AddBoxesTx", "Simple Collision Forge"));
		Mesh->Modify();
		BS->Modify();

		if (bAllowClean)
		{
			switch (S.CleanMode)
			{
			case ESCFCleanMode::ReplaceGenerated: RemoveGeneratedInternal(BS); break;
			case ESCFCleanMode::ClearAllSimple:   BS->RemoveSimpleCollision(); break;
			default: break;
			}
		}

		int32 Counter = 0;
		for (const FKBoxElem& E : BS->AggGeom.BoxElems)
		{
			if (E.GetName().ToString().StartsWith(NameTag)) { ++Counter; }
		}

		int32 Added = 0;
		for (const SCF::FBoxResult& B : Boxes)
		{
			FKBoxElem E;
			E.X = static_cast<float>(B.HalfExtents.X * 2.0);
			E.Y = static_cast<float>(B.HalfExtents.Y * 2.0);
			E.Z = static_cast<float>(B.HalfExtents.Z * 2.0);
			const FMatrix Basis(B.AxisX, B.AxisY, B.AxisZ, FVector::ZeroVector);
			E.SetTransform(FTransform(FQuat(Basis), B.Center));
			E.SetName(FName(*FString::Printf(TEXT("%s_%d"), NameTag, Counter++)));
			BS->AggGeom.BoxElems.Add(E);
			++Added;
		}

		FinalizeCollision(Mesh, BS, S.bUseSimpleAsComplex);
		UE_LOG(LogSCF, Log, TEXT("[%s] added %d box(es); BodySetup now has %d box elem(s), TraceFlag=%d"),
			*Mesh->GetName(), Added, BS->AggGeom.BoxElems.Num(), (int32)BS->CollisionTraceFlag);
		for (const FKBoxElem& E : BS->AggGeom.BoxElems)
		{
			UE_LOG(LogSCF, Log, TEXT("   %s center=%s size=(%.1f %.1f %.1f)"), *E.GetName().ToString(), *E.Center.ToString(), E.X, E.Y, E.Z);
		}
		return Added;
	}

	// ---- marker helpers ----
	struct FMarkerContext
	{
		UStaticMeshComponent* Comp = nullptr;
		UStaticMesh* Mesh = nullptr;
		TArray<ASCFMarkerActor*> Markers;
	};

	bool ResolveContext(USCFToolSettings& S, FMarkerContext& Ctx, FString& OutError)
	{
		USelection* Sel = GEditor ? GEditor->GetSelectedActors() : nullptr;
		if (Sel)
		{
			for (FSelectionIterator It(*Sel); It; ++It)
			{
				AActor* A = Cast<AActor>(*It);
				if (!A) { continue; }
				if (ASCFMarkerActor* M = Cast<ASCFMarkerActor>(A))
				{
					Ctx.Markers.Add(M);
				}
				else if (!Ctx.Comp)
				{
					TArray<UStaticMeshComponent*> Comps;
					A->GetComponents(Comps);
					for (UStaticMeshComponent* C : Comps)
					{
						if (C && C->GetStaticMesh()) { Ctx.Comp = C; break; }
					}
				}
			}
		}
		if (Ctx.Comp)
		{
			GLastTargetComp = Ctx.Comp;
		}
		else if (GLastTargetComp.IsValid())
		{
			Ctx.Comp = GLastTargetComp.Get();
		}
		if (!Ctx.Comp || !Ctx.Comp->GetStaticMesh())
		{
			OutError = TEXT("Select the Static Mesh actor in the level first (then the markers).");
			return false;
		}
		Ctx.Mesh = Ctx.Comp->GetStaticMesh();
		S.TargetMesh = Ctx.Mesh;

		if (Ctx.Markers.Num() == 0)
		{
			UWorld* World = GEditor->GetEditorWorldContext().World();
			for (TActorIterator<ASCFMarkerActor> It(World); It; ++It)
			{
				Ctx.Markers.Add(*It);
			}
		}
		return true;
	}

	void ConsumeMarkers(const FMarkerContext& Ctx)
	{
		for (ASCFMarkerActor* M : Ctx.Markers)
		{
			if (M && M->GetWorld())
			{
				M->GetWorld()->EditorDestroyActor(M, true);
			}
		}
	}
}

namespace SCFEditorUtils
{
	void Toast(const FString& Text, bool bSuccess)
	{
		UE_LOG(LogSCF, Log, TEXT("%s"), *Text);
		FNotificationInfo Info(FText::FromString(Text));
		Info.ExpireDuration = 4.0f;
		Info.bFireAndForget = true;
		TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info);
		if (Item.IsValid())
		{
			Item->SetCompletionState(bSuccess ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
		}
	}

	bool ExtractMeshForTool(UStaticMesh* Mesh, int32 LOD, TArray<FVector>& OutPos, TArray<int32>& OutIdx, FString& OutError)
	{
		return ExtractMesh(Mesh, LOD, OutPos, OutIdx, OutError);
	}

	UStaticMeshComponent* GetSelectedMeshComponent()
	{
		USelection* Sel = GEditor ? GEditor->GetSelectedActors() : nullptr;
		if (!Sel) { return nullptr; }
		for (FSelectionIterator It(*Sel); It; ++It)
		{
			AActor* A = Cast<AActor>(*It);
			if (!A || Cast<ASCFMarkerActor>(A)) { continue; }
			TArray<UStaticMeshComponent*> Comps;
			A->GetComponents(Comps);
			for (UStaticMeshComponent* C : Comps)
			{
				if (C && C->GetStaticMesh())
				{
					GLastTargetComp = C;
					return C;
				}
			}
		}
		return nullptr;
	}

	FSCFResult AddBoxFromLocalPoints(UStaticMesh* Mesh, const TArray<FVector>& LocalPoints, const USCFToolSettings& S)
	{
		FSCFResult R;
		if (!Mesh) { R.Message = TEXT("No mesh."); return R; }
		if (LocalPoints.Num() < 3) { R.Message = TEXT("Need at least 3 points."); return R; }

		SCF::FPlaneRect Rect;
		if (!SCF::FitRectToPoints(LocalPoints, Rect))
		{
			R.Message = TEXT("Points are collinear - cannot define a plane.");
			return R;
		}
		// Face away from the mesh bounds centre so 'Behind' means 'towards the inside'.
		const FVector Pivot = Mesh->GetBounds().Origin;
		if (FVector::DotProduct(Rect.Normal, Rect.Center - Pivot) < 0.0)
		{
			SCF::FlipRect(Rect);
		}

		TArray<SCF::FBoxResult> Boxes;
		Boxes.Add(SCF::RectToBox(Rect, S.Thickness, S.GetThicknessMode(S.MarkerThicknessMode)));
		R.Planes = 1;
		R.Boxes = AddBoxes(Mesh, Boxes, TEXT("SCF_Marker"), S, false);
		R.bOk = R.Boxes > 0;
		R.Message = FString::Printf(TEXT("%s: 1 box from %d point(s)."), *Mesh->GetName(), LocalPoints.Num());
		return R;
	}

	FSCFResult AddBoxesFromPlanes(UStaticMesh* Mesh, const SCF::FPlaneSet& Set, const TArray<int32>& ClusterIds,
		const SCF::FParams& P, const USCFToolSettings& S, const TCHAR* NameTag, bool bAllowClean)
	{
		FSCFResult R;
		if (!Mesh) { R.Message = TEXT("No mesh."); return R; }

		const SCF::EThicknessMode Mode = S.GetThicknessMode(S.ThicknessMode);
		TArray<SCF::FBoxResult> Boxes;
		for (const int32 ci : ClusterIds)
		{
			TArray<SCF::FPlaneRect> Rects;
			SCF::BuildRects(Set, ci, P, Rects);
			++R.Planes;
			for (const SCF::FPlaneRect& Rect : Rects)
			{
				if (Boxes.Num() >= S.MaxTotalBoxes) { break; }
				Boxes.Add(SCF::RectToBox(Rect, S.Thickness, Mode));
			}
		}
		if (Boxes.Num() == 0)
		{
			R.Message = FString::Printf(TEXT("No boxes from %d plane(s) (filters too strict?)."), ClusterIds.Num());
			return R;
		}
		R.Boxes = AddBoxes(Mesh, Boxes, NameTag, S, bAllowClean);
		R.bOk = R.Boxes > 0;
		R.Message = FString::Printf(TEXT("%s: %d plane(s) -> %d box(es)."), *Mesh->GetName(), R.Planes, R.Boxes);
		return R;
	}

	FSCFResult GenerateAuto(UStaticMesh* Mesh, const USCFToolSettings& S)
	{
		FSCFResult R;
		TArray<FVector> Pos;
		TArray<int32> Idx;
		if (!ExtractMesh(Mesh, S.SourceLOD, Pos, Idx, R.Message))
		{
			return R;
		}

		const SCF::FParams P = S.MakeParams();
		SCF::FPlaneSet Set;
		SCF::Analyze(Pos, Idx, P, Set);
		UE_LOG(LogSCF, Log, TEXT("[%s] LOD%d: %d verts, %d tris -> %d plane(s) after filters"),
			*Mesh->GetName(), S.SourceLOD, Pos.Num(), Idx.Num() / 3, Set.Clusters.Num());

		TArray<int32> Ids;
		for (int32 ci = 0; ci < Set.Clusters.Num(); ++ci)
		{
			if (S.bSkipDownFacingPlanes && Set.Clusters[ci].Normal.Z < -0.7) { continue; }
			Ids.Add(ci);
		}
		if (Ids.Num() == 0)
		{
			R.Message = FString::Printf(TEXT("No boxes: %d verts, %d tris, %d plane(s). Lower 'Min Plane Area' / 'Min Box Size' or raise the tolerances."),
				Pos.Num(), Idx.Num() / 3, Set.Clusters.Num());
			return R;
		}
		return AddBoxesFromPlanes(Mesh, Set, Ids, P, S, TEXT("SCF_Auto"), true);
	}

	int32 RemoveGenerated(UStaticMesh* Mesh)
	{
		if (!Mesh) { return 0; }
		UBodySetup* BS = Mesh->GetBodySetup();
		if (!BS) { return 0; }
		const FScopedTransaction Tx(LOCTEXT("RemoveTx", "Remove generated collision"));
		Mesh->Modify();
		BS->Modify();
		const int32 N = RemoveGeneratedInternal(BS);
		if (N > 0)
		{
			FinalizeCollision(Mesh, BS, false);
		}
		return N;
	}

	void SpawnMarker(USCFToolSettings& S)
	{
		if (!GEditor) { return; }
		UWorld* World = GEditor->GetEditorWorldContext().World();
		if (!World) { return; }

		FMarkerContext Ctx;
		FString Err;
		FVector Loc = FVector::ZeroVector;
		if (ResolveContext(S, Ctx, Err))
		{
			// Each new marker goes to the next corner of the mesh bounds (cycling through 8), so it starts near geometry.
			int32 Existing = 0;
			for (TActorIterator<ASCFMarkerActor> It(World); It; ++It) { ++Existing; }
			const FBox Box = Ctx.Comp->Bounds.GetBox();
			const int32 Corner = Existing % 8;
			Loc = FVector((Corner & 1) ? Box.Max.X : Box.Min.X,
				(Corner & 2) ? Box.Max.Y : Box.Min.Y,
				(Corner & 4) ? Box.Max.Z : Box.Min.Z);
		}

		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ASCFMarkerActor* M = World->SpawnActor<ASCFMarkerActor>(Loc, FRotator::ZeroRotator, Params);
		if (M)
		{
			M->SetActorLabel(TEXT("SCF Marker"));
			M->SetActorScale3D(FVector(S.MarkerScale)); // root = sphere, 1.0 == 100cm diameter
			GEditor->SelectNone(false, true);
			GEditor->SelectActor(M, true, true);
		}
	}

	FSCFResult SnapMarkers(USCFToolSettings& S)
	{
		FSCFResult R;
		FMarkerContext Ctx;
		if (!ResolveContext(S, Ctx, R.Message)) { return R; }
		if (Ctx.Markers.Num() == 0) { R.Message = TEXT("No markers."); return R; }

		TArray<FVector> Pos;
		TArray<int32> Idx;
		if (!ExtractMesh(Ctx.Mesh, S.SourceLOD, Pos, Idx, R.Message)) { return R; }

		const FTransform& XForm = Ctx.Comp->GetComponentTransform();
		int32 Snapped = 0;
		for (ASCFMarkerActor* M : Ctx.Markers)
		{
			const FVector From = M->GetActorLocation();
			double Best = (S.MarkerSnapRadius <= 0.0f) ? TNumericLimits<double>::Max() : (double)S.MarkerSnapRadius;
			FVector BestWorld = From;
			bool bFound = false;
			for (const FVector& V : Pos)
			{
				const FVector W = XForm.TransformPosition(V);
				const double D = FVector::Dist(W, From);
				if (D <= Best) { Best = D; BestWorld = W; bFound = true; }
			}
			if (bFound)
			{
				M->SetActorLocation(BestWorld);
				++Snapped;
			}
		}
		R.bOk = Snapped > 0;
		R.Boxes = Snapped;
		R.Message = FString::Printf(TEXT("Snapped %d of %d marker(s) to vertices."), Snapped, Ctx.Markers.Num());
		return R;
	}

	FSCFResult BoxFromMarkers(USCFToolSettings& S)
	{
		FSCFResult R;
		FMarkerContext Ctx;
		if (!ResolveContext(S, Ctx, R.Message)) { return R; }
		if (Ctx.Markers.Num() < 3) { R.Message = TEXT("Need at least 3 markers."); return R; }

		const FTransform& XForm = Ctx.Comp->GetComponentTransform();
		TArray<FVector> Local;
		for (ASCFMarkerActor* M : Ctx.Markers)
		{
			Local.Add(XForm.InverseTransformPosition(M->GetActorLocation()));
		}

		R = AddBoxFromLocalPoints(Ctx.Mesh, Local, S);
		if (R.bOk && S.bConsumeMarkers) { ConsumeMarkers(Ctx); }
		return R;
	}

	FSCFResult PlanesFromMarkers(USCFToolSettings& S)
	{
		FSCFResult R;
		FMarkerContext Ctx;
		if (!ResolveContext(S, Ctx, R.Message)) { return R; }
		if (Ctx.Markers.Num() == 0) { R.Message = TEXT("No markers."); return R; }

		TArray<FVector> Pos;
		TArray<int32> Idx;
		if (!ExtractMesh(Ctx.Mesh, S.SourceLOD, Pos, Idx, R.Message)) { return R; }

		// Marker-picked planes are explicit, so area/size filters are relaxed.
		SCF::FParams P = S.MakeParams();
		P.MinPlaneArea = 0.0;
		P.MinRectSize = 0.5;
		P.MaxPlanes = 1000000;
		SCF::FPlaneSet Set;
		SCF::Analyze(Pos, Idx, P, Set);

		const FTransform& XForm = Ctx.Comp->GetComponentTransform();
		const double Scale = FMath::Max(Ctx.Comp->GetComponentScale().GetMax(), 1e-3);
		TArray<int32> Picked;
		for (ASCFMarkerActor* M : Ctx.Markers)
		{
			const FVector L = XForm.InverseTransformPosition(M->GetActorLocation());
			const int32 ci = SCF::FindClusterNearPoint(Set, L, S.MarkerPlaneSearchRadius / Scale);
			if (ci >= 0) { Picked.AddUnique(ci); }
		}
		if (Picked.Num() == 0)
		{
			R.Message = TEXT("No marker is close enough to a face (see 'Marker Plane Search Radius').");
			return R;
		}

		R = AddBoxesFromPlanes(Ctx.Mesh, Set, Picked, P, S, TEXT("SCF_Plane"), false);
		if (R.bOk && S.bConsumeMarkers) { ConsumeMarkers(Ctx); }
		return R;
	}

	int32 DeleteAllMarkers()
	{
		if (!GEditor) { return 0; }
		UWorld* World = GEditor->GetEditorWorldContext().World();
		int32 N = 0;
		TArray<ASCFMarkerActor*> All;
		for (TActorIterator<ASCFMarkerActor> It(World); It; ++It) { All.Add(*It); }
		for (ASCFMarkerActor* M : All)
		{
			World->EditorDestroyActor(M, true);
			++N;
		}
		return N;
	}
}

#undef LOCTEXT_NAMESPACE
