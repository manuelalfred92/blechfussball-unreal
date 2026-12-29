#include "../BFBallMesh.h"
#include "../BFSettings.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBallMeshGeometry, TEXT("Blechfussball.Ball.Mesh"), EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter);

bool FBFBallMeshGeometry::RunTest(const FString& Parameters)
{
	int32 Pentagons = 0, Hexagons = 0;
	for (const BFBallMesh::FFace& F : BFBallMesh::Faces())
	{
		if (F.Corners.Num() == 5) ++Pentagons;
		else if (F.Corners.Num() == 6) ++Hexagons;
	}
	TestEqual(TEXT("12 Fuenfecke"), Pentagons, 12);
	TestEqual(TEXT("20 Sechsecke"), Hexagons, 20);
	const int32 Tris = BFBallMesh::Steps * BFBallMesh::Steps;
	const int32 Expected[] = { 20 * 6 * Tris, 12 * 5 * Tris, (12 * 5 + 20 * 6) * BFBallMesh::Steps * 2 };
	for (int32 Part = 0; Part < 3; ++Part)
	{
		const BFBallMesh::FSection S = BFBallMesh::Build((BFBallMesh::EPart)Part);
		TestEqual(FString::Printf(TEXT("Dreiecke Sektion %d"), Part), S.Indices.Num() / 3, Expected[Part]);
		int32 BadRadius = 0, Inward = 0;
		for (const FVector& V : S.Verts)
		{
			if (V.Size() < BFBallMesh::SeamRadius - 0.01 || V.Size() > BFBallMesh::Radius + 0.01) ++BadRadius;
		}
		for (int32 i = 0; i + 2 < S.Indices.Num(); i += 3)
		{
			const FVector& A = S.Verts[S.Indices[i]];
			const FVector N = FVector::CrossProduct(S.Verts[S.Indices[i + 2]] - A, S.Verts[S.Indices[i + 1]] - A);
			if (FVector::DotProduct(N, A) <= 0.0) ++Inward;
		}
		TestEqual(FString::Printf(TEXT("Radius in Sektion %d"), Part), BadRadius, 0);
		TestEqual(FString::Printf(TEXT("Nach aussen gewickelt, Sektion %d"), Part), Inward, 0);
	}
	const BFSettingsData Defaults;
	TestEqual(TEXT("Standardball ist der Blechball"), Defaults.BallStyle, 0);
	return true;
}