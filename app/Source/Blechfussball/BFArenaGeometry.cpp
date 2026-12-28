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

	// P12j: Tor-Rampen-Anfasung. An der Stirnwand laeuft die Boden-Wand-
	// Rundung auf den Torpfosten (Y = +-GoalHalfWidth) ueber GoalRampTaper
	// uu spitz aus (Radius -> 0), damit ein Auto auf der Stirnwand-Rampe
	// nicht an einer senkrechten Endkappe am Torpfosten haengen bleibt,
	// sondern vor dem Tor auf den Boden abrutscht/weiterrollt. Die
	// Endkappe entfaellt damit; die Stirnwand reicht dort bis Z = 0.
	constexpr float GoalRampTaper = 384.f;
	constexpr int32 GoalRampTaperStations = 6;

	float GoalRampScaleAbsY(float YAbs)
	{
		const float T = (YAbs - GoalHalfWidth) / GoalRampTaper;
		if (T <= 0.f) return 0.f;
		if (T >= 1.f) return 1.f;
		return T * T * (3.f - 2.f * T); // weicher Auslauf, Enden exakt 0/1
	}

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

	// Punkt der Boden-Wand-Rundung fuer eine Wandkante: WallPoint2D ist
	// ein Punkt auf der Wand, SegmentIndex in [0, Segments]. Index 0 liegt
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
				// P12j: Fusskante folgt der Tor-Anfasung (Radius nimmt ueber
				// GoalRampTaper bis GoalHalfWidth auf 0 ab), damit Rampen-
				// und Bodenkanten exakt zusammenpassen.
				const float WallX = E.A.X;
				const float SX = E.Out.X > 0.f ? 1.f : -1.f;
				const float FootX = WallX - E.Out.X * FloorWallRampRadius;
				const float XBack = SX * (FieldHalfLength + GoalDepth);
				const float StartSign = E.A.Y >= 0.f ? 1.f : -1.f;
				auto AddFoot = [&](float YAbs, float Sign)
				{
					const float R = FloorWallRampRadius * GoalRampScaleAbsY(YAbs);
					Points.Add(FVector(WallX - E.Out.X * R, Sign * YAbs, 0.f));
				};
				Points.Add(Af);
				// gerade Fusskante CornerY -> GoalHalfWidth + GoalRampTaper
				Points.Add(FVector(FootX, StartSign * (GoalHalfWidth + GoalRampTaper), 0.f));
				// Anfasung bis zum Torpfosten (Radius -> 0)
				for (int32 k = GoalRampTaperStations - 1; k >= 0; --k)
				{
					const float YA = GoalHalfWidth + GoalRampTaper * (float)k / (float)GoalRampTaperStations;
					AddFoot(YA, StartSign);
				}
				// Torraum
				Points.Add(FVector(XBack, StartSign * GoalHalfWidth, 0.f));
				Points.Add(FVector(XBack, -StartSign * GoalHalfWidth, 0.f));
				// gegenueberliegende Seite: Torpfosten -> Anfasung -> gerade Fusskante
				Points.Add(FVector(WallX, -StartSign * GoalHalfWidth, 0.f));
				for (int32 k = 1; k <= GoalRampTaperStations; ++k)
				{
					const float YA = GoalHalfWidth + GoalRampTaper * (float)k / (float)GoalRampTaperStations;
					AddFoot(YA, -StartSign);
				}
				Points.Add(Bf);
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
				// P12j: Deckenrand an denselben Y-Stationen wie die Stirnwand
				// teilen (obere Wandkante ist dort durch die Anfasung geteilt,
				// Wand-Decke-Rampe ebenfalls).
				const float X = Ac.X;
				const float StartSign = E.A.Y >= 0.f ? 1.f : -1.f;
				Points.Add(Ac);
				Points.Add(FVector(X, StartSign * (GoalHalfWidth + GoalRampTaper), FieldHeight));
				for (int32 k = GoalRampTaperStations - 1; k >= 0; --k)
				{
					const float YA = GoalHalfWidth + GoalRampTaper * (float)k / (float)GoalRampTaperStations;
					Points.Add(FVector(X, StartSign * YA, FieldHeight));
				}
				Points.Add(FVector(X, -StartSign * GoalHalfWidth, FieldHeight));
				for (int32 k = 1; k <= GoalRampTaperStations; ++k)
				{
					const float YA = GoalHalfWidth + GoalRampTaper * (float)k / (float)GoalRampTaperStations;
					Points.Add(FVector(X, -StartSign * YA, FieldHeight));
				}
				Points.Add(Bc);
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
				// P12j: Unterkante der Stirnwand folgt der Tor-Rampen-Anfasung
				// (ab GoalHalfWidth + GoalRampTaper wieder auf ZLo = 256, zum
				// Torpfosten hin bis Z = 0). Zellen an denselben Y-Stationen
				// wie die Rampen-Anfasung, damit die Kanten exakt passen; bei
				// Z = 256 geteilt (Torseitenwand hat dort ebenfalls eine Kante).
				for (float SY : { -1.f, 1.f })
				{
					float YPrev = SY * CornerY;
					float BPrev = FloorWallRampRadius;
					auto AddWallCell = [&](float YNext, float BNext)
					{
						if (BPrev < FloorWallRampRadius - 1e-3f && BNext < FloorWallRampRadius - 1e-3f)
						{
							AddQuad(M, FVector(X, YPrev, BPrev), FVector(X, YNext, BNext),
								FVector(X, YNext, FloorWallRampRadius), FVector(X, YPrev, FloorWallRampRadius));
						}
						else if (BPrev < FloorWallRampRadius - 1e-3f)
						{
							AddTri(M, FVector(X, YPrev, BPrev), FVector(X, YNext, FloorWallRampRadius),
								FVector(X, YPrev, FloorWallRampRadius));
						}
						else if (BNext < FloorWallRampRadius - 1e-3f)
						{
							AddTri(M, FVector(X, YPrev, FloorWallRampRadius), FVector(X, YNext, BNext),
								FVector(X, YNext, FloorWallRampRadius));
						}
						AddWallQuad(M, X, YPrev, YNext, FloorWallRampRadius, GoalHeight);
						AddWallQuad(M, X, YPrev, YNext, GoalHeight, ZHi);
						YPrev = YNext;
						BPrev = BNext;
					};
					// gerade Aussenzelle bis GoalHalfWidth + GoalRampTaper
					AddWallCell(SY * (GoalHalfWidth + GoalRampTaper), FloorWallRampRadius);
					for (int32 k = GoalRampTaperStations - 1; k >= 0; --k)
					{
						const float YA = GoalHalfWidth + GoalRampTaper * (float)k / (float)GoalRampTaperStations;
						AddWallCell(SY * YA, FloorWallRampRadius * GoalRampScaleAbsY(YA));
					}
				}
				AddWallQuad(M, X, -GoalHalfWidth, GoalHalfWidth, GoalHeight, ZHi);
			}
		}
	}

	void BuildFloorWallRamps(FBFMesh& Mesh, const TArray<FEdge>& Edges, bool bVisual = false)
	{
		for (const FEdge& E : Edges)
		{
			if (IsEndEdge(E))
			{
				const float X = E.A.X;
				const float CornerY = FMath::Abs(E.A.Y);
				const float FullY = GoalHalfWidth + GoalRampTaper;
				// P12j: Nur ausserhalb der Toroeffnung; Torrand mit Anfasung
				// (Radius 256 an GoalHalfWidth + GoalRampTaper -> 0 am Pfosten).
				AddRampStrip(Mesh, FVector2D(X, CornerY), FVector2D(X, FullY), E.Out, true);
				AddRampStrip(Mesh, FVector2D(X, -CornerY), FVector2D(X, -FullY), E.Out, true);
				for (float SY : { -1.f, 1.f })
				{
					if (!bVisual)
					{
						float YPrevAbs = FullY;
						float RPrev = FloorWallRampRadius;
						for (int32 k = GoalRampTaperStations - 1; k >= 0; --k)
						{
							const float YNextAbs = GoalHalfWidth + GoalRampTaper * (float)k / (float)GoalRampTaperStations;
							const float RNext = FloorWallRampRadius * GoalRampScaleAbsY(YNextAbs);
							for (int32 j = 0; j < FloorWallRampSegments; ++j)
							{
								const FVector A0 = ScaledFloorRampPoint(FVector2D(X, SY * YPrevAbs), E.Out, j, FloorWallRampSegments, RPrev);
								const FVector A1 = ScaledFloorRampPoint(FVector2D(X, SY * YPrevAbs), E.Out, j + 1, FloorWallRampSegments, RPrev);
								const FVector B0 = ScaledFloorRampPoint(FVector2D(X, SY * YNextAbs), E.Out, j, FloorWallRampSegments, RNext);
								const FVector B1 = ScaledFloorRampPoint(FVector2D(X, SY * YNextAbs), E.Out, j + 1, FloorWallRampSegments, RNext);
								AddQuad(Mesh, A0, B0, B1, A1);
							}
							YPrevAbs = YNextAbs;
							RPrev = RNext;
						}
					}
					else
					{
						// R (nur Sicht): Anfasung erst ab der Aussenkante des
						// Torrahmens (GoalHalfWidth + 80), Blend ueber 64 uu
						// weich in den Kollisionsradius; fuer |Y| <=
						// GoalHalfWidth + 80 ist R = 0, ab GoalHalfWidth + 144
						// ist R = R_coll (volle Uebereinstimmung).
						const float YClear = GoalHalfWidth + 80.f;
						auto VisualRadius = [YClear](float YA) -> float
						{
							const float T = FMath::Clamp((YA - GoalHalfWidth) / GoalRampTaper, 0.f, 1.f);
							const float TBlend = FMath::Clamp((YA - YClear) / 64.f, 0.f, 1.f);
							const float SmoothBlend = TBlend * TBlend * (3.f - 2.f * TBlend);
							(void)T; // GoalRampScaleAbsY rechnet denselben T-Wert.
							return FloorWallRampRadius * GoalRampScaleAbsY(YA) * SmoothBlend;
						};
						float YPrevAbs = FullY;
						float RPrev = VisualRadius(FullY);
						for (int32 k = 1; k <= 10; ++k)
						{
							const float YNextAbs = FullY - (FullY - YClear) * (float)k / 10.f;
							const float RNext = VisualRadius(YNextAbs);
							for (int32 j = 0; j < FloorWallRampSegments; ++j)
							{
								const FVector A0 = ScaledFloorRampPoint(FVector2D(X, SY * YPrevAbs), E.Out, j, FloorWallRampSegments, RPrev);
								const FVector A1 = ScaledFloorRampPoint(FVector2D(X, SY * YPrevAbs), E.Out, j + 1, FloorWallRampSegments, RPrev);
								const FVector B0 = ScaledFloorRampPoint(FVector2D(X, SY * YNextAbs), E.Out, j, FloorWallRampSegments, RNext);
								const FVector B1 = ScaledFloorRampPoint(FVector2D(X, SY * YNextAbs), E.Out, j + 1, FloorWallRampSegments, RNext);
								AddQuad(Mesh, A0, B0, B1, A1);
							}
							YPrevAbs = YNextAbs;
							RPrev = RNext;
						}
					}
				}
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
				const float FullY = GoalHalfWidth + GoalRampTaper;
				// P12j: Aussenstuecke an den Y-Stationen der Stirnwand geteilt
				// (obere Wandkante der Anfasung), Tor-Abschnitt in einem Stueck.
				AddRampStrip(Mesh, FVector2D(X, CornerY), FVector2D(X, FullY), E.Out, false);
				AddRampStrip(Mesh, FVector2D(X, -CornerY), FVector2D(X, -FullY), E.Out, false);
				for (float SY : { -1.f, 1.f })
				{
					float YPrevAbs = FullY;
					for (int32 k = GoalRampTaperStations - 1; k >= 0; --k)
					{
						const float YNextAbs = GoalHalfWidth + GoalRampTaper * (float)k / (float)GoalRampTaperStations;
						AddRampStrip(Mesh, FVector2D(X, SY * YPrevAbs), FVector2D(X, SY * YNextAbs), E.Out, false);
						YPrevAbs = YNextAbs;
					}
				}
				AddRampStrip(Mesh, FVector2D(X, GoalHalfWidth), FVector2D(X, -GoalHalfWidth), E.Out, false);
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
	// das Auto die Rundungen fahren kann: Querschnitt = abgerundetes Rechteck
	// (Wi = GoalHalfWidth - 10, Hi = GoalHeight - 10, innerer Eckenradius
	// Ri = 130, 8 Segmente je Ecke wie das Sichtmodell), von X = 0 (Tormund) bis
	// Dt = GoalDepth gezogen; die letzten Rb = 100 laufen ueber eine Viertelrunde
	// in die Rueckwand (Cap), die Unterkante steigt dabei an (unten gerundet).
	// Boden kommt vom Arena-Boden; im geraden Ring wird die Unterkante (Z = 0)
	// ausgelassen (keine coplanare Flaeche auf dem Boden).
	void BuildGoals(FBFMesh& Mesh, const TArray<FEdge>& Edges)
	{
		(void)Edges;
		const float Wi = GoalHalfWidth - 10.f;
		const float Hi = GoalHeight - 10.f;
		const float Ri = 130.f;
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

FBFMesh BFArenaGeometry::BuildVisualFloorWallRamps()
{
	const auto Edges = WallEdges();
	FBFMesh Mesh;
	BuildFloorWallRamps(Mesh, Edges, true);
	return Mesh;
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
