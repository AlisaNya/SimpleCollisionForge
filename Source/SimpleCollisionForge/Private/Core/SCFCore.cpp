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

namespace
{
	struct FPiece
	{
		TArray<int32> V;   // welded vertex ids, counter-clockwise in the plane frame
		bool bAlive = true;
	};

	struct FShapeOut
	{
		bool bRect = true;
		FPlaneRect Rect;
		FPlanePoly Poly;
		double Area = 0.0;
	};

	double PolyArea2(const TArray<FVec2>& H)
	{
		double A = 0.0;
		for (int32 i = 0; i < H.Num(); ++i)
		{
			const FVec2& a = H[i];
			const FVec2& b = H[(i + 1) % H.Num()];
			A += a.X * b.Y - b.X * a.Y;
		}
		return 0.5 * A;
	}

	// left turn or (nearly) straight at B when going A -> B -> C
	bool ConvexAt(const FVec2& A, const FVec2& B, const FVec2& C)
	{
		const double L1 = FMath::Sqrt((B.X - A.X) * (B.X - A.X) + (B.Y - A.Y) * (B.Y - A.Y));
		const double L2 = FMath::Sqrt((C.X - B.X) * (C.X - B.X) + (C.Y - B.Y) * (C.Y - B.Y));
		return Cross2(A, B, C) >= -0.01 * L1 * L2;
	}

	// Drop the corner whose removal loses the least area; a convex polygon stays convex.
	void SimplifyConvex(TArray<FVec2>& H, int32 MaxVerts)
	{
		const int32 Limit = FMath::Max(3, MaxVerts);
		while (H.Num() > Limit)
		{
			int32 Best = 0;
			double BestA = 1e300;
			for (int32 i = 0; i < H.Num(); ++i)
			{
				const double Tri = FMath::Abs(Cross2(H[(i + H.Num() - 1) % H.Num()], H[i], H[(i + 1) % H.Num()]));
				if (Tri < BestA) { BestA = Tri; Best = i; }
			}
			H.RemoveAt(Best);
		}
	}

	void RemoveCollinear(TArray<FVec2>& H)
	{
		bool bChanged = true;
		while (bChanged && H.Num() > 3)
		{
			bChanged = false;
			for (int32 i = 0; i < H.Num() && H.Num() > 3; ++i)
			{
				const FVec2& a = H[(i + H.Num() - 1) % H.Num()];
				const FVec2& b = H[i];
				const FVec2& c = H[(i + 1) % H.Num()];
				const double L1 = FMath::Sqrt((b.X - a.X) * (b.X - a.X) + (b.Y - a.Y) * (b.Y - a.Y));
				const double L2 = FMath::Sqrt((c.X - b.X) * (c.X - b.X) + (c.Y - b.Y) * (c.Y - b.Y));
				if (FMath::Abs(Cross2(a, b, c)) <= 1e-3 * L1 * L2 || L1 < 1e-9 || L2 < 1e-9)
				{
					H.RemoveAt(i);
					bChanged = true;
					break;
				}
			}
		}
	}

	uint64 EdgeKey64(int32 A, int32 B) { return ((uint64)(uint32)A << 32) | (uint64)(uint32)B; }

	// Merge convex polygons PA (edge a->b at index i) and PB (edge b->a at index j) if the union stays convex.
	bool TryMerge(const TArray<int32>& PA, int32 i, const TArray<int32>& PB, int32 j, const TMap<int32, FVec2>& P2, TArray<int32>& Out)
	{
		const int32 nA = PA.Num();
		const int32 nB = PB.Num();
		Out.Reset();
		for (int32 k = 1; k <= nA; ++k) { Out.Add(PA[(i + k) % nA]); }
		for (int32 k = 2; k <= nB - 1; ++k) { Out.Add(PB[(j + k) % nB]); }
		TSet<int32> Uniq;
		for (const int32 V : Out) { bool bAlready = false; Uniq.Add(V, &bAlready); if (bAlready) { return false; } }

		const int32 a = PA[i];
		const int32 b = PA[(i + 1) % nA];
		const FVec2& Pa = P2.FindChecked(a);
		const FVec2& Pb = P2.FindChecked(b);
		if (!ConvexAt(P2.FindChecked(PA[(i + nA - 1) % nA]), Pa, P2.FindChecked(PB[(j + 2) % nB]))) { return false; }
		if (!ConvexAt(P2.FindChecked(PB[(j + nB - 1) % nB]), Pb, P2.FindChecked(PA[(i + 2) % nA]))) { return false; }
		return true;
	}
}

namespace
{
	// Sutherland-Hodgman against one half-plane (keeps the side where dot(p - Pt, N) >= 0 when bKeepPositive)
	void ClipHalf(const TArray<FVec2>& In, const FVec2& Pt, const FVec2& N, bool bKeepPositive, TArray<FVec2>& Out)
	{
		Out.Reset();
		auto Dist = [&](const FVec2& Q) { const double d = (Q.X - Pt.X) * N.X + (Q.Y - Pt.Y) * N.Y; return bKeepPositive ? d : -d; };
		for (int32 i = 0; i < In.Num(); ++i)
		{
			const FVec2& A = In[i];
			const FVec2& B = In[(i + 1) % In.Num()];
			const double da = Dist(A), db = Dist(B);
			if (da >= 0.0) { Out.Add(A); }
			if ((da >= 0.0) != (db >= 0.0))
			{
				const double t = da / (da - db);
				FVec2 X;
				X.X = A.X + (B.X - A.X) * t;
				X.Y = A.Y + (B.Y - A.Y) * t;
				Out.Add(X);
			}
		}
	}

	// Split a convex polygon until its oriented extent is <= MaxSize everywhere.
	void SplitConvex(const TArray<FVec2>& Poly, double MaxSize, int32 Depth, TArray<TArray<FVec2>>& Out)
	{
		if (Poly.Num() < 3) { return; }
		TArray<FVec2> Tmp = Poly, Hull;
		ConvexHull(Tmp, Hull);
		FVec2 Dir;
		if (Depth >= 6 || Hull.Num() < 3 || !MinAreaRect(Hull, Dir)) { Out.Add(Poly); return; }
		double MinA = 1e300, MaxA = -1e300, MinB = 1e300, MaxB = -1e300;
		for (const FVec2& Q : Poly)
		{
			const double a = Q.X * Dir.X + Q.Y * Dir.Y;
			const double b = -Q.X * Dir.Y + Q.Y * Dir.X;
			MinA = FMath::Min(MinA, a); MaxA = FMath::Max(MaxA, a);
			MinB = FMath::Min(MinB, b); MaxB = FMath::Max(MaxB, b);
		}
		const double LenA = MaxA - MinA, LenB = MaxB - MinB;
		if (LenA <= MaxSize && LenB <= MaxSize) { Out.Add(Poly); return; }
		FVec2 N, Pt;
		if (LenA >= LenB)
		{
			N.X = Dir.X; N.Y = Dir.Y;
			const double M = 0.5 * (MinA + MaxA);
			Pt.X = Dir.X * M; Pt.Y = Dir.Y * M;
		}
		else
		{
			N.X = -Dir.Y; N.Y = Dir.X;
			const double M = 0.5 * (MinB + MaxB);
			Pt.X = -Dir.Y * M; Pt.Y = Dir.X * M;
		}
		TArray<FVec2> L, R;
		ClipHalf(Poly, Pt, N, true, L);
		ClipHalf(Poly, Pt, N, false, R);
		SplitConvex(L, MaxSize, Depth + 1, Out);
		SplitConvex(R, MaxSize, Depth + 1, Out);
	}

	void SplitRect(const FPlaneRect& R, double MaxSize, TArray<FPlaneRect>& Out)
	{
		const int32 NU = FMath::Clamp((int32)FMath::CeilToInt(2.0 * R.HalfU / MaxSize), 1, 16);
		const int32 NV = FMath::Clamp((int32)FMath::CeilToInt(2.0 * R.HalfV / MaxSize), 1, 16);
		for (int32 j = 0; j < NV; ++j)
		{
			for (int32 i = 0; i < NU; ++i)
			{
				FPlaneRect Sub = R;
				Sub.HalfU = R.HalfU / NU;
				Sub.HalfV = R.HalfV / NV;
				Sub.Center = R.Center + R.AxisU * (-R.HalfU + (2.0 * i + 1.0) * Sub.HalfU) + R.AxisV * (-R.HalfV + (2.0 * j + 1.0) * Sub.HalfV);
				Out.Add(Sub);
			}
		}
	}
}

static void BuildShapesImpl(const FPlaneSet& S, int32 ClusterIndex, const FParams& P,
	TArray<FPlaneRect>& OutRects, TArray<FPlanePoly>& OutPolys)
{
	if (ClusterIndex < 0 || ClusterIndex >= S.Clusters.Num()) { return; }
	const FCluster& C = S.Clusters[ClusterIndex];

	auto EmitRects = [&](const TArray<FPlaneRect>& In)
	{
		for (const FPlaneRect& R : In)
		{
			if (P.MaxShapeSize > 1.0) { SplitRect(R, P.MaxShapeSize, OutRects); } else { OutRects.Add(R); }
		}
	};

	if (P.ShapeMode == EShapeMode::Boxes || C.Triangles.Num() > 6000)
	{
		TArray<FPlaneRect> A;
		BuildRects(S, ClusterIndex, P, A);
		EmitRects(A);
		return;
	}

	// convex pieces of the plane's own triangles (Hertel-Mehlhorn)
	const FVector U0 = PerpTo(C.Normal);
	const FVector V0 = Cross(C.Normal, U0);
	TMap<int32, FVec2> P2;
	TArray<FPiece> Pieces;
	for (const int32 T : C.Triangles)
	{
		int32 Id[3];
		for (int32 k = 0; k < 3; ++k)
		{
			Id[k] = S.Indices[T * 3 + k];
			if (!P2.Contains(Id[k]))
			{
				FVec2 Q;
				Q.X = Dot(S.Positions[Id[k]], U0);
				Q.Y = Dot(S.Positions[Id[k]], V0);
				P2.Add(Id[k], Q);
			}
		}
		const double Cr = Cross2(P2.FindChecked(Id[0]), P2.FindChecked(Id[1]), P2.FindChecked(Id[2]));
		if (FMath::Abs(Cr) < 1e-9) { continue; }
		if (Cr < 0.0) { Swap(Id[1], Id[2]); }
		FPiece Pc;
		Pc.V.Add(Id[0]);
		Pc.V.Add(Id[1]);
		Pc.V.Add(Id[2]);
		Pieces.Add(MoveTemp(Pc));
	}

	for (int32 Pass = 0; Pass < 64; ++Pass)
	{
		TMap<uint64, TPair<int32, int32>> Edges; // directed edge -> (piece, index)
		for (int32 p = 0; p < Pieces.Num(); ++p)
		{
			if (!Pieces[p].bAlive) { continue; }
			const TArray<int32>& V = Pieces[p].V;
			for (int32 i = 0; i < V.Num(); ++i) { Edges.Add(EdgeKey64(V[i], V[(i + 1) % V.Num()]), TPair<int32, int32>(p, i)); }
		}
		TArray<uint8> Touched;
		Touched.SetNumZeroed(Pieces.Num());
		bool bChanged = false;
		for (int32 p = 0; p < Pieces.Num(); ++p)
		{
			if (!Pieces[p].bAlive || Touched[p]) { continue; }
			const int32 nV = Pieces[p].V.Num();
			for (int32 i = 0; i < nV; ++i)
			{
				const TPair<int32, int32>* Opp = Edges.Find(EdgeKey64(Pieces[p].V[(i + 1) % nV], Pieces[p].V[i]));
				if (!Opp) { continue; }
				const int32 q = Opp->Key;
				if (q == p || !Pieces[q].bAlive || Touched[q]) { continue; }
				TArray<int32> Merged;
				if (TryMerge(Pieces[p].V, i, Pieces[q].V, Opp->Value, P2, Merged))
				{
					Pieces[p].V = MoveTemp(Merged);
					Pieces[q].bAlive = false;
					Touched[p] = 1;
					Touched[q] = 1;
					bChanged = true;
					break;
				}
			}
		}
		if (!bChanged) { break; }
	}

	const bool bTriangles = P.ShapeMode == EShapeMode::Triangles;
	TArray<FShapeOut> Shapes;

	auto AddPoly = [&](const TArray<FVec2>& Poly)
	{
		const double Area = PolyArea2(Poly);
		if (Area < P.MinPlaneArea * 0.25) { return; }
		FShapeOut Out;
		Out.bRect = false;
		Out.Area = Area;
		Out.Poly.Normal = C.Normal;
		Out.Poly.ClusterIndex = ClusterIndex;
		for (const FVec2& Q : Poly) { Out.Poly.Verts.Add(C.Normal * C.PlaneOffset + U0 * Q.X + V0 * Q.Y); }
		Shapes.Add(MoveTemp(Out));
	};

	for (const FPiece& Pc : Pieces)
	{
		if (!Pc.bAlive) { continue; }
		TArray<FVec2> Poly;
		for (const int32 V : Pc.V) { Poly.Add(P2.FindChecked(V)); }
		RemoveCollinear(Poly);
		if (Poly.Num() < 3) { continue; }
		const double Area = PolyArea2(Poly);
		if (Area < P.MinPlaneArea * 0.25) { continue; }

		TArray<FVector> Pts3;
		for (const FVec2& Q : Poly) { Pts3.Add(C.Normal * C.PlaneOffset + U0 * Q.X + V0 * Q.Y); }
		FVector U, V;
		double MinU, MaxU, MinV, MaxV;
		const bool bFit = FitRectInPlane(Pts3, C.Normal, U, V, MinU, MaxU, MinV, MaxV);
		const double W = MaxU - MinU, Hh = MaxV - MinV;

		if (bFit && Area / (W * Hh) >= 0.95 && P.ShapeMode != EShapeMode::ConvexOnly && (P.ShapeMode == EShapeMode::Convex || P.bMergeTrianglesToBoxes))
		{
			if (FMath::Min(W, Hh) < P.MinRectSize) { continue; }
			FShapeOut Out;
			Out.bRect = true;
			Out.Area = Area;
			Out.Rect.AxisU = U;
			Out.Rect.AxisV = V;
			Out.Rect.Normal = C.Normal;
			Out.Rect.HalfU = 0.5 * W;
			Out.Rect.HalfV = 0.5 * Hh;
			Out.Rect.Center = C.Normal * C.PlaneOffset + U * (0.5 * (MinU + MaxU)) + V * (0.5 * (MinV + MaxV));
			Out.Rect.ClusterIndex = ClusterIndex;
			Shapes.Add(MoveTemp(Out));
			continue;
		}

		SimplifyConvex(Poly, P.MaxHullVertices);
		if (bTriangles)
		{
			for (int32 i = 1; i + 1 < Poly.Num(); ++i)
			{
				TArray<FVec2> Tri;
				Tri.Add(Poly[0]); Tri.Add(Poly[i]); Tri.Add(Poly[i + 1]);
				AddPoly(Tri);
			}
		}
		else
		{
			AddPoly(Poly);
		}
	}

	Shapes.Sort([](const FShapeOut& A, const FShapeOut& B) { return A.Area > B.Area; });
	const int32 Cap = FMath::Max(1, P.MaxShapesPerPlane);
	if (Shapes.Num() > Cap) { Shapes.SetNum(Cap); }

	for (FShapeOut& Sh : Shapes)
	{
		if (Sh.bRect)
		{
			TArray<FPlaneRect> One;
			One.Add(Sh.Rect);
			EmitRects(One);
			continue;
		}
		if (P.MaxShapeSize > 1.0)
		{
			TArray<FVec2> Poly2;
			for (const FVector& Vtx : Sh.Poly.Verts) { FVec2 Q; Q.X = Dot(Vtx, U0); Q.Y = Dot(Vtx, V0); Poly2.Add(Q); }
			TArray<TArray<FVec2>> Parts;
			SplitConvex(Poly2, P.MaxShapeSize, 0, Parts);
			for (const TArray<FVec2>& Part : Parts)
			{
				if (PolyArea2(Part) < P.MinPlaneArea * 0.05) { continue; }
				FPlanePoly Pp;
				Pp.Normal = C.Normal;
				Pp.ClusterIndex = ClusterIndex;
				for (const FVec2& Q : Part) { Pp.Verts.Add(C.Normal * C.PlaneOffset + U0 * Q.X + V0 * Q.Y); }
				OutPolys.Add(MoveTemp(Pp));
			}
		}
		else
		{
			OutPolys.Add(MoveTemp(Sh.Poly));
		}
	}
}

void BuildShapes(const FPlaneSet& S, int32 ClusterIndex, const FParams& P,
	TArray<FPlaneRect>& OutRects, TArray<FPlanePoly>& OutPolys)
{
	BuildShapesImpl(S, ClusterIndex, P, OutRects, OutPolys);
	if (P.ShapeMode != EShapeMode::ConvexOnly) { return; }
	// convex-only: no boxes at all, rectangles become 4-corner convex polygons
	for (const FPlaneRect& R : OutRects)
	{
		const FVector U = R.AxisU * R.HalfU;
		const FVector V = R.AxisV * R.HalfV;
		FPlanePoly Pp;
		Pp.Normal = R.Normal;
		Pp.ClusterIndex = R.ClusterIndex;
		Pp.Verts.Add(R.Center - U - V);
		Pp.Verts.Add(R.Center + U - V);
		Pp.Verts.Add(R.Center + U + V);
		Pp.Verts.Add(R.Center - U + V);
		OutPolys.Add(MoveTemp(Pp));
	}
	OutRects.Reset();
}

FConvexPrism PolyToPrism(const FPlanePoly& Poly, double Thickness, EThicknessMode Mode)
{
	const double T = FMath::Max(Thickness, 0.1);
	double Lo = 0.0, Hi = 0.0; // offsets along the normal
	switch (Mode)
	{
	case EThicknessMode::Behind:  Lo = -T; Hi = 0.0; break;
	case EThicknessMode::InFront: Lo = 0.0; Hi = T; break;
	default:                      Lo = -0.5 * T; Hi = 0.5 * T; break;
	}
	FConvexPrism Out;
	for (const FVector& Vtx : Poly.Verts) { Out.Verts.Add(Vtx + Poly.Normal * Lo); }
	for (const FVector& Vtx : Poly.Verts) { Out.Verts.Add(Vtx + Poly.Normal * Hi); }
	return Out;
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

double PlaneCoverage(const FPlaneSet& S, int32 ClusterIndex, const TArray<FVector>& OtherPos, const TArray<int32>& OtherIdx,
	double Tolerance, double AngleToleranceDeg, int32 MaxSamples)
{
	if (ClusterIndex < 0 || ClusterIndex >= S.Clusters.Num()) { return 0.0; }
	const FCluster& C = S.Clusters[ClusterIndex];
	const double CosTol = FMath::Cos(FMath::DegreesToRadians(AngleToleranceDeg));

	struct FTri { FVector A, B, C; };
	TArray<FTri> Cands;
	const int32 NumTris = OtherIdx.Num() / 3;
	for (int32 t = 0; t < NumTris; ++t)
	{
		const FVector& A = OtherPos[OtherIdx[t * 3]];
		const FVector& B = OtherPos[OtherIdx[t * 3 + 1]];
		const FVector& Cc = OtherPos[OtherIdx[t * 3 + 2]];
		const FVector Cr = Cross(B - A, Cc - A);
		const double Len = Cr.Size();
		if (Len < 1e-6) { continue; }
		if (Dot(Cr / Len, C.Normal) < CosTol) { continue; }
		const FVector Cen = (A + B + Cc) / 3.0;
		if (FMath::Abs(Dot(C.Normal, Cen) - C.PlaneOffset) > Tolerance + 1e-3) { continue; }
		FTri T;
		T.A = A; T.B = B; T.C = Cc;
		Cands.Add(T);
	}

	const int32 N = C.Triangles.Num();
	if (N == 0) { return 0.0; }
	const int32 Samples = FMath::Min(N, FMath::Max(MaxSamples, 1));
	int32 Hits = 0;
	for (int32 s = 0; s < Samples; ++s)
	{
		const int32 T = C.Triangles[(int32)((int64)s * N / Samples)];
		const FVector P = (S.Positions[S.Indices[T * 3]] + S.Positions[S.Indices[T * 3 + 1]] + S.Positions[S.Indices[T * 3 + 2]]) / 3.0;
		for (int32 k = 0; k < Cands.Num(); ++k)
		{
			if ((ClosestPtTri(P, Cands[k].A, Cands[k].B, Cands[k].C) - P).Size() <= Tolerance)
			{
				++Hits;
				break;
			}
		}
	}
	return (double)Hits / (double)Samples;
}
}



// todo : gkioliln 

// #include "SCFCore.h"
//
// namespace SCF
// {
// namespace
// {
// 	struct FVec2
// 	{
// 		double X = 0.0;
// 		double Y = 0.0;
// 	};
//
// 	struct FVertKey
// 	{
// 		int64 K[3];
// 		int32 Idx;
// 	};
//
// 	struct FEdgeKey
// 	{
// 		int32 A;
// 		int32 B;
// 		int32 Tri;
// 	};
//
// 	struct FCellRect
// 	{
// 		int32 C0 = 0;
// 		int32 C1 = -1;
// 		int32 R0 = 0;
// 		int32 R1 = -1;
// 		int32 Area = 0;
// 	};
//
// 	inline double Dot(const FVector& A, const FVector& B) { return FVector::DotProduct(A, B); }
// 	inline FVector Cross(const FVector& A, const FVector& B) { return FVector::CrossProduct(A, B); }
//
// 	FVector PerpTo(const FVector& N)
// 	{
// 		const FVector Helper = (FMath::Abs(N.X) < 0.9) ? FVector(1, 0, 0) : FVector(0, 1, 0);
// 		return Cross(N, Helper).GetSafeNormal();
// 	}
//
// 	double Cross2(const FVec2& O, const FVec2& A, const FVec2& B)
// 	{
// 		return (A.X - O.X) * (B.Y - O.Y) - (A.Y - O.Y) * (B.X - O.X);
// 	}
//
// 	void ConvexHull(TArray<FVec2>& Pts, TArray<FVec2>& Hull)
// 	{
// 		Pts.Sort([](const FVec2& A, const FVec2& B) { return A.X < B.X || (A.X == B.X && A.Y < B.Y); });
// 		const int32 n = Pts.Num();
// 		Hull.Reset();
// 		if (n < 3)
// 		{
// 			for (int32 i = 0; i < n; ++i) { Hull.Add(Pts[i]); }
// 			return;
// 		}
// 		Hull.SetNum(2 * n);
// 		int32 k = 0;
// 		for (int32 i = 0; i < n; ++i)
// 		{
// 			while (k >= 2 && Cross2(Hull[k - 2], Hull[k - 1], Pts[i]) <= 0.0) { --k; }
// 			Hull[k++] = Pts[i];
// 		}
// 		for (int32 i = n - 2, t = k + 1; i >= 0; --i)
// 		{
// 			while (k >= t && Cross2(Hull[k - 2], Hull[k - 1], Pts[i]) <= 0.0) { --k; }
// 			Hull[k++] = Pts[i];
// 		}
// 		Hull.SetNum(k > 1 ? k - 1 : k);
// 	}
//
// 	// Min-area bounding rectangle of a convex hull. Dir = direction of the first rectangle axis.
// 	bool MinAreaRect(const TArray<FVec2>& Hull, FVec2& Dir)
// 	{
// 		const int32 n = Hull.Num();
// 		if (n < 3) { return false; }
// 		double BestArea = 1e300;
// 		bool bFound = false;
// 		for (int32 i = 0; i < n; ++i)
// 		{
// 			const FVec2& P0 = Hull[i];
// 			const FVec2& P1 = Hull[(i + 1) % n];
// 			const double ex = P1.X - P0.X;
// 			const double ey = P1.Y - P0.Y;
// 			const double len = FMath::Sqrt(ex * ex + ey * ey);
// 			if (len < 1e-9) { continue; }
// 			const double dx = ex / len;
// 			const double dy = ey / len;
// 			double MinA = 1e300, MaxA = -1e300, MinB = 1e300, MaxB = -1e300;
// 			for (int32 j = 0; j < n; ++j)
// 			{
// 				const double a = Hull[j].X * dx + Hull[j].Y * dy;
// 				const double b = -Hull[j].X * dy + Hull[j].Y * dx;
// 				MinA = FMath::Min(MinA, a); MaxA = FMath::Max(MaxA, a);
// 				MinB = FMath::Min(MinB, b); MaxB = FMath::Max(MaxB, b);
// 			}
// 			const double Area = (MaxA - MinA) * (MaxB - MinB);
// 			if (Area < BestArea)
// 			{
// 				BestArea = Area;
// 				Dir.X = dx;
// 				Dir.Y = dy;
// 				bFound = true;
// 			}
// 		}
// 		return bFound && BestArea > 1e-9;
// 	}
//
// 	// Oriented min-area rectangle of 3D points projected on the plane with normal N.
// 	bool FitRectInPlane(const TArray<FVector>& Pts3D, const FVector& N, FVector& U, FVector& V,
// 		double& MinU, double& MaxU, double& MinV, double& MaxV)
// 	{
// 		if (Pts3D.Num() < 3) { return false; }
// 		const FVector U0 = PerpTo(N);
// 		const FVector V0 = Cross(N, U0);
// 		TArray<FVec2> Pts2D;
// 		Pts2D.Reserve(Pts3D.Num());
// 		for (int32 i = 0; i < Pts3D.Num(); ++i)
// 		{
// 			FVec2 P;
// 			P.X = Dot(Pts3D[i], U0);
// 			P.Y = Dot(Pts3D[i], V0);
// 			Pts2D.Add(P);
// 		}
// 		TArray<FVec2> Hull;
// 		ConvexHull(Pts2D, Hull);
// 		FVec2 Dir;
// 		if (!MinAreaRect(Hull, Dir)) { return false; }
// 		U = (U0 * Dir.X + V0 * Dir.Y).GetSafeNormal();
// 		V = Cross(N, U);
// 		MinU = 1e300; MaxU = -1e300; MinV = 1e300; MaxV = -1e300;
// 		for (int32 i = 0; i < Pts3D.Num(); ++i)
// 		{
// 			const double u = Dot(Pts3D[i], U);
// 			const double v = Dot(Pts3D[i], V);
// 			MinU = FMath::Min(MinU, u); MaxU = FMath::Max(MaxU, u);
// 			MinV = FMath::Min(MinV, v); MaxV = FMath::Max(MaxV, v);
// 		}
// 		return true;
// 	}
//
// 	bool PointInTri(const FVec2& P, const FVec2& A, const FVec2& B, const FVec2& C)
// 	{
// 		auto Sign = [](const FVec2& p1, const FVec2& p2, const FVec2& p3)
// 		{
// 			return (p1.X - p3.X) * (p2.Y - p3.Y) - (p2.X - p3.X) * (p1.Y - p3.Y);
// 		};
// 		const double Eps = 1e-9;
// 		const double d1 = Sign(P, A, B);
// 		const double d2 = Sign(P, B, C);
// 		const double d3 = Sign(P, C, A);
// 		const bool bNeg = (d1 < -Eps) || (d2 < -Eps) || (d3 < -Eps);
// 		const bool bPos = (d1 > Eps) || (d2 > Eps) || (d3 > Eps);
// 		return !(bNeg && bPos);
// 	}
//
// 	// Largest all-ones rectangle in a binary grid (histogram + stack, O(cells)).
// 	FCellRect LargestRect(const TArray<uint8>& G, int32 NU, int32 NV)
// 	{
// 		FCellRect Best;
// 		TArray<int32> H;
// 		H.SetNumZeroed(NU);
// 		TArray<int32> StackS;
// 		TArray<int32> StackH;
// 		StackS.SetNum(NU + 2);
// 		StackH.SetNum(NU + 2);
// 		for (int32 r = 0; r < NV; ++r)
// 		{
// 			for (int32 c = 0; c < NU; ++c)
// 			{
// 				H[c] = G[r * NU + c] ? H[c] + 1 : 0;
// 			}
// 			int32 SN = 0;
// 			for (int32 c = 0; c <= NU; ++c)
// 			{
// 				const int32 Cur = (c < NU) ? H[c] : 0;
// 				int32 Start = c;
// 				while (SN > 0 && StackH[SN - 1] >= Cur)
// 				{
// 					const int32 h = StackH[SN - 1];
// 					const int32 s = StackS[SN - 1];
// 					--SN;
// 					const int32 Area = h * (c - s);
// 					if (Area > Best.Area)
// 					{
// 						Best.Area = Area;
// 						Best.C0 = s;
// 						Best.C1 = c - 1;
// 						Best.R0 = r - h + 1;
// 						Best.R1 = r;
// 					}
// 					Start = s;
// 				}
// 				StackS[SN] = Start;
// 				StackH[SN] = Cur;
// 				++SN;
// 			}
// 		}
// 		return Best;
// 	}
//
// 	FVector ClosestPtTri(const FVector& p, const FVector& a, const FVector& b, const FVector& c)
// 	{
// 		const FVector ab = b - a, ac = c - a, ap = p - a;
// 		const double d1 = Dot(ab, ap), d2 = Dot(ac, ap);
// 		if (d1 <= 0.0 && d2 <= 0.0) { return a; }
// 		const FVector bp = p - b;
// 		const double d3 = Dot(ab, bp), d4 = Dot(ac, bp);
// 		if (d3 >= 0.0 && d4 <= d3) { return b; }
// 		const double vc = d1 * d4 - d3 * d2;
// 		if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0) { return a + ab * (d1 / (d1 - d3)); }
// 		const FVector cp = p - c;
// 		const double d5 = Dot(ab, cp), d6 = Dot(ac, cp);
// 		if (d6 >= 0.0 && d5 <= d6) { return c; }
// 		const double vb = d5 * d2 - d1 * d6;
// 		if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0) { return a + ac * (d2 / (d2 - d6)); }
// 		const double va = d3 * d6 - d5 * d4;
// 		if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0)
// 		{
// 			return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
// 		}
// 		const double Denom = 1.0 / (va + vb + vc);
// 		return a + ab * (vb * Denom) + ac * (vc * Denom);
// 	}
// }
//
// void Analyze(const TArray<FVector>& InPos, const TArray<int32>& InIdx, const FParams& P, FPlaneSet& S)
// {
// 	S = FPlaneSet();
//
// 	// ---- 1. weld vertices (render/mesh data is split on UV seams and hard edges) ----
// 	const int32 NumIn = InPos.Num();
// 	const double WeldQ = 1e-3;
// 	TArray<FVertKey> Keys;
// 	Keys.SetNum(NumIn);
// 	for (int32 i = 0; i < NumIn; ++i)
// 	{
// 		Keys[i].K[0] = (int64)FMath::RoundToDouble(InPos[i].X / WeldQ);
// 		Keys[i].K[1] = (int64)FMath::RoundToDouble(InPos[i].Y / WeldQ);
// 		Keys[i].K[2] = (int64)FMath::RoundToDouble(InPos[i].Z / WeldQ);
// 		Keys[i].Idx = i;
// 	}
// 	auto SameKey = [](const FVertKey& A, const FVertKey& B)
// 	{
// 		return A.K[0] == B.K[0] && A.K[1] == B.K[1] && A.K[2] == B.K[2];
// 	};
// 	Keys.Sort([](const FVertKey& A, const FVertKey& B)
// 	{
// 		if (A.K[0] != B.K[0]) { return A.K[0] < B.K[0]; }
// 		if (A.K[1] != B.K[1]) { return A.K[1] < B.K[1]; }
// 		if (A.K[2] != B.K[2]) { return A.K[2] < B.K[2]; }
// 		return A.Idx < B.Idx;
// 	});
// 	TArray<int32> Remap;
// 	Remap.SetNum(NumIn);
// 	for (int32 i = 0; i < NumIn;)
// 	{
// 		const int32 WeldId = S.Positions.Num();
// 		S.Positions.Add(InPos[Keys[i].Idx]);
// 		int32 j = i;
// 		while (j < NumIn && SameKey(Keys[j], Keys[i]))
// 		{
// 			Remap[Keys[j].Idx] = WeldId;
// 			++j;
// 		}
// 		i = j;
// 	}
//
// 	// ---- 2. triangle data ----
// 	const int32 NumTris = InIdx.Num() / 3;
// 	S.Indices.SetNum(NumTris * 3);
// 	S.TriNormal.SetNum(NumTris);
// 	S.TriArea.SetNum(NumTris);
// 	S.TriCluster.Init(-1, NumTris);
// 	for (int32 t = 0; t < NumTris; ++t)
// 	{
// 		const int32 a = Remap[InIdx[t * 3 + 0]];
// 		const int32 b = Remap[InIdx[t * 3 + 1]];
// 		const int32 c = Remap[InIdx[t * 3 + 2]];
// 		S.Indices[t * 3 + 0] = a;
// 		S.Indices[t * 3 + 1] = b;
// 		S.Indices[t * 3 + 2] = c;
// 		S.TriNormal[t] = FVector(0, 0, 0);
// 		S.TriArea[t] = 0.0;
// 		if (a == b || b == c || a == c) { continue; }
// 		const FVector Cr = Cross(S.Positions[b] - S.Positions[a], S.Positions[c] - S.Positions[a]);
// 		const double Len = Cr.Size();
// 		if (Len < 1e-6) { continue; }
// 		S.TriNormal[t] = Cr / Len;
// 		S.TriArea[t] = 0.5 * Len;
// 	}
//
// 	// ---- 3. adjacency through shared (welded) edges ----
// 	TArray<FEdgeKey> Edges;
// 	Edges.Reserve(NumTris * 3);
// 	for (int32 t = 0; t < NumTris; ++t)
// 	{
// 		if (S.TriArea[t] <= 0.0) { continue; }
// 		for (int32 k = 0; k < 3; ++k)
// 		{
// 			const int32 a = S.Indices[t * 3 + k];
// 			const int32 b = S.Indices[t * 3 + (k + 1) % 3];
// 			FEdgeKey E;
// 			E.A = FMath::Min(a, b);
// 			E.B = FMath::Max(a, b);
// 			E.Tri = t;
// 			Edges.Add(E);
// 		}
// 	}
// 	Edges.Sort([](const FEdgeKey& X, const FEdgeKey& Y)
// 	{
// 		if (X.A != Y.A) { return X.A < Y.A; }
// 		if (X.B != Y.B) { return X.B < Y.B; }
// 		return X.Tri < Y.Tri;
// 	});
// 	TArray<TArray<int32>> Adj;
// 	Adj.SetNum(NumTris);
// 	for (int32 i = 0; i < Edges.Num();)
// 	{
// 		int32 j = i;
// 		while (j < Edges.Num() && Edges[j].A == Edges[i].A && Edges[j].B == Edges[i].B) { ++j; }
// 		if (j - i >= 2 && j - i <= 8)
// 		{
// 			for (int32 x = i; x < j; ++x)
// 			{
// 				for (int32 y = i; y < j; ++y)
// 				{
// 					if (x != y) { Adj[Edges[x].Tri].Add(Edges[y].Tri); }
// 				}
// 			}
// 		}
// 		i = j;
// 	}
//
// 	// ---- 4. region growing against the seed plane (no drift on curved surfaces) ----
// 	const double CosTol = FMath::Cos(FMath::DegreesToRadians(P.AngleToleranceDeg));
// 	TArray<int32> Order;
// 	for (int32 t = 0; t < NumTris; ++t)
// 	{
// 		if (S.TriArea[t] > 0.0) { Order.Add(t); }
// 	}
// 	Order.Sort([&S](int32 A, int32 B) { return S.TriArea[A] > S.TriArea[B]; });
//
// 	TArray<FCluster> Raw;
// 	TArray<int32> RawOf;
// 	RawOf.Init(-1, NumTris);
// 	TArray<int32> Queue;
// 	for (int32 oi = 0; oi < Order.Num(); ++oi)
// 	{
// 		const int32 Seed = Order[oi];
// 		if (RawOf[Seed] >= 0) { continue; }
// 		const int32 CI = Raw.Num();
// 		const FVector SN = S.TriNormal[Seed];
// 		const FVector SP = S.Positions[S.Indices[Seed * 3]];
// 		FCluster C;
// 		Queue.Reset();
// 		Queue.Add(Seed);
// 		RawOf[Seed] = CI;
// 		FVector NSum(0, 0, 0), CSum(0, 0, 0);
// 		double ASum = 0.0;
// 		for (int32 H = 0; H < Queue.Num(); ++H)
// 		{
// 			const int32 T = Queue[H];
// 			C.Triangles.Add(T);
// 			const double A = S.TriArea[T];
// 			const FVector V0 = S.Positions[S.Indices[T * 3 + 0]];
// 			const FVector V1 = S.Positions[S.Indices[T * 3 + 1]];
// 			const FVector V2 = S.Positions[S.Indices[T * 3 + 2]];
// 			NSum += S.TriNormal[T] * A;
// 			CSum += (V0 + V1 + V2) * (A / 3.0);
// 			ASum += A;
// 			for (int32 ni = 0; ni < Adj[T].Num(); ++ni)
// 			{
// 				const int32 N = Adj[T][ni];
// 				if (RawOf[N] >= 0 || S.TriArea[N] <= 0.0) { continue; }
// 				if (Dot(S.TriNormal[N], SN) < CosTol) { continue; }
// 				bool bOk = true;
// 				for (int32 k = 0; k < 3; ++k)
// 				{
// 					if (FMath::Abs(Dot(SN, S.Positions[S.Indices[N * 3 + k]] - SP)) > P.PlaneTolerance) { bOk = false; break; }
// 				}
// 				if (!bOk) { continue; }
// 				RawOf[N] = CI;
// 				Queue.Add(N);
// 			}
// 		}
// 		C.Area = ASum;
// 		C.Normal = NSum.GetSafeNormal();
// 		if (C.Normal.SizeSquared() < 0.5) { C.Normal = SN; }
// 		C.Centroid = CSum / ASum;
// 		C.PlaneOffset = Dot(C.Normal, C.Centroid);
// 		Raw.Add(MoveTemp(C));
// 	}
//
// 	// ---- 5. merge disconnected clusters that lie in the same plane ----
// 	TArray<int32> ClOrder;
// 	for (int32 i = 0; i < Raw.Num(); ++i) { ClOrder.Add(i); }
// 	ClOrder.Sort([&Raw](int32 A, int32 B) { return Raw[A].Area > Raw[B].Area; });
//
// 	TArray<FCluster> Merged;
// 	const int32 MergeCount = FMath::Min(ClOrder.Num(), 2000);
// 	for (int32 k = 0; k < ClOrder.Num(); ++k)
// 	{
// 		const FCluster& C = Raw[ClOrder[k]];
// 		int32 Target = -1;
// 		if (P.bMergeCoplanarClusters && k < MergeCount)
// 		{
// 			for (int32 g = 0; g < Merged.Num(); ++g)
// 			{
// 				const FCluster& G = Merged[g];
// 				if (Dot(G.Normal, C.Normal) >= CosTol && FMath::Abs(Dot(G.Normal, C.Centroid) - G.PlaneOffset) <= P.PlaneTolerance)
// 				{
// 					Target = g;
// 					break;
// 				}
// 			}
// 		}
// 		if (Target < 0)
// 		{
// 			Merged.Add(C);
// 		}
// 		else
// 		{
// 			FCluster& G = Merged[Target];
// 			const double NewArea = G.Area + C.Area;
// 			G.Centroid = (G.Centroid * G.Area + C.Centroid * C.Area) / NewArea;
// 			G.Area = NewArea;
// 			G.PlaneOffset = Dot(G.Normal, G.Centroid);
// 			for (int32 i = 0; i < C.Triangles.Num(); ++i) { G.Triangles.Add(C.Triangles[i]); }
// 		}
// 	}
//
// 	// ---- 6. filter / sort / cap ----
// 	Merged.Sort([](const FCluster& A, const FCluster& B) { return A.Area > B.Area; });
// 	for (int32 i = 0; i < Merged.Num() && S.Clusters.Num() < P.MaxPlanes; ++i)
// 	{
// 		if (Merged[i].Area < P.MinPlaneArea) { break; }
// 		S.Clusters.Add(Merged[i]);
// 	}
// 	for (int32 ci = 0; ci < S.Clusters.Num(); ++ci)
// 	{
// 		const FCluster& C = S.Clusters[ci];
// 		for (int32 i = 0; i < C.Triangles.Num(); ++i) { S.TriCluster[C.Triangles[i]] = ci; }
// 	}
// }
//
// void BuildRects(const FPlaneSet& S, int32 ClusterIndex, const FParams& P, TArray<FPlaneRect>& Out)
// {
// 	if (ClusterIndex < 0 || ClusterIndex >= S.Clusters.Num()) { return; }
// 	const FCluster& C = S.Clusters[ClusterIndex];
//
// 	// unique vertices of the cluster
// 	TArray<uint8> Seen;
// 	Seen.SetNumZeroed(S.Positions.Num());
// 	TArray<FVector> Pts;
// 	for (int32 i = 0; i < C.Triangles.Num(); ++i)
// 	{
// 		for (int32 k = 0; k < 3; ++k)
// 		{
// 			const int32 vi = S.Indices[C.Triangles[i] * 3 + k];
// 			if (!Seen[vi]) { Seen[vi] = 1; Pts.Add(S.Positions[vi]); }
// 		}
// 	}
//
// 	FVector U, V;
// 	double MinU, MaxU, MinV, MaxV;
// 	if (!FitRectInPlane(Pts, C.Normal, U, V, MinU, MaxU, MinV, MaxV)) { return; }
//
// 	const double W = MaxU - MinU;
// 	const double Hh = MaxV - MinV;
// 	if (W <= 0.0 || Hh <= 0.0) { return; }
//
// 	auto Emit = [&](double u0, double u1, double v0, double v1)
// 	{
// 		if (FMath::Min(u1 - u0, v1 - v0) < P.MinRectSize) { return; }
// 		if ((u1 - u0) * (v1 - v0) < P.MinPlaneArea * 0.25) { return; }
// 		FPlaneRect R;
// 		R.AxisU = U;
// 		R.AxisV = V;
// 		R.Normal = C.Normal;
// 		R.HalfU = 0.5 * (u1 - u0);
// 		R.HalfV = 0.5 * (v1 - v0);
// 		R.Center = C.Normal * C.PlaneOffset + U * (0.5 * (u0 + u1)) + V * (0.5 * (v0 + v1));
// 		R.ClusterIndex = ClusterIndex;
// 		Out.Add(R);
// 	};
//
// 	// raster the plane in the rectangle's own frame
// 	const double Cell = FMath::Max(P.MinFeatureSize, FMath::Max(W, Hh) / (double)FMath::Max(P.MaxGridDimension, 4));
// 	const int32 NU = FMath::Max(1, (int32)FMath::CeilToInt(W / Cell));
// 	const int32 NV = FMath::Max(1, (int32)FMath::CeilToInt(Hh / Cell));
// 	TArray<uint8> Grid;
// 	Grid.SetNumZeroed(NU * NV);
//
// 	for (int32 ti = 0; ti < C.Triangles.Num(); ++ti)
// 	{
// 		const int32 T = C.Triangles[ti];
// 		FVec2 Q[3];
// 		for (int32 k = 0; k < 3; ++k)
// 		{
// 			const FVector& Pp = S.Positions[S.Indices[T * 3 + k]];
// 			Q[k].X = Dot(Pp, U) - MinU;
// 			Q[k].Y = Dot(Pp, V) - MinV;
// 		}
// 		const double bx0 = FMath::Min(Q[0].X, FMath::Min(Q[1].X, Q[2].X));
// 		const double bx1 = FMath::Max(Q[0].X, FMath::Max(Q[1].X, Q[2].X));
// 		const double by0 = FMath::Min(Q[0].Y, FMath::Min(Q[1].Y, Q[2].Y));
// 		const double by1 = FMath::Max(Q[0].Y, FMath::Max(Q[1].Y, Q[2].Y));
// 		const int32 c0 = FMath::Clamp((int32)FMath::FloorToInt(bx0 / Cell), 0, NU - 1);
// 		const int32 c1 = FMath::Clamp((int32)FMath::FloorToInt(bx1 / Cell), 0, NU - 1);
// 		const int32 r0 = FMath::Clamp((int32)FMath::FloorToInt(by0 / Cell), 0, NV - 1);
// 		const int32 r1 = FMath::Clamp((int32)FMath::FloorToInt(by1 / Cell), 0, NV - 1);
// 		for (int32 r = r0; r <= r1; ++r)
// 		{
// 			for (int32 c = c0; c <= c1; ++c)
// 			{
// 				FVec2 Ctr;
// 				Ctr.X = (c + 0.5) * Cell;
// 				Ctr.Y = (r + 0.5) * Cell;
// 				if (PointInTri(Ctr, Q[0], Q[1], Q[2])) { Grid[r * NU + c] = 1; }
// 			}
// 		}
// 		// tiny triangles that miss every cell centre still mark the cell of their centroid
// 		FVec2 Cen;
// 		Cen.X = (Q[0].X + Q[1].X + Q[2].X) / 3.0;
// 		Cen.Y = (Q[0].Y + Q[1].Y + Q[2].Y) / 3.0;
// 		const int32 cc = FMath::Clamp((int32)FMath::FloorToInt(Cen.X / Cell), 0, NU - 1);
// 		const int32 cr = FMath::Clamp((int32)FMath::FloorToInt(Cen.Y / Cell), 0, NV - 1);
// 		Grid[cr * NU + cc] = 1;
// 	}
//
// 	int32 Filled = 0;
// 	for (int32 i = 0; i < Grid.Num(); ++i) { Filled += Grid[i] ? 1 : 0; }
// 	const double Fill = (double)Filled / (double)(NU * NV);
//
// 	if (Fill >= P.SingleBoxFillRatio)
// 	{
// 		Emit(MinU, MaxU, MinV, MaxV);
// 		return;
// 	}
//
// 	// greedy decomposition into the biggest filled rectangles (keeps openings like doors free)
// 	for (int32 n = 0; n < P.MaxBoxesPerPlane; ++n)
// 	{
// 		const FCellRect R = LargestRect(Grid, NU, NV);
// 		if (R.Area <= 0) { break; }
// 		const double u0 = MinU + R.C0 * Cell;
// 		const double u1 = FMath::Min(MinU + (R.C1 + 1) * Cell, MaxU);
// 		const double v0 = MinV + R.R0 * Cell;
// 		const double v1 = FMath::Min(MinV + (R.R1 + 1) * Cell, MaxV);
// 		for (int32 r = R.R0; r <= R.R1; ++r)
// 		{
// 			for (int32 c = R.C0; c <= R.C1; ++c) { Grid[r * NU + c] = 0; }
// 		}
// 		if ((u1 - u0) * (v1 - v0) < P.MinPlaneArea * 0.25) { break; }
// 		Emit(u0, u1, v0, v1);
// 	}
// }
//
// namespace
// {
// 	struct FPiece
// 	{
// 		TArray<int32> V;   // welded vertex ids, counter-clockwise in the plane frame
// 		bool bAlive = true;
// 	};
//
// 	struct FShapeOut
// 	{
// 		bool bRect = true;
// 		FPlaneRect Rect;
// 		FPlanePoly Poly;
// 		double Area = 0.0;
// 	};
//
// 	double PolyArea2(const TArray<FVec2>& H)
// 	{
// 		double A = 0.0;
// 		for (int32 i = 0; i < H.Num(); ++i)
// 		{
// 			const FVec2& a = H[i];
// 			const FVec2& b = H[(i + 1) % H.Num()];
// 			A += a.X * b.Y - b.X * a.Y;
// 		}
// 		return 0.5 * A;
// 	}
//
// 	// left turn or (nearly) straight at B when going A -> B -> C
// 	bool ConvexAt(const FVec2& A, const FVec2& B, const FVec2& C)
// 	{
// 		const double L1 = FMath::Sqrt((B.X - A.X) * (B.X - A.X) + (B.Y - A.Y) * (B.Y - A.Y));
// 		const double L2 = FMath::Sqrt((C.X - B.X) * (C.X - B.X) + (C.Y - B.Y) * (C.Y - B.Y));
// 		return Cross2(A, B, C) >= -0.01 * L1 * L2;
// 	}
//
// 	// Drop the corner whose removal loses the least area; a convex polygon stays convex.
// 	void SimplifyConvex(TArray<FVec2>& H, int32 MaxVerts)
// 	{
// 		const int32 Limit = FMath::Max(3, MaxVerts);
// 		while (H.Num() > Limit)
// 		{
// 			int32 Best = 0;
// 			double BestA = 1e300;
// 			for (int32 i = 0; i < H.Num(); ++i)
// 			{
// 				const double Tri = FMath::Abs(Cross2(H[(i + H.Num() - 1) % H.Num()], H[i], H[(i + 1) % H.Num()]));
// 				if (Tri < BestA) { BestA = Tri; Best = i; }
// 			}
// 			H.RemoveAt(Best);
// 		}
// 	}
//
// 	void RemoveCollinear(TArray<FVec2>& H)
// 	{
// 		bool bChanged = true;
// 		while (bChanged && H.Num() > 3)
// 		{
// 			bChanged = false;
// 			for (int32 i = 0; i < H.Num() && H.Num() > 3; ++i)
// 			{
// 				const FVec2& a = H[(i + H.Num() - 1) % H.Num()];
// 				const FVec2& b = H[i];
// 				const FVec2& c = H[(i + 1) % H.Num()];
// 				const double L1 = FMath::Sqrt((b.X - a.X) * (b.X - a.X) + (b.Y - a.Y) * (b.Y - a.Y));
// 				const double L2 = FMath::Sqrt((c.X - b.X) * (c.X - b.X) + (c.Y - b.Y) * (c.Y - b.Y));
// 				if (FMath::Abs(Cross2(a, b, c)) <= 1e-3 * L1 * L2 || L1 < 1e-9 || L2 < 1e-9)
// 				{
// 					H.RemoveAt(i);
// 					bChanged = true;
// 					break;
// 				}
// 			}
// 		}
// 	}
//
// 	uint64 EdgeKey64(int32 A, int32 B) { return ((uint64)(uint32)A << 32) | (uint64)(uint32)B; }
//
// 	// Merge convex polygons PA (edge a->b at index i) and PB (edge b->a at index j) if the union stays convex.
// 	bool TryMerge(const TArray<int32>& PA, int32 i, const TArray<int32>& PB, int32 j, const TMap<int32, FVec2>& P2, TArray<int32>& Out)
// 	{
// 		const int32 nA = PA.Num();
// 		const int32 nB = PB.Num();
// 		Out.Reset();
// 		for (int32 k = 1; k <= nA; ++k) { Out.Add(PA[(i + k) % nA]); }
// 		for (int32 k = 2; k <= nB - 1; ++k) { Out.Add(PB[(j + k) % nB]); }
// 		TSet<int32> Uniq;
// 		for (const int32 V : Out) { bool bAlready = false; Uniq.Add(V, &bAlready); if (bAlready) { return false; } }
//
// 		const int32 a = PA[i];
// 		const int32 b = PA[(i + 1) % nA];
// 		const FVec2& Pa = P2.FindChecked(a);
// 		const FVec2& Pb = P2.FindChecked(b);
// 		if (!ConvexAt(P2.FindChecked(PA[(i + nA - 1) % nA]), Pa, P2.FindChecked(PB[(j + 2) % nB]))) { return false; }
// 		if (!ConvexAt(P2.FindChecked(PB[(j + nB - 1) % nB]), Pb, P2.FindChecked(PA[(i + 2) % nA]))) { return false; }
// 		return true;
// 	}
// }
//
// namespace
// {
// 	// Sutherland-Hodgman against one half-plane (keeps the side where dot(p - Pt, N) >= 0 when bKeepPositive)
// 	void ClipHalf(const TArray<FVec2>& In, const FVec2& Pt, const FVec2& N, bool bKeepPositive, TArray<FVec2>& Out)
// 	{
// 		Out.Reset();
// 		auto Dist = [&](const FVec2& Q) { const double d = (Q.X - Pt.X) * N.X + (Q.Y - Pt.Y) * N.Y; return bKeepPositive ? d : -d; };
// 		for (int32 i = 0; i < In.Num(); ++i)
// 		{
// 			const FVec2& A = In[i];
// 			const FVec2& B = In[(i + 1) % In.Num()];
// 			const double da = Dist(A), db = Dist(B);
// 			if (da >= 0.0) { Out.Add(A); }
// 			if ((da >= 0.0) != (db >= 0.0))
// 			{
// 				const double t = da / (da - db);
// 				FVec2 X;
// 				X.X = A.X + (B.X - A.X) * t;
// 				X.Y = A.Y + (B.Y - A.Y) * t;
// 				Out.Add(X);
// 			}
// 		}
// 	}
//
// 	// Split a convex polygon until its oriented extent is <= MaxSize everywhere.
// 	void SplitConvex(const TArray<FVec2>& Poly, double MaxSize, int32 Depth, TArray<TArray<FVec2>>& Out)
// 	{
// 		if (Poly.Num() < 3) { return; }
// 		TArray<FVec2> Tmp = Poly, Hull;
// 		ConvexHull(Tmp, Hull);
// 		FVec2 Dir;
// 		if (Depth >= 6 || Hull.Num() < 3 || !MinAreaRect(Hull, Dir)) { Out.Add(Poly); return; }
// 		double MinA = 1e300, MaxA = -1e300, MinB = 1e300, MaxB = -1e300;
// 		for (const FVec2& Q : Poly)
// 		{
// 			const double a = Q.X * Dir.X + Q.Y * Dir.Y;
// 			const double b = -Q.X * Dir.Y + Q.Y * Dir.X;
// 			MinA = FMath::Min(MinA, a); MaxA = FMath::Max(MaxA, a);
// 			MinB = FMath::Min(MinB, b); MaxB = FMath::Max(MaxB, b);
// 		}
// 		const double LenA = MaxA - MinA, LenB = MaxB - MinB;
// 		if (LenA <= MaxSize && LenB <= MaxSize) { Out.Add(Poly); return; }
// 		FVec2 N, Pt;
// 		if (LenA >= LenB)
// 		{
// 			N.X = Dir.X; N.Y = Dir.Y;
// 			const double M = 0.5 * (MinA + MaxA);
// 			Pt.X = Dir.X * M; Pt.Y = Dir.Y * M;
// 		}
// 		else
// 		{
// 			N.X = -Dir.Y; N.Y = Dir.X;
// 			const double M = 0.5 * (MinB + MaxB);
// 			Pt.X = -Dir.Y * M; Pt.Y = Dir.X * M;
// 		}
// 		TArray<FVec2> L, R;
// 		ClipHalf(Poly, Pt, N, true, L);
// 		ClipHalf(Poly, Pt, N, false, R);
// 		SplitConvex(L, MaxSize, Depth + 1, Out);
// 		SplitConvex(R, MaxSize, Depth + 1, Out);
// 	}
//
// 	void SplitRect(const FPlaneRect& R, double MaxSize, TArray<FPlaneRect>& Out)
// 	{
// 		const int32 NU = FMath::Clamp((int32)FMath::CeilToInt(2.0 * R.HalfU / MaxSize), 1, 16);
// 		const int32 NV = FMath::Clamp((int32)FMath::CeilToInt(2.0 * R.HalfV / MaxSize), 1, 16);
// 		for (int32 j = 0; j < NV; ++j)
// 		{
// 			for (int32 i = 0; i < NU; ++i)
// 			{
// 				FPlaneRect Sub = R;
// 				Sub.HalfU = R.HalfU / NU;
// 				Sub.HalfV = R.HalfV / NV;
// 				Sub.Center = R.Center + R.AxisU * (-R.HalfU + (2.0 * i + 1.0) * Sub.HalfU) + R.AxisV * (-R.HalfV + (2.0 * j + 1.0) * Sub.HalfV);
// 				Out.Add(Sub);
// 			}
// 		}
// 	}
// }
//
// void BuildShapes(const FPlaneSet& S, int32 ClusterIndex, const FParams& P,
// 	TArray<FPlaneRect>& OutRects, TArray<FPlanePoly>& OutPolys)
// {
// 	if (ClusterIndex < 0 || ClusterIndex >= S.Clusters.Num()) { return; }
// 	const FCluster& C = S.Clusters[ClusterIndex];
//
// 	auto EmitRects = [&](const TArray<FPlaneRect>& In)
// 	{
// 		for (const FPlaneRect& R : In)
// 		{
// 			if (P.MaxShapeSize > 1.0) { SplitRect(R, P.MaxShapeSize, OutRects); } else { OutRects.Add(R); }
// 		}
// 	};
//
// 	if (P.ShapeMode == EShapeMode::Boxes || C.Triangles.Num() > 6000)
// 	{
// 		TArray<FPlaneRect> A;
// 		BuildRects(S, ClusterIndex, P, A);
// 		EmitRects(A);
// 		return;
// 	}
//
// 	// convex pieces of the plane's own triangles (Hertel-Mehlhorn)
// 	const FVector U0 = PerpTo(C.Normal);
// 	const FVector V0 = Cross(C.Normal, U0);
// 	TMap<int32, FVec2> P2;
// 	TArray<FPiece> Pieces;
// 	for (const int32 T : C.Triangles)
// 	{
// 		int32 Id[3];
// 		for (int32 k = 0; k < 3; ++k)
// 		{
// 			Id[k] = S.Indices[T * 3 + k];
// 			if (!P2.Contains(Id[k]))
// 			{
// 				FVec2 Q;
// 				Q.X = Dot(S.Positions[Id[k]], U0);
// 				Q.Y = Dot(S.Positions[Id[k]], V0);
// 				P2.Add(Id[k], Q);
// 			}
// 		}
// 		const double Cr = Cross2(P2.FindChecked(Id[0]), P2.FindChecked(Id[1]), P2.FindChecked(Id[2]));
// 		if (FMath::Abs(Cr) < 1e-9) { continue; }
// 		if (Cr < 0.0) { Swap(Id[1], Id[2]); }
// 		FPiece Pc;
// 		Pc.V.Add(Id[0]);
// 		Pc.V.Add(Id[1]);
// 		Pc.V.Add(Id[2]);
// 		Pieces.Add(MoveTemp(Pc));
// 	}
//
// 	for (int32 Pass = 0; Pass < 64; ++Pass)
// 	{
// 		TMap<uint64, TPair<int32, int32>> Edges; // directed edge -> (piece, index)
// 		for (int32 p = 0; p < Pieces.Num(); ++p)
// 		{
// 			if (!Pieces[p].bAlive) { continue; }
// 			const TArray<int32>& V = Pieces[p].V;
// 			for (int32 i = 0; i < V.Num(); ++i) { Edges.Add(EdgeKey64(V[i], V[(i + 1) % V.Num()]), TPair<int32, int32>(p, i)); }
// 		}
// 		TArray<uint8> Touched;
// 		Touched.SetNumZeroed(Pieces.Num());
// 		bool bChanged = false;
// 		for (int32 p = 0; p < Pieces.Num(); ++p)
// 		{
// 			if (!Pieces[p].bAlive || Touched[p]) { continue; }
// 			const int32 nV = Pieces[p].V.Num();
// 			for (int32 i = 0; i < nV; ++i)
// 			{
// 				const TPair<int32, int32>* Opp = Edges.Find(EdgeKey64(Pieces[p].V[(i + 1) % nV], Pieces[p].V[i]));
// 				if (!Opp) { continue; }
// 				const int32 q = Opp->Key;
// 				if (q == p || !Pieces[q].bAlive || Touched[q]) { continue; }
// 				TArray<int32> Merged;
// 				if (TryMerge(Pieces[p].V, i, Pieces[q].V, Opp->Value, P2, Merged))
// 				{
// 					Pieces[p].V = MoveTemp(Merged);
// 					Pieces[q].bAlive = false;
// 					Touched[p] = 1;
// 					Touched[q] = 1;
// 					bChanged = true;
// 					break;
// 				}
// 			}
// 		}
// 		if (!bChanged) { break; }
// 	}
//
// 	const bool bTriangles = P.ShapeMode == EShapeMode::Triangles;
// 	TArray<FShapeOut> Shapes;
//
// 	auto AddPoly = [&](const TArray<FVec2>& Poly)
// 	{
// 		const double Area = PolyArea2(Poly);
// 		if (Area < P.MinPlaneArea * 0.25) { return; }
// 		FShapeOut Out;
// 		Out.bRect = false;
// 		Out.Area = Area;
// 		Out.Poly.Normal = C.Normal;
// 		Out.Poly.ClusterIndex = ClusterIndex;
// 		for (const FVec2& Q : Poly) { Out.Poly.Verts.Add(C.Normal * C.PlaneOffset + U0 * Q.X + V0 * Q.Y); }
// 		Shapes.Add(MoveTemp(Out));
// 	};
//
// 	for (const FPiece& Pc : Pieces)
// 	{
// 		if (!Pc.bAlive) { continue; }
// 		TArray<FVec2> Poly;
// 		for (const int32 V : Pc.V) { Poly.Add(P2.FindChecked(V)); }
// 		RemoveCollinear(Poly);
// 		if (Poly.Num() < 3) { continue; }
// 		const double Area = PolyArea2(Poly);
// 		if (Area < P.MinPlaneArea * 0.25) { continue; }
//
// 		TArray<FVector> Pts3;
// 		for (const FVec2& Q : Poly) { Pts3.Add(C.Normal * C.PlaneOffset + U0 * Q.X + V0 * Q.Y); }
// 		FVector U, V;
// 		double MinU, MaxU, MinV, MaxV;
// 		const bool bFit = FitRectInPlane(Pts3, C.Normal, U, V, MinU, MaxU, MinV, MaxV);
// 		const double W = MaxU - MinU, Hh = MaxV - MinV;
//
// 		if (bFit && Area / (W * Hh) >= 0.95 && (P.ShapeMode == EShapeMode::Convex || P.bMergeTrianglesToBoxes))
// 		{
// 			if (FMath::Min(W, Hh) < P.MinRectSize) { continue; }
// 			FShapeOut Out;
// 			Out.bRect = true;
// 			Out.Area = Area;
// 			Out.Rect.AxisU = U;
// 			Out.Rect.AxisV = V;
// 			Out.Rect.Normal = C.Normal;
// 			Out.Rect.HalfU = 0.5 * W;
// 			Out.Rect.HalfV = 0.5 * Hh;
// 			Out.Rect.Center = C.Normal * C.PlaneOffset + U * (0.5 * (MinU + MaxU)) + V * (0.5 * (MinV + MaxV));
// 			Out.Rect.ClusterIndex = ClusterIndex;
// 			Shapes.Add(MoveTemp(Out));
// 			continue;
// 		}
//
// 		SimplifyConvex(Poly, P.MaxHullVertices);
// 		if (bTriangles)
// 		{
// 			for (int32 i = 1; i + 1 < Poly.Num(); ++i)
// 			{
// 				TArray<FVec2> Tri;
// 				Tri.Add(Poly[0]); Tri.Add(Poly[i]); Tri.Add(Poly[i + 1]);
// 				AddPoly(Tri);
// 			}
// 		}
// 		else
// 		{
// 			AddPoly(Poly);
// 		}
// 	}
//
// 	Shapes.Sort([](const FShapeOut& A, const FShapeOut& B) { return A.Area > B.Area; });
// 	const int32 Cap = FMath::Max(1, P.MaxShapesPerPlane);
// 	if (Shapes.Num() > Cap) { Shapes.SetNum(Cap); }
//
// 	for (FShapeOut& Sh : Shapes)
// 	{
// 		if (Sh.bRect)
// 		{
// 			TArray<FPlaneRect> One;
// 			One.Add(Sh.Rect);
// 			EmitRects(One);
// 			continue;
// 		}
// 		if (P.MaxShapeSize > 1.0)
// 		{
// 			TArray<FVec2> Poly2;
// 			for (const FVector& Vtx : Sh.Poly.Verts) { FVec2 Q; Q.X = Dot(Vtx, U0); Q.Y = Dot(Vtx, V0); Poly2.Add(Q); }
// 			TArray<TArray<FVec2>> Parts;
// 			SplitConvex(Poly2, P.MaxShapeSize, 0, Parts);
// 			for (const TArray<FVec2>& Part : Parts)
// 			{
// 				if (PolyArea2(Part) < P.MinPlaneArea * 0.05) { continue; }
// 				FPlanePoly Pp;
// 				Pp.Normal = C.Normal;
// 				Pp.ClusterIndex = ClusterIndex;
// 				for (const FVec2& Q : Part) { Pp.Verts.Add(C.Normal * C.PlaneOffset + U0 * Q.X + V0 * Q.Y); }
// 				OutPolys.Add(MoveTemp(Pp));
// 			}
// 		}
// 		else
// 		{
// 			OutPolys.Add(MoveTemp(Sh.Poly));
// 		}
// 	}
// }
//
// FConvexPrism PolyToPrism(const FPlanePoly& Poly, double Thickness, EThicknessMode Mode)
// {
// 	const double T = FMath::Max(Thickness, 0.1);
// 	double Lo = 0.0, Hi = 0.0; // offsets along the normal
// 	switch (Mode)
// 	{
// 	case EThicknessMode::Behind:  Lo = -T; Hi = 0.0; break;
// 	case EThicknessMode::InFront: Lo = 0.0; Hi = T; break;
// 	default:                      Lo = -0.5 * T; Hi = 0.5 * T; break;
// 	}
// 	FConvexPrism Out;
// 	for (const FVector& Vtx : Poly.Verts) { Out.Verts.Add(Vtx + Poly.Normal * Lo); }
// 	for (const FVector& Vtx : Poly.Verts) { Out.Verts.Add(Vtx + Poly.Normal * Hi); }
// 	return Out;
// }
//
// int32 FindClusterNearPoint(const FPlaneSet& S, const FVector& Pt, double MaxDistance)
// {
// 	double Best = MaxDistance;
// 	int32 BestCluster = -1;
// 	const int32 NumTris = S.TriCluster.Num();
// 	for (int32 t = 0; t < NumTris; ++t)
// 	{
// 		if (S.TriCluster[t] < 0) { continue; }
// 		const FVector Cp = ClosestPtTri(Pt, S.Positions[S.Indices[t * 3]], S.Positions[S.Indices[t * 3 + 1]], S.Positions[S.Indices[t * 3 + 2]]);
// 		const double D = (Cp - Pt).Size();
// 		if (D <= Best)
// 		{
// 			Best = D;
// 			BestCluster = S.TriCluster[t];
// 		}
// 	}
// 	return BestCluster;
// }
//
// bool FitRectToPoints(const TArray<FVector>& Points, FPlaneRect& Out)
// {
// 	const int32 n = Points.Num();
// 	if (n < 3) { return false; }
//
// 	// normal from the largest triangle spanned by the points
// 	double BestArea = 0.0;
// 	FVector N(0, 0, 1);
// 	for (int32 i = 0; i < n; ++i)
// 	{
// 		for (int32 j = i + 1; j < n; ++j)
// 		{
// 			for (int32 k = j + 1; k < n; ++k)
// 			{
// 				const FVector Cr = Cross(Points[j] - Points[i], Points[k] - Points[i]);
// 				const double A = Cr.Size();
// 				if (A > BestArea) { BestArea = A; N = Cr / A; }
// 			}
// 		}
// 	}
// 	if (BestArea < 1e-6) { return false; }
//
// 	double Offset = 0.0;
// 	for (int32 i = 0; i < n; ++i) { Offset += Dot(N, Points[i]); }
// 	Offset /= (double)n;
//
// 	FVector U, V;
// 	double MinU, MaxU, MinV, MaxV;
// 	if (!FitRectInPlane(Points, N, U, V, MinU, MaxU, MinV, MaxV)) { return false; }
//
// 	Out.AxisU = U;
// 	Out.AxisV = V;
// 	Out.Normal = N;
// 	Out.HalfU = 0.5 * (MaxU - MinU);
// 	Out.HalfV = 0.5 * (MaxV - MinV);
// 	Out.Center = N * Offset + U * (0.5 * (MinU + MaxU)) + V * (0.5 * (MinV + MaxV));
// 	Out.ClusterIndex = -1;
// 	return true;
// }
//
// void FlipRect(FPlaneRect& R)
// {
// 	R.Normal = R.Normal * -1.0;
// 	R.AxisV = R.AxisV * -1.0;
// }
//
// FBoxResult RectToBox(const FPlaneRect& R, double Thickness, EThicknessMode Mode)
// {
// 	const double T = FMath::Max(Thickness, 0.1);
// 	FBoxResult B;
// 	B.AxisX = R.AxisU;
// 	B.AxisY = R.AxisV;
// 	B.AxisZ = R.Normal;
// 	B.HalfExtents = FVector(FMath::Max(R.HalfU, 0.05), FMath::Max(R.HalfV, 0.05), 0.5 * T);
// 	switch (Mode)
// 	{
// 	case EThicknessMode::Behind:   B.Center = R.Center - R.Normal * (0.5 * T); break;
// 	case EThicknessMode::InFront:  B.Center = R.Center + R.Normal * (0.5 * T); break;
// 	default:                       B.Center = R.Center; break;
// 	}
// 	return B;
// }
//
// bool RayTriangle(const FVector& O, const FVector& D, const FVector& A, const FVector& B, const FVector& C, double& OutT)
// {
// 	const FVector E1 = B - A;
// 	const FVector E2 = C - A;
// 	const FVector Pv = Cross(D, E2);
// 	const double Det = Dot(E1, Pv);
// 	if (FMath::Abs(Det) < 1e-12) { return false; }
// 	const double Inv = 1.0 / Det;
// 	const FVector Tv = O - A;
// 	const double U = Dot(Tv, Pv) * Inv;
// 	if (U < 0.0 || U > 1.0) { return false; }
// 	const FVector Qv = Cross(Tv, E1);
// 	const double V = Dot(D, Qv) * Inv;
// 	if (V < 0.0 || U + V > 1.0) { return false; }
// 	const double T = Dot(E2, Qv) * Inv;
// 	if (T <= 1e-9) { return false; }
// 	OutT = T;
// 	return true;
// }
//
// int32 PickVertexNearRay(const TArray<FVector>& Verts, const FVector& O, const FVector& D, double TolAngle)
// {
// 	int32 Best = -1;
// 	double BestT = 1e300;
// 	for (int32 i = 0; i < Verts.Num(); ++i)
// 	{
// 		const FVector V = Verts[i] - O;
// 		const double T = Dot(V, D);
// 		if (T <= 1e-6) { continue; }
// 		const double Perp = (V - D * T).Size();
// 		if (Perp / T <= TolAngle && T < BestT)
// 		{
// 			BestT = T;
// 			Best = i;
// 		}
// 	}
// 	return Best;
// }
//
// int32 PickTriangle(const FPlaneSet& S, const FVector& O, const FVector& D, double& OutT)
// {
// 	int32 Best = -1;
// 	double BestT = 1e300;
// 	const int32 NumTris = S.TriArea.Num();
// 	for (int32 t = 0; t < NumTris; ++t)
// 	{
// 		if (S.TriArea[t] <= 0.0) { continue; }
// 		double T;
// 		if (RayTriangle(O, D, S.Positions[S.Indices[t * 3]], S.Positions[S.Indices[t * 3 + 1]], S.Positions[S.Indices[t * 3 + 2]], T) && T < BestT)
// 		{
// 			BestT = T;
// 			Best = t;
// 		}
// 	}
// 	OutT = BestT;
// 	return Best;
// }
//
// double PlaneCoverage(const FPlaneSet& S, int32 ClusterIndex, const TArray<FVector>& OtherPos, const TArray<int32>& OtherIdx,
// 	double Tolerance, double AngleToleranceDeg, int32 MaxSamples)
// {
// 	if (ClusterIndex < 0 || ClusterIndex >= S.Clusters.Num()) { return 0.0; }
// 	const FCluster& C = S.Clusters[ClusterIndex];
// 	const double CosTol = FMath::Cos(FMath::DegreesToRadians(AngleToleranceDeg));
//
// 	struct FTri { FVector A, B, C; };
// 	TArray<FTri> Cands;
// 	const int32 NumTris = OtherIdx.Num() / 3;
// 	for (int32 t = 0; t < NumTris; ++t)
// 	{
// 		const FVector& A = OtherPos[OtherIdx[t * 3]];
// 		const FVector& B = OtherPos[OtherIdx[t * 3 + 1]];
// 		const FVector& Cc = OtherPos[OtherIdx[t * 3 + 2]];
// 		const FVector Cr = Cross(B - A, Cc - A);
// 		const double Len = Cr.Size();
// 		if (Len < 1e-6) { continue; }
// 		if (Dot(Cr / Len, C.Normal) < CosTol) { continue; }
// 		const FVector Cen = (A + B + Cc) / 3.0;
// 		if (FMath::Abs(Dot(C.Normal, Cen) - C.PlaneOffset) > Tolerance + 1e-3) { continue; }
// 		FTri T;
// 		T.A = A; T.B = B; T.C = Cc;
// 		Cands.Add(T);
// 	}
//
// 	const int32 N = C.Triangles.Num();
// 	if (N == 0) { return 0.0; }
// 	const int32 Samples = FMath::Min(N, FMath::Max(MaxSamples, 1));
// 	int32 Hits = 0;
// 	for (int32 s = 0; s < Samples; ++s)
// 	{
// 		const int32 T = C.Triangles[(int32)((int64)s * N / Samples)];
// 		const FVector P = (S.Positions[S.Indices[T * 3]] + S.Positions[S.Indices[T * 3 + 1]] + S.Positions[S.Indices[T * 3 + 2]]) / 3.0;
// 		for (int32 k = 0; k < Cands.Num(); ++k)
// 		{
// 			if ((ClosestPtTri(P, Cands[k].A, Cands[k].B, Cands[k].C) - P).Size() <= Tolerance)
// 			{
// 				++Hits;
// 				break;
// 			}
// 		}
// 	}
// 	return (double)Hits / (double)Samples;
// }
// }
