#pragma once
#include "CoreMinimal.h"

class UWorld;

// Rasenhalme als instanzierte Geometrie (nur Optik, ohne Kollision).
// -bf.Rasen=0 schaltet sie ab.
namespace BFGrass
{
	void Build(UWorld* World);
}
