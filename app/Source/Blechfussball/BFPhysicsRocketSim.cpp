#include "BFPhysicsRocketSim.h"
#include "BFArenaGeometry.h"
#include "BFDebug.h"
#include "BFRocketSim.h"
#include "Misc/Paths.h"
#include "HAL/FileManagerGeneric.h"

namespace
{
	// --- BF <-> RS Vektor-Umrechnung: BF.X = RS.Y, BF.Y = -RS.X, BF.Z = RS.Z ---
	FVector RSToBFVec(const FVector& V) { return FVector(V.Y, -V.X, V.Z); }
	FVector BFToRSVec(const FVector& V) { return FVector(-V.Y, V.X, V.Z); }

	// Quaternion aus Basisvektoren (Spalten: X-Achse, Y-Achse, Z-Achse).
	FQuat QuatFromBasis(const FVector& XAxis, const FVector& YAxis, const FVector& ZAxis)
	{
		const float m00 = XAxis.X, m01 = YAxis.X, m02 = ZAxis.X;
		const float m10 = XAxis.Y, m11 = YAxis.Y, m12 = ZAxis.Y;
		const float m20 = XAxis.Z, m21 = YAxis.Z, m22 = ZAxis.Z;
		const float Trace = m00 + m11 + m22;
		FQuat Q = FQuat::Identity;
		if (Trace > 0.f)
		{
			const float s = FMath::Sqrt(Trace + 1.f) * 2.f;
			Q.X = (m21 - m12) / s;
			Q.Y = (m02 - m20) / s;
			Q.Z = (m10 - m01) / s;
			Q.W = 0.25f * s;
		}
		else if (m00 > m11 && m00 > m22)
		{
			const float s = FMath::Sqrt(1.f + m00 - m11 - m22) * 2.f;
			Q.X = 0.25f * s;
			Q.Y = (m01 + m10) / s;
			Q.Z = (m02 + m20) / s;
			Q.W = (m21 - m12) / s;
		}
		else if (m11 > m22)
		{
			const float s = FMath::Sqrt(1.f + m11 - m00 - m22) * 2.f;
			Q.X = (m01 + m10) / s;
			Q.Y = 0.25f * s;
			Q.Z = (m12 + m21) / s;
			Q.W = (m02 - m20) / s;
		}
		else
		{
			const float s = FMath::Sqrt(1.f + m22 - m00 - m11) * 2.f;
			Q.X = (m02 + m20) / s;
			Q.Y = (m12 + m21) / s;
			Q.Z = 0.25f * s;
			Q.W = (m10 - m01) / s;
		}
		return Q.GetNormalized();
	}

	// Orientierung ueber Basisvektoren: RS (Vorne/Rechts/Hoch) -> BF
	// (Vorne/Rechts/Hoch), damit lokale X = Vorne, Y = Rechts, Z = Hoch.
	FQuat RSToBFQuat(const FQuat& Q)
	{
		return QuatFromBasis(
			RSToBFVec(Q.RotateVector(FVector(1.f, 0.f, 0.f))),
			RSToBFVec(Q.RotateVector(FVector(0.f, 1.f, 0.f))),
			RSToBFVec(Q.RotateVector(FVector(0.f, 0.f, 1.f))));
	}

	FQuat BFToRSQuat(const FQuat& Q)
	{
		return QuatFromBasis(
			BFToRSVec(Q.RotateVector(FVector(1.f, 0.f, 0.f))),
			BFToRSVec(Q.RotateVector(FVector(0.f, 1.f, 0.f))),
			BFToRSVec(Q.RotateVector(FVector(0.f, 0.f, 1.f))));
	}

	float SanitizeAxis(float V)
	{
		return FMath::IsNaN(V) ? 0.f : FMath::Clamp(V, -1.f, 1.f);
	}

	float SanitizeBoost(float V)
	{
		return FMath::IsNaN(V) ? 0.f : FMath::Clamp(V, 0.f, 100.f);
	}

	FVector SanitizeVec(const FVector& V)
	{
		return FVector(FMath::IsNaN(V.X) ? 0.f : V.X, FMath::IsNaN(V.Y) ? 0.f : V.Y, FMath::IsNaN(V.Z) ? 0.f : V.Z);
	}
}

FBFPhysicsRocketSim::~FBFPhysicsRocketSim()
{
	if (ArenaHandle >= 0)
	{
		BFRS::DestroyArena(ArenaHandle);
		ArenaHandle = -1;
	}
	bInitialized = false;
}

bool FBFPhysicsRocketSim::Init(FString& OutError)
{
	if (IsInitialized()) { OutError.Reset(); return true; }
	// Mesh aus BFArenaGeometry exportieren, falls noch nicht vorhanden,
	// dann BFRS-Init (einmalig pro Prozess, Fehler -> false, kein Crash).
	const FString MeshRoot = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("BFRocketSim"), TEXT("meshes"));
	const FString MeshFile = FPaths::Combine(MeshRoot, TEXT("soccar"), TEXT("bf_arena_soccar_s100_h100_p14.cmf")); // P14: 45-Grad-Ecken, Tor exakt, Deckenrampe 512
	if (!FPaths::FileExists(MeshFile))
	{
		FString ExportError;
		if (!BFArenaGeometry::ExportRocketSimMesh(MeshRoot, ExportError))
		{
			OutError = ExportError;
			return false;
		}
	}
	if (!BFRS::Init(MeshRoot, OutError)) return false;
	// P9-Testknopf: Ballmasse-Skalierung VOR CreateArena setzen, damit
	// BFRS::CreateArena sie per MutatorConfig uebernimmt.
	BFRS::SetBallMassScale(GetBFBallMassScale());
	// P11-5-Testknopf: Schwerkraft-Skalierung ebenfalls VOR CreateArena.
	BFRS::SetGravityScale(GetBFGravityScale());
	// P11-7-Testknopf: Balltreffer-Skalierung ebenfalls VOR CreateArena.
	BFRS::SetBallHitScale(GetBFBallHitScale());
	// P11-3: Hitbox-Modus VOR AddCar uebergeben (AddOctaneCar liest ihn).
	BFRS::SetHitboxMode(GetBFHitboxMode());
	FString ArenaError;
	ArenaHandle = BFRS::CreateArena(120.f, &ArenaError);
	if (ArenaHandle < 0)
	{
		OutError = ArenaError;
		return false;
	}
	// P10b: effektive RocketSim-Werte einmalig nach CreateArena loggen
	// (aus Arena::GetMutatorConfig gelesen, keine eigenen Sollwerte).
	{
		BFRS::FBFRSMutatorConfig Eff;
		if (BFRS::GetEffectiveMutatorConfig(ArenaHandle, Eff))
		{
			UE_LOG(LogTemp, Log,
				TEXT("BFPhysicsRocketSim: effektive MutatorConfig Gravity=(%.2f, %.2f, %.2f) BallMass=%.4f BallRadius=%.4f BallDrag=%.4f BallMaxSpeed=%.1f BallWorldFriction=%.4f BallWorldRestitution=%.4f GoalBaseThresholdY=%.4f BallHitExtraForceScale=%.4f CarMass=%.1f JumpAccel=%.4f JumpImmediateForce=%.4f BoostAccelGround=%.4f BoostAccelAir=%.4f BoostUsedPerSecond=%.4f CarSpawnBoostAmount=%.4f"),
				Eff.Gravity.X, Eff.Gravity.Y, Eff.Gravity.Z, Eff.BallMass, Eff.BallRadius, Eff.BallDrag,
				Eff.BallMaxSpeed, Eff.BallWorldFriction, Eff.BallWorldRestitution, Eff.GoalBaseThresholdY, Eff.BallHitExtraForceScale,
				Eff.CarMass, Eff.JumpAccel, Eff.JumpImmediateForce, Eff.BoostAccelGround, Eff.BoostAccelAir,
				Eff.BoostUsedPerSecond, Eff.CarSpawnBoostAmount);
		}
	}
	bInitialized = true;
	OutError.Reset();
	return true;
}

bool FBFPhysicsRocketSim::AddCar(int32 Team, int32 Slot, int32 HitboxClass)
{
	if (!IsInitialized() || SlotToCarIndex.Contains(Slot)) return false;
	const int32 Index = BFRS::AddOctaneCar(ArenaHandle, Team, Slot, HitboxClass);
	if (Index < 0) return false;
	SlotToCarIndex.Add(Slot, Index);
	SlotToTeam.Add(Slot, Team);
	return true;
}

bool FBFPhysicsRocketSim::RemoveCar(int32 Slot)
{
	const int32* Index = SlotToCarIndex.Find(Slot);
	if (!IsInitialized() || !Index) return false;
	if (!BFRS::RemoveCar(ArenaHandle, *Index)) return false;
	// BFRS-Indizes der folgenden Autos sinken um 1.
	for (auto& Pair : SlotToCarIndex)
	{
		if (Pair.Key != Slot && Pair.Value > *Index) --Pair.Value;
	}
	SlotToCarIndex.Remove(Slot);
	SlotToTeam.Remove(Slot);
	return true;
}

int32 FBFPhysicsRocketSim::RemoveAllCars()
{
	TArray<int32> Slots;
	for (const auto& Pair : SlotToCarIndex) Slots.Add(Pair.Key);
	int32 Removed = 0;
	for (int32 Slot : Slots) if (RemoveCar(Slot)) ++Removed;
	return Removed;
}

void FBFPhysicsRocketSim::ResetKickoff(const TArray<FBFPhysCarState>& Cars, const FBFPhysBallState& Ball)
{
	if (!IsInitialized()) return;
	// Tor-Sperre, Restuebertrag und Kontakt-Merkliste zuruecksetzen und die
	// Ereignis-Warteschlange leeren: ein altes Tor darf nicht doppelt zaehlen.
	PendingEvents.Reset();
	bGoalLocked = false;
	StepRemainder = 0.f;
	BallContactEpisodes.Reset();
	for (const FBFPhysCarState& Car : Cars)
	{
		if (Car.Slot >= 0) SetCarState(Car.Slot, Car);
	}
	SetBallState(Ball);
	BFRS::ResetPads(ArenaHandle);
}

void FBFPhysicsRocketSim::SetCarInput(int32 Slot, const FBFInput& Input)
{
	const int32* Index = SlotToCarIndex.Find(Slot);
	if (!IsInitialized() || !Index) return;
	// Vorzeichen: Steer/Yaw/Roll direkt wie Legacy (Adapter-Tests pruefen
	// es gegen die Simulation). Pitch muss gespiegelt werden: RocketSim
	// nickt mit pitch=+1 nach OBEN (gemessen Forward.Z=+0.545 nach 0.3 s),
	// die BF-Konvention ist Pitch +1 = Nase runter (Forward.Z negativ).
	// P9-Testknopf Lenkung: Steer mit GetBFSteerScale() skalieren
	// (Standard 1.0 = RL); SanitizeAxis klemmt danach auf -1..1 und
	// bildet NaN auf 0 ab. Yaw/Roll/Pitch bleiben unverändert.
	BFRS::SetCarInput(ArenaHandle, *Index,
		SanitizeAxis(Input.Throttle), SanitizeAxis(Input.Steer * GetBFSteerScale()),
		SanitizeAxis(-Input.Pitch), SanitizeAxis(Input.Yaw), SanitizeAxis(Input.Roll),
		Input.Jump, Input.Boost, Input.Drift);
}

void FBFPhysicsRocketSim::Step(float Dt)
{
	if (!IsInitialized() || Dt <= 0.f) return;
	// Feste 1/120-s-Schritte mit Restuebertrag; maximal 8 pro Aufruf,
	// darueber hinaus wird der Ueberschuss verworfen (Nachhol-Obergrenze).
	StepRemainder += Dt;
	int32 Ticks = FMath::FloorToInt(StepRemainder * 120.f);
	if (Ticks > 8)
	{
		Ticks = 8;
		StepRemainder = 0.f;
	}
	else
	{
		StepRemainder -= (float)Ticks / 120.f;
	}
	if (Ticks <= 0) return;
	// BallHit-Erkennung (P7a): Ballzustand vor dem Schritt merken, danach
	// pro Slot CarState.ballHitInfo auswerten. Nur ein Auto, dessen
	// tickCountWhenHit sich geaendert hat, hat den Ball tatsaechlich
	// beruehrt (kein Naeherungs-Abstand mehr). Demoed-Autos melden nie.
	// Der Impuls kommt oft erst nach dem ersten Kontakt, darum
	// Peak-|Delta v| ueber die ganze Episode speichern und einmalig
	// melden, sobald Peak > 100 uu/s.
	FBFPhysBallState BallBefore;
	bool bHaveBallBefore = GetBallState(BallBefore);
	BFRS::Step(ArenaHandle, Ticks);
	// Zustände nach jedem Schritt neu abholen (RS aktualisiert einige
	// Felder erst in GetState) und wartende Ereignisse in BF-Form uebernehmen.
	for (auto& Pair : SlotToCarIndex)
	{
		BFRS::FBFRSMappedCar Ignored;
		BFRS::GetCarState(ArenaHandle, Pair.Value, Ignored);
	}
	BFRS::FBFRSBall IgnoredBall;
	BFRS::GetBallState(ArenaHandle, IgnoredBall);
	FBFPhysBallState BallAfter;
	if (GetBallState(BallAfter))
	{
		for (auto& Pair : SlotToCarIndex)
		{
			BFRS::FBFRSMappedCar S;
			if (!BFRS::GetCarState(ArenaHandle, Pair.Value, S)) continue;
			FBallContactEpisode& Ep = BallContactEpisodes.FindOrAdd(Pair.Key);
			// tickCountWhenHit wird bei jedem Kontakt-Tick neu gesetzt und
			// danach (isValid bleibt true) stehen gelassen. Eine Episode
			// sammelt daher nur die ersten 4 Step()-Aufrufe nach der
			// ersten Sichtung eines neuen Ticks: Danach ist der Impuls
			// abgeklungen und spaetere Ball-Aenderungen (z. B. durch ein
			// anderes Auto) duerfen nicht an dieses Auto gehoengen.
			if (!S.BallHitValid || S.BallHitTick == 0 || S.BallHitTick == ~0ULL || S.IsDemoed)
			{
				Ep = FBallContactEpisode();
				continue;
			}
			if (S.BallHitTick != Ep.LastHitTick)
			{
				Ep.bInContact = true;
				Ep.LastHitTick = S.BallHitTick;
				Ep.PeakStrength = 0.f;
				Ep.bEmitted = false;
				Ep.StepsSinceHit = 0;
			}
			else if (Ep.StepsSinceHit >= 4)
			{
				continue; // Episode geschlossen, warten auf neuen Tick.
			}
			++Ep.StepsSinceHit;
			if (bHaveBallBefore)
			{
				const float Delta = (BallAfter.Vel - BallBefore.Vel).Size();
				if (Delta > Ep.PeakStrength)
				{
					Ep.PeakStrength = Delta;
					Ep.PeakPos = RSToBFVec(S.BallHitPos);
				}
				if (Ep.PeakStrength > 100.f && !Ep.bEmitted)
				{
					FBFPhysEvent Hit;
					Hit.Type = EBFPhysEventType::BallHit;
					Hit.Slot = Pair.Key;
					Hit.Strength = Ep.PeakStrength;
					Hit.Pos = Ep.PeakPos;
					PendingEvents.Add(Hit);
					Ep.bEmitted = true;
				}
			}
		}
	}
	TArray<BFRS::FBFRSArenaEvent> RsEvents;
	BFRS::ConsumeEvents(ArenaHandle, RsEvents);
	for (const BFRS::FBFRSArenaEvent& Ev : RsEvents)
	{
		// Tor nur einmal je Ueberschreitung: Solange die Sperre aktiv ist
		// (bis zum naechsten ResetKickoff), werden Duplikate verworfen.
		if (Ev.Type == BFRS::EBFRSArenaEventType::Goal && bGoalLocked) continue;
		FBFPhysEvent Out;
		switch (Ev.Type)
		{
		case BFRS::EBFRSArenaEventType::Goal:
			Out.Type = EBFPhysEventType::Goal;
			bGoalLocked = true;
			Out.Pos = BallAfter.Pos;
			break;
		case BFRS::EBFRSArenaEventType::Bump: Out.Type = EBFPhysEventType::Bump; break;
		case BFRS::EBFRSArenaEventType::Demolition: Out.Type = EBFPhysEventType::Demolition; break;
		case BFRS::EBFRSArenaEventType::PadPickup: Out.Type = EBFPhysEventType::PadPickup; break;
		}
		Out.Team = Ev.Team;
		Out.PadIndex = Ev.PadIndex;
		// BFRS-Index -> Slot zurueckrechnen.
		for (auto& Pair : SlotToCarIndex)
		{
			if (Pair.Value == Ev.CarIndex) Out.Slot = Pair.Key;
			if (Pair.Value == Ev.OtherCarIndex) Out.OtherSlot = Pair.Key;
		}
		PendingEvents.Add(Out);
	}
}

bool FBFPhysicsRocketSim::GetCarState(int32 Slot, FBFPhysCarState& Out)
{
	const int32* Index = SlotToCarIndex.Find(Slot);
	if (!IsInitialized() || !Index) return false;
	BFRS::FBFRSMappedCar S;
	if (!BFRS::GetCarState(ArenaHandle, *Index, S)) return false;
	Out.Slot = Slot;
	const int32* Team = SlotToTeam.Find(Slot);
	Out.Team = Team ? *Team : -1;
	Out.Pos = RSToBFVec(S.Position);
	Out.Rot = RSToBFQuat(S.Rotation);
	Out.Vel = RSToBFVec(S.Velocity);
	Out.AngVel = RSToBFVec(S.AngularVelocity);
	Out.Boost = SanitizeBoost(S.Boost);
	Out.bGrounded = S.IsOnGround;
	Out.bSupersonic = S.IsSupersonic;
	Out.bBoosting = S.IsBoosting;
	Out.bHasJumped = S.HasJumped;
	Out.bHasFlipped = S.HasFlipped;
	Out.bIsDemoed = S.IsDemoed;
	return true;
}

bool FBFPhysicsRocketSim::SetCarState(int32 Slot, const FBFPhysCarState& State)
{
	const int32* Index = SlotToCarIndex.Find(Slot);
	if (!IsInitialized() || !Index) return false;
	return BFRS::SetCarState(ArenaHandle, *Index,
		BFToRSVec(SanitizeVec(State.Pos)), BFToRSQuat(State.Rot),
		BFToRSVec(SanitizeVec(State.Vel)), BFToRSVec(SanitizeVec(State.AngVel)), SanitizeBoost(State.Boost));
}

bool FBFPhysicsRocketSim::GetBallState(FBFPhysBallState& Out)
{
	if (!IsInitialized()) return false;
	BFRS::FBFRSBall S;
	if (!BFRS::GetBallState(ArenaHandle, S)) return false;
	Out.Pos = RSToBFVec(S.Position);
	Out.Rot = RSToBFQuat(S.Rotation);
	Out.Vel = RSToBFVec(S.Velocity);
	Out.AngVel = RSToBFVec(S.AngularVelocity);
	return true;
}

bool FBFPhysicsRocketSim::SetBallState(const FBFPhysBallState& State)
{
	if (!IsInitialized()) return false;
	return BFRS::SetBallState(ArenaHandle,
		BFToRSVec(SanitizeVec(State.Pos)), BFToRSQuat(State.Rot),
		BFToRSVec(SanitizeVec(State.Vel)), BFToRSVec(SanitizeVec(State.AngVel)));
}

bool FBFPhysicsRocketSim::GetPads(TArray<FBFPhysPadState>& Out)
{
	if (!IsInitialized()) return false;
	TArray<BFRS::FBFRSBoostPad> RsPads;
	if (!BFRS::GetPads(ArenaHandle, RsPads)) return false;
	Out.Reset();
	Out.Reserve(RsPads.Num());
	for (const BFRS::FBFRSBoostPad& P : RsPads)
	{
		FBFPhysPadState Pad;
		Pad.Pos = RSToBFVec(P.Position);
		Pad.bBig = P.Big;
		Pad.bActive = P.Active;
		Pad.Cooldown = P.Cooldown;
		Out.Add(Pad);
	}
	return true;
}

bool FBFPhysicsRocketSim::GetEffectiveMutatorConfig(BFRS::FBFRSMutatorConfig& Out) const
{
	if (!IsInitialized()) return false;
	return BFRS::GetEffectiveMutatorConfig(ArenaHandle, Out);
}

bool FBFPhysicsRocketSim::SetDemolitionEnabled(bool bEnabled)
{
	if (!IsInitialized()) return false;
	return BFRS::SetDemoEnabled(ArenaHandle, bEnabled);
}

TArray<FBFPhysEvent> FBFPhysicsRocketSim::ConsumeEvents()
{
	TArray<FBFPhysEvent> Result = PendingEvents;
	PendingEvents.Reset();
	return Result;
}
