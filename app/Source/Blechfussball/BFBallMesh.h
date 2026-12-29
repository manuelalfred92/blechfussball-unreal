#pragma once
#include "CoreMinimal.h"

// Blechball: abgestumpftes Ikosaeder (12 Fuenfecke, 20 Sechsecke) auf der
// Kugel mit Radius 100, reine Geometrie ohne Fremddaten. Die Felder sind leicht
// gewoelbt, die Nahtstreifen liegen 1 Einheit tiefer. Drei Sektionen.
namespace BFBallMesh
{
	enum EPart { Silver = 0, Dark = 1, Seam = 2 };

	constexpr float Radius = 100.f;
	constexpr float SeamRadius = 99.0f;
	constexpr double SeamHalfAngle = 0.0085; // rad
	constexpr int32 Steps = 8;

	struct FSection
	{
		TArray<FVector> Verts;
		TArray<int32> Indices;
		TArray<FVector> Normals;
	};

	struct FFace
	{
		FVector Center = FVector::ZeroVector;
		TArray<FVector> Corners; // Einheitsvektoren, im Kreis sortiert
	};

	// Die 32 Flaechen aus den 12 Ikosaeder-Ecken.
	inline TArray<FFace> Faces()
	{
		const double P = (1.0 + FMath::Sqrt(5.0)) / 2.0;
		TArray<FVector> V;
		for (double A : { -1.0, 1.0 })
		{
			for (double B : { -P, P })
			{
				V.Add(FVector(0.0, A, B)); V.Add(FVector(A, B, 0.0)); V.Add(FVector(B, 0.0, A));
			}
		}
		auto Near = [&V](int32 i, int32 j) { return FMath::Abs(FVector::Dist(V[i], V[j]) - 2.0) < 0.01; };
		auto Sorted = [](TArray<FVector> Points)
		{
			FFace F;
			for (const FVector& Q : Points) F.Center += Q;
			F.Center.Normalize();
			const FVector X = (Points[0] - F.Center * FVector::DotProduct(Points[0], F.Center)).GetSafeNormal();
			const FVector Y = FVector::CrossProduct(F.Center, X);
			Points.Sort([&](const FVector& L, const FVector& R)
			{
				return FMath::Atan2(FVector::DotProduct(L, Y), FVector::DotProduct(L, X)) < FMath::Atan2(FVector::DotProduct(R, Y), FVector::DotProduct(R, X));
			});
			F.Corners = Points;
			return F;
		};
		auto Third = [&V](int32 From, int32 To) { return (V[From] + (V[To] - V[From]) / 3.0).GetSafeNormal(); };
		TArray<FFace> Out;
		for (int32 i = 0; i < V.Num(); ++i) // Fuenfecke
		{
			TArray<FVector> Points;
			for (int32 j = 0; j < V.Num(); ++j) if (Near(i, j)) Points.Add(Third(i, j));
			Out.Add(Sorted(Points));
		}
		for (int32 i = 0; i < V.Num(); ++i) // Sechsecke
		{
			for (int32 j = i + 1; j < V.Num(); ++j)
			{
				for (int32 k = j + 1; k < V.Num(); ++k)
				{
					if (!Near(i, j) || !Near(j, k) || !Near(i, k)) continue;
					Out.Add(Sorted({ Third(i, j), Third(j, i), Third(j, k), Third(k, j), Third(k, i), Third(i, k) }));
				}
			}
		}
		return Out;
	}

	inline FSection Build(EPart Part)
	{
		FSection S;
		auto Add = [&S](const FVector& Dir, float R)
		{
			S.Normals.Add(Dir);
			return S.Verts.Add(Dir * R);
		};
		// Unreal: sichtbare Seite, wenn (C-A) x (B-A) nach aussen zeigt.
		auto Tri = [&S](int32 A, int32 B, int32 C)
		{
			const FVector N = FVector::CrossProduct(S.Verts[C] - S.Verts[A], S.Verts[B] - S.Verts[A]);
			if (FVector::DotProduct(N, S.Verts[A]) < 0.0) Swap(B, C);
			S.Indices.Add(A); S.Indices.Add(B); S.Indices.Add(C);
		};
		for (const FFace& F : Faces())
		{
			const int32 N = F.Corners.Num();
			const bool bPentagon = N == 5;
			if (Part != Seam && bPentagon != (Part == Dark)) continue;
			const FVector EdgeMid = (F.Corners[0] + F.Corners[1]).GetSafeNormal();
			const double InRadius = FMath::Acos(FMath::Clamp(FVector::DotProduct(F.Center, EdgeMid), -1.0, 1.0));
			const double Inset = SeamHalfAngle / InRadius;
			for (int32 e = 0; e < N; ++e)
			{
				const FVector A = F.Corners[e], B = F.Corners[(e + 1) % N];
				const FVector IA = FMath::Lerp(A, F.Center, Inset).GetSafeNormal(), IB = FMath::Lerp(B, F.Center, Inset).GetSafeNormal();
				if (Part == Seam)
				{
					for (int32 s = 0; s < Steps; ++s)
					{
						const double U = (double)s / Steps, W = (double)(s + 1) / Steps;
						const int32 O0 = Add(FMath::Lerp(A, B, U).GetSafeNormal(), SeamRadius), O1 = Add(FMath::Lerp(A, B, W).GetSafeNormal(), SeamRadius);
						const int32 I0 = Add(FMath::Lerp(IA, IB, U).GetSafeNormal(), SeamRadius), I1 = Add(FMath::Lerp(IA, IB, W).GetSafeNormal(), SeamRadius);
						Tri(O0, O1, I1); Tri(O0, I1, I0);
					}
					continue;
				}
				// Feld: Dreieck Mitte-IA-IB, fein unterteilt; am Rand abgerundet.
				auto Point = [&](int32 i, int32 j) // i Reihen von der Mitte, j quer
				{
					const double Down = (double)i / Steps;
					const FVector Edge = FMath::Lerp(IA, IB, i > 0 ? (double)j / i : 0.0);
					const float Bevel = FMath::Clamp((float)((1.0 - Down) / 0.16), 0.f, 1.f);
					return Add(FMath::Lerp(F.Center, Edge, Down).GetSafeNormal(), SeamRadius + 0.3f + (Radius - SeamRadius - 0.3f) * Bevel);
				};
				TArray<int32> Prev = { Point(0, 0) };
				for (int32 i = 1; i <= Steps; ++i)
				{
					TArray<int32> Row;
					for (int32 j = 0; j <= i; ++j) Row.Add(Point(i, j));
					for (int32 j = 0; j < i; ++j)
					{
						Tri(Prev[j], Row[j], Row[j + 1]);
						if (j + 1 < i) Tri(Prev[j], Row[j + 1], Prev[j + 1]);
					}
					Prev = Row;
				}
			}
		}
		return S;
	}
}