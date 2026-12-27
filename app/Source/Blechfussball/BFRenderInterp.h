#pragma once
#include "CoreMinimal.h"

// Anzeige-Interpolation zwischen den letzten beiden 60-Hz-Sim-Schritten
// (Standalone/Listen-Host; Clients glaetten weiter in Tick). Reine Optik:
// SimPos/SimRot, Physik und Replikation bleiben unveraendert. Die Anzeige
// liegt dadurch bis zu einen Sim-Schritt (16,7 ms) hinter der Simulation.
struct FBFRenderInterp
{
	FVector PrevPos = FVector::ZeroVector;
	FVector CurPos = FVector::ZeroVector;
	FQuat PrevRot = FQuat::Identity;
	FQuat CurRot = FQuat::Identity;
	bool bValid = false;

	// SnapDistance: groessere Spruenge (Reset, Kickoff, Respawn) werden nicht
	// interpoliert, sondern sofort uebernommen.
	void Push(const FVector& Pos, const FQuat& Rot, float SnapDistance)
	{
		const bool bSnap = !bValid || FVector::DistSquared(CurPos, Pos) > FMath::Square(SnapDistance);
		PrevPos = bSnap ? Pos : CurPos;
		PrevRot = bSnap ? Rot : CurRot;
		CurPos = Pos;
		CurRot = Rot;
		bValid = true;
	}
	FVector Position(float Alpha) const { return FMath::Lerp(PrevPos, CurPos, FMath::Clamp(Alpha, 0.f, 1.f)); }
	FQuat Rotation(float Alpha) const { return FQuat::Slerp(PrevRot, CurRot, FMath::Clamp(Alpha, 0.f, 1.f)); }
};
