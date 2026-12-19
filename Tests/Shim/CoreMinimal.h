// Tiny stand-in for UE's CoreMinimal.h, ONLY for compiling the pure-geometry core outside the engine.
// Deliberately strict about template argument types, like the real FMath.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

typedef int32_t int32;
typedef int64_t int64;
typedef uint8_t uint8;
typedef uint32_t uint32;

template <class T> T&& MoveTemp(T& V) { return std::move(V); }

template <class T>
struct TArray : std::vector<T>
{
	using std::vector<T>::vector;
	int32 Num() const { return (int32)this->size(); }
	int32 Add(const T& V) { this->push_back(V); return Num() - 1; }
	int32 Add(T&& V) { this->push_back(std::move(V)); return Num() - 1; }
	void Reserve(int32 N) { this->reserve(N); }
	void SetNum(int32 N) { this->resize(N); }
	void SetNumZeroed(int32 N) { this->assign(N, T()); }
	void Reset() { this->clear(); }
	void Init(const T& V, int32 N) { this->assign(N, V); }
	template <class P> void Sort(P Pred) { std::sort(this->begin(), this->end(), Pred); }
};

struct FVector
{
	double X, Y, Z;
	FVector() : X(0), Y(0), Z(0) {}
	FVector(double x, double y, double z) : X(x), Y(y), Z(z) {}
	FVector operator+(const FVector& O) const { return FVector(X + O.X, Y + O.Y, Z + O.Z); }
	FVector operator-(const FVector& O) const { return FVector(X - O.X, Y - O.Y, Z - O.Z); }
	FVector operator*(double S) const { return FVector(X * S, Y * S, Z * S); }
	FVector operator/(double S) const { return FVector(X / S, Y / S, Z / S); }
	FVector& operator+=(const FVector& O) { X += O.X; Y += O.Y; Z += O.Z; return *this; }
	double Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	double SizeSquared() const { return X * X + Y * Y + Z * Z; }
	FVector GetSafeNormal() const { const double L = Size(); return L > 1e-8 ? *this / L : FVector(0, 0, 0); }
	static double DotProduct(const FVector& A, const FVector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	static FVector CrossProduct(const FVector& A, const FVector& B)
	{
		return FVector(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X);
	}
};

struct FMath
{
	template <class T> static T Abs(const T V) { return V < 0 ? -V : V; }
	template <class T> static T Min(const T A, const T B) { return A < B ? A : B; }
	template <class T> static T Max(const T A, const T B) { return A > B ? A : B; }
	template <class T> static T Clamp(const T X, const T Lo, const T Hi) { return X < Lo ? Lo : (X < Hi ? X : Hi); }
	static double Sqrt(double V) { return std::sqrt(V); }
	static double Cos(double V) { return std::cos(V); }
	static double DegreesToRadians(double D) { return D * 3.14159265358979323846 / 180.0; }
	static double RoundToDouble(double V) { return std::round(V); }
	static int32 CeilToInt(double V) { return (int32)std::ceil(V); }
	static int32 FloorToInt(double V) { return (int32)std::floor(V); }
};
