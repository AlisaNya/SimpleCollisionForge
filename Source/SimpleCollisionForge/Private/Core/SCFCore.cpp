#include "SCFCore.h"

namespace SCF
{
namespace
{
	struct FVec2
	{
		double X = 0.0;
		double Y = 0.0;
	};

	struct FVertKey
	{
		int64 K[3];
		int32 Idx;
	};

	struct FEdgeKey
	{
		int32 A;
		int32 B;
		int32 Tri;
	};

	struct FCellRect
	{
		int32 C0 = 0;
		int32 C1 = -1;
		int32 R0 = 0;
		int32 R1 = -1;
		int32 Area = 0;
	};

	inline double Dot(const FVector& A, const FVector& B) { return FVector::DotProduct(A, B); }
	inline FVector Cross(const FVector& A, const FVector& B) { return FVector::CrossProduct(A, B); }

	FVector PerpTo(const FVector& N)
	{
		const FVector Helper = (FMath::Abs(N.X) < 0.9) ? FVector(1, 0, 0) : FVector(0, 1, 0);
		return Cross(N, Helper).GetSafeNormal();
	}

	double Cross2(const FVec2& O, const FVec2& A, const FVec2& B)
	{
		return (A.X - O.X) * (B.Y - O.Y) - (A.Y - O.Y) * (B.X - O.X);
	}

	void ConvexHull(TArray<FVec2>& Pts, TArray<FVec2>& Hull)
	{
		Pts.Sort([](const FVec2& A, const FVec2& B) { return A.X < B.X || (A.X == B.X && A.Y < B.Y); });
		const int32 n = Pts.Num();
		Hull.Reset();
		if (n < 3)
		{
			for (int32 i = 0; i < n; ++i) { Hull.Add(Pts[i]); }
			return;
		}
		Hull.SetNum(2 * n);
		int32 k = 0;
		for (int32 i = 0; i < n; ++i)
		{
			while (k >= 2 && Cross2(Hull[k - 2], Hull[k - 1], Pts[i]) <= 0.0) { --k; }
			Hull[k++] = Pts[i];
		}
		for (int32 i = n - 2, t = k + 1; i >= 0; --i)
		{
			while (k >= t && Cross2(Hull[k - 2], Hull[k - 1], Pts[i]) <= 0.0) { --k; }
			Hull[k++] = Pts[i];
		}
		Hull.SetNum(k > 1 ? k - 1 : k);
	}

	// Min-area bounding rectangle of a convex hull. Dir = direction of the first rectangle axis.
	bool MinAreaRect(const TArray<FVec2>& Hull, FVec2& Dir)
	{
		const int32 n = Hull.Num();
		if (n < 3) { return false; }
		double BestArea = 1e300;
		bool bFound = false;
		for (int32 i = 0; i < n; ++i)
		{
			const FVec2& P0 = Hull[i];
			const FVec2& P1 = Hull[(i + 1) % n];
			const double ex = P1.X - P0.X;
			const double ey = P1.Y - P0.Y;
			const double len = FMath::Sqrt(ex * ex + ey * ey);
			if (len < 1e-9) { continue; }
			const double dx = ex / len;
			const double dy = ey / len;
			double MinA = 1e300, MaxA = -1e300, MinB = 1e300, MaxB = -1e300;
			for (int32 j = 0; j < n; ++j)
			{
				const double a = Hull[j].X * dx + Hull[j].Y * dy;
				const double b = -Hull[j].X * dy + Hull[j].Y * dx;
				MinA = FMath::Min(MinA, a); MaxA = FMath::Max(MaxA, a);
				MinB = FMath::Min(MinB, b); MaxB = FMath::Max(MaxB, b);
			}
			const double Area = (MaxA - MinA) * (MaxB - MinB);
			if (Area < BestArea)
			{
				BestArea = Area;
				Dir.X = dx;
				Dir.Y = dy;
				bFound = true;
			}
		}
		return bFound && BestArea > 1e-9;
	}

	// Oriented min-area rectangle of 3D points projected on the plane with normal N.
	bool FitRectInPlane(const TArray<FVector>& Pts3D, const FVector& N, FVector& U, FVector& V,
		double& MinU, double& MaxU, double& MinV, double& MaxV)
	{
		if (Pts3D.Num() < 3) { return false; }
		const FVector U0 = PerpTo(N);
		const FVector V0 = Cross(N, U0);
		TArray<FVec2> Pts2D;
		Pts2D.Reserve(Pts3D.Num());
		for (int32 i = 0; i < Pts3D.Num(); ++i)
		{
			FVec2 P;
			P.X = Dot(Pts3D[i], U0);
			P.Y = Dot(Pts3D[i], V0);
			Pts2D.Add(P);
		}
		TArray<FVec2> Hull;
		ConvexHull(Pts2D, Hull);
		FVec2 Dir;
		if (!MinAreaRect(Hull, Dir)) { return false; }
		U = (U0 * Dir.X + V0 * Dir.Y).GetSafeNormal();
		V = Cross(N, U);
		MinU = 1e300; MaxU = -1e300; MinV = 1e300; MaxV = -1e300;
		for (int32 i = 0; i < Pts3D.Num(); ++i)
		{
			const double u = Dot(Pts3D[i], U);
			const double v = Dot(Pts3D[i], V);
			MinU = FMath::Min(MinU, u); MaxU = FMath::Max(MaxU, u);
			MinV = FMath::Min(MinV, v); MaxV = FMath::Max(MaxV, v);
		}
		return true;
	}

	bool PointInTri(const FVec2& P, const FVec2& A, const FVec2& B, const FVec2& C)
	{
		auto Sign = [](const FVec2& p1, const FVec2& p2, const FVec2& p3)
		{
			return (p1.X - p3.X) * (p2.Y - p3.Y) - (p2.X - p3.X) * (p1.Y - p3.Y);
		};
		const double Eps = 1e-9;
		const double d1 = Sign(P, A, B);
		const double d2 = Sign(P, B, C);
		const double d3 = Sign(P, C, A);
		const bool bNeg = (d1 < -Eps) || (d2 < -Eps) || (d3 < -Eps);
		const bool bPos = (d1 > Eps) || (d2 > Eps) || (d3 > Eps);
		return !(bNeg && bPos);
	}

	// Largest all-ones rectangle in a binary grid (histogram + stack, O(cells)).
	FCellRect LargestRect(const TArray<uint8>& G, int32 NU, int32 NV)
	{
		FCellRect Best;
		TArray<int32> H;
		H.SetNumZeroed(NU);
		TArray<int32> StackS;
		TArray<int32> StackH;
		StackS.SetNum(NU + 2);
		StackH.SetNum(NU + 2);
		for (int32 r = 0; r < NV; ++r)
		{
			for (int32 c = 0; c < NU; ++c)
			{
				H[c] = G[r * NU + c] ? H[c] + 1 : 0;
			}
			int32 SN = 0;
			for (int32 c = 0; c <= NU; ++c)
			{
				const int32 Cur = (c < NU) ? H[c] : 0;
				int32 Start = c;
				while (SN > 0 && StackH[SN - 1] >= Cur)
				{
					const int32 h = StackH[SN - 1];
					const int32 s = StackS[SN - 1];
					--SN;
					const int32 Area = h * (c - s);
					if (Area > Best.Area)
					{
						Best.Area = Area;
						Best.C0 = s;
						Best.C1 = c - 1;
						Best.R0 = r - h + 1;
						Best.R1 = r;
					}
					Start = s;
				}
				StackS[SN] = Start;
				StackH[SN] = Cur;
				++SN;
			}
		}
		return Best;
	}

	FVector ClosestPtTri(const FVector& p, const FVector& a, const FVector& b, const FVector& c)
	{
		const FVector ab = b - a, ac = c - a, ap = p - a;
		const double d1 = Dot(ab, ap), d2 = Dot(ac, ap);
		if (d1 <= 0.0 && d2 <= 0.0) { return a; }
		const FVector bp = p - b;
		const double d3 = Dot(ab, bp), d4 = Dot(ac, bp);
		if (d3 >= 0.0 && d4 <= d3) { return b; }
		const double vc = d1 * d4 - d3 * d2;
		if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0) { return a + ab * (d1 / (d1 - d3)); }
		const FVector cp = p - c;
		const double d5 = Dot(ab, cp), d6 = Dot(ac, cp);
		if (d6 >= 0.0 && d5 <= d6) { return c; }
		const double vb = d5 * d2 - d1 * d6;
		if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0) { return a + ac * (d2 / (d2 - d6)); }
		const double va = d3 * d6 - d5 * d4;
		if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0)
		{
			return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
		}
		const double Denom = 1.0 / (va + vb + vc);
		return a + ab * (vb * Denom) + ac * (vc * Denom);
	}
}

void Analyze(const TArray<FVector>& InPos, const TArray<int32>& InIdx, const FParams& P, FPlaneSet& S)
{
	S = FPlaneSet();

	// ---- 1. weld vertices (render/mesh data is split on UV seams and hard edges) ----
	const int32 NumIn = InPos.Num();
	const double WeldQ = 1e-3;
	TArray<FVertKey> Keys;
	Keys.SetNum(NumIn);
	for (int32 i = 0; i < NumIn; ++i)
	{
		Keys[i].K[0] = (int64)FMath::RoundToDouble(InPos[i].X / WeldQ);
		Keys[i].K[1] = (int64)FMath::RoundToDouble(InPos[i].Y / WeldQ);
		Keys[i].K[2] = (int64)FMath::RoundToDouble(InPos[i].Z / WeldQ);
		Keys[i].Idx = i;
	}
	auto SameKey = [](const FVertKey& A, const FVertKey& B)
	{
		return A.K[0] == B.K[0] && A.K[1] == B.K[1] && A.K[2] == B.K[2];
	};
	Keys.Sort([](const FVertKey& A, const FVertKey& B)
	{
		if (A.K[0] != B.K[0]) { return A.K[0] < B.K[0]; }
		if (A.K[1] != B.K[1]) { return A.K[1] < B.K[1]; }
		if (A.K[2] != B.K[2]) { return A.K[2] < B.K[2]; }
		return A.Idx < B.Idx;
	});
	TArray<int32> Remap;
	Remap.SetNum(NumIn);
	for (int32 i = 0; i < NumIn;)
	{
		const int32 WeldId = S.Positions.Num();
		S.Positions.Add(InPos[Keys[i].Idx]);
		int32 j = i;
		while (j < NumIn && SameKey(Keys[j], Keys[i]))
		{
			Remap[Keys[j].Idx] = WeldId;
			++j;
		}
		i = j;
	}

	// ---- 2. triangle data ----
	const int32 NumTris = InIdx.Num() / 3;
	S.Indices.SetNum(NumTris * 3);
	S.TriNormal.SetNum(NumTris);
	S.TriArea.SetNum(NumTris);
	S.TriCluster.Init(-1, NumTris);
	for (int32 t = 0; t < NumTris; ++t)
	{
		const int32 a = Remap[InIdx[t * 3 + 0]];
		const int32 b = Remap[InIdx[t * 3 + 1]];
		const int32 c = Remap[InIdx[t * 3 + 2]];
		S.Indices[t * 3 + 0] = a;
		S.Indices[t * 3 + 1] = b;
		S.Indices[t * 3 + 2] = c;
		S.TriNormal[t] = FVector(0, 0, 0);
		S.TriArea[t] = 0.0;
		if (a == b || b == c || a == c) { continue; }
		const FVector Cr = Cross(S.Positions[b] - S.Positions[a], S.Positions[c] - S.Positions[a]);
		const double Len = Cr.Size();
		if (Len < 1e-6) { continue; }
		S.TriNormal[t] = Cr / Len;
		S.TriArea[t] = 0.5 * Len;
	}

	// ---- 3. adjacency through shared (welded) edges ----
	TArray<FEdgeKey> Edges;
	Edges.Reserve(NumTris * 3);
	for (int32 t = 0; t < NumTris; ++t)
	{
		if (S.TriArea[t] <= 0.0) { continue; }
		for (int32 k = 0; k < 3; ++k)
		{
			const int32 a = S.Indices[t * 3 + k];
			const int32 b = S.Indices[t * 3 + (k + 1) % 3];
			FEdgeKey E;
			E.A = FMath::Min(a, b);
			E.B = FMath::Max(a, b);
			E.Tri = t;
			Edges.Add(E);
		}
	}
	Edges.Sort([](const FEdgeKey& X, const FEdgeKey& Y)
	{
		if (X.A != Y.A) { return X.A < Y.A; }
		if (X.B != Y.B) { return X.B < Y.B; }
		return X.Tri < Y.Tri;
	});
	TArray<TArray<int32>> Adj;
	Adj.SetNum(NumTris);
	for (int32 i = 0; i < Edges.Num();)
	{
		int32 j = i;
		while (j < Edges.Num() && Edges[j].A == Edges[i].A && Edges[j].B == Edges[i].B) { ++j; }
		if (j - i >= 2 && j - i <= 8)
		{
			for (int32 x = i; x < j; ++x)
			{
				for (int32 y = i; y < j; ++y)
				{
					if (x != y) { Adj[Edges[x].Tri].Add(Edges[y].Tri); }
				}
			}
		}
		i = j;
	}

	// ---- 4. region growing against the seed plane (no drift on curved surfaces) ----
	const double CosTol = FMath::Cos(FMath::DegreesToRadians(P.AngleToleranceDeg));
	TArray<int32> Order;
	for (int32 t = 0; t < NumTris; ++t)
	{
		if (S.TriArea[t] > 0.0) { Order.Add(t); }
	}
	Order.Sort([&S](int32 A, int32 B) { return S.TriArea[A] > S.TriArea[B]; });

	TArray<FCluster> Raw;
	TArray<int32> RawOf;
	RawOf.Init(-1, NumTris);
	TArray<int32> Queue;
	for (int32 oi = 0; oi < Order.Num(); ++oi)
	{
		const int32 Seed = Order[oi];
		if (RawOf[Seed] >= 0) { continue; }
		const int32 CI = Raw.Num();
		const FVector SN = S.TriNormal[Seed];
		const FVector SP = S.Positions[S.Indices[Seed * 3]];
		FCluster C;
		Queue.Reset();
		Queue.Add(Seed);
		RawOf[Seed] = CI;
		FVector NSum(0, 0, 0), CSum(0, 0, 0);
		double ASum = 0.0;
		for (int32 H = 0; H < Queue.Num(); ++H)
		{
			const int32 T = Queue[H];
			C.Triangles.Add(T);
			const double A = S.TriArea[T];
			const FVector V0 = S.Positions[S.Indices[T * 3 + 0]];
			const FVector V1 = S.Positions[S.Indices[T * 3 + 1]];
			const FVector V2 = S.Positions[S.Indices[T * 3 + 2]];
			NSum += S.TriNormal[T] * A;
			CSum += (V0 + V1 + V2) * (A / 3.0);
			ASum += A;
			for (int32 ni = 0; ni < Adj[T].Num(); ++ni)
			{
				const int32 N = Adj[T][ni];
				if (RawOf[N] >= 0 || S.TriArea[N] <= 0.0) { continue; }
				if (Dot(S.TriNormal[N], SN) < CosTol) { continue; }
				bool bOk = true;
				for (int32 k = 0; k < 3; ++k)
				{
					if (FMath::Abs(Dot(SN, S.Positions[S.Indices[N * 3 + k]] - SP)) > P.PlaneTolerance) { bOk = false; break; }
				}
				if (!bOk) { continue; }
				RawOf[N] = CI;
				Queue.Add(N);
			}
		}
		C.Area = ASum;
		C.Normal = NSum.GetSafeNormal();
		if (C.Normal.SizeSquared() < 0.5) { C.Normal = SN; }
		C.Centroid = CSum / ASum;
		C.PlaneOffset = Dot(C.Normal, C.Centroid);
		Raw.Add(MoveTemp(C));
	}

	// ---- 5. merge disconnected clusters that lie in the same plane ----
	TArray<int32> ClOrder;
	for (int32 i = 0; i < Raw.Num(); ++i) { ClOrder.Add(i); }
	ClOrder.Sort([&Raw](int32 A, int32 B) { return Raw[A].Area > Raw[B].Area; });

	TArray<FCluster> Merged;
	const int32 MergeCount = FMath::Min(ClOrder.Num(), 2000);
	for (int32 k = 0; k < ClOrder.Num(); ++k)
	{
		const FCluster& C = Raw[ClOrder[k]];
		int32 Target = -1;
		if (P.bMergeCoplanarClusters && k < MergeCount)
		{
			for (int32 g = 0; g < Merged.Num(); ++g)
			{
				const FCluster& G = Merged[g];
				if (Dot(G.Normal, C.Normal) >= CosTol && FMath::Abs(Dot(G.Normal, C.Centroid) - G.PlaneOffset) <= P.PlaneTolerance)
				{
					Target = g;
					break;
				}
			}
		}
		if (Target < 0)
		{
			Merged.Add(C);
		}
		else
		{
			FCluster& G = Merged[Target];
			const double NewArea = G.Area + C.Area;
			G.Centroid = (G.Centroid * G.Area + C.Centroid * C.Area) / NewArea;
			G.Area = NewArea;
			G.PlaneOffset = Dot(G.Normal, G.Centroid);
			for (int32 i = 0; i < C.Triangles.Num(); ++i) { G.Triangles.Add(C.Triangles[i]); }
		}
	}

	// ---- 6. filter / sort / cap ----
	Merged.Sort([](const FCluster& A, const FCluster& B) { return A.Area > B.Area; });
	for (int32 i = 0; i < Merged.Num() && S.Clusters.Num() < P.MaxPlanes; ++i)
	{
		if (Merged[i].Area < P.MinPlaneArea) { break; }
		S.Clusters.Add(Merged[i]);
	}
	for (int32 ci = 0; ci < S.Clusters.Num(); ++ci)
	{
		const FCluster& C = S.Clusters[ci];
		for (int32 i = 0; i < C.Triangles.Num(); ++i) { S.TriCluster[C.Triangles[i]] = ci; }
	}
}

void BuildRects(const FPlaneSet& S, int32 ClusterIndex, const FParams& P, TArray<FPlaneRect>& Out)
{
	if (ClusterIndex < 0 || ClusterIndex >= S.Clusters.Num()) { return; }
	const FCluster& C = S.Clusters[ClusterIndex];

	// unique vertices of the cluster
	TArray<uint8> Seen;
	Seen.SetNumZeroed(S.Positions.Num());
	TArray<FVector> Pts;
	for (int32 i = 0; i < C.Triangles.Num(); ++i)
	{
		for (int32 k = 0; k < 3; ++k)
		{
			const int32 vi = S.Indices[C.Triangles[i] * 3 + k];
			if (!Seen[vi]) { Seen[vi] = 1; Pts.Add(S.Positions[vi]); }
		}
	}

	FVector U, V;
	double MinU, MaxU, MinV, MaxV;
	if (!FitRectInPlane(Pts, C.Normal, U, V, MinU, MaxU, MinV, MaxV)) { return; }

	const double W = MaxU - MinU;
	const double Hh = MaxV - MinV;
	if (W <= 0.0 || Hh <= 0.0) { return; }

	auto Emit = [&](double u0, double u1, double v0, double v1)
	{
		if (FMath::Min(u1 - u0, v1 - v0) < P.MinRectSize) { return; }
		if ((u1 - u0) * (v1 - v0) < P.MinPlaneArea * 0.25) { return; }
		FPlaneRect R;
		R.AxisU = U;
		R.AxisV = V;
		R.Normal = C.Normal;
		R.HalfU = 0.5 * (u1 - u0);
		R.HalfV = 0.5 * (v1 - v0);
		R.Center = C.Normal * C.PlaneOffset + U * (0.5 * (u0 + u1)) + V * (0.5 * (v0 + v1));
		R.ClusterIndex = ClusterIndex;
		Out.Add(R);
	};

	// raster the plane in the rectangle's own frame
	const double Cell = FMath::Max(P.MinFeatureSize, FMath::Max(W, Hh) / (double)FMath::Max(P.MaxGridDimension, 4));
	const int32 NU = FMath::Max(1, (int32)FMath::CeilToInt(W / Cell));
	const int32 NV = FMath::Max(1, (int32)FMath::CeilToInt(Hh / Cell));
	TArray<uint8> Grid;
	Grid.SetNumZeroed(NU * NV);

	for (int32 ti = 0; ti < C.Triangles.Num(); ++ti)
	{
		const int32 T = C.Triangles[ti];
		FVec2 Q[3];
		for (int32 k = 0; k < 3; ++k)
		{
			const FVector& Pp = S.Positions[S.Indices[T * 3 + k]];
			Q[k].X = Dot(Pp, U) - MinU;
			Q[k].Y = Dot(Pp, V) - MinV;
		}
		const double bx0 = FMath::Min(Q[0].X, FMath::Min(Q[1].X, Q[2].X));
		const double bx1 = FMath::Max(Q[0].X, FMath::Max(Q[1].X, Q[2].X));
		const double by0 = FMath::Min(Q[0].Y, FMath::Min(Q[1].Y, Q[2].Y));
		const double by1 = FMath::Max(Q[0].Y, FMath::Max(Q[1].Y, Q[2].Y));
		const int32 c0 = FMath::Clamp((int32)FMath::FloorToInt(bx0 / Cell), 0, NU - 1);
		const int32 c1 = FMath::Clamp((int32)FMath::FloorToInt(bx1 / Cell), 0, NU - 1);
		const int32 r0 = FMath::Clamp((int32)FMath::FloorToInt(by0 / Cell), 0, NV - 1);
		const int32 r1 = FMath::Clamp((int32)FMath::FloorToInt(by1 / Cell), 0, NV - 1);
		for (int32 r = r0; r <= r1; ++r)
		{
			for (int32 c = c0; c <= c1; ++c)
			{
				FVec2 Ctr;
				Ctr.X = (c + 0.5) * Cell;
				Ctr.Y = (r + 0.5) * Cell;
				if (PointInTri(Ctr, Q[0], Q[1], Q[2])) { Grid[r * NU + c] = 1; }
			}
		}
		// tiny triangles that miss every cell centre still mark the cell of their centroid
		FVec2 Cen;
		Cen.X = (Q[0].X + Q[1].X + Q[2].X) / 3.0;
		Cen.Y = (Q[0].Y + Q[1].Y + Q[2].Y) / 3.0;
		const int32 cc = FMath::Clamp((int32)FMath::FloorToInt(Cen.X / Cell), 0, NU - 1);
		const int32 cr = FMath::Clamp((int32)FMath::FloorToInt(Cen.Y / Cell), 0, NV - 1);
		Grid[cr * NU + cc] = 1;
	}

	int32 Filled = 0;
	for (int32 i = 0; i < Grid.Num(); ++i) { Filled += Grid[i] ? 1 : 0; }
	const double Fill = (double)Filled / (double)(NU * NV);

	if (Fill >= P.SingleBoxFillRatio)
	{
		Emit(MinU, MaxU, MinV, MaxV);
		return;
	}

	// greedy decomposition into the biggest filled rectangles (keeps openings like doors free)
	for (int32 n = 0; n < P.MaxBoxesPerPlane; ++n)
	{
		const FCellRect R = LargestRect(Grid, NU, NV);
		if (R.Area <= 0) { break; }
		const double u0 = MinU + R.C0 * Cell;
		const double u1 = FMath::Min(MinU + (R.C1 + 1) * Cell, MaxU);
		const double v0 = MinV + R.R0 * Cell;
		const double v1 = FMath::Min(MinV + (R.R1 + 1) * Cell, MaxV);
		for (int32 r = R.R0; r <= R.R1; ++r)
		{
			for (int32 c = R.C0; c <= R.C1; ++c) { Grid[r * NU + c] = 0; }
		}
		if ((u1 - u0) * (v1 - v0) < P.MinPlaneArea * 0.25) { break; }
		Emit(u0, u1, v0, v1);
	}
}

int32 FindClusterNearPoint(const FPlaneSet& S, const FVector& Pt, double MaxDistance)
{
	double Best = MaxDistance;
	int32 BestCluster = -1;
	const int32 NumTris = S.TriCluster.Num();
	for (int32 t = 0; t < NumTris; ++t)
	{
		if (S.TriCluster[t] < 0) { continue; }
		const FVector Cp = ClosestPtTri(Pt, S.Positions[S.Indices[t * 3]], S.Positions[S.Indices[t * 3 + 1]], S.Positions[S.Indices[t * 3 + 2]]);
		const double D = (Cp - Pt).Size();
		if (D <= Best)
		{
			Best = D;
			BestCluster = S.TriCluster[t];
		}
	}
	return BestCluster;
}

bool FitRectToPoints(const TArray<FVector>& Points, FPlaneRect& Out)
{
	const int32 n = Points.Num();
	if (n < 3) { return false; }

	// normal from the largest triangle spanned by the points
	double BestArea = 0.0;
	FVector N(0, 0, 1);
	for (int32 i = 0; i < n; ++i)
	{
		for (int32 j = i + 1; j < n; ++j)
		{
			for (int32 k = j + 1; k < n; ++k)
			{
				const FVector Cr = Cross(Points[j] - Points[i], Points[k] - Points[i]);
				const double A = Cr.Size();
				if (A > BestArea) { BestArea = A; N = Cr / A; }
			}
		}
	}
	if (BestArea < 1e-6) { return false; }

	double Offset = 0.0;
	for (int32 i = 0; i < n; ++i) { Offset += Dot(N, Points[i]); }
	Offset /= (double)n;

	FVector U, V;
	double MinU, MaxU, MinV, MaxV;
	if (!FitRectInPlane(Points, N, U, V, MinU, MaxU, MinV, MaxV)) { return false; }

	Out.AxisU = U;
	Out.AxisV = V;
	Out.Normal = N;
	Out.HalfU = 0.5 * (MaxU - MinU);
	Out.HalfV = 0.5 * (MaxV - MinV);
	Out.Center = N * Offset + U * (0.5 * (MinU + MaxU)) + V * (0.5 * (MinV + MaxV));
	Out.ClusterIndex = -1;
	return true;
}

void FlipRect(FPlaneRect& R)
{
	R.Normal = R.Normal * -1.0;
	R.AxisV = R.AxisV * -1.0;
}

FBoxResult RectToBox(const FPlaneRect& R, double Thickness, EThicknessMode Mode)
{
	const double T = FMath::Max(Thickness, 0.1);
	FBoxResult B;
	B.AxisX = R.AxisU;
	B.AxisY = R.AxisV;
	B.AxisZ = R.Normal;
	B.HalfExtents = FVector(FMath::Max(R.HalfU, 0.05), FMath::Max(R.HalfV, 0.05), 0.5 * T);
	switch (Mode)
	{
	case EThicknessMode::Behind:   B.Center = R.Center - R.Normal * (0.5 * T); break;
	case EThicknessMode::InFront:  B.Center = R.Center + R.Normal * (0.5 * T); break;
	default:                       B.Center = R.Center; break;
	}
	return B;
}

bool RayTriangle(const FVector& O, const FVector& D, const FVector& A, const FVector& B, const FVector& C, double& OutT)
{
	const FVector E1 = B - A;
	const FVector E2 = C - A;
	const FVector Pv = Cross(D, E2);
	const double Det = Dot(E1, Pv);
	if (FMath::Abs(Det) < 1e-12) { return false; }
	const double Inv = 1.0 / Det;
	const FVector Tv = O - A;
	const double U = Dot(Tv, Pv) * Inv;
	if (U < 0.0 || U > 1.0) { return false; }
	const FVector Qv = Cross(Tv, E1);
	const double V = Dot(D, Qv) * Inv;
	if (V < 0.0 || U + V > 1.0) { return false; }
	const double T = Dot(E2, Qv) * Inv;
	if (T <= 1e-9) { return false; }
	OutT = T;
	return true;
}

int32 PickVertexNearRay(const TArray<FVector>& Verts, const FVector& O, const FVector& D, double TolAngle)
{
	int32 Best = -1;
	double BestT = 1e300;
	for (int32 i = 0; i < Verts.Num(); ++i)
	{
		const FVector V = Verts[i] - O;
		const double T = Dot(V, D);
		if (T <= 1e-6) { continue; }
		const double Perp = (V - D * T).Size();
		if (Perp / T <= TolAngle && T < BestT)
		{
			BestT = T;
			Best = i;
		}
	}
	return Best;
}

int32 PickTriangle(const FPlaneSet& S, const FVector& O, const FVector& D, double& OutT)
{
	int32 Best = -1;
	double BestT = 1e300;
	const int32 NumTris = S.TriArea.Num();
	for (int32 t = 0; t < NumTris; ++t)
	{
		if (S.TriArea[t] <= 0.0) { continue; }
		double T;
		if (RayTriangle(O, D, S.Positions[S.Indices[t * 3]], S.Positions[S.Indices[t * 3 + 1]], S.Positions[S.Indices[t * 3 + 2]], T) && T < BestT)
		{
			BestT = T;
			Best = t;
		}
	}
	OutT = BestT;
	return Best;
}
}
