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
				const float CornerY = FMath::Abs(E.A.Y); // P14: EndWallTangentY = 2571,208 (gerade Stirnwand)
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
						// R2 (nur Sicht): Anfasung erst ab der Aussenkante des
						// neuen Pfostenfusses (GoalFrameFootOuterY = GoalHalfWidth + 220, P14: 1112,755),
						// Blend ueber 96 uu weich in den Kollisionsradius; fuer
						// |Y| <= GoalFrameFootOuterY ist R = 0, ab +96 ist R = R_coll.
						const float YClear = BFConfig::GoalFrameFootOuterY;
						auto VisualRadius = [YClear](float YA) -> float
						{
							const float TBlend = FMath::Clamp((YA - YClear) / 96.f, 0.f, 1.f);
							const float SmoothBlend = TBlend * TBlend * (3.f - 2.f * TBlend);
							return FloorWallRampRadius * GoalRampScaleAbsY(YA) * SmoothBlend;
						};
						float YPrevAbs = FullY;
						float RPrev = VisualRadius(FullY);
						for (int32 k = 1; k <= 12; ++k)
						{
							const float YNextAbs = FullY - (FullY - YClear) * (float)k / 12.f;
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
