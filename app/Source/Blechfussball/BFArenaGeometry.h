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
// Maße aus BFConfig (P11-6: Basismaesse mal ArenaHorizontalScale = 1,15):
// Stirnwaende X = +-5888, Seitenwaende Y = +-4710,4, Decke 2048, Ecken:
// Viertelkreis-Radius CornerRadius = 1324,8 (tangential an Seiten- und
// Stirnwand, Mittelpunkt (SX*(FieldHalfLength-CornerRadius),
// SY*(FieldHalfWidth-CornerRadius))), Tor: halbe Breite 1026,66825,
// Hoehe 642,775, Tiefe 1012.
// BFConfig::CornerSum (|X|+|Y| = 9273,6) gilt nur noch fuer die Legacy-Physik
// in BFSim::StepBall; die Arena-Geometrie benutzt den Rundungsbogen.
// Die Rampe Boden-Wand hat Radius ca. 256 (in RL nicht kreisfoermig, hier
// als Rundung mit Segmenten angenaehrt). Der Radius der Rampe Wand-Decke
// ist UNGEPRUEFT und als benannter Parameter gefuehrt.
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
	constexpr float WallCeilingRampRadius = 256.f; // UNGEPRUEFT (keine Quelle in REFERENZWERTE.md)
	constexpr int32 FloorWallRampSegments = 8;      // Rundungssegmente der Boden-Wand-Rampe
	constexpr int32 WallCeilingRampSegments = 8;    // Rundungssegmente der Wand-Decke-Rampe
	// P11-6: CornerRadius nur noch in BFConfig (1324,8 = 1152 * 1,15) -
	// hier kein Alias, damit `using namespace` beider Namespaces nicht
	// mehrdeutig wird. Aufrufer nutzen BFConfig::CornerRadius.
	constexpr int32 CornerSegments = 12;           // Bogensegmente je Ecke (Winkel 90 Grad -> 0 Grad)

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
	// SideWalls: Y = +-4710,4, X von -4563,2 bis +4563,2 (FieldHalfLength-CornerRadius).
	// EndWalls: X = +-5888 mit Toroeffnung, Y von -3385,6 bis +3385,6 (FieldHalfWidth-CornerRadius).
	// Corners: Viertelkreis-Boegen (CornerSegments je Ecke, Z Lo..GoalHeight
	// und GoalHeight..ZHi wie die anderen Waende). FloorWallRamps:
	// Boden-Wand-Rampen inkl.
	// Eck-Patches. WallCeilingRamps: Wand-Decke-Rampen inkl. Eck-Patches.
	// Goals: Torrueckwaende, -seiten, -decken und die End-Kappen der
	// Boden-Wand-Rampen an der Toroeffnung.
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
	// beginnt erst an der Aussenkante des Torrahmens (|Y| = GoalHalfWidth + 80)
	// und blendet ueber 64 uu weich in den Kollisionsradius ein; der
	// Rahmen-/LED-Fuss wird nicht mehr durchdrungen. Kollision/Export bleiben
	// unveraendert (Build().FloorWallRamps).
	FBFMesh BuildVisualFloorWallRamps();

	// P5a: Exportiert die fuer RocketSim noetigen Abschnitte (EndWalls,
	// Corners, FloorWallRamps, WallCeilingRamps, Goals) als eine .cmf-Datei
	// nach <TargetRootDir>\soccar\bf_arena_soccar_s115_h115.cmf (P11-6/P11-7:
	// versionierter Name, damit alte Caches nicht faelschlich geladen werden).
	// Boden, Decke und die Seitenwaende (RS: X = +-4710,4, Z = 0 / FieldHeight)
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
