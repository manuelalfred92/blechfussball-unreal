#pragma once
#include "CoreMinimal.h"
#include "Math/RotationMatrix.h"
#include "BFConfig.h"

// P11-1: weltfreie Kamera-Rechnung fuer die Ballkamera und die
// stufenlose Arenaklemmung der Autokamera. Keine UObject-/World-,
// keine Rendering-Abhaengigkeiten: nur FVector/FMath, damit die
// Rechnung in Automation-Tests direkt ueberprueft werden kann.
// Referenzrechnung: .ai/plan/p11/kamera_regel.js (Funktion neu),
// Parameter EM=48, LM=200, M=20.
//
// Wandfix (P11-1-Nachtrage): Die Kamera rechnet nicht mehr immer
// mit der Welt-Hochachse. Aus der angezeigten Fahrzeuglage kommt
// ein weicher lokaler Hochvektor U (nur im Bodenkontakt, wenn das
// Fahrzeug kippt); auf ebener Fahrbahn ist U == Welt-Hochachse
// und das Verhalten ist numerisch unveraendert. Ball- und
// Autokamera arbeiten in der Ebene senkrecht zu U, der Blick
// wird vektorell auf K um die Richtung zum Fokus geklemmt und
// die Rotation aus Blickrichtung und U gebildet. Es wird nie
// eine Position ausserhalb der Arena oder ein Abstand 0
// erzwungen (siehe ClampToInterior / InteriorFallbackPosition).
namespace BFCameraRig
{
	constexpr float WallMargin = 20.f;              // M: Rand zur Arenagrenze
	constexpr float MinCameraLength = 200.f;        // LM: Mindestabstand zu F
	constexpr float ShortLengthThreshold = 300.f;   // unter 300: steiler stellen
	constexpr float MaxPreferredElevationDeg = 48.f; // EM
	constexpr float MinElevationDeg = -5.f;
	constexpr float BallFocusZOffset = 20.f;        // F = Orbitzentrum + U*20
	constexpr float SmoothingRate = 10.f;           // 1-exp(-10*dt), wie bisher

	inline float Hypot(float A, float B) { return FMath::Sqrt(A * A + B * B); }

	// UE 5.9: FMath::Dot gibt es nicht (FVector ist double) - DotProduct.
	inline double DotP(const FVector& A, const FVector& B) { return FVector::DotProduct(A, B); }

	// P14: Abstand zur naechsten Wand im Grundriss (45-Grad-Ecken mit
	// Uebergangsrunden wie BFArenaGeometry): X,Y sind auf (|X|,|Y|) gefaltet
	// (>= 0). Liefert den vorzeichenbehafteten Abstand (positiv innen) und
	// die nach aussen zeigende Einheitsnormale in der gefalteten Ecke.
	inline void HorizontalWallFold(float X, float Y, float& OutDist, FVector2D& OutNormal)
	{
		const float L = BFConfig::FieldHalfLength;
		const float W = BFConfig::FieldHalfWidth;
		float Best = W - Y;
		FVector2D N(0.f, 1.f);
		if (L - X < Best) { Best = L - X; N = FVector2D(1.f, 0.f); }
		const float DBevel = (BFConfig::CornerSum - X - Y) * 0.70710678f;
		if (DBevel < Best) { Best = DBevel; N = FVector2D(0.70710678f, 0.70710678f); }
		const float r = BFConfig::CornerJointRadius;
		const float T = BFConfig::CornerTangentLength();
		// Bogen 1 (Seitenwand -> Eckebene), Sektor 45..90 Grad.
		{
			const float Dx = X - (L - BFConfig::CornerCut - T);
			const float Dy = Y - (W - r);
			if (Dx >= 0.f && Dy >= Dx)
			{
				const float Len = Hypot(Dx, Dy);
				const float D = r - Len;
				if (D < Best)
				{
					Best = D;
					N = Len > 1e-4f ? FVector2D(Dx / Len, Dy / Len) : FVector2D(0.f, 1.f);
				}
			}
		}
		// Bogen 2 (Eckebene -> Stirnwand), Sektor 0..45 Grad.
		{
			const float Dx = X - (L - r);
			const float Dy = Y - (W - BFConfig::CornerCut - T);
			if (Dx >= 0.f && Dy >= 0.f && Dy <= Dx)
			{
				const float Len = Hypot(Dx, Dy);
				const float D = r - Len;
				if (D < Best)
				{
					Best = D;
					N = Len > 1e-4f ? FVector2D(Dx / Len, Dy / Len) : FVector2D(1.f, 0.f);
				}
			}
		}
		OutDist = Best;
		OutNormal = N;
	}

	// Spielfeld-Innenraum mit Rand M (Z >= M*0.75, Abstand zur Wand >= M).
	inline bool InsideField(const FVector& P, float Margin = WallMargin)
	{
		if (P.Z < Margin * 0.75f || P.Z > BFConfig::FieldHeight - Margin) return false;
		float D = 0.f;
		FVector2D N;
		HorizontalWallFold(FMath::Abs(P.X), FMath::Abs(P.Y), D, N);
		return D >= Margin;
	}

	// Torraum (beide Tore): erlaubtes Kameravolumen im Tor. Oeffnung an
	// |X| = FieldHalfLength, Rueckwand bei FieldHalfLength + GoalDepth,
	// Breite +-GoalHalfWidth, Hoehe GoalHeight. Der Torraum schliesst mit
	// Rand M an das Spielfeld an (X >= FieldHalfLength - M), damit die
	// Kamera hinter der Torlinie im Tor bleiben kann statt an die Linie
	// geklemmt zu werden. Sonst wuerde der Fokus an die Torlinie springen
	// und die Kamera vor dem Auto landen (Auto nicht mehr sichtbar).
	inline bool InsideGoal(const FVector& P, float Margin = WallMargin)
	{
		const float X = FMath::Abs(P.X);
		const float Y = FMath::Abs(P.Y);
		return X >= BFConfig::FieldHalfLength - Margin
			&& X <= BFConfig::FieldHalfLength + BFConfig::GoalDepth - Margin
			&& Y <= BFConfig::GoalHalfWidth - Margin
			&& P.Z >= Margin * 0.75f && P.Z <= BFConfig::GoalHeight - Margin;
	}

	// Innenraum = Spielfeld ODER Torraum, mit Rand M.
	inline bool InsideArena(const FVector& P, float Margin = WallMargin)
	{
		return InsideField(P, Margin) || InsideGoal(P, Margin);
	}

	// Klemmt einen Punkt in den Spielfeld-Innenraum (InsideField mit Rand M).
	// P14: Projektion entlang der Wandnormale bis Abstand >= M (konvexer
	// Grundriss aus Geraden und Kreisboegen mit Radius > M).
	inline FVector ClampToField(const FVector& P, float Margin = WallMargin)
	{
		FVector C(
			FMath::Clamp(P.X, -(BFConfig::FieldHalfLength - Margin), BFConfig::FieldHalfLength - Margin),
			FMath::Clamp(P.Y, -(BFConfig::FieldHalfWidth - Margin), BFConfig::FieldHalfWidth - Margin),
			FMath::Clamp(P.Z, Margin * 0.75f, BFConfig::FieldHeight - Margin));
		const float SX = C.X < 0.f ? -1.f : 1.f;
		const float SY = C.Y < 0.f ? -1.f : 1.f;
		float X = FMath::Abs(C.X);
		float Y = FMath::Abs(C.Y);
		for (int32 i = 0; i < 16; ++i)
		{
			float D = 0.f;
			FVector2D N;
			HorizontalWallFold(X, Y, D, N);
			if (D >= Margin - 1e-3f) break;
			const float Push = Margin - D;
			X = FMath::Max(0.f, X - N.X * Push);
			Y = FMath::Max(0.f, Y - N.Y * Push);
		}
		C.X = SX * X;
		C.Y = SY * Y;
		return C;
	}

	// Klemmt einen Punkt in den Torraum der Seite mit demselben Vorzeichen
	// von X (X zwischen FieldHalfLength - M und FieldHalfLength + GoalDepth - M).
	inline FVector ClampToGoal(const FVector& P, float Margin = WallMargin)
	{
		const float Sign = P.X < 0.f ? -1.f : 1.f;
		const float MinX = BFConfig::FieldHalfLength - Margin;
		const float MaxX = BFConfig::FieldHalfLength + BFConfig::GoalDepth - Margin;
		return FVector(
			Sign * FMath::Clamp(FMath::Abs(P.X), MinX, MaxX),
			FMath::Clamp(P.Y, -(BFConfig::GoalHalfWidth - Margin), BFConfig::GoalHalfWidth - Margin),
			FMath::Clamp(P.Z, Margin * 0.75f, BFConfig::GoalHeight - Margin));
	}

	// Klemmt einen Punkt in den Innenraum (Spielfeld oder Torraum) und
	// waehlt bei Punkten ausserhalb den naechstgelegenen gueltigen Kandidaten.
	// Wird benutzt, wenn Fokus/Zentrum ausserhalb liegt, statt eine
	// Kamera-Position ausserhalb der Arena zu erzwingen.
	inline FVector ClampToInterior(const FVector& P, float Margin = WallMargin)
	{
		if (InsideArena(P, Margin)) return P;
		const FVector Field = ClampToField(P, Margin);
		const FVector Goal = ClampToGoal(P, Margin);
		return (Field - P).SizeSquared() <= (Goal - P).SizeSquared() ? Field : Goal;
	}

	// UCameraComponent::FieldOfView ist die horizontale Oeffnung.
	inline float VerticalHalfFovRad(float HorizontalFovDeg, float AspectRatio)
	{
		const float Aspect = AspectRatio > 0.1f ? AspectRatio : 16.f / 9.f;
		return FMath::Atan(FMath::Tan(FMath::DegreesToRadians(HorizontalFovDeg) * 0.5f) / Aspect);
	}
	inline float VerticalFovDeg(float HorizontalFovDeg, float AspectRatio)
	{
		return FMath::RadiansToDegrees(VerticalHalfFovRad(HorizontalFovDeg, AspectRatio)) * 2.f;
	}
	// K: Pitch-Halbweite, damit das Auto hoechstens 80 % unter der Bildmitte liegt.
	inline float PitchClampHalfWidthDeg(float HorizontalFovDeg, float AspectRatio)
	{
		return FMath::RadiansToDegrees(FMath::Atan(0.8f * FMath::Tan(VerticalHalfFovRad(HorizontalFovDeg, AspectRatio))));
	}

	// Weiche Hochachse aus der Fahrzeuglage: nur im Bodenkontakt
	// kippt U von der Welt-Hochachse zum Fahrzeug-Up (CarUp.Z <= 0.3
	// voll, >= 0.7 gar nicht). In der Luft/bei Flips bleibt U die
	// Welt-Hochachse, damit die Kamera nicht mitkippt.
	inline FVector EffectiveUp(const FVector& CarUp, bool bGrounded)
	{
		if (!bGrounded || CarUp.SizeSquared() < 1e-6f) return FVector::UpVector;
		const FVector Up = CarUp.GetSafeNormal(1e-6, FVector::UpVector);
		const float WallFactor = FMath::Clamp((0.7f - Up.Z) / 0.7f, 0.f, 1.f);
		if (WallFactor <= 0.f) return FVector::UpVector;
		if (WallFactor >= 1.f) return Up;
		return FMath::Lerp(FVector::UpVector, Up, WallFactor).GetSafeNormal(1e-6, FVector::UpVector);
	}

	// Orthonormale Basis der Ebene senkrecht zu U: A aus der
	// Projektion der Welt-X-Achse (Fallback Welt-Y, falls U fast
	// parallel zu X), B = U x A. Fuer U=(0,0,1) ist A=X, B=Y, d. h.
	// der lokale Gierwinkel ist dann der weltuebliche Yaw.
	inline void BuildBasis(const FVector& U, FVector& OutA, FVector& OutB)
	{
		const FVector Up = U.GetSafeNormal(1e-6, FVector::UpVector);
		FVector A = FVector(1.f, 0.f, 0.f) - Up * DotP(FVector(1.f, 0.f, 0.f), Up);
		if (A.SizeSquared() < 0.01f)
		{
			A = FVector(0.f, 1.f, 0.f) - Up * DotP(FVector(0.f, 1.f, 0.f), Up);
		}
		OutA = A.GetSafeNormal(1e-6, FVector(1.f, 0.f, 0.f));
		OutB = Up.Cross(OutA).GetSafeNormal(1e-6, FVector(0.f, 1.f, 0.f));
	}

	// Position auf der Kugel um Focus in der Ebene senkrecht zu U:
	// Focus - Dir*cos(e)*L + U*sin(e)*L.
	inline FVector PositionAtDir(const FVector& Focus, const FVector& Dir, const FVector& U,
		float ElevationRad, float Length)
	{
		return Focus - Dir * (FMath::Cos(ElevationRad) * Length) + U * (FMath::Sin(ElevationRad) * Length);
	}

	// Position auf der Kugel um Focus, entgegen der horizontalen Richtung
	// YawRad (Kamera hinter dem Orbitzentrum), Hoehenwinkel ElevationRad.
	inline FVector PositionAt(const FVector& Focus, float YawRad, float ElevationRad, float Length)
	{
		return PositionAtDir(Focus, FVector(FMath::Cos(YawRad), FMath::Sin(YawRad), 0.f),
			FVector::UpVector, ElevationRad, Length);
	}

	// P12-Nachtrag Kamerawinkel (CameraAngle, Grad): Blickrichtung um AngleDeg
	// nach unten (positiv, steiler) bzw. oben (negativ, flacher) neigen, in
	// der Ebene aus horizontaler Blickrichtung und Hochachse U. AngleDeg 0
	// liefert die Richtung unveraendert (bisheriges Verhalten exakt).
	inline FVector PitchLookDirection(const FVector& DirIn, const FVector& U, float AngleDeg)
	{
		const FVector Dir = DirIn.GetSafeNormal(1e-6, FVector(1.f, 0.f, 0.f));
		if (FMath::Abs(AngleDeg) < 1e-6f) return Dir;
		const FVector Up = U.SizeSquared() > 1e-6f ? U.GetSafeNormal(1e-6, FVector::UpVector) : FVector::UpVector;
		const FVector HorizRaw = Dir - Up * DotP(Dir, Up);
		if (HorizRaw.SizeSquared() < 1e-4f) return Dir; // fast senkrecht: unveraendert
		const FVector Horiz = HorizRaw.GetSafeNormal();
		const float PitchRad = FMath::Asin(FMath::Clamp(DotP(Dir, Up), -1.f, 1.f));
		const float NewPitch = FMath::Clamp(PitchRad - FMath::DegreesToRadians(AngleDeg),
			FMath::DegreesToRadians(-89.f), FMath::DegreesToRadians(89.f));
		return (Horiz * FMath::Cos(NewPitch) + Up * FMath::Sin(NewPitch)).GetSafeNormal(1e-6, Dir);
	}

	// Groesster Abstand <= MaxLength, dessen Position noch in der Arena
	// liegt (Bisektion, 20 Iterationen wie in der Referenz). Liegt Focus
	// selbst ausserhalb, bleibt das Ergebnis 0; Aufrufer klemmen den
	// Fokus vorher in den Innenraum und nutzen den Innenraum-Fallback.
	inline float MaxInsideLengthDir(const FVector& Focus, const FVector& Dir, const FVector& U,
		float ElevationRad, float MaxLength)
	{
		if (MaxLength <= 0.f) return 0.f;
		if (InsideArena(PositionAtDir(Focus, Dir, U, ElevationRad, MaxLength))) return MaxLength;
		float Lo = 0.f, Hi = MaxLength;
		for (int32 i = 0; i < 20; ++i)
		{
			const float Mid = (Lo + Hi) * 0.5f;
			if (InsideArena(PositionAtDir(Focus, Dir, U, ElevationRad, Mid))) Lo = Mid; else Hi = Mid;
		}
		return Lo;
	}

	inline float MaxInsideLength(const FVector& Focus, float YawDeg, float ElevationDeg, float MaxLength)
	{
		return MaxInsideLengthDir(Focus, FVector(FMath::Cos(FMath::DegreesToRadians(YawDeg)),
			FMath::Sin(FMath::DegreesToRadians(YawDeg)), 0.f), FVector::UpVector,
			FMath::DegreesToRadians(ElevationDeg), MaxLength);
	}

	// Dokumentierter Innenraum-Fallback: keine erzwungene Position
	// ausserhalb der Arena und kein Abstand 0. Zuerst wird ein
	// Abstand (200, dann kleiner) ueber alle Hoehenwinkel in der
	// Dir/U-Ebene gesucht, danach ein Schritt von 10 uu in eine der
	// Basisrichtungen, geklemmt in den Innenraum.
	inline FVector InteriorFallbackPosition(const FVector& Focus, const FVector& Dir, const FVector& U)
	{
		const float OneDeg = FMath::DegreesToRadians(1.f);
		for (float TryLength : { MinCameraLength, 100.f, 50.f, 25.f, 10.f, 5.f, 1.f })
		{
			for (float ElevDeg = -89.f; ElevDeg <= 89.f + 1e-6f; ElevDeg += 1.f)
			{
				const FVector P = PositionAtDir(Focus, Dir, U, ElevDeg * OneDeg, TryLength);
				if (InsideArena(P)) return P;
			}
		}
		FVector A, B;
		BuildBasis(U, A, B);
		const FVector Up = U.GetSafeNormal(1e-6, FVector::UpVector);
		FVector Best = Focus;
		float BestDist = 0.f;
		for (const FVector Step : { Up, -Up, A, -A, B, -B })
		{
			const FVector C = ClampToInterior(Focus + Step * 10.f);
			const float Dist = (C - Focus).Size();
			if (Dist > BestDist) { BestDist = Dist; Best = C; }
		}
		return Best;
	}

	// P15b (Referenzvideo 28.12.2026, Ballkamera): An der Wand bleibt die
	// Hochachse Welt-oben und der Abstand erhalten; die Kamera faehrt dafuer
	// durch die Seiten-/Stirnwand nach draussen. BallCamOutside begrenzt das
	// auf den freien Streifen vor den Tribuenen (Innenkante 450 uu hinter der
	// Wand, BFArena.cpp). Boden und Decke bleiben Grenzen. Steht der Fokus im
	// Torraum, gilt weiter der bisherige Innenraum.
	constexpr float BallCamOutside = 420.f;
	inline bool BallCamFocusInGoal(const FVector& Focus)
	{
		// Erst hinter der Torlinie: der an der Stirnwand geklemmte Fokus liegt
		// bei FieldHalfLength - WallMargin und zaehlt noch zum Feld.
		return FMath::Abs(Focus.X) > BFConfig::FieldHalfLength;
	}
	inline bool InsideBallCamVolume(const FVector& P, const FVector& Focus)
	{
		if (InsideArena(P)) return true;
		if (BallCamFocusInGoal(Focus)) return false;
		if (P.Z < WallMargin * 0.75f || P.Z > BFConfig::FieldHeight - WallMargin) return false;
		float D = 0.f;
		FVector2D N;
		HorizontalWallFold(FMath::Abs(P.X), FMath::Abs(P.Y), D, N);
		return D >= -BallCamOutside;
	}
	// Wie MaxInsideLengthDir, aber im Ballkamera-Volumen.
	inline float MaxBallCamLengthDir(const FVector& Focus, const FVector& Dir, const FVector& U,
		float ElevationRad, float MaxLength)
	{
		if (MaxLength <= 0.f) return 0.f;
		if (InsideBallCamVolume(PositionAtDir(Focus, Dir, U, ElevationRad, MaxLength), Focus)) return MaxLength;
		float Lo = 0.f, Hi = MaxLength;
		for (int32 i = 0; i < 20; ++i)
		{
			const float Mid = (Lo + Hi) * 0.5f;
			if (InsideBallCamVolume(PositionAtDir(Focus, Dir, U, ElevationRad, Mid), Focus)) Lo = Mid; else Hi = Mid;
		}
		return Lo;
	}

	inline float WrapAngleDeg(float Deg)
	{
		while (Deg <= -180.f) Deg += 360.f;
		while (Deg > 180.f) Deg -= 360.f;
		return Deg;
	}

	// Orthonormale Kamera-Basis aus Blickrichtung und Hoch-Hinweis.
	// Right = U x Forward (ausser bei fast paralleler Blickrichtung,
	// dann Achse mit kleinstem |Skalarprodukt| als Hinweis).
	inline void BuildCameraBasis(const FVector& ForwardIn, const FVector& UpHint,
		FVector& OutRight, FVector& OutUp)
	{
		const FVector Forward = ForwardIn.GetSafeNormal(1e-6, FVector::UpVector);
		const FVector Up = UpHint.SizeSquared() > 1e-6f ? UpHint.GetSafeNormal(1e-6, FVector::UpVector) : FVector::UpVector;
		FVector Right;
		if (FMath::Abs(DotP(Up, Forward)) < 0.99f)
		{
			Right = Up.Cross(Forward);
		}
		else
		{
			// Blick fast parallel zu U: stabile willkuerliche Querachse.
			FVector Axis = FVector(1.f, 0.f, 0.f);
			float Best = FMath::Abs(DotP(Axis, Forward));
			for (const FVector Candidate : { FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, 1.f) })
			{
				const float D = FMath::Abs(DotP(Candidate, Forward));
				if (D < Best) { Best = D; Axis = Candidate; }
			}
			Right = Axis.Cross(Forward);
		}
		OutRight = Right.GetSafeNormal(1e-6, FVector(1.f, 0.f, 0.f));
		OutUp = Forward.Cross(OutRight).GetSafeNormal(1e-6, FVector::UpVector);
	}

	// Kamera-Rotation aus Blickrichtung und Hoch-Hinweis U, damit die
	// Wand-/Deckenansicht nicht rollt oder umkippt.
	inline FRotator CameraRotationFromLook(const FVector& LookDir, const FVector& UpHint)
	{
		if (LookDir.SizeSquared() < 1e-6f) return FRotator::ZeroRotator;
		const FVector Forward = LookDir.GetSafeNormal();
		FVector Right, CamUp;
		BuildCameraBasis(Forward, UpHint, Right, CamUp);
		return FRotationMatrix::MakeFromXY(Forward, Right).Rotator();
	}

	// Vektorielle Slerp-Klemmung: Want auf hoechstens MaxAngleRad
	// Abstand zu ToFocus (beide normiert), sonst unveraendert.
	inline FVector ClampLookDirection(const FVector& Want, const FVector& ToFocus, float MaxAngleRad)
	{
		const float Angle = FMath::Acos(FMath::Clamp(DotP(Want, ToFocus), -1.f, 1.f));
		if (Angle <= MaxAngleRad || Angle < 1e-6f) return Want;
		if (Angle > UE_DOUBLE_PI - 1e-4) return ToFocus; // entgegengesetzt: willkuerliche Ebene, Fokus sicher
		const float SinAngle = FMath::Sin(Angle);
		if (FMath::Abs(SinAngle) < 1e-6f) return ToFocus;
		const float T = (Angle - MaxAngleRad) / Angle; // Anteil Richtung ToFocus
		return (Want * (FMath::Sin(Angle * (1.f - T)) / SinAngle)
			+ ToFocus * (FMath::Sin(Angle * T) / SinAngle)).GetSafeNormal(1e-6, Want);
	}

	struct FBallCameraResult
	{
		FVector Focus = FVector::ZeroVector; // F (immer im Innenraum)
		FVector Position = FVector::ZeroVector; // Zielposition (ungeglaettet, in der Arena)
		float YawDeg = 0.f;            // Gierwinkel im lokalen Dir/U-Rahmen (flach == Welt-Yaw)
		float ElevationDeg = 0.f;      // Hoehenwinkel e der Zielposition (relativ zu U)
		float Length = 0.f;            // Abstand |Position - F| (> 0, Ziel >= 200)
		float PitchDeg = 0.f;          // Welt-Pitch der geklemmten Blickrichtung (flach == bisher)
		float VerticalFovDeg = 0.f;
		float PitchClampDeg = 0.f;     // K
		FVector Up = FVector::UpVector;   // weiche Hochachse U
		FVector Dir = FVector(1.f, 0.f, 0.f); // Richtung Fokus -> Ball, Ebene senkrecht zu U
		FVector BasisA = FVector(1.f, 0.f, 0.f);
		FVector BasisB = FVector(0.f, 1.f, 0.f);
		FVector LookDir = FVector(1.f, 0.f, 0.f); // geklemmte Blickrichtung (normiert)
		float HorizontalDist = 0.f;    // Abstand in der Ebene senkrecht zu U
	};

	// Ballkamera-Ziel: F = Center + U*20 (Fokus geklemmt), Dir aus der
	// auf die Ebene senkrecht zu U projizierten Ballrichtung,
	// L = hypot(D,H), e0 = clamp(atan(H/D) - 0.6*max(0, Ballhoehenwinkel),
	// -5, atan(H/D)). Unter 300 uu Abstand: Hoehenwinkel stufenlos
	// bis 48 deg steigern; falls 200 uu nicht erreicht: weiter bis
	// +-89 deg. Blick: vektorell auf K um die Richtung zum Fokus
	// geklemmt. Auf ebener Fahrbahn numerisch wie P11-1.
	// P15b: U ist immer Welt-oben (CarUp/bGrounded wirken nur noch auf die
	// Autokamera), die Kamera darf durch die Waende (InsideBallCamVolume).
	inline FBallCameraResult ComputeBallCamera(const FVector& CarCenter, const FVector& BallPos,
		float CameraDistance, float CameraHeight, float HorizontalFovDeg, float AspectRatio,
		const FVector& CarUp, bool bGrounded, float CameraAngleDeg = 0.f)
	{
		const float D = FMath::Max(CameraDistance, 1.f);
		const float H = FMath::Max(CameraHeight, 0.f);
		(void)CarUp; (void)bGrounded;
		const FVector U = FVector::UpVector;
		FVector BasisA, BasisB;
		BuildBasis(U, BasisA, BasisB);

		const FVector ToBall = BallPos - CarCenter;
		const FVector Plane = ToBall - U * DotP(ToBall, U);
		const float Hd = Plane.Size();
		const FVector Dir = Hd > 1.f ? Plane / Hd : BasisA;
		const float YawDeg = FMath::RadiansToDegrees(FMath::Atan2(DotP(Dir, BasisB), DotP(Dir, BasisA)));

		// Fokus in den Innenraum klemmen, statt die Kamera ausserhalb
		// der Arena zu zwingen (Wand/Decke: F lag frueher ausserhalb).
		const FVector Focus = ClampToInterior(CarCenter + U * BallFocusZOffset);

		const float BaseRad = FMath::Atan2(H, D);
		const float MaxLength = Hypot(D, H);
		const float BallElevRad = FMath::Atan2(DotP(BallPos - Focus, U), FMath::Max(200.f, Hd));

		const auto LengthAt = [&](float ElevationRad) {
			return MaxBallCamLengthDir(Focus, Dir, U, ElevationRad, MaxLength);
		};

		float E0Rad = FMath::Clamp(BaseRad - 0.6f * FMath::Max(0.f, BallElevRad),
			FMath::DegreesToRadians(MinElevationDeg), BaseRad);
		if (!BallCamFocusInGoal(Focus))
		{
			// P15b: Hoehenwinkel so begrenzen, dass der volle Abstand unter die
			// Decke bzw. ueber den Boden passt (statt die Kamera heranzuziehen).
			const float MaxSin = (BFConfig::FieldHeight - WallMargin - 1.f - Focus.Z) / MaxLength;
			const float MinSin = (WallMargin * 0.75f + 1.f - Focus.Z) / MaxLength;
			E0Rad = FMath::Min(E0Rad, FMath::Asin(FMath::Clamp(MaxSin, -1.f, 1.f)));
			E0Rad = FMath::Max(E0Rad, FMath::Asin(FMath::Clamp(MinSin, -1.f, 1.f)));
		}
		float ElevationRad = E0Rad;
		float Length = LengthAt(ElevationRad);
		bool bUseFallbackPosition = false;

		if (Length < ShortLengthThreshold)
		{
			float BestElev = ElevationRad, BestLen = Length;
			const float OneDeg = FMath::DegreesToRadians(1.f);
			for (float Q = ElevationRad; Q <= FMath::DegreesToRadians(MaxPreferredElevationDeg) + 1e-6f; Q += OneDeg)
			{
				const float K = LengthAt(Q);
				if (K > BestLen) { BestLen = K; BestElev = Q; }
				if (K >= ShortLengthThreshold) break;
			}
			ElevationRad = BestElev;
			Length = BestLen;
			if (Length < MinCameraLength)
			{
				for (float Q = FMath::DegreesToRadians(MaxPreferredElevationDeg); Q <= FMath::DegreesToRadians(89.f) + 1e-6f; Q += OneDeg)
				{
					const float K = LengthAt(Q);
					if (K > Length) { Length = K; ElevationRad = Q; }
					if (K >= MinCameraLength) break;
				}
			}
			if (Length < MinCameraLength)
			{
				for (float Q = E0Rad; Q >= -FMath::DegreesToRadians(89.f) - 1e-6f; Q -= OneDeg)
				{
					const float K = LengthAt(Q);
					if (K > Length) { Length = K; ElevationRad = Q; }
					if (K >= MinCameraLength) break;
				}
			}
			// Harte Sicherung: kein erzwungener Abstand 200 ohne
			// Gültigkeitsprüfung. Bei fehlender Länge wird der
			// dokumentierte Innenraum-Fallback benutzt.
			if (Length < 1.f) bUseFallbackPosition = true;
		}

		FBallCameraResult Result;
		Result.Focus = Focus;
		Result.YawDeg = YawDeg;
		Result.ElevationDeg = FMath::RadiansToDegrees(ElevationRad);
		Result.Up = U;
		Result.Dir = Dir;
		Result.BasisA = BasisA;
		Result.BasisB = BasisB;
		Result.HorizontalDist = Hd;
		if (bUseFallbackPosition || Length < 1.f)
		{
			Result.Position = InteriorFallbackPosition(Focus, Dir, U);
			Result.Length = (Result.Position - Focus).Size();
		}
		else
		{
			// Abstand < 200 nur, wenn geometrisch keine grössere
			// Länge möglich war (Elevation-Suche über alle Winkel).
			Result.Position = PositionAtDir(Focus, Dir, U, ElevationRad, Length);
			Result.Length = Length;
		}
		// Letzte Sicherung: Position muss im Ballkamera-Volumen liegen.
		if (!InsideBallCamVolume(Result.Position, Focus))
		{
			Result.Position = InteriorFallbackPosition(Focus, Dir, U);
			Result.Length = (Result.Position - Focus).Size();
		}
		Result.VerticalFovDeg = VerticalFovDeg(HorizontalFovDeg, AspectRatio);
		Result.PitchClampDeg = PitchClampHalfWidthDeg(HorizontalFovDeg, AspectRatio);
		// Blick zum Ball, vektorell auf K um die Richtung zum AUTO-ZENTRUM
		// geklemmt (nicht um den Fokus 20 uu darueber): so bleibt das Auto
		// auch dann im Bild, wenn die Kamera nahe an der Torrueckwand steil
		// steht und der Fokus-Versatz einen groesseren Winkel einnimmt.
		FVector ToCar = CarCenter - Result.Position;
		FVector ToFocus = Focus - Result.Position;
		if (ToCar.SizeSquared() < 1e-6f) ToCar = ToFocus;
		if (ToCar.SizeSquared() < 1e-6f) ToCar = Dir; else ToCar = ToCar.GetSafeNormal();
		FVector Want = BallPos - Result.Position;
		if (Want.SizeSquared() < 25.f) Want = ToCar; else Want = Want.GetSafeNormal();
		// P12-Nachtrag Kamerawinkel: Blickwunsch vor der Klemmung nach
		// unten/oben neigen; die Klemmung um das Auto-Zentrum bleibt
		// erhalten, damit das Auto im Bild bleibt. 0 = exakt wie bisher.
		if (FMath::Abs(CameraAngleDeg) > 1e-6f) Want = PitchLookDirection(Want, U, CameraAngleDeg);
		Result.LookDir = ClampLookDirection(Want, ToCar, FMath::DegreesToRadians(Result.PitchClampDeg));
		Result.PitchDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Result.LookDir.Z, -1.f, 1.f)));
		return Result;
	}

	// Rueckwaertskompatible Form: Welt-Hochachse (ebene Fahrbahn).
	inline FBallCameraResult ComputeBallCamera(const FVector& CarCenter, const FVector& BallPos,
		float CameraDistance, float CameraHeight, float HorizontalFovDeg, float AspectRatio)
	{
		return ComputeBallCamera(CarCenter, BallPos, CameraDistance, CameraHeight,
			HorizontalFovDeg, AspectRatio, FVector::UpVector, true);
	}

	// P15b Autokamera an der Wand: Hochachse, Fahrtrichtung und Bild-oben.
	// Die Hochachse wird zeitlich geglaettet (Alpha = 1-exp(-k*dt)), damit
	// Auffahren und Abspringen nicht springen. Side loest den Gegenlauf-Fall
	// (Decke -> Luft) auf, in dem reines Mischen auf der Stelle bliebe.
	inline FVector SmoothUp(const FVector& Current, const FVector& Target, float Alpha, const FVector& Side)
	{
		FVector From = Current;
		if (DotP(From, Target) < -0.99f) From = (From + Side * 0.2f).GetSafeNormal(1e-6, Current);
		const FVector Mixed = From + (Target - From) * FMath::Clamp(Alpha, 0.f, 1.f);
		return Mixed.GetSafeNormal(1e-6, Target);
	}
	// Ebene Fahrbahn: genau die waagrechte Fahrtrichtung (Heading). An der
	// Wand: echte Vorwaertsachse des Autos, auch bei senkrechter Fahrt.
	inline FVector CarCameraForward(const FVector& CarForward, const FVector& Heading, const FVector& U)
	{
		const float WallFactor = FMath::Clamp((0.7f - (float)U.Z) / 0.7f, 0.f, 1.f);
		if (WallFactor <= 0.f) return Heading;
		return (Heading + (CarForward - Heading) * WallFactor).GetSafeNormal(1e-6, CarForward);
	}
	// Horizont aufrecht; nur bei fast senkrechter Fahrt (dort ist Welt-oben
	// als Bild-oben unbestimmt) stufenlos zur Wand-Hochachse U.
	inline FVector CarCameraViewUp(const FVector& ForwardPlane, const FVector& U)
	{
		const float T = FMath::SmoothStep(0.7f, 0.95f, FMath::Abs((float)ForwardPlane.Z));
		return (FVector::UpVector + (U - FVector::UpVector) * T).GetSafeNormal(1e-6, FVector::UpVector);
	}

	struct FCarCameraResult
	{
		FVector Position = FVector::ZeroVector; // in der Arena, Abstand > 0
		FVector LookTarget = FVector::ZeroVector; // Center + FwdPlane*150 + U*40
		FVector Up = FVector::UpVector;
		FVector ForwardPlane = FVector(1.f, 0.f, 0.f); // Fahrtrichtung, Ebene senkrecht zu U
		float Length = 0.f;
		float ElevationDeg = 0.f;
	};

	// Autokamera: Fahrtrichtung auf die Ebene senkrecht zu U
	// projiziert, dieselbe stufenlose Arenaklemmung wie die
	// Ballkamera, fester Hoehenwinkel atan(H/D). Auf ebener
	// Fahrbahn unveraendert. Kein Abstand 0: Zentrum wird in den
	// Innenraum geklemmt und bei fehlender Länge wird über alle
	// Hoehenwinkel bzw. den Innenraum-Fallback gesucht.
	inline FCarCameraResult ComputeCarCamera(const FVector& Center, const FVector& Forward,
		float CameraDistance, float CameraHeight, const FVector& CarUp, bool bGrounded,
		float CameraAngleDeg = 0.f)
	{
		const float D = FMath::Max(CameraDistance, 1.f);
		const float H = FMath::Max(CameraHeight, 0.f);
		const FVector U = EffectiveUp(CarUp, bGrounded);
		FVector Plane = Forward - U * DotP(Forward, U);
		FVector FwdPlane;
		if (Plane.SizeSquared() > 1e-6f)
		{
			FwdPlane = Plane.GetSafeNormal();
		}
		else
		{
			FVector A, B;
			BuildBasis(U, A, B);
			FwdPlane = A; // Fahrtrichtung parallel zu U: Basisrichtung als Fallback
		}
		const FVector BaseCenter = InsideArena(Center) ? Center : ClampToInterior(Center);
		const float ElevationRad = FMath::Atan2(H, D);
		const float MaxLength = Hypot(D, H);
		float Length = MaxInsideLengthDir(BaseCenter, FwdPlane, U, ElevationRad, MaxLength);
		float UsedElevationRad = ElevationRad;
		FVector Position = PositionAtDir(BaseCenter, FwdPlane, U, ElevationRad, Length);
		if (Length < 1.f || !InsideArena(Position))
		{
			float BestLen = Length, BestElev = ElevationRad;
			const float OneDeg = FMath::DegreesToRadians(1.f);
			for (float Q = -89.f; Q <= 89.f + 1e-6f; Q += 1.f)
			{
				const float K = MaxInsideLengthDir(BaseCenter, FwdPlane, U, Q * OneDeg, MaxLength);
				if (K > BestLen) { BestLen = K; BestElev = Q * OneDeg; }
				if (BestLen >= MinCameraLength) break;
			}
			if (BestLen >= 1.f)
			{
				Length = BestLen;
				UsedElevationRad = BestElev;
				Position = PositionAtDir(BaseCenter, FwdPlane, U, UsedElevationRad, Length);
			}
			else
			{
				Position = InteriorFallbackPosition(BaseCenter, FwdPlane, U);
				Length = (Position - BaseCenter).Size();
				UsedElevationRad = ElevationRad;
			}
		}
		FCarCameraResult Result;
		Result.Position = Position;
		Result.LookTarget = BaseCenter + FwdPlane * 150.f + U * 40.f;
		if (FMath::Abs(CameraAngleDeg) > 1e-6f)
		{
			// P12-Nachtrag: Blickziel um den Kamerawinkel nach unten/oben
			// neigen; die Kameraposition bleibt unveraendert.
			const FVector ToTarget = Result.LookTarget - Result.Position;
			const FVector Dir = PitchLookDirection(ToTarget, U, CameraAngleDeg);
			Result.LookTarget = Result.Position + Dir * ToTarget.Size();
		}
		Result.Up = U;
		Result.ForwardPlane = FwdPlane;
		Result.Length = Length;
		Result.ElevationDeg = FMath::RadiansToDegrees(UsedElevationRad);
		return Result;
	}

	inline FVector ComputeCarCameraPosition(const FVector& Center, const FVector& Forward,
		float CameraDistance, float CameraHeight, const FVector& CarUp, bool bGrounded)
	{
		return ComputeCarCamera(Center, Forward, CameraDistance, CameraHeight, CarUp, bGrounded).Position;
	}

	inline FVector ComputeCarCameraPosition(const FVector& Center, const FVector& ForwardHorizontal,
		float CameraDistance, float CameraHeight)
	{
		return ComputeCarCamera(Center, ForwardHorizontal, CameraDistance, CameraHeight,
			FVector::UpVector, true).Position;
	}

	// --- P16: Autokamera-Zustand, Schwenken, Uebergang ---

	// Steifheit (0..1): 1 = fester Abstand, 0 = bei Hoechsttempo 40 % weiter weg.
	inline float StiffnessScale(float Stiffness, float Speed)
	{
		return 1.f + 0.4f * (1.f - FMath::Clamp(Stiffness, 0.f, 1.f)) * FMath::Clamp(Speed / BFConfig::BoostMaxSpeed, 0.f, 1.f);
	}

	struct FCarCameraState
	{
		bool bValid = false;
		float HeadingYawDeg = 0.f; // Zielrichtung (waagrecht)
		float TumbleHold = 0.f;    // Restzeit, in der die Richtung nach einem Ueberschlag haelt
		FVector Forward = FVector(1.f, 0.f, 0.f);
		FVector Up = FVector::UpVector;
		FVector ViewUp = FVector::UpVector;
		float Length = 0.f;
	};

	// Ueberschlagen: Drehung, die die Nase kippt. Reines Gieren (um Welt-oben)
	// und reines Rollen (um die Laengsachse) zaehlen nicht.
	inline float TumbleRate(const FQuat& Rot, const FVector& AngVel)
	{
		const FVector Nose = Rot.GetForwardVector();
		const FVector NoRoll = AngVel - Nose * DotP(AngVel, Nose);
		return (float)FVector2D(NoRoll.X, NoRoll.Y).Size();
	}

	// Am Boden/an der Wand gilt die Nase, in der Luft ebenso - ausser waehrend
	// eines Flips: Dort schwenkt die waagrechte Nasenrichtung hin und zurueck
	// (Nutzervideo 28.12.2026, 11,8-12,6 s) und riss die Kamera mit.
	inline void UpdateCarHeading(FCarCameraState& S, const FQuat& Rot, const FVector& AngVel, bool bGrounded, float Dt)
	{
		constexpr float TumbleLimit = 2.f;    // rad/s
		constexpr float TumbleRelease = 0.35f; // s
		if (bGrounded) S.TumbleHold = 0.f;
		else if (TumbleRate(Rot, AngVel) > TumbleLimit) S.TumbleHold = TumbleRelease;
		else S.TumbleHold = FMath::Max(0.f, S.TumbleHold - Dt);
		if (S.TumbleHold > 0.f && S.bValid) return;
		const FVector Nose = Rot.GetForwardVector();
		if (FVector2D(Nose.X, Nose.Y).Size() < 0.2f) return; // Nase fast senkrecht: halten
		S.HeadingYawDeg = FMath::RadiansToDegrees(FMath::Atan2((float)Nose.Y, (float)Nose.X));
	}

	// Dreht Current in der Ebene senkrecht zu U um den Anteil Alpha zum Ziel
	// (kuerzester Winkelweg). Kein Mischen von Punkten: auch bei 180 Grad bleibt
	// die Kamera auf ihrer Hoehe und laeuft nicht durch das Auto.
	inline FVector SmoothForward(const FVector& Current, const FVector& Target, const FVector& U, float Alpha)
	{
		const FVector C = Current - U * DotP(Current, U);
		const FVector T = Target - U * DotP(Target, U);
		if (C.SizeSquared() < 1e-4f || T.SizeSquared() < 1e-4f) return Target;
		const FVector CN = C.GetSafeNormal(), TN = T.GetSafeNormal();
		const float Angle = FMath::Atan2((float)DotP(U, FVector::CrossProduct(CN, TN)), (float)DotP(CN, TN));
		return CN.RotateAngleAxis(FMath::RadiansToDegrees(Angle) * FMath::Clamp(Alpha, 0.f, 1.f), U);
	}

	struct FCameraPose
	{
		FVector Focus = FVector::ZeroVector;
		FVector Position = FVector::ZeroVector;
		FVector LookDir = FVector(1.f, 0.f, 0.f);
		FVector Up = FVector::UpVector;     // Drehachse fuer das Schwenken
		FVector ViewUp = FVector::UpVector; // Bild-oben
	};

	// Autokamera: Richtung, Hochachse und Abstand werden relativ zum Auto
	// geglaettet. Bisher lief die Weltposition nach (Tempo/10 Rueckstand).
	inline FCameraPose UpdateCarCamera(FCarCameraState& S, const FVector& Center, const FQuat& Rot, const FVector& AngVel,
		bool bGrounded, float Distance, float Height, float AngleDeg, float Dt)
	{
		UpdateCarHeading(S, Rot, AngVel, bGrounded, Dt);
		const float YawRad = FMath::DegreesToRadians(S.HeadingYawDeg);
		const FVector Heading(FMath::Cos(YawRad), FMath::Sin(YawRad), 0.f);
		const float UpAlpha = S.bValid ? 1.f - FMath::Exp(-8.f * Dt) : 1.f;
		const float Alpha = S.bValid ? 1.f - FMath::Exp(-SmoothingRate * Dt) : 1.f;
		S.Up = SmoothUp(S.Up, EffectiveUp(Rot.GetUpVector(), bGrounded), UpAlpha, Rot.GetRightVector());
		S.Forward = SmoothForward(S.Forward, CarCameraForward(Rot.GetForwardVector(), Heading, S.Up), S.Up, Alpha);
		const FCarCameraResult R = ComputeCarCamera(Center, S.Forward, Distance, Height, S.Up, true, AngleDeg);
		S.ViewUp = SmoothUp(S.ViewUp, CarCameraViewUp(R.ForwardPlane, S.Up), UpAlpha, Rot.GetRightVector());

		FCameraPose P;
		P.Focus = InsideArena(Center) ? Center : ClampToInterior(Center);
		const FVector Offset = R.Position - P.Focus;
		const float Full = (float)Offset.Size();
		// Heran sofort (Wand), wieder hinaus weich.
		S.Length = S.bValid ? FMath::Min(Full, FMath::Lerp(S.Length, Full, Alpha)) : Full;
		P.Position = P.Focus + Offset.GetSafeNormal() * S.Length;
		P.LookDir = (R.LookTarget - P.Position).GetSafeNormal(1e-6, R.ForwardPlane);
		P.Up = S.Up;
		P.ViewUp = S.ViewUp;
		S.bValid = true;
		return P;
	}

	// Rechter Stick: ganze Kamera um das Auto drehen. Yaw + = nach rechts
	// blicken, Pitch + = nach oben. 0/0 laesst die Pose exakt unveraendert.
	constexpr float SwivelMaxYawDeg = 150.f;
	constexpr float SwivelMaxPitchDeg = 35.f;
	inline void ApplySwivel(FCameraPose& P, float YawDeg, float PitchDeg, bool bAllowOutside)
	{
		if (FMath::Abs(YawDeg) < 0.01f && FMath::Abs(PitchDeg) < 0.01f) return;
		FVector Off = (P.Position - P.Focus).RotateAngleAxis(YawDeg, P.Up);
		P.LookDir = PitchLookDirection(P.LookDir.RotateAngleAxis(YawDeg, P.Up), P.Up, -PitchDeg);
		const float Len = (float)Off.Size();
		const FVector Flat = Off - P.Up * DotP(Off, P.Up);
		if (Len > 1.f && Flat.SizeSquared() > 1.f)
		{
			// Beim Hochblicken nicht unter das Auto sinken (Boden/Wand).
			const float Elev = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp((float)DotP(Off, P.Up) / Len, -1.f, 1.f)));
			const float NewElev = FMath::DegreesToRadians(FMath::Clamp(Elev - PitchDeg, FMath::Min(Elev, 2.f), 80.f));
			Off = Flat.GetSafeNormal() * (FMath::Cos(NewElev) * Len) + P.Up * (FMath::Sin(NewElev) * Len);
		}
		auto Clamp = [&P, bAllowOutside](FVector Q)
		{
			if (!bAllowOutside || BallCamFocusInGoal(P.Focus)) return ClampToInterior(Q);
			if (InsideBallCamVolume(Q, P.Focus)) return Q;
			Q.Z = FMath::Clamp(Q.Z, WallMargin * 0.75f, BFConfig::FieldHeight - WallMargin);
			return InsideBallCamVolume(Q, P.Focus) ? Q : ClampToInterior(Q);
		};
		FVector Q = Clamp(P.Focus + Off);
		// Auto dicht an der Wand: nicht ins Auto hinein, sondern darueber.
		constexpr float MinDist = 150.f;
		if ((Q - P.Focus).Size() < MinDist) Q = Clamp(Q + P.Up * MinDist);
		P.Position = Q;
	}

	// Uebergang Ball-/Autokamera: Versatz zum Auto als Gier/Hoehe/Abstand
	// mischen, damit die Kamera um das Auto herum und nicht hindurch faehrt.
	inline FVector BlendOrbit(const FVector& From, const FVector& To, float Alpha)
	{
		const float LenA = (float)From.Size(), LenB = (float)To.Size();
		if (LenA < 1.f || LenB < 1.f) return FMath::Lerp(From, To, Alpha);
		const float YawA = FMath::RadiansToDegrees(FMath::Atan2((float)From.Y, (float)From.X));
		const float YawB = FMath::RadiansToDegrees(FMath::Atan2((float)To.Y, (float)To.X));
		const float Yaw = FMath::DegreesToRadians(YawA + WrapAngleDeg(YawB - YawA) * Alpha);
		const float Elev = FMath::Lerp(FMath::Asin(FMath::Clamp((float)From.Z / LenA, -1.f, 1.f)), FMath::Asin(FMath::Clamp((float)To.Z / LenB, -1.f, 1.f)), Alpha);
		const float Len = FMath::Lerp(LenA, LenB, Alpha);
		return FVector(FMath::Cos(Yaw) * FMath::Cos(Elev), FMath::Sin(Yaw) * FMath::Cos(Elev), FMath::Sin(Elev)) * Len;
	}

	// Geglaetteter Zustand der Ballkamera: lokaler Gierwinkel,
	// Hoehenwinkel und Abstand werden einzeln mit 1-exp(-10*dt)
	// gegen das Ziel gezogen. Up/BasisA/BasisB beschreiben den
	// lokalen Rahmen, in dem YawDeg gilt; bei kippendem U wird
	// der alte Gierwinkel vor dem Glaetten in den neuen Rahmen
	// ueberfuehrt, damit die Welt-Richtung nicht springt.
	struct FBallCameraSmoothed
	{
		float YawDeg = 0.f;
		float ElevationDeg = 0.f;
		float Length = 0.f;
		bool bValid = false;
		FVector Up = FVector::UpVector;
		FVector BasisA = FVector(1.f, 0.f, 0.f);
		FVector BasisB = FVector(0.f, 1.f, 0.f);
	};

	inline void SmoothBallCamera(FBallCameraSmoothed& State, const FBallCameraResult& Desired,
		float DeltaSeconds, bool bHoldYaw)
	{
		FVector DesiredUp = Desired.Up.SizeSquared() > 1e-6f ? Desired.Up.GetSafeNormal(1e-6, FVector::UpVector) : FVector::UpVector;
		FVector DesiredA = Desired.BasisA.SizeSquared() > 1e-6f ? Desired.BasisA.GetSafeNormal() : FVector(1.f, 0.f, 0.f);
		FVector DesiredB = Desired.BasisB.SizeSquared() > 1e-6f ? Desired.BasisB.GetSafeNormal() : FVector(0.f, 1.f, 0.f);
		// Degenerierte (manuell gesetzte) Ergebnisse: Basis aus U ableiten.
		if (Desired.BasisA.SizeSquared() < 1e-6f || Desired.BasisB.SizeSquared() < 1e-6f)
		{
			BuildBasis(DesiredUp, DesiredA, DesiredB);
		}
		if (!State.bValid)
		{
			State.YawDeg = Desired.YawDeg;
			State.ElevationDeg = Desired.ElevationDeg;
			State.Length = Desired.Length;
			State.Up = DesiredUp;
			State.BasisA = DesiredA;
			State.BasisB = DesiredB;
			State.bValid = true;
			return;
		}
		// Alten Gierwinkel in den neuen lokalen Rahmen ueberfuehren:
		// Welt-Richtung aus alter Basis, projiziert auf die neue Ebene.
		const float OldRad = FMath::DegreesToRadians(State.YawDeg);
		const FVector OldDir = State.BasisA * FMath::Cos(OldRad) + State.BasisB * FMath::Sin(OldRad);
		const FVector Projected = OldDir - DesiredUp * DotP(OldDir, DesiredUp);
		if (Projected.SizeSquared() > 1e-6f)
		{
			State.YawDeg = FMath::RadiansToDegrees(FMath::Atan2(
				DotP(Projected, DesiredB), DotP(Projected, DesiredA)));
		}
		State.Up = DesiredUp;
		State.BasisA = DesiredA;
		State.BasisB = DesiredB;
		const float Alpha = 1.f - FMath::Exp(-SmoothingRate * FMath::Max(DeltaSeconds, 0.f));
		if (!bHoldYaw)
		{
			// Kuerzester Winkelweg: Delta in (-180, 180].
			State.YawDeg = WrapAngleDeg(State.YawDeg + WrapAngleDeg(Desired.YawDeg - State.YawDeg) * Alpha);
		}
		State.ElevationDeg = FMath::Lerp(State.ElevationDeg, Desired.ElevationDeg, Alpha);
		State.Length = FMath::Lerp(State.Length, Desired.Length, Alpha);
	}

	inline FVector SmoothedCameraPosition(const FVector& Focus, const FBallCameraSmoothed& State)
	{
		const float Rad = FMath::DegreesToRadians(State.YawDeg);
		const FVector Dir = (State.BasisA * FMath::Cos(Rad) + State.BasisB * FMath::Sin(Rad)).GetSafeNormal(1e-6, State.BasisA);
		const float ElevRad = FMath::DegreesToRadians(State.ElevationDeg);
		FVector Position = PositionAtDir(Focus, Dir, State.Up, ElevRad, State.Length);
		if (!InsideBallCamVolume(Position, Focus))
		{
			// Geglaettete Position kann bei kippendem U oder
			// Wandnaehe aus der Arena fallen: stufenlos zurueck-
			// klemmen statt ausserhalb zu stehen.
			const float SafeLength = MaxBallCamLengthDir(Focus, Dir, State.Up, ElevRad, State.Length);
			if (SafeLength >= 1.f) return PositionAtDir(Focus, Dir, State.Up, ElevRad, SafeLength);
			return InteriorFallbackPosition(Focus, Dir, State.Up);
		}
		return Position;
	}

	// Blick von der Kamera zum Ziel, vektorell auf K um die
	// Richtung zum Anker (Auto-Zentrum) geklemmt; Anker ist bewusst
	// nicht der Fokus 20 uu darueber, damit das Auto immer im Bild bleibt.
	inline FVector ComputeClampedLookDirection(const FVector& CameraPosition, const FVector& Anchor,
		const FVector& Target, float HorizontalFovDeg, float AspectRatio)
	{
		FVector ToAnchor = Anchor - CameraPosition;
		if (ToAnchor.SizeSquared() < 1e-6f) return FVector::UpVector;
		ToAnchor = ToAnchor.GetSafeNormal();
		FVector Want = Target - CameraPosition;
		if (Want.SizeSquared() < 25.f) return ToAnchor;
		return ClampLookDirection(Want.GetSafeNormal(), ToAnchor,
			FMath::DegreesToRadians(PitchClampHalfWidthDeg(HorizontalFovDeg, AspectRatio)));
	}

	// Welt-Pitch der geklemmten Blickrichtung (Kompatibilitaet).
	inline float SmoothedCameraPitchDeg(const FVector& CameraPosition, const FVector& Anchor,
		const FVector& Target, float HorizontalFovDeg, float AspectRatio)
	{
		const FVector Look = ComputeClampedLookDirection(CameraPosition, Anchor, Target, HorizontalFovDeg, AspectRatio);
		return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Look.Z, -1.f, 1.f)));
	}

	// Projektion wie in der Referenz (proj): UV in -1..1 = sichtbar,
	// false = hinter der Kamera (F <= 5). Welt-Yaw/Pitch-Variante.
	inline bool TryProject(const FVector& CameraPos, float YawDeg, float PitchDeg,
		float HorizontalFovDeg, float AspectRatio, const FVector& Target, FVector2D& OutUV)
	{
		const float YawRad = FMath::DegreesToRadians(YawDeg);
		const float PitchRad = FMath::DegreesToRadians(PitchDeg);
		const float DX = Target.X - CameraPos.X;
		const float DY = Target.Y - CameraPos.Y;
		const float DZ = Target.Z - CameraPos.Z;
		const float F = (DX * FMath::Cos(YawRad) + DY * FMath::Sin(YawRad)) * FMath::Cos(PitchRad) + DZ * FMath::Sin(PitchRad);
		if (F <= 5.f) return false;
		const float S = -DX * FMath::Sin(YawRad) + DY * FMath::Cos(YawRad);
		const float U = -(DX * FMath::Cos(YawRad) + DY * FMath::Sin(YawRad)) * FMath::Sin(PitchRad) + DZ * FMath::Cos(PitchRad);
		OutUV = FVector2D(S / F / FMath::Tan(FMath::DegreesToRadians(HorizontalFovDeg) * 0.5f),
			U / F / FMath::Tan(VerticalHalfFovRad(HorizontalFovDeg, AspectRatio)));
		return true;
	}

	// Sichtbarkeits-Pruefung in der lokalen Kamera-Basis (Blick + U).
	inline bool TryProjectLook(const FVector& CameraPos, const FVector& LookDir, const FVector& UpHint,
		float HorizontalFovDeg, float AspectRatio, const FVector& Target, FVector2D& OutUV)
	{
		if (LookDir.SizeSquared() < 1e-6f) return false;
		FVector Right, CamUp;
		BuildCameraBasis(LookDir, UpHint, Right, CamUp);
		const FVector Delta = Target - CameraPos;
		const float F = DotP(Delta, LookDir.GetSafeNormal());
		if (F <= 5.f) return false;
		OutUV = FVector2D(DotP(Delta, Right) / F / FMath::Tan(FMath::DegreesToRadians(HorizontalFovDeg) * 0.5f),
			DotP(Delta, CamUp) / F / FMath::Tan(VerticalHalfFovRad(HorizontalFovDeg, AspectRatio)));
		return true;
	}
}
