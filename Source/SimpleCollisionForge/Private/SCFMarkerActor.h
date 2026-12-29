// Copyright 2026 UnrealEssence. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SCFMarkerActor.generated.h"

class UStaticMeshComponent;

/** Editor-only point marker. Spawned transient (never saved into the level). */
UCLASS(NotBlueprintable, HideCategories = (Input, Replication, Collision, HLOD, Cooking, LOD, Physics, Rendering))
class ASCFMarkerActor : public AActor
{
	GENERATED_BODY()

public:
	ASCFMarkerActor();

	UPROPERTY(VisibleAnywhere, Category = "Marker")
	TObjectPtr<UStaticMeshComponent> Visual;
};
