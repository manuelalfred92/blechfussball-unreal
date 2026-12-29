// P3 - Arena-Geometrie: prueft BFArenaGeometry::Build() (reine Geometrie,
// keine Welt). Gleiche Machart wie BFPhysicsTests.cpp.
// Maße: Toleranz 1 uu. Die Tests sind echte Behauptungen (TestTrue) -
// sie sollen bei falscher Geometrie fehlschlagen.
#include "../BFArenaGeometry.h"
#include "../BFConfig.h"
#include "Misc/AutomationTest.h"

namespace
{
	using namespace BFArenaGeometry;
	using namespace BFConfig;

	constexpr float Tol = 1.f; // 1 uu

	bool Near(float A, float B, float Tolerance = Tol) { return FMath::Abs(A - B) <= Tolerance; }

	float MeshMinX(const FBFMesh& M) { float V = TNumericLimits<float>::Max(); for (const FVector& P : M.Vertices) V = FMath::Min(V, P.X); return V; }
	float MeshMaxX(const FBFMesh& M) { float V = TNumericLimits<float>::Min(); for (const FVector& P : M.Vertices) V = FMath::Max(V, P.X); return V; }
	float MeshMinY(const FBFMesh& M) { float V = TNumericLimits<float>::Max(); for (const FVector& P : M.Vertices) V = FMath::Min(V, P.Y); return V; }
	float MeshMaxY(const FBFMesh& M) { float V = TNumericLimits<float>::Min(); for (const FVector& P : M.Vertices) V = FMath::Max(V, P.Y); return V; }
	float MeshMinZ(const FBFMesh& M) { float V = TNumericLimits<float>::Max(); for (const FVector& P : M.Vertices) V = FMath::Min(V, P.Z); return V; }
	float MeshMaxZ(const FBFMesh& M) { float V = TNumericLimits<float>::Min(); for (const FVector& P : M.Vertices) V = FMath::Max(V, P.Z); return V; }

	float MeshArea(const FBFMesh& M)
	{
		float Area = 0.f;
		for (int32 i = 0; i + 2 < M.Indices.Num(); i += 3)
		{
			const FVector& A = M.Vertices[M.Indices[i]];
			const FVector& B = M.Vertices[M.Indices[i + 1]];
			const FVector& C = M.Vertices[M.Indices[i + 2]];
			Area += (B - A).Cross(C - A).Size() * 0.5f;
		}
		return Area;
	}

	// Quantisierter Punkt fuer den Kanten-Abgleich. 0,1 uu (nicht 1 uu):
	// benachbarte Bogen-Segmente (P14: 45/CornerArcSegments Grad je Segment)
	// haben Outs, die nur wenig differieren; ihre Rampen-Einschnittspunkte
	// nahe der Wand (letztes Segment) liegen < 1 uu auseinander, sind
	// aber geometrisch verschieden und duerfen nicht zusammengefasst
	// werden. 0,1 uu trennt sie (>= 0,6 uu Abstand) und vereinheitlicht
	// trotzdem Float-Reste beim Zurueckrechnen auf den Wandpunkt.
	FString QuantKey(const FVector& P)
	{
		return FString::FromInt(FMath::RoundToInt(P.X * 10.f)) + TEXT(",") + FString::FromInt(FMath::RoundToInt(P.Y * 10.f)) + TEXT(",") + FString::FromInt(FMath::RoundToInt(P.Z * 10.f));
	}
	FString EdgeKey(const FVector& A, const FVector& B)
	{
		const FString Ka = QuantKey(A), Kb = QuantKey(B);
		return Ka.Compare(Kb) < 0 ? Ka + TEXT("|") + Kb : Kb + TEXT("|") + Ka;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaGeometryDimensions, TEXT("Blechfussball.Arena.Dimensions"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFArenaGeometryDimensions::RunTest(const FString& Parameters)
{
	const FBFMeshSet Set = Build();
	const TArray<FBFMesh> All = Set.AllMeshes();
	TestTrue(TEXT("Alle Abschnitte vorhanden"), All.Num() == 8);
	for (int32 i = 0; i < All.Num(); ++i)
	{
		TestTrue(TEXT("Abschnitt nicht leer ") + FString::FromInt(i), !All[i].IsEmpty());
	}
	TestTrue(TEXT("Decke = 2048 (P13 Originalmass)"), Near(FieldHeight, 2048.f));
	TestTrue(TEXT("Gesamt-Dreieckszahl sinnvoll (> 100)"), Set.TriangleCount() > 100);

	// Ausdehnung ueber alle Abschnitte: X bis zu den Torrueckwaenden,
	// Y bis zu den Seitenwaenden, Z bis zur Decke.
	float MinX = TNumericLimits<float>::Max(), MaxX = TNumericLimits<float>::Min();
	float MinY = TNumericLimits<float>::Max(), MaxY = TNumericLimits<float>::Min();
	float MinZ = TNumericLimits<float>::Max(), MaxZ = TNumericLimits<float>::Min();
	for (const FBFMesh& M : All)
	{
		MinX = FMath::Min(MinX, MeshMinX(M)); MaxX = FMath::Max(MaxX, MeshMaxX(M));
		MinY = FMath::Min(MinY, MeshMinY(M)); MaxY = FMath::Max(MaxY, MeshMaxY(M));
		MinZ = FMath::Min(MinZ, MeshMinZ(M)); MaxZ = FMath::Max(MaxZ, MeshMaxZ(M));
	}
	TestTrue(TEXT("MinX = -6000 (Torraumtiefe, P13)"), Near(MinX, -(FieldHalfLength + GoalDepth)));
	TestTrue(TEXT("MaxX = +6000 (Torraumtiefe, P13)"), Near(MaxX, FieldHalfLength + GoalDepth));
	TestTrue(TEXT("MinY = -4096 (P13)"), Near(MinY, -FieldHalfWidth));
	TestTrue(TEXT("MaxY = +4096 (P13)"), Near(MaxY, FieldHalfWidth));
	TestTrue(TEXT("MinZ = 0"), Near(MinZ, 0.f));
	TestTrue(TEXT("MaxZ = FieldHeight (Decke 2048, P13)"), Near(MaxZ, FieldHeight));

	// P14: Ecken = 45-Grad-Ebene |X|+|Y| = CornerSum (8064) mit weichen
	// Uebergaengen (Bogenradius CornerJointRadius = 900) an Seiten- und
	// Stirnwand. Jeder Vertex der Corners liegt auf einem der beiden Boegen
	// je Ecke (Mitte (+-SideWallTangentX, +-(FieldHalfWidth-r)) bzw.
	// (+-(FieldHalfLength-r), +-EndWallTangentY)), keiner ausserhalb der
	// 45-Grad-Ebene. Die Tangentenpunkte auf Wand und Eckebene existieren.
	const float Xs = BFConfig::SideWallTangentX(); // 3595,208
	const float Yt = BFConfig::EndWallTangentY();  // 2571,208
	const float T1x = Xs + CornerJointRadius * 0.70710678f, T1y = FieldHalfWidth - CornerJointRadius + CornerJointRadius * 0.70710678f;
	const float T2x = FieldHalfLength - CornerJointRadius + CornerJointRadius * 0.70710678f, T2y = Yt + CornerJointRadius * 0.70710678f;
	bool bHasTangentSide = false, bHasTangentEnd = false, bHasBevelT1 = false, bHasBevelT2 = false;
	for (const FVector& P : Set.Corners.Vertices)
	{
		const float SX = P.X >= 0.f ? 1.f : -1.f;
		const float SY = P.Y >= 0.f ? 1.f : -1.f;
		const float AbsX = FMath::Abs(P.X), AbsY = FMath::Abs(P.Y);
		const float D1 = FVector2D(AbsX - Xs, AbsY - (FieldHalfWidth - CornerJointRadius)).Size();
		const float D2 = FVector2D(AbsX - (FieldHalfLength - CornerJointRadius), AbsY - Yt).Size();
		TestTrue(FString::Printf(TEXT("Eckpunkt auf Uebergangsbogen R=900 (%.2f, %.2f)"), AbsX, AbsY),
			Near(D1, CornerJointRadius, 0.2f) || Near(D2, CornerJointRadius, 0.2f));
		TestTrue(FString::Printf(TEXT("Eckpunkt nicht hinter der 45-Grad-Ebene (|X|+|Y|=%.2f <= %.2f)"), AbsX + AbsY, CornerSum),
			AbsX + AbsY <= CornerSum + 0.05f);
		(void)SX; (void)SY;
		if (Near(AbsX, Xs, 0.05f) && Near(AbsY, FieldHalfWidth, 0.05f)) bHasTangentSide = true;
		if (Near(AbsX, FieldHalfLength, 0.05f) && Near(AbsY, Yt, 0.05f)) bHasTangentEnd = true;
		if (Near(AbsX, T1x, 0.05f) && Near(AbsY, T1y, 0.05f)) bHasBevelT1 = true;
		if (Near(AbsX, T2x, 0.05f) && Near(AbsY, T2y, 0.05f)) bHasBevelT2 = true;
	}
	TestTrue(TEXT("Corners hat Vertices"), Set.Corners.Vertices.Num() > 0);
	TestTrue(TEXT("Ecke beruehrt Seitenwand bei (3595,208 / 4096)"), bHasTangentSide);
	TestTrue(TEXT("Ecke beruehrt Stirnwand bei (5120 / 2571,208)"), bHasTangentEnd);
	TestTrue(TEXT("45-Grad-Ebene beginnt am Bogen (T1)"), bHasBevelT1);
	TestTrue(TEXT("45-Grad-Ebene endet am Bogen (T2)"), bHasBevelT2);
	const float BevelLen = (FVector2D(T2x, T2y) - FVector2D(T1x, T1y)).Size();
	TestTrue(FString::Printf(TEXT("45-Grad-Ebene gerade 883,6 lang (%.2f)"), BevelLen), Near(BevelLen, 883.59f, 0.1f));
	// 4 Ecken * CornerSegments (2*CornerArcSegments+1 = 17) Kanten * 2 Quads (unter/ueber Torhoehe) * 2 Dreiecke.
	TestEqual(TEXT("Corners-Dreiecke = 4*CornerSegments*4"), Set.Corners.TriangleCount(), 4 * CornerSegments * 4);
	// Seitenwaende enden bei X = +-Xs, Stirnwaende bei Y = +-Yt.
	TestTrue(TEXT("SideWalls enden bei X=+-3595,208"), Near(MeshMaxX(Set.SideWalls), Xs, 0.1f) && Near(MeshMinX(Set.SideWalls), -Xs, 0.1f));
	TestTrue(TEXT("EndWalls enden bei Y=+-2571,208"), Near(MeshMaxY(Set.EndWalls), Yt, 0.1f) && Near(MeshMinY(Set.EndWalls), -Yt, 0.1f));

	// G3/P14: Torraum-Kollision ist ein abgerundeter Tunnel mit lichten
	// Massen = RL-Tormund: Breite GoalHalfWidth = 892,755, Hoehe GoalHeight =
	// 642,775, Eckenradius 130, Tiefe GoalDepth, Rueckwandrundung Rb 100.
	bool bGoalWidth = false, bGoalHeight = false;
	for (const FVector& P : Set.Goals.Vertices)
	{
		if (Near(FMath::Abs(P.Y), GoalHalfWidth, 0.01f)) bGoalWidth = true;
		if (Near(P.Z, GoalHeight, 0.01f)) bGoalHeight = true;
	}
	TestTrue(TEXT("Tunnel-Innenbreite = GoalHalfWidth 892,755 in Goals (P14)"), bGoalWidth);
	TestTrue(TEXT("Tunnel-Innenhoehe = GoalHeight 642,775 in Goals (P14)"), bGoalHeight);
	// P12j: Rampen-Endkappen am Torpfosten entfallen (Goals beginnt erst an
	// der Torlinie |X| >= FieldHalfLength); Rampen-Anfasung endet bei Z=0
	// am Torpfosten (FloorWallRamps hat Vertex |Y| = GoalHalfWidth, Z = 0).
	bool bNoRampCaps = true;
	for (const FVector& P : Set.Goals.Vertices)
	{
		if (FMath::Abs(P.X) < FieldHalfLength - 0.01f) bNoRampCaps = false;
	}
	TestTrue(TEXT("Goals ohne Rampen-Endkappen vor der Torlinie (P12j)"), bNoRampCaps);
	// Rundung laeuft um den Pfosten: volle Rampe an der Pfostenkante und Fuss
	// der Tunnelrundung (GoalHalfWidth - 130) auf der Torlinie.
	bool bFullAtPost = false, bTunnelFoot = false;
	for (const FVector& P : Set.FloorWallRamps.Vertices)
	{
		if (!Near(P.Z, 0.f, 0.01f)) continue;
		if (Near(FMath::Abs(P.X), FieldHalfLength - FloorWallRampRadius, 0.05f) && Near(FMath::Abs(P.Y), GoalHalfWidth, 0.05f)) bFullAtPost = true;
		if (Near(FMath::Abs(P.X), FieldHalfLength, 0.05f) && Near(FMath::Abs(P.Y), GoalHalfWidth - GoalInnerRampRadius, 0.05f)) bTunnelFoot = true;
	}
	TestTrue(TEXT("Rampe hat an der Pfostenkante volle Breite 256"), bFullAtPost);
	TestTrue(TEXT("Rundung schliesst an die Tunnelrundung an"), bTunnelFoot);
	TestTrue(TEXT("Torrueckwand bei |X| = 6000 (5120 + 880, P13)"), Near(MeshMaxX(Set.Goals), FieldHalfLength + GoalDepth) && Near(MeshMinX(Set.Goals), -(FieldHalfLength + GoalDepth)));
	for (const FVector& P : Set.EndWalls.Vertices)
	{
		if (Near(FMath::Abs(P.X), FieldHalfLength) && FMath::Abs(P.Y) < GoalHalfWidth - 0.5f && P.Z < GoalHeight - 0.5f)
		{
			TestTrue(TEXT("Endwand hat Vertex in der Toroeffnung"), false);
			return false;
		}
	}
	TestTrue(TEXT("Endwaende lassen Toroeffnung frei"), true);

	// Rampenparameter: Boden-Wand-Rampe endet auf Hoehe 256 und faengt
	// 256 vor der Wand an; Wand-Decke-Rampe (P14: Radius 512 aus dem
	// RL-Kollisionsmesh) endet auf der Decke und beginnt 2048 - 512 = 1536.
	TestTrue(TEXT("Boden-Wand-Rampe Radius 256"), Near(FloorWallRampRadius, 256.f));
	TestTrue(TEXT("Wand-Decke-Rampe Radius 512 (P14)"), Near(WallCeilingRampRadius, 512.f));
	TestTrue(TEXT("Wand-Decke-Rampe beginnt 512 unter der Decke (1536)"), Near(FieldHeight - WallCeilingRampRadius, 1536.f));
	TestTrue(TEXT("Boden-Wand-Rampe max Z = 256"), Near(MeshMaxZ(Set.FloorWallRamps), FloorWallRampRadius));
	TestTrue(TEXT("Boden-Wand-Rampe min Z = 0"), Near(MeshMinZ(Set.FloorWallRamps), 0.f));
	TestTrue(TEXT("Wand-Decke-Rampe max Z = 2048"), Near(MeshMaxZ(Set.WallCeilingRamps), FieldHeight));
	TestTrue(TEXT("Wand-Decke-Rampe min Z = 2048 - Radius"), Near(MeshMinZ(Set.WallCeilingRamps), FieldHeight - WallCeilingRampRadius));
	bool bFloorInset = false;
	for (const FVector& P : Set.FloorWallRamps.Vertices) if (Near(P.Z, 0.f) && Near(FMath::Abs(P.Y), FieldHalfWidth - FloorWallRampRadius)) bFloorInset = true;
	TestTrue(TEXT("Boden-Wand-Rampe startet Radius vor der Seitenwand"), bFloorInset);

	// Flaechen sinnvoll: Boden groesser als die verkleinerte Grundflaeche,
	// kleiner als die volle Rechteckflaeche zzgl. Tor-Auslaeufe.
	const float FloorArea = MeshArea(Set.Floor);
	AddInfo(TEXT("Bodenflaeche = ") + FString::SanitizeFloat(FloorArea));
	// Rechteck mit 45-Grad-Ecken (Uebergangsrunden) plus zwei Tor-Auslaeufe
	// (je 880 x 1785,51) minus Rampen-Einschnitt (256) - als Sanity-Schranke
	// 80M..90M (P14, gemessen 85,14M; P13-Viertelkreis lag hoeher).
	TestTrue(FString::Printf(TEXT("Bodenflaeche zwischen 80M und 90M (P14, Ist %.0f)"), FloorArea), FloorArea > 80000000.f && FloorArea < 90000000.f);
	TestTrue(TEXT("Deckenflaeche sinnvoll (> 60M)"), MeshArea(Set.Ceiling) > 60000000.f);
	TestTrue(TEXT("Rampenflaeche sinnvoll (> 1M)"), MeshArea(Set.FloorWallRamps) > 1000000.f && MeshArea(Set.WallCeilingRamps) > 1000000.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaGeometryNormals, TEXT("Blechfussball.Arena.Normals"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFArenaGeometryNormals::RunTest(const FString& Parameters)
{
	const FBFMeshSet Set = Build();
	const FVector Ref(0.f, 0.f, 300.f);
	int32 Checked = 0;
	for (const FBFMesh& M : Set.AllMeshes())
	{
		for (int32 i = 0; i + 2 < M.Indices.Num(); i += 3)
		{
			const FVector& A = M.Vertices[M.Indices[i]];
			const FVector& B = M.Vertices[M.Indices[i + 1]];
			const FVector& C = M.Vertices[M.Indices[i + 2]];
			const FVector Normal = (B - A).Cross(C - A);
			if (Normal.SizeSquared() < 1e-6f)
			{
				AddError(TEXT("Degeneriertes Dreieck gefunden"));
				return false;
			}
			const FVector Centroid = (A + B + C) / 3.f;
			if (Normal.Dot(Ref - Centroid) <= 0.f)
			{
				AddError(TEXT("Normale zeigt nach aussen: ") + A.ToString() + TEXT(" ") + B.ToString() + TEXT(" ") + C.ToString());
				return false;
			}
			++Checked;
		}
	}
	AddInfo(TEXT("Gepruefte Dreiecke: ") + FString::FromInt(Checked));
	TestTrue(TEXT("Alle Dreiecke geprueft"), Checked == Set.TriangleCount() && Checked > 100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaGeometrySeams, TEXT("Blechfussball.Arena.Seams"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFArenaGeometrySeams::RunTest(const FString& Parameters)
{
	const FBFMeshSet Set = Build();
	// Jede (quantisierte) Kante muss genau zweimal vorkommen: einmal in
	// jedem angrenzenden Dreieck. Einmalige Kanten = Luecke, dreifache =
	// Ueberlappung. So werden Luecken zwischen den benannten Abschnitten
	// (inkl. Rampen-Eck-Patches und Tor-Endkappen) nachgewiesen.
	TMap<FString, int32> EdgeCount;
	int32 TotalEdges = 0;
	// G3: Die Torraum-Kollision ist ein eigener, offener abgerundeter Tunnel
	// (Kapsel, nicht wasserdicht mit Boden/Stirnwand des Aussenraums) - Kanten
	// im Torbereich werden vom Naht-Abgleich ausgenommen; ueberall sonst gilt
	// weiter "jede Kante genau zweimal".
	auto InGoalZone = [](const FVector& P)
	{
		return FMath::Abs(P.X) >= FieldHalfLength - 0.01f
			&& FMath::Abs(P.Y) <= GoalHalfWidth + 0.01f
			&& P.Z <= GoalHeight + 0.01f;
	};
	int32 GoalEdgesSkipped = 0;
	for (const FBFMesh& M : Set.AllMeshes())
	{
		for (int32 i = 0; i + 2 < M.Indices.Num(); i += 3)
		{
			const FVector V[3] = { M.Vertices[M.Indices[i]], M.Vertices[M.Indices[i + 1]], M.Vertices[M.Indices[i + 2]] };
			for (int32 e = 0; e < 3; ++e)
			{
				if (InGoalZone(V[e]) && InGoalZone(V[(e + 1) % 3])) { ++GoalEdgesSkipped; continue; }
				EdgeCount.FindOrAdd(EdgeKey(V[e], V[(e + 1) % 3])) += 1;
				++TotalEdges;
			}
		}
	}
	AddInfo(TEXT("Torraum-Kanten vom Naht-Abgleich ausgenommen: ") + FString::FromInt(GoalEdgesSkipped));
	int32 Bad = 0;
	for (const TPair<FString, int32>& Pair : EdgeCount)
	{
		if (Pair.Value != 2)
		{
			++Bad;
			if (Bad <= 200) AddError(TEXT("Kante ") + Pair.Key + TEXT(" kommt ") + FString::FromInt(Pair.Value) + TEXT("-mal vor (erwartet 2)"));
		}
	}
	AddInfo(TEXT("Kanten: ") + FString::FromInt(EdgeCount.Num()) + TEXT(" unique, ") + FString::FromInt(TotalEdges) + TEXT(" Dreieckskanten, ") + FString::FromInt(Bad) + TEXT(" fehlerhaft"));
	TestTrue(TEXT("Keine Luecke/Ueberlappung: jede Kante genau zweimal"), Bad == 0);
	TestTrue(TEXT("Kanten-Abgleich ausgefuehrt"), EdgeCount.Num() > 50);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaGeometryDeterminism, TEXT("Blechfussball.Arena.Determinism"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFArenaGeometryDeterminism::RunTest(const FString& Parameters)
{
	const FBFMeshSet A = Build();
	const FBFMeshSet B = Build();
	TestTrue(TEXT("Deterministisch: Dreieckszahl"), A.TriangleCount() == B.TriangleCount());
	for (int32 i = 0; i < A.AllMeshes().Num(); ++i)
	{
		TestTrue(TEXT("Deterministisch: Abschnitt ") + FString::FromInt(i),
			A.AllMeshes()[i].Vertices.Num() == B.AllMeshes()[i].Vertices.Num() &&
			A.AllMeshes()[i].Indices == B.AllMeshes()[i].Indices);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaGeometryVisualRampClearance, TEXT("Blechfussball.Arena.VisualRampClearance"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFArenaGeometryVisualRampClearance::RunTest(const FString& Parameters)
{
	const FBFMeshSet Set = Build();
	// Am Uebergang Rampe -> Tortunnel (|X| = 5120) muss jeder Profilpunkt der
	// Rundung im Tunnel wieder vorkommen, sonst gibt es dort eine Stufe.
	int32 Checked = 0;
	for (const FVector& P : Set.FloorWallRamps.Vertices)
	{
		if (!Near(FMath::Abs(P.X), FieldHalfLength, 0.01f) || FMath::Abs(P.Y) > GoalHalfWidth - 0.01f) continue;
		bool bFound = false;
		for (const FVector& G : Set.Goals.Vertices) if (G.Equals(P, 0.05f)) { bFound = true; break; }
		TestTrue(FString::Printf(TEXT("Profilpunkt (%.1f, %.1f, %.1f) auch im Tunnel"), P.X, P.Y, P.Z), bFound);
		++Checked;
	}
	TestTrue(FString::Printf(TEXT("Uebergang geprueft (%d Punkte)"), Checked), Checked >= 4 * FloorWallRampSegments);
	TestTrue(TEXT("Radius 256 an der Stirnwand"), Near(GoalCornerRadius(0), FloorWallRampRadius, 0.01f));
	TestTrue(TEXT("Radius 130 im Tunnel"), Near(GoalCornerRadius(GoalCornerStations), GoalInnerRampRadius, 0.01f));

	// Keine Loecher rund um Pfosten und Tor: Strahlen aus Feld und Torraum in
	// alle Richtungen muessen immer eine Arenaflaeche treffen.
	int32 Holes = 0;
	const FVector Eyes[] = { FVector(4600.f, 700.f, 300.f), FVector(4950.f, 850.f, 420.f), FVector(5500.f, 300.f, 200.f), FVector(-4600.f, -700.f, 300.f), FVector(-5500.f, -300.f, 200.f) };
	const int32 NumRays = 6000;
	const TArray<FBFMesh> All = Set.AllMeshes();
	for (const FVector& Eye : Eyes)
	{
		for (int32 r = 0; r < NumRays; ++r)
		{
			const double Zd = 1.0 - 2.0 * (r + 0.5) / NumRays, Rd = FMath::Sqrt(1.0 - Zd * Zd), Ph = r * 2.399963229728653;
			const FVector D(Rd * FMath::Cos(Ph), Rd * FMath::Sin(Ph), Zd);
			bool bHit = false;
			for (const FBFMesh& M : All)
			{
				for (int32 i = 0; i + 2 < M.Indices.Num() && !bHit; i += 3)
				{
					const FVector& A = M.Vertices[M.Indices[i]];
					const FVector E1 = M.Vertices[M.Indices[i + 1]] - A, E2 = M.Vertices[M.Indices[i + 2]] - A;
					const FVector H = D.Cross(E2);
					const double Det = E1.Dot(H);
					if (FMath::Abs(Det) < 1e-9) continue;
					const FVector S = Eye - A;
					const double U = S.Dot(H) / Det;
					if (U < -1e-5 || U > 1.00001) continue;
					const FVector Q = S.Cross(E1);
					const double V = D.Dot(Q) / Det;
					if (V < -1e-5 || U + V > 1.00001) continue;
					bHit = E2.Dot(Q) / Det > 0.0;
				}
				if (bHit) break;
			}
			if (!bHit && ++Holes <= 10) AddInfo(FString::Printf(TEXT("Loch: von (%.0f, %.0f, %.0f) Richtung (%.3f, %.3f, %.3f)"), Eye.X, Eye.Y, Eye.Z, D.X, D.Y, D.Z));
		}
	}
	TestTrue(FString::Printf(TEXT("Keine Loecher um Pfosten und Tor (%d von %d Strahlen)"), Holes, 5 * NumRays), Holes == 0);
	return true;
}
