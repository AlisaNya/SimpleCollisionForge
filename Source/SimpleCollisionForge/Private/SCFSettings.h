#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Core/SCFCore.h"
#include "SCFSettings.generated.h"

class UStaticMesh;

UENUM()
enum class ESCFThicknessMode : uint8
{
	Behind   UMETA(DisplayName = "Behind surface (into the solid)"),
	Centered UMETA(DisplayName = "Centered on surface"),
	InFront  UMETA(DisplayName = "In front of surface")
};

UENUM()
enum class ESCFCleanMode : uint8
{
	KeepExisting       UMETA(DisplayName = "Keep existing collision"),
	ReplaceGenerated   UMETA(DisplayName = "Replace boxes made by this tool"),
	ClearAllSimple     UMETA(DisplayName = "Clear ALL simple collision first")
};

UENUM()
enum class ESCFPreset : uint8
{
	Custom   UMETA(DisplayName = "Custom (edit values below)"),
	Rough    UMETA(DisplayName = "Rough - few big boxes, fastest"),
	Balanced UMETA(DisplayName = "Balanced"),
	Precise  UMETA(DisplayName = "Precise - small openings and details")
};

/**
 * Settings + buttons shown in the Simple Collision Forge window.
 * The functions below are wired to the buttons at the top of the tool window.
 */
UCLASS(config = EditorPerProjectUserSettings)
class USCFToolSettings : public UObject
{
	GENERATED_BODY()

public:
	// ---------------- Target ----------------
	UPROPERTY(EditAnywhere, Category = "0 Target")
	TObjectPtr<UStaticMesh> TargetMesh = nullptr;

	/** Picking a preset overwrites the detection and box values below. Editing any of them afterwards is fine. */
	UPROPERTY(EditAnywhere, Category = "0 Target")
	ESCFPreset Preset = ESCFPreset::Balanced;

	/** Mesh LOD whose vertices are analysed. */
	UPROPERTY(EditAnywhere, config, Category = "0 Target", meta = (ClampMin = "0", ClampMax = "7"))
	int32 SourceLOD = 0;

	// ---------------- Plane detection ----------------
	/** Triangles whose normals differ from the plane's by less than this belong to the same plane. */
	UPROPERTY(EditAnywhere, config, Category = "1 Plane detection", meta = (ClampMin = "0.1", ClampMax = "30", Units = "deg"))
	float AngleTolerance = 3.0f;

	/** Max distance of a vertex from the plane. Raise for slightly wavy walls. */
	UPROPERTY(EditAnywhere, config, Category = "1 Plane detection", meta = (ClampMin = "0.01", Units = "cm"))
	float PlaneTolerance = 1.0f;

	/** Planes with less area (cm^2) are ignored (trim, screws, small details). */
	UPROPERTY(EditAnywhere, config, Category = "1 Plane detection", meta = (ClampMin = "0"))
	float MinPlaneArea = 400.0f;

	/** Merge separate patches lying in the same plane (e.g. floor split by seams) into one plane. */
	UPROPERTY(EditAnywhere, config, Category = "1 Plane detection")
	bool bMergeCoplanarPatches = true;

	/** Skip planes facing down (undersides, ceilings seen from above). */
	UPROPERTY(EditAnywhere, config, Category = "1 Plane detection")
	bool bSkipDownFacingPlanes = false;

	// ---------------- Boxes ----------------
	UPROPERTY(EditAnywhere, config, Category = "2 Boxes", meta = (ClampMin = "0.1", Units = "cm"))
	float Thickness = 10.0f;

	UPROPERTY(EditAnywhere, config, Category = "2 Boxes")
	ESCFThicknessMode ThicknessMode = ESCFThicknessMode::Behind;

	/** If a plane is filled at least this much, one box covers it. Below that it is split around holes (doors, windows). */
	UPROPERTY(EditAnywhere, config, Category = "2 Boxes", meta = (ClampMin = "0.3", ClampMax = "1.0"))
	float SingleBoxFillRatio = 0.92f;

	/** Raster cell used to find holes. Openings smaller than this are ignored. */
	UPROPERTY(EditAnywhere, config, Category = "2 Boxes", meta = (ClampMin = "0.5", Units = "cm"))
	float MinOpeningSize = 8.0f;

	/** Boxes narrower than this are dropped. */
	UPROPERTY(EditAnywhere, config, Category = "2 Boxes", meta = (ClampMin = "0.1", Units = "cm"))
	float MinBoxSize = 8.0f;

	UPROPERTY(EditAnywhere, config, Category = "2 Boxes", meta = (ClampMin = "1", ClampMax = "64"))
	int32 MaxBoxesPerPlane = 12;

	UPROPERTY(EditAnywhere, config, Category = "2 Boxes", meta = (ClampMin = "1", ClampMax = "100000"))
	int32 MaxPlanes = 64;

	UPROPERTY(EditAnywhere, config, Category = "2 Boxes", meta = (ClampMin = "1", ClampMax = "100000"))
	int32 MaxTotalBoxes = 128;

	// ---------------- Output ----------------
	UPROPERTY(EditAnywhere, config, Category = "3 Output")
	ESCFCleanMode CleanMode = ESCFCleanMode::ReplaceGenerated;

	/** Also set Collision Complexity = "Use Simple Collision As Complex" so traces use these boxes too. */
	UPROPERTY(EditAnywhere, config, Category = "3 Output")
	bool bUseSimpleAsComplex = false;

	// ---------------- Markers ----------------
	/** Thickness mode for boxes made from markers (the surface direction is unknown, so Centered is the safe default). */
	UPROPERTY(EditAnywhere, config, Category = "4 Markers")
	ESCFThicknessMode MarkerThicknessMode = ESCFThicknessMode::Centered;

	/** Markers are moved to the nearest mesh vertex if it is closer than this (world cm). 0 = no limit. */
	UPROPERTY(EditAnywhere, config, Category = "4 Markers", meta = (ClampMin = "0", Units = "cm"))
	float MarkerSnapRadius = 0.0f;

	/** 'Planes From Markers' picks the plane nearest to a marker within this distance (world cm). */
	UPROPERTY(EditAnywhere, config, Category = "4 Markers", meta = (ClampMin = "0.1", Units = "cm"))
	float MarkerPlaneSearchRadius = 30.0f;

	UPROPERTY(EditAnywhere, config, Category = "4 Markers", meta = (ClampMin = "0.01"))
	float MarkerScale = 0.2f;

	/** Remove the markers after they were used. */
	UPROPERTY(EditAnywhere, config, Category = "4 Markers")
	bool bConsumeMarkers = true;

	// ---------------- Buttons ----------------
	/** Detect planes on TargetMesh and add boxes. */
	UFUNCTION()
	void GenerateAuto();

	/** Remove only the boxes this tool made (named SCF_*). */
	UFUNCTION()
	void RemoveGeneratedBoxes();

	/** Spawn a marker next to the selected mesh actor. Drag it (hold V for vertex snapping) or use Snap. */
	UFUNCTION()
	void SpawnMarker();

	/** Move selected markers (or all, if none selected) to the nearest vertex of the mesh actor. */
	UFUNCTION()
	void SnapMarkersToVertices();

	/** 3+ markers => ONE box fitted to their plane (min-area rectangle). */
	UFUNCTION()
	void CreateBoxFromMarkers();

	/** Each marker near a face => the whole coplanar surface under it becomes box(es), holes respected. */
	UFUNCTION()
	void CreatePlanesFromMarkers();

	UFUNCTION()
	void DeleteAllMarkers();

	void ApplyPreset();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	SCF::FParams MakeParams() const;
	SCF::EThicknessMode GetThicknessMode(ESCFThicknessMode M) const;
};
