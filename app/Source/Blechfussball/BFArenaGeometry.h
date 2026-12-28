#pragma once
#include "CoreMinimal.h"
#include "BFConfig.h"

// P3 - Arena-Geometrie: eine Quelle fuer Kollision UND Sichtbild.
//
// BFArenaGeometry::Build() erzeugt die Arena als benannte Abschnitte
// (FBFMeshSet). Die Funktionen sind rein und weltunabhaengig: keine
// UWorld, keine Komponenten, nur Punkte und Dreiecke in den Koordinaten
// des Projekts (X = Laenge, Tore bei +-FieldHalfLength; Y = Breite; Z = Hoehe).
//
// Maße aus BFConfig (P13: Originalmass, ArenaHorizontalScale = 1,0; P14:
// RL-Form): Stirnwaende X = +-5120, Seitenwaende Y = +-4096, Decke 2048.
// Ecken = 45-Grad-Ebenen |X|+|Y| = CornerSum (8064; Abschnitt CornerCut =
// 1152 je Wand, RLBot-Wiki) mit weichen Uebergaengen: je Ecke zwei
// 45-Grad-Boegen mit Radius CornerJointRadius = 900
// (Seitenwand -> Eckebene und Eckebene -> Stirnwand, tangential). Der
// gerade Teil der Eckebene ist 1152*sqrt2 - 2*900*tan(22,5 Grad) = 883,6
// lang; tangentiale Endpunkte: Seitenwand |X| = 5120-1152-900*(sqrt2-1) =
// 3595,2, Stirnwand |Y| = 4096-1152-900*(sqrt2-1) = 2571,2.
// Tor: Oeffnung exakt RL-Tormund, halbe Breite 892,755, Hoehe 642,775,
// Tiefe 880; Torraum-Tunnel mit gerader Innenbreite/-hoehe = Tormund und
// innerem Eckenradius 130.
// Die Rampe Boden-Wand hat Radius ca. 256 (in RL nicht kreisfoermig, hier
// als Rundung mit Segmenten angenaehrt). Die Rampe Wand-Decke hat Radius
// 512 (Messung aus dem RL-Kollisionsmesh, subtr-actor/rlrml).
//
// P5 exportiert spaeter die fuer RocketSim noetigen Teile aus den
// einzelnen Abschnitten; die von RocketSim selbst als Ebenen gelieferten
// Teile (Boden, Decke, X-Waende) muessen dort also nicht doppelt
// uebergeben werden. Hier wird ein vollstaendiges, lueckenloses Mesh
// ohne Doppelungen erzeugt: benachbarte Abschnitte teilen sich exakt
// dieselben Kantenpunkte (gleiche Positionen, keine Ueberlappung).
// Alle Dreiecksnormalen zeigen ins Spielfeld (bzw. in den Torraum).

namespace BFArenaGeometry
{
	// Benannte Parameter (REFERENZWERTE.md, s. o.)
	constexpr float FloorWallRampRadius = 256.f;    // ca. 256, in RL nicht kreisfoermig
	constexpr float WallCeilingRampRadius = 512.f;  // P14: 512 aus RL-Kollisionsmesh (War 256, ungeprueft)
	constexpr int32 FloorWallRampSegments = 8;      // Rundungssegmente der Boden-Wand-Rampe
	constexpr int32 WallCeilingRampSegments = 8;    // Rundungssegmente der Wand-Decke-Rampe
	// P14: Ecken = 45-Grad-Ebene mit zwei Uebergangsboegen (45 Grad je Bogen).
	// CornerArcSegments = Segmente je Uebergangsbogen; der Fruehere 90-Grad-
	// Viertelkreis (CornerSegments = 12) ist ersetzt.
	constexpr int32 CornerArcSegments = 8;
	constexpr int32 CornerSegments = 2 * CornerArcSegments + 1; // Kanten je Ecke (Bogen + Ebene + Bogen) = 17

	// Wandfuss-Umriss (Grundriss) im Uhrzeigersinn von +Z gesehen (A -> B),
	// wie die Ecken in WallEdges() aufeinanderfolgen. Out = normierte, nach
	// aussen zeigende Normale.
	// bSide = gerade Seitenwand (Y = +-FieldHalfWidth), bEnd = gerade
	// Stirnwand (X = +-FieldHalfLength); alles andere sind Eckkanten
	// (Uebergangsboegen und 45-Grad-Ebene). Eine gemeinsame Quelle fuer
	// Geometrie, Sichtwaende (BFArena.cpp) und Kamera (BFCameraRig.h).
	struct FBFWallOutlineEdge
	{
		FVector2D A;
		FVector2D B;
		FVector2D Out;
		bool bSide = false;
		bool bEnd = false;
	};
	TArray<FBFWallOutlineEdge> BuildWallOutline();

	// Ein Mesh-Abschnitt: gemeinsame Eckpunkte (dedupliziert) + Indexliste
	// (jeweils drei Indizes pro Dreieck, gegen den Uhrzeigersinn bezogen
	// auf die ins Spielfeld zeigende Normale).
	struct FBFMesh
	{
		TArray<FVector> Vertices;
		TArray<int32> Indices;

		int32 TriangleCount() const { return Indices.Num() / 3; }
		bool IsEmpty() const { return Indices.IsEmpty() || Vertices.IsEmpty(); }
	};

	// Die Arena in benannten Abschnitten, damit P5 und G3 sie einzeln nutzen
	// koennen. Floor/Ceiling: Grundflaeche inkl. Torauslaeufe bzw. Dach.
	// SideWalls: Y = +-4096, X von -3595,2 bis +3595,2 (FieldHalfLength -
	// CornerCut - CornerJointRadius*(sqrt2-1)).
	// EndWalls: X = +-5120 mit Toroeffnung (exakt +-GoalHalfWidth, Z < GoalHeight),
	// Y von -2571,2 bis +2571,2 (FieldHalfWidth - CornerCut - ...).
	// Corners: je Ecke zwei Uebergangsboegen (CornerArcSegments Segmente,
	// Radius CornerJointRadius) und die 45-Grad-Ebene |X|+|Y| = CornerSum
	// (Z Lo..GoalHeight und GoalHeight..ZHi wie die anderen Waende). FloorWallRamps:
	// Boden-Wand-Rampen inkl.
	// Eck-Patches. WallCeilingRamps: Wand-Decke-Rampen inkl. Eck-Patches.
	// Goals: Torraum-Tunnel (Rueckwand-Cap, Seiten, Decke) mit Innenmassen
	// = Tormund; End-Kappen der Boden-Wand-Rampen sind seit P12j entfallen.
	struct FBFMeshSet
	{
		FBFMesh Floor;
		FBFMesh Ceiling;
		FBFMesh SideWalls;
		FBFMesh EndWalls;
		FBFMesh Corners;
		FBFMesh FloorWallRamps;
		FBFMesh WallCeilingRamps;
		FBFMesh Goals;

		TArray<FBFMesh> AllMeshes() const
		{
			return { Floor, Ceiling, SideWalls, EndWalls, Corners, FloorWallRamps, WallCeilingRamps, Goals };
		}

		int32 TriangleCount() const
		{
			int32 Total = 0;
			for (const FBFMesh& M : AllMeshes()) Total += M.TriangleCount();
			return Total;
		}
	};

	// Erzeugt die komplette Arena-Geometrie (deterministisch).
	FBFMeshSet Build();

	// R (Nutzerfeedback Uebergang am Torpfosten): Nur-Sicht-Variante der
	// Boden-Wand-Rampen. Wie Build().FloorWallRamps, aber die Tor-Anfasung
	// beginnt erst an der Aussenkante des Torrahmens (BFConfig::
	// GoalFrameFootOuterY, P14 1112,755) und blendet ueber 96 uu weich in
	// den Kollisionsradius ein; der Rahmen-/LED-Fuss wird nicht mehr
	// durchdrungen. Kollision/Export bleiben unveraendert (Build().FloorWallRamps).
	FBFMesh BuildVisualFloorWallRamps();

	// P5a: Exportiert die fuer RocketSim noetigen Abschnitte (EndWalls,
	// Corners, FloorWallRamps, WallCeilingRamps, Goals) als eine .cmf-Datei
	// nach <TargetRootDir>\soccar\bf_arena_soccar_s100_h100_p14.cmf (P14:
	// versionierter Name, damit der P13-Cache mit runden Ecken nicht geladen wird).
	// Boden, Decke und die Seitenwaende (RS: X = +-4096, Z = 0 / FieldHeight)
	// liefert RocketSim als
	// Ebenen und werden nicht exportiert. Format wie
	// CollisionMeshFile::ReadFromStream: int32 Dreieckszahl, int32
	// Punktzahl, Dreiecke (3 x int32), Punkte (3 x float). Punkte in
	// Bullet-Einheiten (uu / 50) mit der Rotation RS.x = -BF.Y,
	// RS.y = BF.X, RS.z = BF.Z (Rotation mit Determinante +1, die
	// ins-Feld-gerichteten Normalen bleiben erhalten). Gibt false mit
	// OutError zurueck, wenn das Schreiben fehlschlaegt.
	bool ExportRocketSimMesh(const FString& TargetRootDir, FString& OutError);
}
