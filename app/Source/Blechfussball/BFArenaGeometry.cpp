#include "BFArenaGeometry.h"
#include "BFConfig.h"
#include "HAL/PlatformFile.h"

namespace
{
	using namespace BFArenaGeometry;
	using namespace BFConfig;

	// Referenzpunkt "drinnen": Dreiecke werden so gewickelt, dass ihre
	// Normale auf diesen Punkt zeigt (alle Abschnitte einschliesslich
	// Torraeume sind um ihn herum orientiert; fuer die Torseiten ist der
	// Y-Abstand zur Mittelachse entscheidend, fuer Boden/Decke die Hoehe).
	const FVector InteriorRef(0.f, 0.f, 300.f);

	int32 AddVertex(FBFMesh& Mesh, const FVector& P)
	{
		for (int32 i = 0; i < Mesh.Vertices.Num(); ++i)
		{
			if (Mesh.Vertices[i] == P) return i;
		}
		Mesh.Vertices.Add(P);
		return Mesh.Vertices.Num() - 1;
	}

	void AddTri(FBFMesh& Mesh, const FVector& A, const FVector& B, const FVector& C)
	{
		const FVector Normal = (B - A).Cross(C - A);
		if (Normal.SizeSquared() < 1e-6f) return; // degeneriert
		const FVector Centroid = (A + B + C) / 3.f;
		FVector P0 = A, P1 = B, P2 = C;
		if (Normal.Dot(InteriorRef - Centroid) < 0.f) std::swap(P1, P2);
		Mesh.Indices.Add(AddVertex(Mesh, P0));
		Mesh.Indices.Add(AddVertex(Mesh, P1));
		Mesh.Indices.Add(AddVertex(Mesh, P2));
	}

	void AddQuad(FBFMesh& Mesh, const FVector& A, const FVector& B, const FVector& C, const FVector& D)
	{
		AddTri(Mesh, A, B, C);
		AddTri(Mesh, A, C, D);
	}

	// Eine Kante des Grundriss-Achtcks (Wandfuss), gegen den Uhrzeigersinn
	// von oben betrachtet im Uhrzeigersinn umlaufen (A -> B). Out ist die
	// nach aussen zeigende, normierte Kanten-Normale.
	struct FEdge
	{
		FVector2D A;
		FVector2D B;
		FVector2D Out;
	};

	// P14: Ecken = 45-Grad-Ebene |X|+|Y| = CornerSum mit zwei weichen
	// Uebergaengen (Bogenradius CornerJointRadius = 900) tangential an
	// Seitenwand, Eckebene und Stirnwand. Herleitung in der kanonischen
	// Ecke (+,+), X zur Stirnwand, Y zur Seitenwand:
	//   Seitenwand-Ende  Xs = FieldHalfLength - CornerCut - r*(sqrt2 - 1)
	//   Stirnwand-Ende   Yt = FieldHalfWidth  - CornerCut - r*(sqrt2 - 1)
	//   Bogen 1 (Seitenwand -> Eckebene): Mittelpunkt (Xs, FieldHalfWidth-r),
	//           Winkel 90 -> 45 Grad, Out radial am Segmentmittelpunkt.
	//   Bogen 2 (Eckebene -> Stirnwand):  Mittelpunkt (FieldHalfLength-r, Yt),
	//           Winkel 45 -> 0 Grad.
	// Die uebrigen Ecken entstehen durch Spiegeln (SX*X, SY*Y); fuer
	// SX*SY < 0 wird die Laufrichtung umgekehrt, damit der Umlauf um den
	// Grundriss ueberall im Uhrzeigersinn (von +Z) bleibt.
	constexpr float kCornerInvSqrt2 = 0.70710678118654752f;

	void AddCanonicalCornerSegments(TArray<FEdge>& Out)
	{
		const float r = BFConfig::CornerJointRadius;
		const float Xs = BFConfig::SideWallTangentX();
		const float Yt = BFConfig::EndWallTangentY();
		const float Step = (UE_PI * 0.25f) / (float)CornerArcSegments;
		const FVector2D C1(Xs, FieldHalfWidth - r);
		const FVector2D C2(FieldHalfLength - r, Yt);
		// Eckebenen-Endpunkte exakt (liegen auf |X|+|Y| = CornerSum).
		const FVector2D T1(Xs + r * kCornerInvSqrt2, FieldHalfWidth - r + r * kCornerInvSqrt2);
		const FVector2D T2(FieldHalfLength - r + r * kCornerInvSqrt2, Yt + r * kCornerInvSqrt2);
		// Bogen 1: 90 -> 45 Grad.
		FVector2D Prev(Xs, FieldHalfWidth); // exakter Wandpunkt
		for (int32 k = 0; k < CornerArcSegments; ++k)
		{
			const float A0 = UE_HALF_PI - (float)k * Step;
			const float A1 = UE_HALF_PI - (float)(k + 1) * Step;
			const FVector2D Next = (k + 1 == CornerArcSegments)
				? T1
				: FVector2D(C1.X + r * FMath::Cos(A1), C1.Y + r * FMath::Sin(A1));
			const float Am = 0.5f * (A0 + A1);
			Out.Add(FEdge{ Prev, Next, FVector2D(FMath::Cos(Am), FMath::Sin(Am)) });
			Prev = Next;
		}
		// 45-Grad-Ebene T1 -> T2.
		Out.Add(FEdge{ T1, T2, FVector2D(kCornerInvSqrt2, kCornerInvSqrt2) });
		// Bogen 2: 45 -> 0 Grad (UE_PI * 0.25f = 45 Grad).
		Prev = T2;
		for (int32 k = 0; k < CornerArcSegments; ++k)
		{
			const float A0 = UE_PI * 0.25f - (float)k * Step;
			const float A1 = UE_PI * 0.25f - (float)(k + 1) * Step;
			const FVector2D Next = (k + 1 == CornerArcSegments)
				? FVector2D(FieldHalfLength, Yt) // exakter Wandpunkt
				: FVector2D(C2.X + r * FMath::Cos(A1), C2.Y + r * FMath::Sin(A1));
			const float Am = 0.5f * (A0 + A1);
			Out.Add(FEdge{ Prev, Next, FVector2D(FMath::Cos(Am), FMath::Sin(Am)) });
			Prev = Next;
		}
	}

	void AddCornerEdges(TArray<FEdge>& Edges, float SX, float SY)
	{
		TArray<FEdge> Canon;
		AddCanonicalCornerSegments(Canon);
		auto MapPt = [SX, SY](const FVector2D& P) { return FVector2D(SX * P.X, SY * P.Y); };
		auto MapOut = [SX, SY](const FVector2D& N) { return FVector2D(SX * N.X, SY * N.Y); };
		if (SX * SY >= 0.f)
		{
			for (const FEdge& E : Canon)
				Edges.Add(FEdge{ MapPt(E.A), MapPt(E.B), MapOut(E.Out) });
		}
		else
		{
			for (int32 i = Canon.Num() - 1; i >= 0; --i)
			{
				const FEdge& E = Canon[i];
				Edges.Add(FEdge{ MapPt(E.B), MapPt(E.A), MapOut(E.Out) });
			}
		}
	}

	TArray<FEdge> WallEdges()
	{
		// Reihenfolge im Uhrzeigersinn von +Z: +Y-Seite, Ecke ++, +X-Stirnwand,
		// Ecke +-, -Y-Seite, Ecke --, -X-Stirnwand, Ecke -+.
		TArray<FEdge> Edges;
		auto AddStraight = [](TArray<FEdge>& Edges, const FVector2D& A, const FVector2D& B)
		{
			const FVector2D D = (B - A).GetSafeNormal();
			// Uhrzeigersinn: nach aussen zeigende Normale = D um +90 Grad.
			Edges.Add(FEdge{ A, B, FVector2D(-D.Y, D.X) });
		};
		const float Xs = BFConfig::SideWallTangentX();
		const float Yt = BFConfig::EndWallTangentY();
		AddStraight(Edges, FVector2D(-Xs, FieldHalfWidth), FVector2D(Xs, FieldHalfWidth));
		AddCornerEdges(Edges, 1.f, 1.f);
		AddStraight(Edges, FVector2D(FieldHalfLength, Yt), FVector2D(FieldHalfLength, -Yt));
		AddCornerEdges(Edges, 1.f, -1.f);
		AddStraight(Edges, FVector2D(Xs, -FieldHalfWidth), FVector2D(-Xs, -FieldHalfWidth));
		AddCornerEdges(Edges, -1.f, -1.f);
		AddStraight(Edges, FVector2D(-FieldHalfLength, -Yt), FVector2D(-FieldHalfLength, Yt));
		AddCornerEdges(Edges, -1.f, 1.f);
		return Edges;
	}

	bool IsSideEdge(const FEdge& E) { return FMath::Abs(E.A.Y) == FieldHalfWidth && FMath::Abs(E.B.Y) == FieldHalfWidth; }
	bool IsEndEdge(const FEdge& E) { return FMath::Abs(E.A.X) == FieldHalfLength && FMath::Abs(E.B.X) == FieldHalfLength; }
	bool IsCornerEdge(const FEdge& E) { return !IsSideEdge(E) && !IsEndEdge(E); }

	// Torpfosten (29.12.2026): Die Boden-Wand-Rundung laeuft in voller Groesse
	// bis an die Pfostenkante, dreht sich dort um 90 Grad um den Pfosten und
	// geht in die Rundung des Tortunnels ueber (Radius GoalInnerRampRadius).
	// Kein Auslaufen und keine Endkappe: eine durchgehende Flaeche.
	// Punkt der Boden-Wand-Rundung mit variablem Radius (P12j: Tor-Anfasung;
	// Radius = FloorWallRampRadius ergibt exakt FloorRampPoint).
	FVector ScaledFloorRampPoint(const FVector2D& WallPoint, const FVector2D& Out, int32 SegmentIndex, int32 Segments, float Radius)
	{
		if (Radius <= 1e-3f) return FVector(WallPoint.X, WallPoint.Y, 0.f);
		const FVector2D Center = WallPoint - Out * Radius;
		// Endpunkte exakt als Wandpunkt bzw. Rundungszentrum zurueckgeben:
		// Center + Out*Radius rundet bei schrägen Out-Richtungen (Ecken) sonst
		// 1 ULP daneben und erzeugt Export-Dubletten zu den Wandpunkten.
		if (SegmentIndex <= 0) return FVector(Center.X, Center.Y, 0.f);
		if (SegmentIndex >= Segments) return FVector(WallPoint.X, WallPoint.Y, Radius);
		const float Angle = -UE_HALF_PI + (float)SegmentIndex / (float)Segments * (UE_PI / 2.f);
		return FVector(Center.X + Out.X * Radius * FMath::Cos(Angle),
			Center.Y + Out.Y * Radius * FMath::Cos(Angle),
			Radius + Radius * FMath::Sin(Angle));
	}

	// Rundung um die Pfostenkante (WallX, SY*GoalHalfWidth): Station 0 = Rampe
	// der Stirnwand, letzte Station = Rundung des Tortunnels.
	FVector GoalCornerPoint(float WallX, float SY, int32 Station, int32 SegmentIndex)
	{
		const float SX = WallX > 0.f ? 1.f : -1.f;
		FVector2D Out(SX, 0.f);
		if (Station >= GoalCornerStations) Out = FVector2D(0.f, SY);
		else if (Station > 0)
		{
			const float Phi = UE_HALF_PI * (float)Station / (float)GoalCornerStations;
			Out = FVector2D(SX * FMath::Cos(Phi), SY * FMath::Sin(Phi));
		}
		return ScaledFloorRampPoint(FVector2D(WallX, SY * GoalHalfWidth), Out, SegmentIndex, FloorWallRampSegments, GoalCornerRadius(Station));
	}

	// Punkt der Boden-Wand-Rundung fuer eine Wandkante: WallPoint2D ist	// ein Punkt auf der Wand, SegmentIndex in [0, Segments]. Index 0 liegt
	// auf dem Boden (Abstand Radius von der Wand), Index Segments auf der
	// Wand (Hoehe = Radius). Die Rundung ist ein Viertelkreis im
	// Querschnitt, zentriert Radius von der Wand entfernt.
	FVector FloorRampPoint(const FVector2D& WallPoint, const FVector2D& Out, int32 SegmentIndex, int32 Segments)
	{
		return ScaledFloorRampPoint(WallPoint, Out, SegmentIndex, Segments, FloorWallRampRadius);
	}

	// Entsprechend die Wand-Decke-Rundung: Index 0 auf der Wand
	// (Hoehe = Decke - Radius), Index Segments auf der Decke.
	FVector CeilRampPoint(const FVector2D& WallPoint, const FVector2D& Out, int32 SegmentIndex, int32 Segments)
	{
		const float R = WallCeilingRampRadius;
		const FVector2D Center = WallPoint - Out * R;
		// Endpunkte exakt (s. FloorRampPoint): Segment 0 = Wandpunkt an der
		// Decken-Umkehrhoehe, Segment Segments = Rundungszentrum an der Decke.
		if (SegmentIndex <= 0) return FVector(WallPoint.X, WallPoint.Y, FieldHeight - R);
		if (SegmentIndex >= Segments) return FVector(Center.X, Center.Y, FieldHeight);
		const float Angle = (float)SegmentIndex / (float)Segments * (UE_PI / 2.f);
		return FVector(Center.X + Out.X * R * FMath::Cos(Angle),
			Center.Y + Out.Y * R * FMath::Cos(Angle),
			FieldHeight - R + R * FMath::Sin(Angle));
	}

	FVector ArcPoint(const FVector2D& WallPoint, const FVector2D& Out, int32 SegmentIndex, int32 Segments, bool bFloor)
	{
		return bFloor ? FloorRampPoint(WallPoint, Out, SegmentIndex, Segments)
					  : CeilRampPoint(WallPoint, Out, SegmentIndex, Segments);
	}

	// Rampenstreifen zwischen zwei Wandpunkten A2 -> B2 entlang einer
	// Kante (nur die beiden Endpunkte, dazwischen gerade).
	void AddRampStrip(FBFMesh& Mesh, const FVector2D& A2, const FVector2D& B2, const FVector2D& Out, bool bFloor)
	{
		const int32 Segments = bFloor ? FloorWallRampSegments : WallCeilingRampSegments;
		for (int32 j = 0; j < Segments; ++j)
		{
			const FVector A0 = ArcPoint(A2, Out, j, Segments, bFloor);
			const FVector A1 = ArcPoint(A2, Out, j + 1, Segments, bFloor);
			const FVector B0 = ArcPoint(B2, Out, j, Segments, bFloor);
			const FVector B1 = ArcPoint(B2, Out, j + 1, Segments, bFloor);
			AddQuad(Mesh, A0, B0, B1, A1);
		}
	}

	// Eck-Patch zwischen zwei aneinanderstossenden Rampen: verbindet die
	// Rundungsbögen der beiden Kanten, die am gemeinsamen Wandeckpunkt
	// zusammenlaufen. Am Boden/der Decke schliesst die Verbindungskante
	// exakt an die Grundriss-Ecke der Boden-/Deckenflaeche an, am Wandeck
	// laufen beide Bögen in denselben Punkt (letztes Segment wird ein
	// Dreieck statt eines Vierecks).
	void AddRampCornerPatch(FBFMesh& Mesh, const FVector2D& Corner, const FVector2D& OutPrev, const FVector2D& OutNext, bool bFloor)
	{
		const int32 Segments = bFloor ? FloorWallRampSegments : WallCeilingRampSegments;
		for (int32 j = 0; j < Segments - 1; ++j)
		{
			const FVector Prev0 = ArcPoint(Corner, OutPrev, j, Segments, bFloor);
			const FVector Prev1 = ArcPoint(Corner, OutPrev, j + 1, Segments, bFloor);
			const FVector Next0 = ArcPoint(Corner, OutNext, j, Segments, bFloor);
			const FVector Next1 = ArcPoint(Corner, OutNext, j + 1, Segments, bFloor);
			AddQuad(Mesh, Prev0, Prev1, Next1, Next0);
		}
		if (bFloor)
		{
			// Letztes Segment: Prev[Segments] == Next[Segments] == Wandeckpunkt.
			const FVector PrevLast = ArcPoint(Corner, OutPrev, Segments - 1, Segments, bFloor);
			const FVector NextLast = ArcPoint(Corner, OutNext, Segments - 1, Segments, bFloor);
			const FVector WallPoint(Corner.X, Corner.Y, FloorWallRampRadius);
			AddTri(Mesh, PrevLast, WallPoint, NextLast);
		}
		else
		{
			// Letztes Segment an der Decke: Prev[Segments] und Next[Segments]
			// sind die beiden unterschiedlichen Decken-Einschnittspunkte
			// (je Radius von der Wand entfernt) - das Segment ist ein
			// Viereck, dessen obere Kante zur Deckenflaeche passt.
			const FVector PrevLast = ArcPoint(Corner, OutPrev, Segments - 1, Segments, bFloor);
			const FVector NextLast = ArcPoint(Corner, OutNext, Segments - 1, Segments, bFloor);
			const FVector PrevCeil = ArcPoint(Corner, OutPrev, Segments, Segments, bFloor);
			const FVector NextCeil = ArcPoint(Corner, OutNext, Segments, Segments, bFloor);
			AddQuad(Mesh, PrevLast, PrevCeil, NextCeil, NextLast);
		}
	}

	void AddWallQuad(FBFMesh& Mesh, float X, float Y1, float Y2, float Z1, float Z2)
	{
		AddQuad(Mesh, FVector(X, Y1, Z1), FVector(X, Y2, Z1), FVector(X, Y2, Z2), FVector(X, Y1, Z2));
	}

	void BuildFloor(FBFMesh& Mesh, const TArray<FEdge>& Edges)
	{
		TArray<FVector> Points;
		for (const FEdge& E : Edges)
		{
			const FVector Af(E.A.X - E.Out.X * FloorWallRampRadius, E.A.Y - E.Out.Y * FloorWallRampRadius, 0.f);
			const FVector Bf(E.B.X - E.Out.X * FloorWallRampRadius, E.B.Y - E.Out.Y * FloorWallRampRadius, 0.f);
			if (IsEndEdge(E))
			{
				// Hauptflaeche geht gerade ueber die Toroeffnung; der Streifen um
				// die Pfosten und in den Torraum folgt unten als eigener Faecher.
				const float StartSign = E.A.Y >= 0.f ? 1.f : -1.f;
				Points.Add(Af);
				Points.Add(FVector(Af.X, StartSign * GoalHalfWidth, 0.f));
				Points.Add(FVector(Af.X, -StartSign * GoalHalfWidth, 0.f));				Points.Add(Bf);
			}
			else
			{
				Points.Add(Af);
				Points.Add(Bf);
			}
		}
		// Fächer vom Ursprung ueber die Hauptflaeche.
		const FVector Origin = FVector::ZeroVector;
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			AddTri(Mesh, Origin, Points[i], Points[(i + 1) % Points.Num()]);
		}
		// Je Tor: Fusskante um beide Pfosten herum und Torraumboden.
		for (const FEdge& E : Edges)
		{
			if (!IsEndEdge(E)) continue;
			const float SX = E.Out.X > 0.f ? 1.f : -1.f;
			const float StartSign = E.A.Y >= 0.f ? 1.f : -1.f;
			const float XBack = SX * (FieldHalfLength + GoalDepth);
			TArray<FVector> Goal;
			for (int32 k = 0; k <= GoalCornerStations; ++k)
				Goal.Add(GoalCornerPoint(E.A.X, StartSign, k, 0));
			Goal.Add(FVector(XBack, StartSign * (GoalHalfWidth - GoalInnerRampRadius), 0.f));
			Goal.Add(FVector(XBack, -StartSign * (GoalHalfWidth - GoalInnerRampRadius), 0.f));
			for (int32 k = GoalCornerStations; k >= 0; --k)
				Goal.Add(GoalCornerPoint(E.A.X, -StartSign, k, 0));
			const FVector Center(E.A.X - SX * 200.f, 0.f, 0.f);
			for (int32 i = 0; i < Goal.Num(); ++i)
				AddTri(Mesh, Center, Goal[i], Goal[(i + 1) % Goal.Num()]);
		}
	}

	void BuildCeiling(FBFMesh& Mesh, const TArray<FEdge>& Edges)
	{
		TArray<FVector> Points;
		for (const FEdge& E : Edges)
		{
			const float R = WallCeilingRampRadius;
			const FVector Ac(E.A.X - E.Out.X * R, E.A.Y - E.Out.Y * R, FieldHeight);
			const FVector Bc(E.B.X - E.Out.X * R, E.B.Y - E.Out.Y * R, FieldHeight);
			if (IsEndEdge(E))
			{
				// An den Torpfosten geteilt wie die Stirnwand.
				const float X = Ac.X;
				const float StartSign = E.A.Y >= 0.f ? 1.f : -1.f;
				Points.Add(Ac);
				Points.Add(FVector(X, StartSign * GoalHalfWidth, FieldHeight));
				Points.Add(FVector(X, -StartSign * GoalHalfWidth, FieldHeight));				Points.Add(Bc);
			}
			else
			{
				Points.Add(Ac);
				Points.Add(Bc);
			}
		}
		const FVector Origin(0.f, 0.f, FieldHeight);
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			AddTri(Mesh, Origin, Points[i], Points[(i + 1) % Points.Num()]);
		}
	}

	void BuildWalls(FBFMeshSet& Set, const TArray<FEdge>& Edges)
	{
		const float ZLo = FloorWallRampRadius;
		const float ZHi = FieldHeight - WallCeilingRampRadius;
		for (const FEdge& E : Edges)
		{
			if (IsSideEdge(E))
			{
				FBFMesh& M = Set.SideWalls;
				// Bei Torhoehe gesplittet: die Stirnwand-Seitenenden sind
				// ebenfalls dort geteilt, sonst passt keine Kante.
				AddQuad(M, FVector(E.A.X, E.A.Y, ZLo), FVector(E.B.X, E.B.Y, ZLo),
					FVector(E.B.X, E.B.Y, GoalHeight), FVector(E.A.X, E.A.Y, GoalHeight));
				AddQuad(M, FVector(E.A.X, E.A.Y, GoalHeight), FVector(E.B.X, E.B.Y, GoalHeight),
					FVector(E.B.X, E.B.Y, ZHi), FVector(E.A.X, E.A.Y, ZHi));
			}
			else if (IsCornerEdge(E))
			{
				FBFMesh& M = Set.Corners;
				AddQuad(M, FVector(E.A.X, E.A.Y, ZLo), FVector(E.B.X, E.B.Y, ZLo),
					FVector(E.B.X, E.B.Y, GoalHeight), FVector(E.A.X, E.A.Y, GoalHeight));
				AddQuad(M, FVector(E.A.X, E.A.Y, GoalHeight), FVector(E.B.X, E.B.Y, GoalHeight),
					FVector(E.B.X, E.B.Y, ZHi), FVector(E.A.X, E.A.Y, ZHi));
			}
			else // Stirnwand mit Toroeffnung: zwei Seiten + Abschnitt ueber dem Tor
			{
				FBFMesh& M = Set.EndWalls;
				const float X = E.A.X;
				const float CornerY = FMath::Abs(E.A.Y); // P14: EndWallTangentY = 2571,208 (gerade Stirnwand)
				for (float SY : { -1.f, 1.f })
				{
					AddWallQuad(M, X, SY * CornerY, SY * GoalHalfWidth, ZLo, GoalHeight);
					AddWallQuad(M, X, SY * CornerY, SY * GoalHalfWidth, GoalHeight, ZHi);
				}				AddWallQuad(M, X, -GoalHalfWidth, GoalHalfWidth, GoalHeight, ZHi);
			}
		}
	}

	void BuildFloorWallRamps(FBFMesh& Mesh, const TArray<FEdge>& Edges)
	{
		for (const FEdge& E : Edges)
		{
			if (IsEndEdge(E))
			{
				const float X = E.A.X;
				const float CornerY = FMath::Abs(E.A.Y);
				// Volle Rundung bis zur Pfostenkante, dann um den Pfosten herum.
				for (float SY : { -1.f, 1.f })
				{
					AddRampStrip(Mesh, FVector2D(X, SY * CornerY), FVector2D(X, SY * GoalHalfWidth), E.Out, true);
					for (int32 k = 0; k < GoalCornerStations; ++k)
						for (int32 j = 0; j < FloorWallRampSegments; ++j)
							AddQuad(Mesh, GoalCornerPoint(X, SY, k, j), GoalCornerPoint(X, SY, k + 1, j),
								GoalCornerPoint(X, SY, k + 1, j + 1), GoalCornerPoint(X, SY, k, j + 1));
				}			}
			else
			{
				AddRampStrip(Mesh, E.A, E.B, E.Out, true);
			}
		}
		for (int32 i = 0; i < Edges.Num(); ++i)
		{
			const FEdge& Prev = Edges[i];
			const FEdge& Next = Edges[(i + 1) % Edges.Num()];
			AddRampCornerPatch(Mesh, Prev.B, Prev.Out, Next.Out, true);
		}
	}

	void BuildWallCeilingRamps(FBFMesh& Mesh, const TArray<FEdge>& Edges)
	{
		for (const FEdge& E : Edges)
		{
			if (IsEndEdge(E))
			{
				const float X = E.A.X;
				const float CornerY = FMath::Abs(E.A.Y);
				// An den Torpfosten geteilt wie die Stirnwand.
				AddRampStrip(Mesh, FVector2D(X, CornerY), FVector2D(X, GoalHalfWidth), E.Out, false);
				AddRampStrip(Mesh, FVector2D(X, -CornerY), FVector2D(X, -GoalHalfWidth), E.Out, false);				AddRampStrip(Mesh, FVector2D(X, GoalHalfWidth), FVector2D(X, -GoalHalfWidth), E.Out, false);
			}
			else
			{
				AddRampStrip(Mesh, E.A, E.B, E.Out, false);
			}
		}
		for (int32 i = 0; i < Edges.Num(); ++i)
		{
			const FEdge& Prev = Edges[i];
			const FEdge& Next = Edges[(i + 1) % Edges.Num()];
			AddRampCornerPatch(Mesh, Prev.B, Prev.Out, Next.Out, false);
		}
	}

	// G3: Torraum als abgerundeter Tunnel - Kollision passend zur Optik, damit
	// das Auto die Rundungen fahren kann: Querschnitt = abgerundetes Rechteck.
	// P14: lichte Masse exakt RL-Tormund (Wi = GoalHalfWidth 892,755,
	// Hi = GoalHeight 642,775; vorher je 10 uu schmaler), innerer Eckenradius
	// Ri = 130, 8 Segmente je Ecke wie das Sichtmodell, von X = 0 (Tormund) bis
	// Dt = GoalDepth gezogen; die letzten Rb = 100 laufen ueber eine Viertelrunde
	// in die Rueckwand (Cap), die Unterkante steigt dabei an (unten gerundet).
	// Boden kommt vom Arena-Boden; im geraden Ring wird die Unterkante (Z = 0)
	// ausgelassen (keine coplanare Flaeche auf dem Boden).
	void BuildGoals(FBFMesh& Mesh, const TArray<FEdge>& Edges)
	{
		(void)Edges;
		const float Wi = GoalHalfWidth;
		const float Hi = GoalHeight;
		const float Ri = GoalInnerRampRadius;
		const float Dt = GoalDepth;
		const float Rb = 100.f;
		const int32 ArcN = 8;
		const int32 BackN = 6;

		auto MakeSection = [Wi, Hi, Ri, ArcN](float Off, TArray<FVector2D>& Pts)
		{
			Pts.Reset();
			const float W = Wi - Off;
			const float H = Hi - Off;
			const float R = FMath::Max(1.f, Ri - Off);
			const float Zc = Off + R; // Unterkante steigt mit Off (unten gerundet)
			for (int32 i = 0; i <= ArcN; ++i)
			{
				const float a = -UE_HALF_PI + UE_HALF_PI * (float)i / (float)ArcN;
				Pts.Add(FVector2D((W - R) + R * FMath::Cos(a), Zc + R * FMath::Sin(a)));
			}
			Pts.Add(FVector2D(W, H - R));
			for (int32 i = 1; i <= ArcN; ++i)
			{
				const float a = UE_HALF_PI * (float)i / (float)ArcN;
				Pts.Add(FVector2D((W - R) + R * FMath::Cos(a), (H - R) + R * FMath::Sin(a)));
			}
			Pts.Add(FVector2D(-(W - R), H));
			for (int32 i = 1; i <= ArcN; ++i)
			{
				const float a = UE_HALF_PI + UE_HALF_PI * (float)i / (float)ArcN;
				Pts.Add(FVector2D(-(W - R) + R * FMath::Cos(a), (H - R) + R * FMath::Sin(a)));
			}
			Pts.Add(FVector2D(-W, Zc));
			for (int32 i = 1; i <= ArcN; ++i)
			{
				const float a = UE_PI + UE_HALF_PI * (float)i / (float)ArcN;
				Pts.Add(FVector2D(-(W - R) + R * FMath::Cos(a), Zc + R * FMath::Sin(a)));
			}
		};

		TArray<float> Xs, Offs;
		Xs.Add(0.f); Offs.Add(0.f);
		Xs.Add(Dt - Rb); Offs.Add(0.f);
		for (int32 i = 1; i <= BackN; ++i)
		{
			const float t = (float)i / (float)BackN * UE_HALF_PI;
			Xs.Add((Dt - Rb) + Rb * FMath::Sin(t));
			Offs.Add(Rb * (1.f - FMath::Cos(t)));
		}
		TArray<TArray<FVector2D>> Secs;
		for (int32 s = 0; s < Xs.Num(); ++s)
		{
			TArray<FVector2D> P;
			MakeSection(Offs[s], P);
			Secs.Add(P);
		}
		for (float SX : { -1.f, 1.f })
		{
			for (int32 s = 0; s + 1 < Xs.Num(); ++s)
			{
				const TArray<FVector2D>& A = Secs[s];
				const TArray<FVector2D>& B = Secs[s + 1];
				const int32 N = FMath::Min(A.Num(), B.Num());
				for (int32 k = 0; k < N; ++k)
				{
					if (s == 0 && k == N - 1) continue; // gerade Unterkante auf Z = 0 auslassen
					const int32 k1 = (k + 1) % N;
					const float Xa = SX * (FieldHalfLength + Xs[s]);
					const float Xb = SX * (FieldHalfLength + Xs[s + 1]);
					const FVector VA(Xa, A[k].X, A[k].Y);
					const FVector VB(Xa, A[k1].X, A[k1].Y);
					const FVector VC(Xb, B[k1].X, B[k1].Y);
					const FVector VD(Xb, B[k].X, B[k].Y);
					AddQuad(Mesh, VA, VB, VC, VD);
				}
			}
			// Zwickel zwischen eckiger Wandoeffnung und runden oberen
			// Tunnelecken schliessen (sonst Loch in der Stirnwand).
			for (float SY : { -1.f, 1.f })
			{
				const float Xw = SX * FieldHalfLength;
				for (int32 i = 0; i < ArcN; ++i)
				{
					const float a0 = UE_HALF_PI * (float)i / (float)ArcN, a1 = UE_HALF_PI * (float)(i + 1) / (float)ArcN;
					AddTri(Mesh, FVector(Xw, SY * Wi, Hi),
						FVector(Xw, SY * ((Wi - Ri) + Ri * FMath::Cos(a0)), (Hi - Ri) + Ri * FMath::Sin(a0)),
						FVector(Xw, SY * ((Wi - Ri) + Ri * FMath::Cos(a1)), (Hi - Ri) + Ri * FMath::Sin(a1)));
				}
			}
			// Rueckwand (Cap) am Tunnelende
			const TArray<FVector2D>& A = Secs.Last();
			const float Xc = SX * (FieldHalfLength + Xs.Last());
			const FVector CapCenter(Xc, 0.f, Hi * 0.5f);
			const int32 N = A.Num();
			for (int32 k = 0; k < N; ++k)
			{
				const int32 k1 = (k + 1) % N;
				AddTri(Mesh, CapCenter, FVector(Xc, A[k].X, A[k].Y), FVector(Xc, A[k1].X, A[k1].Y));
			}
		}
	}

}

float BFArenaGeometry::GoalCornerRadius(int32 Station)
{
	const float T = FMath::Clamp((float)Station / (float)GoalCornerStations, 0.f, 1.f);
	return FMath::Lerp(FloorWallRampRadius, GoalInnerRampRadius, T * T * (3.f - 2.f * T));
}

FBFMeshSet BFArenaGeometry::Build()
{
	const auto Edges = WallEdges();
	FBFMeshSet Set;
	BuildFloor(Set.Floor, Edges);
	BuildCeiling(Set.Ceiling, Edges);
	BuildWalls(Set, Edges);
	BuildFloorWallRamps(Set.FloorWallRamps, Edges);
	BuildWallCeilingRamps(Set.WallCeilingRamps, Edges);
	BuildGoals(Set.Goals, Edges);
	return Set;
}

TArray<BFArenaGeometry::FBFWallOutlineEdge> BFArenaGeometry::BuildWallOutline()
{
	const auto Edges = WallEdges();
	TArray<FBFWallOutlineEdge> Out;
	Out.Reserve(Edges.Num());
	for (const auto& E : Edges)
	{
		FBFWallOutlineEdge O;
		O.A = E.A;
		O.B = E.B;
		O.Out = E.Out;
		O.bSide = IsSideEdge(E);
		O.bEnd = IsEndEdge(E);
		Out.Add(O);
	}
	return Out;
}

bool BFArenaGeometry::ExportRocketSimMesh(const FString& TargetRootDir, FString& OutError)
{
	OutError.Reset();
	if (TargetRootDir.IsEmpty())
	{
		OutError = TEXT("ExportRocketSimMesh: Zielordner leer.");
		return false;
	}
	const FBFMeshSet Set = Build();
	const FBFMesh Selected[5] = { Set.EndWalls, Set.Corners, Set.FloorWallRamps, Set.WallCeilingRamps, Set.Goals };

	// Punkte global deduplizieren (exakte Gleichheit wie AddVertex) und in
	// RocketSim-Koordinaten schreiben: RS.x = -BF.Y, RS.y = BF.X, RS.z = BF.Z,
	// alles in Bullet-Einheiten (uu / 50).
	TArray<FVector> Points;
	TArray<int32> Triangles;
	for (const FBFMesh& Mesh : Selected)
	{
		for (int32 i = 0; i + 2 < Mesh.Indices.Num(); i += 3)
		{
			const int32 Src[3] = { Mesh.Indices[i], Mesh.Indices[i + 1], Mesh.Indices[i + 2] };
			for (int32 k = 0; k < 3; ++k)
			{
				const FVector& P = Mesh.Vertices[Src[k]];
				const FVector RS(P.Y * -1.f, P.X, P.Z);
				int32 Found = INDEX_NONE;
				for (int32 j = 0; j < Points.Num(); ++j)
				{
					if (Points[j] == RS) { Found = j; break; }
				}
				if (Found == INDEX_NONE)
				{
					Points.Add(RS);
					Found = Points.Num() - 1;
				}
				Triangles.Add(Found);
			}
		}
	}
	if (Triangles.IsEmpty() || Points.IsEmpty())
	{
		OutError = TEXT("ExportRocketSimMesh: Keine Dreiecke erzeugt.");
		return false;
	}

	const FString SoccarDir = FPaths::Combine(TargetRootDir, TEXT("soccar"));
	IFileManager::Get().MakeDirectory(*SoccarDir, true);
	const FString FilePath = FPaths::Combine(SoccarDir, TEXT("bf_arena_soccar_s100_h100_p14.cmf")); // P14: 45-Grad-Ecken, Tor exakt, Deckenrampe 512

	// Binary-Buffer im little-endian Layout der .cmf-Datei (x86-Plattform).
	TArray<uint8> Data;
	Data.Reserve(sizeof(int32) * 2 + Triangles.Num() * sizeof(int32) + Points.Num() * 3 * sizeof(float));
	const auto AppendInt32 = [&Data](int32 V) { const uint8* B = reinterpret_cast<const uint8*>(&V); Data.Append(B, sizeof(int32)); };
	const auto AppendFloat = [&Data](float V) { const uint8* B = reinterpret_cast<const uint8*>(&V); Data.Append(B, sizeof(float)); };
	AppendInt32(Triangles.Num() / 3);
	AppendInt32(Points.Num());
	for (int32 V : Triangles) AppendInt32(V);
	for (const FVector& P : Points)
	{
		AppendFloat(P.X * (1.f / 50.f));
		AppendFloat(P.Y * (1.f / 50.f));
		AppendFloat(P.Z * (1.f / 50.f));
	}

	// Atomar: erst in eine temporäre Datei schreiben, dann umbenennen.
	// So bleibt eine vorhandene Zieldatei bei Schreibfehlern unberührt.
	const FString TempPath = FilePath + TEXT(".tmp");
	FArchive* Writer = IFileManager::Get().CreateFileWriter(*TempPath);
	if (!Writer)
	{
		OutError = FString(TEXT("ExportRocketSimMesh: Datei nicht schreibbar: ")) + TempPath;
		return false;
	}
	Writer->Serialize(Data.GetData(), Data.Num());
	delete Writer;
	if (FPaths::FileExists(FilePath)) IPlatformFile::GetPlatformPhysical().DeleteFile(*FilePath);
	if (!IPlatformFile::GetPlatformPhysical().MoveFile(*FilePath, *TempPath))
	{
		IPlatformFile::GetPlatformPhysical().DeleteFile(*TempPath);
		OutError = FString(TEXT("ExportRocketSimMesh: Umbenennen fehlgeschlagen: ")) + TempPath;
		return false;
	}
	return true;
}
