#pragma once
#include "CoreMinimal.h"

class UWorld;

// Rasenhalme als instanzierte Geometrie (nur Optik, ohne Kollision).
// -bf.Rasen=0 schaltet sie ab. Detailstufe (L2): Niedrig = aus, Mittel = weniger Halme.
namespace BFGrass
{
	void Build(UWorld* World);
	// Alte Halme (Actor-Tag BFGrass) entfernen und mit der aktuellen Detailstufe
	// neu aufbauen; fuer das Speichern im Grafikmenue.
	void Rebuild(UWorld* World);
}
