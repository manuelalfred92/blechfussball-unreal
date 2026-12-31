#include "BFCarActor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Math/RotationMatrix.h"
#include "BFConfig.h"
#include "BFDebug.h"
#include "BFPhysics.h"
#include "BFCarCatalog.h"
#include "BFSettings.h"

namespace
{
	// Sicht-Dachhoehe des Nutzer-Modells relativ zur Sichtmitte (Actor-Ursprung
	// seit P9-Feedback 11): Dach Z=+40,68 relativ zur Modellmitte
	// (81,4 cm ueber dem Boden = 23,69 ueber SimPos), P11-3 mit
	// CarVisualScale skaliert (44,75 ueber der Modellmitte). Fuer
	// NameTag/DebugBackendText oberhalb des sichtbaren Dachs.
	float CarVisualRoofZ()
	{
		return BFConfig::CarUserRoofZ * BFConfig::BFCarVisualScaleZRuntime();
	}

	// P11-2: Modell-Lokal-Wert V (relativ zur Modellmitte) als Kinder-
	// Versatz relativ zum Actor-Ursprung: Modus 1 Actor = SimPos, daher
	// +CarVisualOffset; Modus 0 Actor = Sichtmitte, daher unveraendert.
	FVector VisualChildLocal(const FVector& ModelLocal, bool bNewPivot)
	{
		return bNewPivot ? ModelLocal + BFConfig::BFCarVisualOffset() : ModelLocal;
	}

	// Hitbox-Klasse des Autos; die Modi 1/2 haben eine Form fuer alle.
	const BFConfig::FBFHitbox& ActiveHitbox(int32 Model)
	{
		return BFConfig::BFGetHitbox(GetBFHitboxMode() == 0 ? BFGetVisualCarModel(Model)->Hitbox : 0);
	}
}

ABFCarActor::ABFCarActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Movable);
	auto MakePack = [&](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* M = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		M->SetupAttachment(Root);
		M->SetMobility(EComponentMobility::Movable);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetGenerateOverlapEvents(false);
		M->SetVisibility(false);
		return M;
	};
	PackBody = MakePack(TEXT("PackBody"));
	PackWheels = { MakePack(TEXT("PackWheelFL")), MakePack(TEXT("PackWheelFR")), MakePack(TEXT("PackWheelRL")), MakePack(TEXT("PackWheelRR")) };
	FlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flame"));
	FlameMesh->SetupAttachment(Root);
	FlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlameMesh->SetVisibility(false);
	NameTag = CreateDefaultSubobject<UTextRenderComponent>(TEXT("NameTag"));
	NameTag->SetupAttachment(Root);
	NameTag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NameTag->SetHorizontalAlignment(EHTA_Center);
	NameTag->TextRenderColor = FColor::White;
	NameTag->WorldSize = 34.f;
	// TextRenderComponent liegt in der Y-Z-Ebene (Front +X). Die
	// Verfolgerkamera steht hinter dem Auto (-X) und sahe den Ruecken
	// gespiegelt: Yaw 180 dreht die Platte zur Rueckseite.
	NameTag->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	// Oberhalb des sichtbaren Dachs (Nutzer-Modell: 40,68 ueber der
	// Sichtmitte = Actor-Ursprung) + 8 uu.
	NameTag->SetRelativeLocation(FVector(0, 0, CarVisualRoofZ() + 8.f));
	// P8-Debug (bf.ShowHitbox): erst in BeginPlay mit Mesh/Material
	// versehen, hier nur anlegen + ausblenden. P12g: 12 Kanten je Box
	// (Modi 0/1) bzw. ShapeHullDebugEdgeCount (25) fuer die Huelle (Modus 2).
	const int32 DebugEdgeCapacity = FMath::Max(12 * 3, BFConfig::ShapeHullDebugEdgeCount);
	for (int32 i = 0; i < DebugEdgeCapacity; ++i)
	{
		UStaticMeshComponent* Edge = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("DebugEdge%d"), i));
		Edge->SetupAttachment(Root);
		Edge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Edge->SetGenerateOverlapEvents(false);
		Edge->SetVisibility(false);
		DebugHitboxEdges.Add(Edge);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* DW = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("DebugWheel%d"), i));
		DW->SetupAttachment(Root);
		DW->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DW->SetGenerateOverlapEvents(false);
		DW->SetVisibility(false);
		DebugWheels.Add(DW);
	}
	DebugBackendText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("DebugBackendText"));
	DebugBackendText->SetupAttachment(Root);
	DebugBackendText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DebugBackendText->SetHorizontalAlignment(EHTA_Center);
	DebugBackendText->TextRenderColor = FColor::Yellow;
	DebugBackendText->WorldSize = 22.f; // kleiner als NameTag, damit kein Ueberlappen
	// Wie NameTag: Front +X, Rueckseite (-X) zur Verfolgerkamera.
	DebugBackendText->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	DebugBackendText->SetVisibility(false);
}

void ABFCarActor::BeginPlay()
{
	Super::BeginPlay();
	// P12: Profil und Hitbox-Modus zuerst (auch auf Clients, idempotent),
	// damit Skalen/CenterZ unten das aktive Profil sehen.
	BFApplyPhysicsProfileFromCommandLine();
	BFApplyHitboxModeFromCommandLine();
	// P11-2: -bf.CarPivot einmal aus der Kommandozeile setzen (auch auf
	// Clients, wo es keinen GameMode gibt); idempotent, loggt nur einmal.
	BFApplyCarPivotFromCommandLine();
	const bool bNewPivot = GetBFCarPivot() != 0;
	const float SX = BFConfig::BFCarVisualScaleXRuntime();
	const float SZ = BFConfig::BFCarVisualScaleZRuntime();
	// Engine-PrimitiveMeshes (keine externen Assets): nur noch fuer
	// Debug-Overlays, Naben und Flamme.
	UStaticMesh* Box = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube"));
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder"));
	UStaticMesh* Sph = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere"));

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
	if (!Base) Base = UMaterial::GetDefaultMaterial(EMaterialDomain::MD_Surface);
	auto PaintStatic = [&](UStaticMeshComponent* C, FLinearColor Col, float Rough = 0.6f)
	{
		if (!C || !Base) return;
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
		C->SetMaterial(0, D);
		D->SetVectorParameterValue(TEXT("Color"), Col);
		D->SetScalarParameterValue(TEXT("Roughness"), Rough);
	};

	// Boost-Flamme (nur Darstellung) hinter dem Nutzer-Modell (Heck X=-95).
	// Modell-Lokal (-102, 0, -12-CarVisualCenterZ); Modus 1 mit
	// CarVisualOffset versetzt (Actor = SimPos).
	if (Sph)
	{
		FlameMesh->SetStaticMesh(Sph);
		FlameMesh->SetRelativeLocation(VisualChildLocal(FVector(-102.f * SX, 0.f, -12.f * SZ - BFConfig::BFCarVisualCenterZRuntime()), bNewPivot));
		FlameMesh->SetRelativeScale3D(FVector(1.2f, 0.5f, 0.5f) * SZ);
		PaintStatic(FlameMesh, FLinearColor(2.6f, 1.2f, 0.25f), 0.35f);
	}
	// P8-Debug-Komponenten: Kanten = Box-Mesh, Raeder = Zylinder wie die
	// echten (unskaliert, echte Physikmassen - s. UpdateCarDebug).
	if (Box && Cyl)
	{
		for (UStaticMeshComponent* Edge : DebugHitboxEdges)
		{
			Edge->SetStaticMesh(Box);
			BFPaintDebugMesh(Edge, FLinearColor(1.f, 1.f, 0.f));
		}
		for (UStaticMeshComponent* DW : DebugWheels)
		{
			DW->SetStaticMesh(Cyl);
			DW->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
			BFPaintDebugMesh(DW, FLinearColor(0.f, 1.f, 1.f));
		}
	}
	if (!PlayerNameText.IsEmpty()) NameTag->SetText(FText::FromString(PlayerNameText));
	// Issue #3: Namensschild-Groesse aus den Einstellungen (Standard 1,5x).
	if (NameTag) NameTag->SetWorldSize(BFNameTagWorldSize(G_BFSettings.NameTagScale));
	ApplyVisualChildOffsets(bNewPivot);
	SetTeamVisual(Team);
	ApplyCarModel();
}

void ABFCarActor::ApplyVisualChildOffsets(bool bNewPivot)
{
	// NameTag: 8 uu ueber dem sichtbaren Dach (Modell-Lokal +40,68).
	if (NameTag) NameTag->SetRelativeLocation(VisualChildLocal(FVector(0.f, 0.f, CarVisualRoofZ() + 8.f), bNewPivot));
	// DebugBackendText: ueber dem Namensschild; Abstand folgt dessen Groesse
	// (Issue #3), damit die beiden Texte auch bei grossem Schild nicht ueberlappen.
	const float TagSpacing = BFNameTagWorldSize(G_BFSettings.NameTagScale);
	if (DebugBackendText) DebugBackendText->SetRelativeLocation(VisualChildLocal(FVector(0.f, 0.f, CarVisualRoofZ() + 8.f + TagSpacing), bNewPivot));
}

// Issue #3: Namensschild-Groesse aus den Einstellungen uebernehmen (beim Spawn
// und sofort nach Aenderung im Einstellungsmenue).
void ABFCarActor::ApplyNameTagStyle()
{
	if (!NameTag) return;
	NameTag->SetWorldSize(BFNameTagWorldSize(G_BFSettings.NameTagScale));
	ApplyVisualChildOffsets(GetBFCarPivot() != 0);
}

FVector ABFCarActor::GetDisplayedSimPos() const
{
	// Umkehrung von BFCarActorOrigin: Modus 1 Actor = angezeigte SimPos
	// (Versatz tragen die Kinder); Modus 0 Actor = SimPos + (0,0,27,76)
	// in Welt-Hochachse.
	return GetBFCarPivot() != 0
		? GetActorLocation()
		: GetActorLocation() - FVector(0.f, 0.f, BFConfig::BFCarVisualCenterZRuntime());
}

FVector ABFCarActor::GetOrbitCenter() const
{
	return BFConfig::BFCameraOrbitCenter(GetDisplayedSimPos());
}

void ABFCarActor::OnRep_CarModel()
{
	ApplyCarModel();
}

void ABFCarActor::SetPreviewModel(int32 Model)
{
	// Issue #4 Garage: wechselt das Sichtmodell ohne Physik/Netz (nur Anzeige).
	// Namensschild und Debug-Anzeigen gehoeren nicht in die Vorschau.
	if (NameTag) { NameTag->SetText(FText::GetEmpty()); NameTag->SetVisibility(false); }
	if (DebugBackendText) DebugBackendText->SetVisibility(false);
	if (FlameMesh) FlameMesh->SetVisibility(false);
	CarModel = BFClampCarModel(Model);
	ApplyCarModel();
}

void ABFCarActor::ApplyCarModel()
{
	// Vor BeginPlay ist nichts zu tun: BeginPlay ruft am Ende selbst auf.
	if (!HasActorBegunPlay() && !IsActorBeginningPlay()) return;
	// Alle Modelle inkl. Standard (Index 0) laden ihr Paket aus /Game/Cars/Pack/<id>.
	const FBFCarModel* Model = BFGetVisualCarModel(CarModel);
	const TCHAR* TeamName = Team == 0 ? TEXT("blue") : TEXT("orange");
	auto Load = [&](const FString& Name)
	{
		return FString::Printf(TEXT("/Game/Cars/Pack/%s/%s.%s"), Model->Id, *Name, *Name);
	};
	UStaticMesh* Body = LoadObject<UStaticMesh>(nullptr, *Load(FString::Printf(TEXT("SM_%s_body"), Model->Id)));
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, *Load(FString::Printf(TEXT("MI_%s_%s"), Model->Id, TeamName)));
	static const TCHAR* WheelNames[4] = { TEXT("FL"), TEXT("FR"), TEXT("RL"), TEXT("RR") };
	UStaticMesh* Wheels[4] = {};
	bool bComplete = Body && Paint;
	for (int32 i = 0; i < 4; ++i)
	{
		Wheels[i] = LoadObject<UStaticMesh>(nullptr, *Load(FString::Printf(TEXT("SM_%s_wheel_%s"), Model->Id, WheelNames[i])));
		bComplete &= Wheels[i] != nullptr;
	}
	if (!bComplete)
	{
		bUsesPackModel = false;
		if (PackBody) PackBody->SetVisibility(false);
		for (UStaticMeshComponent* W : PackWheels) if (W) W->SetVisibility(false);
		UE_LOG(LogTemp, Error, TEXT("Auto %s unvollstaendig - kein Sichtmodell"), Model->Id);
		return;
	}
	bUsesPackModel = true;
	// Katalogmasse gelten fuer rl_nah; custom skaliert wie das Standard-Auto.
	const float S = BFConfig::BFCarFitHitboxActive() ? 1.f : BFConfig::BFCarVisualScaleRuntime() / 0.7f;
	const bool bNewPivot = GetBFCarPivot() != 0;
	const FVector Shift = bNewPivot ? FVector::ZeroVector : FVector(0.f, 0.f, -BFConfig::BFCarVisualCenterZRuntime());
	const BFConfig::FBFHitbox& Hitbox = ActiveHitbox(CarModel);
	const FVector Base = FVector(Hitbox.OffsetX, 0.f, Hitbox.FloorZ) + Shift;
	PackBody->SetStaticMesh(Body);
	PackBody->SetMaterial(0, Paint);
	PackBody->SetRelativeLocation(Base);
	PackBody->SetRelativeScale3D(FVector(S));
	PackBody->SetVisibility(true);
	for (int32 i = 0; i < 4; ++i)
	{
		PackWheels[i]->SetStaticMesh(Wheels[i]);
		PackWheels[i]->SetMaterial(0, Paint);
		PackWheels[i]->SetRelativeLocation(Base + FVector(Model->WheelX[i], Model->WheelY[i], Model->WheelZ[i]) * S);
		PackWheels[i]->SetRelativeScale3D(FVector(S));
		PackWheels[i]->SetVisibility(true);
	}
	const float RoofZ = Hitbox.FloorZ + Model->RoofZ * S;
	if (NameTag) NameTag->SetRelativeLocation(Shift + FVector(Hitbox.OffsetX, 0.f, RoofZ + 8.f));
	if (FlameMesh) FlameMesh->SetRelativeLocation(Base + FVector(-72.f, 0.f, 20.f) * S);
	UE_LOG(LogTemp, Log, TEXT("Auto geladen: %s (Slot %d, Team %d)"), Model->Id, Slot, Team);
}

void ABFCarActor::OnRep_Team()
{
	SetTeamVisual(Team);
}

void ABFCarActor::SetTeamVisual(int32 InTeam)
{
	Team = InTeam;
	if (NameTag) NameTag->TextRenderColor = InTeam == 0 ? FColor(80, 160, 255) : FColor(255, 150, 40);
	if (bUsesPackModel) ApplyCarModel(); // Team-Textur
}

void ABFCarActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABFCarActor, Slot);
	DOREPLIFETIME(ABFCarActor, Team);
	DOREPLIFETIME(ABFCarActor, CarModel);
	DOREPLIFETIME(ABFCarActor, SimPos);
	DOREPLIFETIME(ABFCarActor, SimVel);
	DOREPLIFETIME(ABFCarActor, SimRot);
	DOREPLIFETIME(ABFCarActor, SimAngVel);
	DOREPLIFETIME(ABFCarActor, SimBoost);
	DOREPLIFETIME(ABFCarActor, bSimActive);
	DOREPLIFETIME(ABFCarActor, bSimGrounded);
	DOREPLIFETIME(ABFCarActor, bSimSupersonic);
	DOREPLIFETIME(ABFCarActor, bSimBoosting);
	DOREPLIFETIME(ABFCarActor, SimRespawnTimer);
}

void ABFCarActor::SetSimState(const FVector& Pos, const FVector& Vel, const FQuat& Rot, const FVector& AngVel, float Boost, bool Active, bool Grounded, bool Supersonic, bool Boosting, float RespawnTimer)
{
	SimPos = Pos; SimVel = Vel;
	SimRot = Rot; SimAngVel = AngVel;
	SimBoost = Boost; bSimActive = Active; bSimGrounded = Grounded;
	bSimSupersonic = Supersonic; bSimBoosting = Boosting; SimRespawnTimer = RespawnTimer;
	if (GetNetMode() == NM_DedicatedServer) return;
	// Nur merken; die Anzeige setzt ABFGameMode::Tick je Bild per
	// ApplyRenderAlpha (auf Clients glaettet Tick).
	RenderInterp.Push(Pos, Rot, BFConfig::CarRenderSnapDistance);
}

void ABFCarActor::ApplyRenderAlpha(float Alpha)
{
	if (!RenderInterp.bValid) return;
	// P11-2: Modus 1 Actor-Ursprung = interpolierte SimPos (Kinder mit
	// CarVisualOffset), Modus 0 Sichtmitte in Welt-Hochachse.
	SetActorLocationAndRotation(BFConfig::BFCarActorOrigin(RenderInterp.Position(Alpha), GetBFCarPivot() != 0), RenderInterp.Rotation(Alpha));
}

void ABFCarActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_Client)
	{
		// Sanfte Interpolation zu repliziertem Zustand (kein Lockstep):
		// Position linear, Orientierung per Slerp auf die replizierte SimRot.
		// Ziel ist der modusabhaengige Actor-Ursprung (P11-2: Modus 1
		// SimPos, Modus 0 Sichtmitte).
		float Alpha = 1.f - FMath::Exp(-14.f * DeltaSeconds);
		const FVector Target = BFConfig::BFCarActorOrigin(SimPos, GetBFCarPivot() != 0);
		SetActorLocation(FMath::Lerp(GetActorLocation(), Target, Alpha));
		SetActorRotation(FRotator(FQuat::Slerp(GetActorTransform().GetRotation(), SimRot, Alpha)));
	}
	SetActorHiddenInGame(!bSimActive);
	// Boost-Flamme (nur Darstellung)
	if (FlameMesh)
	{
		bool bShow = bSimActive && bSimBoosting;
		if (FlameMesh->IsVisible() != bShow) FlameMesh->SetVisibility(bShow);
		if (bShow && GetWorld())
			FlameMesh->SetRelativeScale3D(FVector(1.1f + 0.3f * FMath::Abs(FMath::Sin(GetWorld()->GetTimeSeconds() * 22.f)), 0.5f, 0.5f) * BFConfig::BFCarVisualScaleZRuntime());
	}
	// Rollen der Raeder bei Bewegung (nur Darstellung): Achse Y, Vorzeichen vorwaerts
	const FBFCarModel* PackModel = bUsesPackModel ? BFGetVisualCarModel(CarModel) : nullptr;
	if (PackModel && bSimActive)
	{
		const float Vf = SimVel.Dot(SimRot.RotateVector(FVector(1.f, 0.f, 0.f)));
		PackSpinRad = FMath::Fmod(PackSpinRad + Vf * DeltaSeconds / (PackModel->WheelRadius * PackBody->GetRelativeScale3D().Z), 2.f * PI);
		for (UStaticMeshComponent* W : PackWheels) W->SetRelativeRotation(FQuat(FVector(0.f, 1.f, 0.f), PackSpinRad));
	}
	// P8: Hitbox-/Rad-Debug als sichtbare Komponenten (Sichtbarkeit +
	// Box-Geometrie je Backend pro Tick).
	UpdateCarDebug();
}

void ABFCarActor::UpdateCarDebug()
{
	const bool bShow = BFShowHitboxEnabled() && bSimActive && GetNetMode() != NM_DedicatedServer;
	for (UStaticMeshComponent* Edge : DebugHitboxEdges)
	{
		if (Edge && Edge->IsVisible() != bShow) Edge->SetVisibility(bShow);
	}
	for (UStaticMeshComponent* DW : DebugWheels)
	{
		if (DW && DW->IsVisible() != bShow) DW->SetVisibility(bShow);
	}
	if (bShow)
	{
		static bool bLoggedDebugShow = false;
		if (!bLoggedDebugShow)
		{
			bLoggedDebugShow = true;
			UE_LOG(LogTemp, Log, TEXT("P8-Debug: ShowHitbox aktiv (Slot %d, %d Kanten, %d Raeder, Kante0 sichtbar=%d, Backend=%s)"),
				Slot, DebugHitboxEdges.Num(), DebugWheels.Num(),
				(DebugHitboxEdges.Num() > 0 && DebugHitboxEdges[0]) ? DebugHitboxEdges[0]->IsVisible() : 0,
				GetBFPhysicsBackend() == EBFPhysBackend::RocketSim ? TEXT("rocketsim") : TEXT("legacy"));
		}
	}
	if (!bShow)
	{
		if (DebugBackendText && DebugBackendText->IsVisible()) DebugBackendText->SetVisibility(false);
		return;
	}
	// Aktive Kollisionsform in Fahrzeug-Lokal-Koordinaten (Actor = Pos):
	// RocketSim Modus 2 (P12g, rl_nah-Standard) = formnahe konvexe Huelle
	// aus BFConfig::BFGetShapeHullProfile, Modus 1 (P11-3, custom) =
	// Sichtmodell-passende Box 209x116,6x57,1, Modus 0 = versetzte
	// Box der Hitbox-Klasse, Legacy = 118x84x36 um Pos. Raeder wie Klasse.
	const bool bRocketSim = GetBFPhysicsBackend() == EBFPhysBackend::RocketSim;
	const int32 HitboxMode = GetBFHitboxMode();
	const bool bVisualHitbox = bRocketSim && HitboxMode == 1;
	const bool bShapeHitbox = bRocketSim && HitboxMode == 2;
	const BFConfig::FBFHitbox& Hitbox = ActiveHitbox(CarModel);
	const FVector BoxMid(Hitbox.OffsetX, 0.f, Hitbox.OffsetZ);
	const FVector BoxHalf(Hitbox.Length * 0.5f, Hitbox.Width * 0.5f, Hitbox.Height * 0.5f);
	const float T = 2.5f; // Kantenbalken-Dicke (uu)
	struct EdgeDef { FVector A; FVector B; };
	constexpr int32 MaxEdges = 36;
	EdgeDef Edges[MaxEdges];
	int32 EdgeCount = 0;
	// Debug-Overlays sind in echten SimPos-Koordinaten definiert (Hitbox um
	// den Physik-Ursprung). Modus 1/2 (P11-2): Actor = SimPos, daher direkt
	// die echten lokalen Werte ohne Ausgleich. Modus 0: Actor = Sichtmitte
	// SimPos + (0,0,CarVisualCenterZ) in der Welt-Hochachse, die
	// Actor-Rotation ist die angezeigte (interpolierte) SimRot; Welt =
	// ActorLoc + Rot * Local soll SimPos + Rot * HitboxLokal sein ->
	// Local = HitboxLokal - Rot^-1 * (0,0,CarVisualCenterZ). So liegen
	// die Kanten/Raeder auch bei Pitch/Roll exakt auf der Physik-Hitbox.
	const bool bNewPivot = GetBFCarPivot() != 0;
	const FVector DebugOffset = bNewPivot
		? FVector::ZeroVector
		: -GetActorQuat().UnrotateVector(FVector(0.f, 0.f, BFConfig::BFCarVisualCenterZRuntime()));
	if (bShapeHitbox)
	{
		// Huelle: Seitenketten links/rechts plus Querrippen an jedem Profilpunkt.
		constexpr int32 N = BFConfig::ShapeHullPointCount;
		FVector V[BFConfig::ShapeHullVertexCount];
		BFConfig::BFGetShapeHullVertices(V);
		for (int32 i = 0; i + 1 < N; ++i)
		{
			Edges[EdgeCount++] = { V[2 * i], V[2 * (i + 1)] };
			Edges[EdgeCount++] = { V[2 * i + 1], V[2 * (i + 1) + 1] };
		}
		for (int32 i = 0; i < N; ++i)
		{
			Edges[EdgeCount++] = { V[2 * i], V[2 * i + 1] };
		}
	}
	else
	{
		const FVector Min = bVisualHitbox
			? FVector(BFConfig::VisualHitboxMinX, -BFConfig::VisualHitboxHalfWidth, BFConfig::VisualHitboxMinZ)
			: bRocketSim
				? BoxMid - BoxHalf
				: FVector(-BFConfig::CarLength * 0.5f, -BFConfig::CarWidth * 0.5f, -BFConfig::CarHeight * 0.5f);
		const FVector Max = bVisualHitbox
			? FVector(BFConfig::VisualHitboxMaxX, BFConfig::VisualHitboxHalfWidth, BFConfig::VisualHitboxMaxZ)
			: bRocketSim
				? BoxMid + BoxHalf
				: FVector(BFConfig::CarLength * 0.5f, BFConfig::CarWidth * 0.5f, BFConfig::CarHeight * 0.5f);
		for (int32 iz = 0; iz < 2; ++iz)
		{
			for (int32 iy = 0; iy < 2; ++iy)
			{
				const float Y = iy ? Max.Y : Min.Y;
				const float Z = iz ? Max.Z : Min.Z;
				Edges[EdgeCount++] = { FVector(Min.X, Y, Z), FVector(Max.X, Y, Z) }; // X-Kanten
			}
		}
		for (int32 iz = 0; iz < 2; ++iz)
		{
			for (int32 ix = 0; ix < 2; ++ix)
			{
				const float X = ix ? Max.X : Min.X;
				const float Z = iz ? Max.Z : Min.Z;
				Edges[EdgeCount++] = { FVector(X, Min.Y, Z), FVector(X, Max.Y, Z) }; // Y-Kanten
			}
		}
		for (int32 iy = 0; iy < 2; ++iy)
		{
			for (int32 ix = 0; ix < 2; ++ix)
			{
				const float X = ix ? Max.X : Min.X;
				const float Y = iy ? Max.Y : Min.Y;
				Edges[EdgeCount++] = { FVector(X, Y, Min.Z), FVector(X, Y, Max.Z) }; // Z-Kanten
			}
		}
	}
	for (int32 i = 0; i < EdgeCount && i < DebugHitboxEdges.Num(); ++i)
	{
		UStaticMeshComponent* Edge = DebugHitboxEdges[i];
		if (!Edge) continue;
		const FVector Delta = Edges[i].B - Edges[i].A;
		const float Len = Delta.Size();
		if (Len < 1e-3f) continue;
		Edge->SetRelativeLocation((Edges[i].A + Edges[i].B) * 0.5f + DebugOffset);
		Edge->SetRelativeRotation(FRotationMatrix::MakeFromX(Delta / Len).ToQuat());
		Edge->SetRelativeScale3D(FVector(Len / 100.f, T / 100.f, T / 100.f));
	}
	// Nicht genutzte Kanten (andere Hitbox-Modi) ausblenden.
	for (int32 i = EdgeCount; i < DebugHitboxEdges.Num(); ++i)
	{
		if (UStaticMeshComponent* Edge = DebugHitboxEdges[i])
		{
			if (Edge->IsVisible()) Edge->SetVisibility(false);
		}
	}
	// Vier Raeder der Hitbox-Klasse (Sichtmodell, unabhaengig vom Backend), 3 uu
	// breiter als die echten Raeder, damit sie als Debug-Rahmen lesbar sind.
	const struct { float X, Y, Radius; } Wheels[4] = {
		{ Hitbox.FrontX,  Hitbox.FrontY, Hitbox.FrontRadius },
		{ Hitbox.FrontX, -Hitbox.FrontY, Hitbox.FrontRadius },
		{ Hitbox.RearX,   Hitbox.RearY,  Hitbox.RearRadius },
		{ Hitbox.RearX,  -Hitbox.RearY,  Hitbox.RearRadius },
	};
	for (int32 i = 0; i < DebugWheels.Num() && i < 4; ++i)
	{
		DebugWheels[i]->SetRelativeLocation(FVector(Wheels[i].X, Wheels[i].Y, Wheels[i].Radius + Hitbox.FloorZ) + DebugOffset);
		DebugWheels[i]->SetRelativeScale3D(FVector(Wheels[i].Radius / 50.f, Wheels[i].Radius / 50.f, (BFConfig::OctaneWheelWidth + 3.f) / 100.f));
	}
	// Backend nur am Slot-0-Auto (sonst Wiederholung).
	if (DebugBackendText)
	{
		const bool bSlot0 = Slot == 0;
		if (DebugBackendText->IsVisible() != bSlot0) DebugBackendText->SetVisibility(bSlot0);
		if (bSlot0)
		{
			DebugBackendText->SetText(FText::FromString(FString::Printf(TEXT("Backend: %s"), bRocketSim ? TEXT("rocketsim") : TEXT("legacy"))));
			// 34 uu ueber dem NameTag (sichtbares Dach + 8, relativ zur
			// Modellmitte) - kein Ueberlappen. Debug-Text folgt dem
			// sichtbaren Dach, die Hitbox-Geometrie oben bleibt in echten Maessen.
			DebugBackendText->SetRelativeLocation(VisualChildLocal(FVector(0.f, 0.f, CarVisualRoofZ() + 8.f + 34.f), bNewPivot));
		}
	}
}
