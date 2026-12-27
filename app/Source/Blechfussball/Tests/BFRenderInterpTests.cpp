// Anzeige-Interpolation (BFRenderInterp.h): gleichmaessige Bewegung zwischen
// 60-Hz-Schritten, keine Interpolation ueber Resets. Weltfrei.
#include "../BFRenderInterp.h"
#include "../BFConfig.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFRenderInterpSmooth, TEXT("Blechfussball.Camera.RenderInterp"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFRenderInterpSmooth::RunTest(const FString& Parameters)
{
	const double Dt = 1.0 / BFConfig::TickRate;
	for (const double Fps : { 60.0, 75.0, 144.0, 240.0 })
	{
		FBFRenderInterp I;
		double Acc = 0.0, X = 0.0, Last = 0.0;
		const double V = BFConfig::BoostMaxSpeed;
		I.Push(FVector::ZeroVector, FQuat::Identity, BFConfig::CarRenderSnapDistance);
		double MinStep = 1e9, MaxStep = 0.0, MaxLag = 0.0;
		for (int32 F = 0; F < (int32)Fps * 2; ++F)
		{
			Acc += 1.0 / Fps;
			while (Acc >= Dt) { Acc -= Dt; X += V * Dt; I.Push(FVector(X, 0, 0), FQuat::Identity, BFConfig::CarRenderSnapDistance); }
			const double P = I.Position((float)(Acc / Dt)).X;
			if (F > 10) { MinStep = FMath::Min(MinStep, P - Last); MaxStep = FMath::Max(MaxStep, P - Last); MaxLag = FMath::Max(MaxLag, X - P); }
			Last = P;
		}
		TestTrue(FString::Printf(TEXT("%.0f FPS: gleichmaessige Schritte (%.3f..%.3f)"), Fps, MinStep, MaxStep), FMath::Abs(MinStep - V / Fps) < 0.05 && FMath::Abs(MaxStep - V / Fps) < 0.05);
		TestTrue(FString::Printf(TEXT("%.0f FPS: hoechstens ein Sim-Schritt Verzug"), Fps), MaxLag <= V * Dt + 0.05);
	}
	// Reset/Kickoff: sofort uebernehmen, inklusive Drehung.
	FBFRenderInterp R;
	const FQuat Turn(FVector::UpVector, PI * 0.5f);
	R.Push(FVector(1000, 0, 17), FQuat::Identity, BFConfig::CarRenderSnapDistance);
	R.Push(FVector(-2000, 0, 17), Turn, BFConfig::CarRenderSnapDistance);
	TestTrue(TEXT("Teleport ohne Zwischenposition"), R.Position(0.f).Equals(FVector(-2000, 0, 17), 1e-3));
	TestTrue(TEXT("Teleport ohne Zwischendrehung"), R.Rotation(0.f).AngularDistance(Turn) < 1e-3);
	// Normaler Schritt: halbe Drehung bei Alpha 0,5.
	R.Push(FVector(-1990, 0, 17), Turn * FQuat(FVector::UpVector, 0.1f), BFConfig::CarRenderSnapDistance);
	TestTrue(TEXT("Halber Schritt Position"), FMath::Abs(R.Position(0.5f).X + 1995.0) < 1e-3);
	TestTrue(TEXT("Halber Schritt Drehung"), FMath::Abs(R.Rotation(0.5f).AngularDistance(Turn) - 0.05) < 1e-3);
	return true;
}
