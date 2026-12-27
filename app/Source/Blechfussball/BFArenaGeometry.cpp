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

	// Bogenpunkt einer Ecke: C + R*(cos Theta, sin Theta), mit exakten
	// Achsenpunkten bei Vielfachen von 90 Grad (Tangenzpunkte zur
	// Seiten-/Stirnwand), damit Nachbarkanten exakt dieselben Punkte
	// teilen (kein Float-Rest aus cos(pi/2)).
	FVector2D CornerPoint(const FVector2D& Center, float ThetaRad)
	{
		float C = FMath::Cos(ThetaRad);
		float S = FMath::Sin(ThetaRad);
		if (FMath::Abs(C) < 1e-6f) C = 0.f;
		if (FMath::Abs(S) < 1e-6f) S = 0.f;
		// P11-6: Bei Vielfachen von 90 Grad die Wandkonstante direkt
		// verwenden statt Center +- Radius: mit CornerRadius 1324,8
		// rundet (FieldHalfLength - R) + R nicht exakt auf FieldHalfLength
		// zurueck (1 ULP), die Tangenzpunkte wuerden sich dann von den
		// geraden Kanten-Endpunkten unterscheiden (Dubletten im Export).
		// Jeder Bogen spannt genau zwischen Seiten- und Stirnwand:
		// der Achsenpunkt liegt immer auf der zugehoerigen Wand
		// (Vorzeichen von C bzw. S), nicht auf der Innenseite.
		if (S == 0.f) return FVector2D(C > 0.f ? FieldHalfLength : -FieldHalfLength, Center.Y);
		if (C == 0.f) return FVector2D(Center.X, S > 0.f ? FieldHalfWidth : -FieldHalfWidth);
		return Center + FVector2D(C, S) * BFConfig::CornerRadius;
	}

	TArray<FEdge> WallEdges()
	{
		// P9-Feedback 10: runde Ecken statt 45-Grad-Flachwaenden. Je Ecke
		// ein Viertelkreis Radius CornerRadius (P11-6: 1324,8), tangential an
		// Seitenwand (Y = +-4710,4) und Stirnwand (X = +-5888), Kreismittel-
		// punkt (SX*(FieldHalfLength-R), SY*(FieldHalfWidth-R))
		// = (SX*4563,2, SY*3385,6). Die Seitenkanten laufen daher von X = -4563,2
		// bis +4563,2, die Stirnkanten von Y = -3385,6 bis +3385,6. Die 4 Ecken
		// werden je in CornerSegments Bogensegmente zerlegt, Winkel Theta
		// von 90 Grad bis 0 Grad (je Ecke im Welt-System entsprechend
		// versetzt, immer abnehmend), Punkt P(Theta) = C + R*(cos, sin);
		// Out ist radial (cos, sin) am Segmentmittelpunkt - das ist auch
		// D um +90 Grad bei uhrzeigersinnigem Umlauf (s. unten).
		// Reihenfolge wie bisher: +Y-Seite, Eck ++, +X-Stirnwand, Eck +-,
		// -Y-Seite, Eck --, -X-Stirnwand, Eck -+.
		TArray<FEdge> Edges;
		auto AddStraight = [](TArray<FEdge>& Edges, const FVector2D& A, const FVector2D& B)
		{
			const FVector2D D = (B - A).GetSafeNormal();
			// Umlauf ist uhrzeigersinnig (von +Z gesehen): die nach
			// aussen zeigende Normale ist D um +90 Grad gedreht.
			Edges.Add(FEdge{ A, B, FVector2D(-D.Y, D.X) });
		};
		auto AddCorner = [&Edges](float SX, float SY)
		{
			const FVector2D Center(SX * (FieldHalfLength - BFConfig::CornerRadius),
				SY * (FieldHalfWidth - BFConfig::CornerRadius));
			// Startwinkel (Welt-System): ++ 90 -> 0, +- 0 -> -90,
			// -- -90 -> -180, -+ 180 -> 90 Grad (jeweils abnehmend).
			float StartDeg = (SX > 0.f && SY > 0.f) ? 90.f
				: (SX > 0.f && SY < 0.f) ? 0.f
				: (SX < 0.f && SY < 0.f) ? -90.f : 180.f;
			const float StepDeg = 90.f / (float)CornerSegments;
			for (int32 i = 0; i < CornerSegments; ++i)
			{
				const float ThA = FMath::DegreesToRadians(StartDeg - (float)i * StepDeg);
				const float ThB = FMath::DegreesToRadians(StartDeg - (float)(i + 1) * StepDeg);
				const float ThM = 0.5f * (ThA + ThB);
				const FVector2D A = CornerPoint(Center, ThA);
				const FVector2D B = CornerPoint(Center, ThB);
				// Radial am Segmentmittelpunkt (cos, sin).
				Edges.Add(FEdge{ A, B, FVector2D(FMath::Cos(ThM), FMath::Sin(ThM)) });
			}
		};

		const float Tx = FieldHalfLength - BFConfig::CornerRadius; // 4563,2: Seitenwand-Ende
		const float Ty = FieldHalfWidth - BFConfig::CornerRadius;  // 3385,6: Stirnwand-Ende
		AddStraight(Edges, FVector2D(-Tx, FieldHalfWidth), FVector2D(Tx, FieldHalfWidth));
		AddCorner(1.f, 1.f);
		AddStraight(Edges, FVector2D(FieldHalfLength, Ty), FVector2D(FieldHalfLength, -Ty));
		AddCorner(1.f, -1.f);
		AddStraight(Edges, FVector2D(Tx, -FieldHalfWidth), FVector2D(-Tx, -FieldHalfWidth));
		AddCorner(-1.f, -1.f);
		AddStraight(Edges, FVector2D(-FieldHalfLength, -Ty), FVector2D(-FieldHalfLength, Ty));
		AddCorner(-1.f, 1.f);
		return Edges;
	}

	bool IsSideEdge(const FEdge& E) { return FMath::Abs(E.A.Y) == FieldHalfWidth && FMath::Abs(E.B.Y) == FieldHalfWidth; }
	bool IsEndEdge(const FEdge& E) { return FMath::Abs(E.A.X) == FieldHalfLength && FMath::Abs(E.B.X) == FieldHalfLength; }
	bool IsCornerEdge(const FEdge& E) { return !IsSideEdge(E) && !IsEndEdge(E); }

	// Punkt der Boden-Wand-Rundung fuer eine Wandkante: WallPoint2D ist
	// ein Punkt auf der Wand, SegmentIndex in [0, Segments]. Index 0 liegt
	// auf dem Boden (Abstand Radius von der Wand), Index Segments auf der
	// Wand (Hoehe = Radius). Die Rundung ist ein Viertelkreis im
	// Querschnitt, zentriert Radius von der Wand entfernt.
	FVector FloorRampPoint(const FVector2D& WallPoint, const FVector2D& Out, int32 SegmentIndex, int32 Segments)
	{
		const float R = FloorWallRampRadius;
		const FVector2D Center = WallPoint - Out * R;
		// Endpunkte exakt als Wandpunkt bzw. Rundungszentrum zurueckgeben:
		// Center + Out*R rundet bei schrägen Out-Richtungen (Ecken) sonst
		// 1 ULP daneben und erzeugt Export-Dubletten zu den Wandpunkten.
		if (SegmentIndex <= 0) return FVector(Center.X, Center.Y, 0.f);
		if (SegmentIndex >= Segments) return FVector(WallPoint.X, WallPoint.Y, R);
		const float Angle = -UE_HALF_PI + (float)SegmentIndex / (float)Segments * (UE_PI / 2.f);
		return FVector(Center.X + Out.X * R * FMath::Cos(Angle),
			Center.Y + Out.Y * R * FMath::Cos(Angle),
			R + R * FMath::Sin(Angle));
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
				const float X = Af.X; // = Stirnwand minus Radius
				// Zwischenglied bei X = +-FieldHalfLength (Stirnwand): die Kante
				// Einschnitt -> Stirnwand gehoert zur Rampen-Endkappe,
				// Stirnwand -> Torrueckwand zur Torseitenwand.
				const float XFront = X > 0.f ? FieldHalfLength : -FieldHalfLength;
				const float XBack = X > 0.f ? FieldHalfLength + GoalDepth : -(FieldHalfLength + GoalDepth);
				if (E.A.Y > E.B.Y) // von +Y nach -Y
				{
					Points.Add(Af);
					Points.Add(FVector(X, GoalHalfWidth, 0.f));
					Points.Add(FVector(XFront, GoalHalfWidth, 0.f));
					Points.Add(FVector(XBack, GoalHalfWidth, 0.f));
					Points.Add(FVector(XBack, -GoalHalfWidth, 0.f));
					Points.Add(FVector(XFront, -GoalHalfWidth, 0.f));
					Points.Add(FVector(X, -GoalHalfWidth, 0.f));
					Points.Add(Bf);
				}
				else // von -Y nach +Y
				{
					Points.Add(Af);
					Points.Add(FVector(X, -GoalHalfWidth, 0.f));
					Points.Add(FVector(XFront, -GoalHalfWidth, 0.f));
					Points.Add(FVector(XBack, -GoalHalfWidth, 0.f));
					Points.Add(FVector(XBack, GoalHalfWidth, 0.f));
					Points.Add(FVector(XFront, GoalHalfWidth, 0.f));
					Points.Add(FVector(X, GoalHalfWidth, 0.f));
					Points.Add(Bf);
				}
			}
			else
			{
				Points.Add(Af);
				Points.Add(Bf);
			}
		}
		// Fächer vom Ursprung: der Ursprung sieht jeden Eckpunkt entlang
		// einer Linie, die im Polygon bleibt (auch die Tor-Ausläufe).
		const FVector Origin = FVector::ZeroVector;
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			AddTri(Mesh, Origin, Points[i], Points[(i + 1) % Points.Num()]);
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
				const float X = Ac.X;
				if (E.A.Y > E.B.Y)
				{
					Points.Add(Ac);
					Points.Add(FVector(X, GoalHalfWidth, FieldHeight));
					Points.Add(FVector(X, -GoalHalfWidth, FieldHeight));
					Points.Add(Bc);
				}
				else
				{
					Points.Add(Ac);
					Points.Add(FVector(X, -GoalHalfWidth, FieldHeight));
					Points.Add(FVector(X, GoalHalfWidth, FieldHeight));
					Points.Add(Bc);
				}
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
				const float CornerY = FMath::Abs(E.A.Y); // FieldHalfWidth - CornerRadius = 3385,6
				// Seiten unterteilt in unterem (bis Torhoehe) und oberem
				// Teil, damit die Kanten mit Torseiten (0..R, R..Torhoehe)
				// und dem ueberem Tor-Abschnitt exakt zusammenpassen.
				AddWallQuad(M, X, GoalHalfWidth, CornerY, ZLo, GoalHeight);
				AddWallQuad(M, X, GoalHalfWidth, CornerY, GoalHeight, ZHi);
				AddWallQuad(M, X, -CornerY, -GoalHalfWidth, ZLo, GoalHeight);
				AddWallQuad(M, X, -CornerY, -GoalHalfWidth, GoalHeight, ZHi);
				AddWallQuad(M, X, -GoalHalfWidth, GoalHalfWidth, GoalHeight, ZHi);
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
				// Nur ausserhalb der Toroeffnung: Ecke -> Torrand.
				AddRampStrip(Mesh, FVector2D(X, CornerY), FVector2D(X, GoalHalfWidth), E.Out, true);
				AddRampStrip(Mesh, FVector2D(X, -CornerY), FVector2D(X, -GoalHalfWidth), E.Out, true);
			}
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
				// Drei Stuecke ueber die ganze Stirnwand, passend zu den
				// drei Hoehen-Abschnitten der Endwand (s. BuildWalls).
				AddRampStrip(Mesh, FVector2D(X, CornerY), FVector2D(X, GoalHalfWidth), E.Out, false);
				AddRampStrip(Mesh, FVector2D(X, GoalHalfWidth), FVector2D(X, -GoalHalfWidth), E.Out, false);
				AddRampStrip(Mesh, FVector2D(X, -GoalHalfWidth), FVector2D(X, -CornerY), E.Out, false);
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

	void BuildGoals(FBFMesh& Mesh, const TArray<FEdge>& Edges)
	{
		(void)Edges;
		for (float SX : { -1.f, 1.f })
		{
			const float XFront = SX * FieldHalfLength;                 // +-5888
			const float XBack = SX * (FieldHalfLength + GoalDepth);    // +-6900
			// Rueckwand, bei Hoehe = Boden-Wand-Radius gesplittet wie die
			// Torseitenwande, damit die Eckkanten exakt zusammenpassen.
			AddQuad(Mesh, FVector(XBack, -GoalHalfWidth, 0.f), FVector(XBack, GoalHalfWidth, 0.f),
				FVector(XBack, GoalHalfWidth, FloorWallRampRadius), FVector(XBack, -GoalHalfWidth, FloorWallRampRadius));
			AddQuad(Mesh, FVector(XBack, -GoalHalfWidth, FloorWallRampRadius), FVector(XBack, GoalHalfWidth, FloorWallRampRadius),
				FVector(XBack, GoalHalfWidth, GoalHeight), FVector(XBack, -GoalHalfWidth, GoalHeight));
			// Decke des Toraumes
			AddQuad(Mesh, FVector(XFront, -GoalHalfWidth, GoalHeight), FVector(XBack, -GoalHalfWidth, GoalHeight),
				FVector(XBack, GoalHalfWidth, GoalHeight), FVector(XFront, GoalHalfWidth, GoalHeight));
			for (float SY : { -1.f, 1.f })
			{
				const float Y = SY * GoalHalfWidth;
				// Seitenwande, unterteilt bei Hoehe = Boden-Wand-Radius,
				// damit untere Kante zur Rampen-Endkappe und obere Kante
				// zur Endwand passt (s. BuildWalls).
				AddQuad(Mesh, FVector(XFront, Y, 0.f), FVector(XBack, Y, 0.f),
					FVector(XBack, Y, FloorWallRampRadius), FVector(XFront, Y, FloorWallRampRadius));
				AddQuad(Mesh, FVector(XFront, Y, FloorWallRampRadius), FVector(XBack, Y, FloorWallRampRadius),
					FVector(XBack, Y, GoalHeight), FVector(XFront, Y, GoalHeight));
				// End-Kappe der Boden-Wand-Rampe an der Toroeffnung:
				// ebene Flaeche in Y = +-Torbreite, begrenzt durch
				// Rundungsbogen, vertikaler Vorderkante und Bodenlinie.
				TArray<FVector> Arc;
				for (int32 j = 0; j <= FloorWallRampSegments; ++j)
				{
					Arc.Add(FloorRampPoint(FVector2D(XFront, Y), FVector2D(SX, 0.f), j, FloorWallRampSegments));
				}
				for (int32 j = 0; j < Arc.Num() - 1; ++j)
				{
					AddTri(Mesh, Arc[0], Arc[j], Arc[j + 1]);
				}
				// Dreieck Arc[0] -> letzter Bogenpunkt -> (XFront, Y, 0).
				AddTri(Mesh, Arc[0], Arc[Arc.Num() - 1], FVector(XFront, Y, 0.f));
			}
		}
	}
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
	const FString FilePath = FPaths::Combine(SoccarDir, TEXT("bf_arena_soccar_s115_h115.cmf")); // P11-7: Decke +15 %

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
