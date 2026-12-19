// Standalone test of the geometry core: a 400x400x300 box whose front wall has a 100x200 door opening.
// Build & run: see Tests/run_core_test.sh
#include "SCFCore.h"

static int GFailures = 0;
#define CHECK(Cond, Msg) do { if (!(Cond)) { ++GFailures; std::printf("  FAIL: %s\n", Msg); } else { std::printf("  ok:   %s\n", Msg); } } while (0)

struct FMesh
{
	TArray<FVector> P;
	TArray<int32> I;
};

// Quad grid with outward normal = A x B. Cells for which Skip(i,j) is true are left out (openings).
template <class F>
static void AddFace(FMesh& M, FVector O, FVector A, FVector B, double LenA, double LenB, int NA, int NB, F Skip)
{
	const FVector a = A.GetSafeNormal(), b = B.GetSafeNormal();
	for (int j = 0; j < NB; ++j)
	{
		for (int i = 0; i < NA; ++i)
		{
			if (Skip(i, j)) { continue; }
			const double u0 = LenA * i / NA, u1 = LenA * (i + 1) / NA, v0 = LenB * j / NB, v1 = LenB * (j + 1) / NB;
			const FVector p00 = O + a * u0 + b * v0, p10 = O + a * u1 + b * v0, p11 = O + a * u1 + b * v1, p01 = O + a * u0 + b * v1;
			// separate vertices per quad (like UV-seam split render data) to exercise welding
			const int base = M.P.Num();
			M.P.Add(p00); M.P.Add(p10); M.P.Add(p11); M.P.Add(p01);
			M.I.Add(base + 0); M.I.Add(base + 1); M.I.Add(base + 2);
			M.I.Add(base + 0); M.I.Add(base + 2); M.I.Add(base + 3);
		}
	}
}

int main()
{
	FMesh M;
	auto None = [](int, int) { return false; };
	AddFace(M, FVector(-200, -200, 300), FVector(1, 0, 0), FVector(0, 1, 0), 400, 400, 1, 1, None); // top
	AddFace(M, FVector(-200, -200, 0), FVector(0, 1, 0), FVector(1, 0, 0), 400, 400, 1, 1, None);   // bottom
	AddFace(M, FVector(-200, 200, 0), FVector(0, 0, 1), FVector(1, 0, 0), 300, 400, 1, 1, None);    // back (+Y)
	AddFace(M, FVector(-200, -200, 0), FVector(0, 0, 1), FVector(0, 1, 0), 300, 400, 1, 1, None);   // left (-X)
	AddFace(M, FVector(200, -200, 0), FVector(0, 1, 0), FVector(0, 0, 1), 400, 300, 1, 1, None);    // right (+X)
	// front (-Y): 8 x 6 cells of 50cm, door = cells x 3..4, z 0..3 (100 wide, 200 high)
	AddFace(M, FVector(-200, -200, 0), FVector(1, 0, 0), FVector(0, 0, 1), 400, 300, 8, 6,
		[](int i, int j) { return (i == 3 || i == 4) && j < 4; });

	SCF::FParams P;
	SCF::FPlaneSet Set;
	SCF::Analyze(M.P, M.I, P, Set);

	std::printf("planes found: %d\n", Set.Clusters.Num());
	CHECK(Set.Clusters.Num() == 6, "6 planes (top, bottom, 4 walls)");

	int TotalBoxes = 0;
	int FrontBoxes = 0;
	double FrontArea = 0;
	for (int ci = 0; ci < Set.Clusters.Num(); ++ci)
	{
		TArray<SCF::FPlaneRect> Rects;
		SCF::BuildRects(Set, ci, P, Rects);
		const FVector N = Set.Clusters[ci].Normal;
		std::printf("  plane %d normal(%.2f %.2f %.2f) area %.0f -> %d rect(s)\n", ci, N.X, N.Y, N.Z, Set.Clusters[ci].Area, Rects.Num());
		TotalBoxes += Rects.Num();
		if (N.Y < -0.9)
		{
			FrontBoxes = Rects.Num();
			for (int r = 0; r < Rects.Num(); ++r)
			{
				std::printf("    rect center(%.0f %.0f %.0f) size %.0f x %.0f\n", Rects[r].Center.X, Rects[r].Center.Y, Rects[r].Center.Z, Rects[r].HalfU * 2, Rects[r].HalfV * 2);
				FrontArea += Rects[r].HalfU * Rects[r].HalfV * 4;
				// the door opening centre (0,-200,100) must not be inside any rect
				const FVector D = FVector(0, -200, 100) - Rects[r].Center;
				const bool bInside = FMath::Abs(FVector::DotProduct(D, Rects[r].AxisU)) < Rects[r].HalfU && FMath::Abs(FVector::DotProduct(D, Rects[r].AxisV)) < Rects[r].HalfV;
				CHECK(!bInside, "door opening is not covered by a front-wall rect");
			}
		}
	}
	CHECK(FrontBoxes >= 3 && FrontBoxes <= 4, "front wall decomposed into 3-4 rects (left, right, lintel)");
	CHECK(FrontArea > 400 * 300 - 100 * 200 - 2500 && FrontArea < 400 * 300 - 100 * 200 + 2500, "front wall coverage ~= wall minus door");
	CHECK(TotalBoxes >= 8 && TotalBoxes <= 9, "total boxes 8-9 (vs 24 triangles + holes)");

	// thickness: Behind => box centre moves against the normal
	{
		TArray<SCF::FPlaneRect> Rects;
		for (int ci = 0; ci < Set.Clusters.Num(); ++ci)
		{
			if (Set.Clusters[ci].Normal.Z > 0.9) { SCF::BuildRects(Set, ci, P, Rects); }
		}
		CHECK(Rects.Num() == 1, "top plane is a single rect");
		const SCF::FBoxResult B = SCF::RectToBox(Rects[0], 10.0, SCF::EThicknessMode::Behind);
		std::printf("  top box center z=%.2f half=(%.0f %.0f %.1f)\n", B.Center.Z, B.HalfExtents.X, B.HalfExtents.Y, B.HalfExtents.Z);
		CHECK(FMath::Abs(B.Center.Z - 295.0) < 0.01, "Behind: top slab centre at z=295 (top face at 300)");
		CHECK(FMath::Abs(B.HalfExtents.X - 200.0) < 0.01 && FMath::Abs(B.HalfExtents.Y - 200.0) < 0.01, "top slab spans 400x400");
	}

	// nearest plane lookup (marker mode)
	{
		const int ci = SCF::FindClusterNearPoint(Set, FVector(10, 190, 120), 20.0);
		CHECK(ci >= 0 && Set.Clusters[ci].Normal.Y > 0.9, "marker near back wall picks the back wall plane");
		CHECK(SCF::FindClusterNearPoint(Set, FVector(0, 0, 150), 20.0) == -1, "marker in empty space picks nothing");
	}

	// 4 markers on a rotated quad
	{
		TArray<FVector> Pts;
		const double c = 0.8660254, s = 0.5; // 30 deg about Z
		auto Rot = [&](double x, double y, double z) { return FVector(x * c - y * s, x * s + y * c, z); };
		Pts.Add(Rot(-100, 0, 0)); Pts.Add(Rot(100, 0, 0)); Pts.Add(Rot(100, 0, 150)); Pts.Add(Rot(-100, 0, 150));
		SCF::FPlaneRect R;
		CHECK(SCF::FitRectToPoints(Pts, R), "fit rect through 4 markers");
		std::printf("  marker rect size %.1f x %.1f\n", R.HalfU * 2, R.HalfV * 2);
		const double a = R.HalfU * 2, b = R.HalfV * 2;
		CHECK((FMath::Abs(a - 200) < 0.1 && FMath::Abs(b - 150) < 0.1) || (FMath::Abs(a - 150) < 0.1 && FMath::Abs(b - 200) < 0.1), "rotated 200x150 quad recovered exactly");
		const double UxV = FVector::DotProduct(FVector::CrossProduct(R.AxisU, R.AxisV), R.Normal);
		CHECK(UxV > 0.999, "U x V = Normal");
		SCF::FlipRect(R);
		CHECK(FVector::DotProduct(FVector::CrossProduct(R.AxisU, R.AxisV), R.Normal) > 0.999, "U x V = Normal after FlipRect");
	}

	std::printf(GFailures ? "\n%d FAILURE(S)\n" : "\nALL OK\n", GFailures);
	return GFailures ? 1 : 0;
}
