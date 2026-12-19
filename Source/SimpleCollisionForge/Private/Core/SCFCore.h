// Simple Collision Forge - core geometry (no editor/asset dependencies, only CoreMinimal).
#pragma once

#include "CoreMinimal.h"

namespace SCF
{
	struct FParams
	{
		double AngleToleranceDeg = 3.0;      // max normal deviation inside one plane
		double PlaneTolerance = 0.5;         // max distance from the seed plane (cm)
		double MinPlaneArea = 100.0;         // planes smaller than this are ignored (cm^2)
		bool bMergeCoplanarClusters = true;  // merge disconnected clusters lying in the same plane
		double SingleBoxFillRatio = 0.92;    // plane filled >= this => one box, otherwise decompose
		int32 MaxGridDimension = 96;         // raster resolution used for decomposition
		double MinFeatureSize = 4.0;         // smallest raster cell (cm); openings narrower are ignored
		double MinRectSize = 4.0;            // boxes thinner/narrower than this are dropped (cm)
		int32 MaxBoxesPerPlane = 12;
		int32 MaxPlanes = 64;
	};

	struct FCluster
	{
		FVector Normal = FVector(0, 0, 1);
		FVector Centroid = FVector(0, 0, 0);
		double PlaneOffset = 0.0;
		double Area = 0.0;
		TArray<int32> Triangles;
	};

	struct FPlaneSet
	{
		TArray<FVector> Positions;   // welded
		TArray<int32> Indices;       // welded, 3 per triangle
		TArray<FVector> TriNormal;
		TArray<double> TriArea;      // 0 => degenerate
		TArray<int32> TriCluster;    // -1 => not in a kept plane
		TArray<FCluster> Clusters;   // sorted by area, descending
	};

	// Rectangle lying in a plane. U x V = Normal.
	struct FPlaneRect
	{
		FVector Center = FVector(0, 0, 0);
		FVector AxisU = FVector(1, 0, 0);
		FVector AxisV = FVector(0, 1, 0);
		FVector Normal = FVector(0, 0, 1);
		double HalfU = 0.0;
		double HalfV = 0.0;
		int32 ClusterIndex = -1;
	};

	enum class EThicknessMode : uint8
	{
		Behind,    // box extends against the surface normal (into the solid)
		Centered,  // box centered on the surface
		InFront    // box extends along the surface normal
	};

	struct FBoxResult
	{
		FVector Center = FVector(0, 0, 0);
		FVector AxisX = FVector(1, 0, 0);
		FVector AxisY = FVector(0, 1, 0);
		FVector AxisZ = FVector(0, 0, 1);
		FVector HalfExtents = FVector(0, 0, 0);
	};

	// Detect planar regions of a triangle soup.
	void Analyze(const TArray<FVector>& Positions, const TArray<int32>& Indices, const FParams& Params, FPlaneSet& Out);

	// Turn one detected plane into 1..N rectangles (several if the plane has holes, e.g. a door).
	void BuildRects(const FPlaneSet& Set, int32 ClusterIndex, const FParams& Params, TArray<FPlaneRect>& OutRects);

	// Nearest kept plane to a point; -1 if farther than MaxDistance.
	int32 FindClusterNearPoint(const FPlaneSet& Set, const FVector& Point, double MaxDistance);

	// Fit a min-area rectangle through 3+ points (marker mode). Normal sign is arbitrary - see FlipRect.
	bool FitRectToPoints(const TArray<FVector>& Points, FPlaneRect& Out);

	void FlipRect(FPlaneRect& Rect);

	FBoxResult RectToBox(const FPlaneRect& Rect, double Thickness, EThicknessMode Mode);

	// ---- picking helpers (viewport tool) ----
	// Moller-Trumbore, double sided. Returns hit distance along D (D need not be normalised).
	bool RayTriangle(const FVector& O, const FVector& D, const FVector& A, const FVector& B, const FVector& C, double& OutT);

	// Nearest-to-camera vertex whose angular distance from the ray is <= TolAngle (radians). D must be normalised. -1 if none.
	int32 PickVertexNearRay(const TArray<FVector>& Verts, const FVector& O, const FVector& D, double TolAngle);

	// Nearest triangle hit by the ray (in the same space as the plane set). Returns triangle index or -1.
	int32 PickTriangle(const FPlaneSet& Set, const FVector& O, const FVector& D, double& OutT);
}
