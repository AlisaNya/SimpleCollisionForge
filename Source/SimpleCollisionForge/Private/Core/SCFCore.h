// Simple Collision Forge - core geometry (no editor/asset dependencies, only CoreMinimal).
#pragma once

#include "CoreMinimal.h"

namespace SCF
{
	enum class EShapeMode : uint8
	{
		Boxes,      // rectangles only
		Triangles,  // convex pieces cut into triangles; pieces that are rectangles become boxes (optional)
		Convex,     // convex pieces kept whole (up to MaxHullVertices corners); rectangles become boxes
		ConvexOnly  // like Convex, but NO boxes at all: every shape (rectangles too) is a convex slab
	};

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
		EShapeMode ShapeMode = EShapeMode::Triangles;
		bool bMergeTrianglesToBoxes = true;  // Triangles mode: a rectangular piece (e.g. two triangles) becomes ONE box
		int32 MaxShapesPerPlane = 32;        // Triangles / Convex modes: keep the largest N shapes of a plane
		double MaxShapeSize = 0.0;           // > 0: shapes whose longest side exceeds this (cm) are split into smaller ones
		int32 MaxHullVertices = 8;           // convex outline is simplified to at most this many corners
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

	// Convex polygon lying in a plane (corners on the plane, 3D, counter-clockwise around Normal).
	struct FPlanePoly
	{
		FVector Normal = FVector(0, 0, 1);
		TArray<FVector> Verts;
		int32 ClusterIndex = -1;
	};

	// Convex solid: the polygon extruded along its normal. Vertex list only (UE cooks the hull itself).
	struct FConvexPrism
	{
		TArray<FVector> Verts;
	};

	// Shapes for one plane according to Params.ShapeMode:
	//  Boxes     : rectangles (raster decomposition, holes respected).
	//  Triangles : the plane's own triangles are merged into convex pieces; rectangular pieces become boxes
	//              (if bMergeTrianglesToBoxes), every other piece is cut into triangles (each becomes a thin slab).
	//  Convex    : like Triangles, but a non-rectangular piece stays ONE convex polygon (<= MaxHullVertices corners).
	// Shapes larger than MaxShapeSize are split. Holes (doors, windows) stay open in every mode.
	void BuildShapes(const FPlaneSet& Set, int32 ClusterIndex, const FParams& Params,
		TArray<FPlaneRect>& OutRects, TArray<FPlanePoly>& OutPolys);

	FConvexPrism PolyToPrism(const FPlanePoly& Poly, double Thickness, EThicknessMode Mode);

	// Nearest kept plane to a point; -1 if farther than MaxDistance.
	int32 FindClusterNearPoint(const FPlaneSet& Set, const FVector& Point, double MaxDistance);

	// Fit a min-area rectangle through 3+ points (marker mode). Normal sign is arbitrary - see FlipRect.
	bool FitRectToPoints(const TArray<FVector>& Points, FPlaneRect& Out);

	void FlipRect(FPlaneRect& Rect);

	FBoxResult RectToBox(const FPlaneRect& Rect, double Thickness, EThicknessMode Mode);

	// ---- LOD agreement ----
	// How much of a detected plane is also present in ANOTHER mesh (typically another LOD)?
	// Samples the plane's triangles; a sample "agrees" if the other mesh has a triangle with a similar normal
	// within Tolerance of it. Returns 0..1. OtherIdx must use the same winding convention as the plane set.
	double PlaneCoverage(const FPlaneSet& Set, int32 ClusterIndex, const TArray<FVector>& OtherPos, const TArray<int32>& OtherIdx,
		double Tolerance, double AngleToleranceDeg, int32 MaxSamples = 64);

	// ---- picking helpers (viewport tool) ----
	// Moller-Trumbore, double sided. Returns hit distance along D (D need not be normalised).
	bool RayTriangle(const FVector& O, const FVector& D, const FVector& A, const FVector& B, const FVector& C, double& OutT);

	// Nearest-to-camera vertex whose angular distance from the ray is <= TolAngle (radians). D must be normalised. -1 if none.
	int32 PickVertexNearRay(const TArray<FVector>& Verts, const FVector& O, const FVector& D, double TolAngle);

	// Nearest triangle hit by the ray (in the same space as the plane set). Returns triangle index or -1.
	int32 PickTriangle(const FPlaneSet& Set, const FVector& O, const FVector& D, double& OutT);
}

// todo : jhkbjklnjl 

// // Simple Collision Forge - core geometry (no editor/asset dependencies, only CoreMinimal).
// #pragma once
//
// #include "CoreMinimal.h"
//
// namespace SCF
// {
// 	enum class EShapeMode : uint8
// 	{
// 		Boxes,      // rectangles only
// 		Triangles,  // convex pieces cut into triangles; pieces that are rectangles become boxes (optional)
// 		Convex      // convex pieces kept whole (up to MaxHullVertices corners); rectangles become boxes
// 	};
//
// 	struct FParams
// 	{
// 		double AngleToleranceDeg = 3.0;      // max normal deviation inside one plane
// 		double PlaneTolerance = 0.5;         // max distance from the seed plane (cm)
// 		double MinPlaneArea = 100.0;         // planes smaller than this are ignored (cm^2)
// 		bool bMergeCoplanarClusters = true;  // merge disconnected clusters lying in the same plane
// 		double SingleBoxFillRatio = 0.92;    // plane filled >= this => one box, otherwise decompose
// 		int32 MaxGridDimension = 96;         // raster resolution used for decomposition
// 		double MinFeatureSize = 4.0;         // smallest raster cell (cm); openings narrower are ignored
// 		double MinRectSize = 4.0;            // boxes thinner/narrower than this are dropped (cm)
// 		int32 MaxBoxesPerPlane = 12;
// 		int32 MaxPlanes = 64;
// 		EShapeMode ShapeMode = EShapeMode::Triangles;
// 		bool bMergeTrianglesToBoxes = true;  // Triangles mode: a rectangular piece (e.g. two triangles) becomes ONE box
// 		int32 MaxShapesPerPlane = 32;        // Triangles / Convex modes: keep the largest N shapes of a plane
// 		double MaxShapeSize = 0.0;           // > 0: shapes whose longest side exceeds this (cm) are split into smaller ones
// 		int32 MaxHullVertices = 8;           // convex outline is simplified to at most this many corners
// 	};
//
// 	struct FCluster
// 	{
// 		FVector Normal = FVector(0, 0, 1);
// 		FVector Centroid = FVector(0, 0, 0);
// 		double PlaneOffset = 0.0;
// 		double Area = 0.0;
// 		TArray<int32> Triangles;
// 	};
//
// 	struct FPlaneSet
// 	{
// 		TArray<FVector> Positions;   // welded
// 		TArray<int32> Indices;       // welded, 3 per triangle
// 		TArray<FVector> TriNormal;
// 		TArray<double> TriArea;      // 0 => degenerate
// 		TArray<int32> TriCluster;    // -1 => not in a kept plane
// 		TArray<FCluster> Clusters;   // sorted by area, descending
// 	};
//
// 	// Rectangle lying in a plane. U x V = Normal.
// 	struct FPlaneRect
// 	{
// 		FVector Center = FVector(0, 0, 0);
// 		FVector AxisU = FVector(1, 0, 0);
// 		FVector AxisV = FVector(0, 1, 0);
// 		FVector Normal = FVector(0, 0, 1);
// 		double HalfU = 0.0;
// 		double HalfV = 0.0;
// 		int32 ClusterIndex = -1;
// 	};
//
// 	enum class EThicknessMode : uint8
// 	{
// 		Behind,    // box extends against the surface normal (into the solid)
// 		Centered,  // box centered on the surface
// 		InFront    // box extends along the surface normal
// 	};
//
// 	struct FBoxResult
// 	{
// 		FVector Center = FVector(0, 0, 0);
// 		FVector AxisX = FVector(1, 0, 0);
// 		FVector AxisY = FVector(0, 1, 0);
// 		FVector AxisZ = FVector(0, 0, 1);
// 		FVector HalfExtents = FVector(0, 0, 0);
// 	};
//
// 	// Detect planar regions of a triangle soup.
// 	void Analyze(const TArray<FVector>& Positions, const TArray<int32>& Indices, const FParams& Params, FPlaneSet& Out);
//
// 	// Turn one detected plane into 1..N rectangles (several if the plane has holes, e.g. a door).
// 	void BuildRects(const FPlaneSet& Set, int32 ClusterIndex, const FParams& Params, TArray<FPlaneRect>& OutRects);
//
// 	// Convex polygon lying in a plane (corners on the plane, 3D, counter-clockwise around Normal).
// 	struct FPlanePoly
// 	{
// 		FVector Normal = FVector(0, 0, 1);
// 		TArray<FVector> Verts;
// 		int32 ClusterIndex = -1;
// 	};
//
// 	// Convex solid: the polygon extruded along its normal. Vertex list only (UE cooks the hull itself).
// 	struct FConvexPrism
// 	{
// 		TArray<FVector> Verts;
// 	};
//
// 	// Shapes for one plane according to Params.ShapeMode:
// 	//  Boxes     : rectangles (raster decomposition, holes respected).
// 	//  Triangles : the plane's own triangles are merged into convex pieces; rectangular pieces become boxes
// 	//              (if bMergeTrianglesToBoxes), every other piece is cut into triangles (each becomes a thin slab).
// 	//  Convex    : like Triangles, but a non-rectangular piece stays ONE convex polygon (<= MaxHullVertices corners).
// 	// Shapes larger than MaxShapeSize are split. Holes (doors, windows) stay open in every mode.
// 	void BuildShapes(const FPlaneSet& Set, int32 ClusterIndex, const FParams& Params,
// 		TArray<FPlaneRect>& OutRects, TArray<FPlanePoly>& OutPolys);
//
// 	FConvexPrism PolyToPrism(const FPlanePoly& Poly, double Thickness, EThicknessMode Mode);
//
// 	// Nearest kept plane to a point; -1 if farther than MaxDistance.
// 	int32 FindClusterNearPoint(const FPlaneSet& Set, const FVector& Point, double MaxDistance);
//
// 	// Fit a min-area rectangle through 3+ points (marker mode). Normal sign is arbitrary - see FlipRect.
// 	bool FitRectToPoints(const TArray<FVector>& Points, FPlaneRect& Out);
//
// 	void FlipRect(FPlaneRect& Rect);
//
// 	FBoxResult RectToBox(const FPlaneRect& Rect, double Thickness, EThicknessMode Mode);
//
// 	// ---- LOD agreement ----
// 	// How much of a detected plane is also present in ANOTHER mesh (typically another LOD)?
// 	// Samples the plane's triangles; a sample "agrees" if the other mesh has a triangle with a similar normal
// 	// within Tolerance of it. Returns 0..1. OtherIdx must use the same winding convention as the plane set.
// 	double PlaneCoverage(const FPlaneSet& Set, int32 ClusterIndex, const TArray<FVector>& OtherPos, const TArray<int32>& OtherIdx,
// 		double Tolerance, double AngleToleranceDeg, int32 MaxSamples = 64);
//
// 	// ---- picking helpers (viewport tool) ----
// 	// Moller-Trumbore, double sided. Returns hit distance along D (D need not be normalised).
// 	bool RayTriangle(const FVector& O, const FVector& D, const FVector& A, const FVector& B, const FVector& C, double& OutT);
//
// 	// Nearest-to-camera vertex whose angular distance from the ray is <= TolAngle (radians). D must be normalised. -1 if none.
// 	int32 PickVertexNearRay(const TArray<FVector>& Verts, const FVector& O, const FVector& D, double TolAngle);
//
// 	// Nearest triangle hit by the ray (in the same space as the plane set). Returns triangle index or -1.
// 	int32 PickTriangle(const FPlaneSet& Set, const FVector& O, const FVector& D, double& OutT);
// }
