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
	// benachbarte Bogen-Segmente (P9-Feedback 10) haben Outs, die nur um
	// 90/CornerSegments Grad differieren; ihre Rampen-Einschnittspunkte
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
	TestTrue(TEXT("Decke = 2355.2 (2048 * 1.15, P11-7)"), Near(FieldHeight, 2048.f * 1.15f));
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
	TestTrue(TEXT("MinX = -6900 (Torraumtiefe, P11-6)"), Near(MinX, -(FieldHalfLength + GoalDepth)));
	TestTrue(TEXT("MaxX = +6900 (Torraumtiefe, P11-6)"), Near(MaxX, FieldHalfLength + GoalDepth));
	TestTrue(TEXT("MinY = -4710.4 (P11-6)"), Near(MinY, -FieldHalfWidth));
	TestTrue(TEXT("MaxY = +4710.4 (P11-6)"), Near(MaxY, FieldHalfWidth));
	TestTrue(TEXT("MinZ = 0"), Near(MinZ, 0.f));
	TestTrue(TEXT("MaxZ = FieldHeight (Decke, P11-7)"), Near(MaxZ, FieldHeight));

	// Runde Ecken (P9-Feedback 10): alle Vertices der Corners liegen auf
	// dem Viertelkreis Radius CornerRadius um (SX*4563.2, SY*3385.6), und die
	// Tangenzpunkte sind exakt (4563.2, 4710.4) bzw. (5888, 3385.6) je Vorzeichen.
	bool bHasTangentSide = false, bHasTangentEnd = false;
	for (const FVector& P : Set.Corners.Vertices)
	{
		const float SX = P.X >= 0.f ? 1.f : -1.f;
		const float SY = P.Y >= 0.f ? 1.f : -1.f;
		const float Dist = FVector2D(P.X - SX * (FieldHalfLength - CornerRadius),
			P.Y - SY * (FieldHalfWidth - CornerRadius)).Size();
		TestTrue(TEXT("Eckpunkt auf Viertelkreis R=1324.8 (P11-6)"), Near(Dist, CornerRadius, 1.f));
		if (Near(FMath::Abs(P.X), FieldHalfLength - CornerRadius) && Near(FMath::Abs(P.Y), FieldHalfWidth)) bHasTangentSide = true;
		if (Near(FMath::Abs(P.X), FieldHalfLength) && Near(FMath::Abs(P.Y), FieldHalfWidth - CornerRadius)) bHasTangentEnd = true;
	}
	TestTrue(TEXT("Corners hat Vertices"), Set.Corners.Vertices.Num() > 0);
	TestTrue(TEXT("Ecke beruehrt Seitenwand bei X=4563.2, Y=4710.4"), bHasTangentSide);
	TestTrue(TEXT("Ecke beruehrt Stirnwand bei X=5888, Y=3385.6"), bHasTangentEnd);
	// 4 Ecken * CornerSegments Segmente * 2 Quads (unter/ueber Torhoehe) * 2 Dreiecke.
	TestTrue(TEXT("Corners-Dreiecke = 4*CornerSegments*4"), Set.Corners.TriangleCount() == 4 * CornerSegments * 4);
	// Seitenwaende enden bei X = +-4563.2, Stirnwaende bei Y = +-3385.6.
	TestTrue(TEXT("SideWalls enden bei X=+-4563.2"), Near(MeshMaxX(Set.SideWalls), FieldHalfLength - CornerRadius) && Near(MeshMinX(Set.SideWalls), -(FieldHalfLength - CornerRadius)));
	TestTrue(TEXT("EndWalls enden bei Y=+-3385.6"), Near(MeshMaxY(Set.EndWalls), FieldHalfWidth - CornerRadius) && Near(MeshMinY(Set.EndWalls), -(FieldHalfWidth - CornerRadius)));

	// G3: Torraum-Kollision ist ein abgerundeter Tunnel (Querschnitt wie die
	// Rahmen-Innenkante: Breite GoalHalfWidth-10 = 1016,66825, Hoehe
	// GoalHeight-10 = 632,775, Eckenradius 130, Tiefe GoalDepth, Rueckwand-
	// rundung Rb 100). Endwaende haben keine Vertices im Oeffnungsbereich.
	bool bGoalWidth = false, bGoalHeight = false;
	for (const FVector& P : Set.Goals.Vertices)
	{
		if (Near(FMath::Abs(P.Y), GoalHalfWidth - 10.f, 0.01f)) bGoalWidth = true;
		if (Near(P.Z, GoalHeight - 10.f, 0.01f)) bGoalHeight = true;
	}
	TestTrue(TEXT("Tunnel-Innenbreite GoalHalfWidth-10 = 1016,66825 in Goals (G3)"), bGoalWidth);
	TestTrue(TEXT("Tunnel-Innenhoehe GoalHeight-10 = 632,775 in Goals (G3)"), bGoalHeight);
	// P12j: Rampen-Endkappen am Torpfosten entfallen (Goals beginnt erst an
	// der Torlinie |X| >= FieldHalfLength); Rampen-Anfasung endet bei Z=0
	// am Torpfosten (FloorWallRamps hat Vertex |Y| = GoalHalfWidth, Z = 0).
	bool bNoRampCaps = true;
	for (const FVector& P : Set.Goals.Vertices)
	{
		if (FMath::Abs(P.X) < FieldHalfLength - 0.01f) bNoRampCaps = false;
	}
	TestTrue(TEXT("Goals ohne Rampen-Endkappen vor der Torlinie (P12j)"), bNoRampCaps);
	bool bTaperTip = false;
	for (const FVector& P : Set.FloorWallRamps.Vertices)
	{
		if (Near(P.Z, 0.f, 0.01f) && Near(FMath::Abs(P.Y), GoalHalfWidth, 0.01f)) bTaperTip = true;
	}
	TestTrue(TEXT("Rampen-Anfasung endet am Torpfosten (GoalHalfWidth, Z=0)"), bTaperTip);
	TestTrue(TEXT("Torrueckwand bei |X| = 6900 (5888 + 1012, P11-6)"), Near(MeshMaxX(Set.Goals), FieldHalfLength + GoalDepth) && Near(MeshMinX(Set.Goals), -(FieldHalfLength + GoalDepth)));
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
	// 256 vor der Wand an; Wand-Decke-Rampe endet auf der Decke und
	// beginnt 2048 - Radius unter der Decke.
	TestTrue(TEXT("Boden-Wand-Rampe Radius 256"), Near(FloorWallRampRadius, 256.f));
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
	// Rechteck mit runden Ecken plus zwei Tor-Auslaeufe (je 1012 x 2053,3365,
	// P11-6) minus Rampen-Einschnitt - als Sanity-Schranke 105M..120M.
	TestTrue(TEXT("Bodenflaeche zwischen 105M und 120M (P11-6)"), FloorArea > 105000000.f && FloorArea < 120000000.f);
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
	const FBFMesh Collision = Build().FloorWallRamps;
	const FBFMesh Visual = BuildVisualFloorWallRamps();
	TestTrue(TEXT("Sicht-Rampe nicht leer"), !Visual.IsEmpty() && Visual.TriangleCount() > 100);
	float CollMinAbsY = TNumericLimits<float>::Max();
	for (const FVector& P : Collision.Vertices) CollMinAbsY = FMath::Min(CollMinAbsY, FMath::Abs(P.Y));
	TestTrue(FString::Printf(TEXT("Kollision erreicht GoalHalfWidth (min|Y|=%.2f)"), CollMinAbsY), Near(CollMinAbsY, GoalHalfWidth, 0.05f));
	float VisMinAbsY = TNumericLimits<float>::Max();
	for (const FVector& P : Visual.Vertices) VisMinAbsY = FMath::Min(VisMinAbsY, FMath::Abs(P.Y));
	const float FrameOuterY = BFConfig::GoalFrameFootOuterY;
	TestTrue(FString::Printf(TEXT("Sicht-Rampe beginnt an Rahmen-Aussenkante (min|Y|=%.2f >= %.2f)"), VisMinAbsY, FrameOuterY), VisMinAbsY >= FrameOuterY - 0.05f);
	TestTrue(TEXT("Sicht-Rampe hat volle Hoehe 256"), MeshMaxZ(Visual) > 255.f);
	return true;
}
