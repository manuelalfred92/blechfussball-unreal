// Erzeugt von tools/art/convert_cars.py - nicht von Hand aendern.
#pragma once
#include "CoreMinimal.h"

// Waehlbare Sichtmodelle samt Hitbox-Klasse (Zuordnung: tools/art/hitbox.py).
// Index 0 ist das Standard-Auto, 1.. die Eintraege unten.
// Masse in uu: X vorn, Y rechts, Z ueber dem Boden.
struct FBFCarModel
{
	const TCHAR* Id;
	const TCHAR* Title;
	float WheelX[4]; // FL, FR, RL, RR
	float WheelY[4];
	float WheelZ[4];
	float WheelRadius;
	float RoofZ;
	int32 Hitbox; // Index in BFConfig::HitboxClasses
};

constexpr int32 BFCarModelCount = 14; // inkl. Standard
inline const FBFCarModel* BFGetCarModel(int32 Index)
{
	static const FBFCarModel Models[] = {
		{TEXT("turquesa"), TEXT("Turquesa"), {39.985f, 39.985f, -42.068f, -42.068f}, {-31.324f, 31.371f, -31.123f, 31.170f}, {10.382f, 10.382f, 10.382f, 10.382f}, 10.382f, 47.327f, 0},
		{TEXT("pudim"), TEXT("Pudim"), {42.630f, 42.630f, -42.489f, -42.489f}, {-32.394f, 32.394f, -31.972f, 31.972f}, {10.728f, 10.728f, 10.728f, 10.728f}, 10.728f, 55.588f, 0},
		{TEXT("hatchback"), TEXT("Hatchback"), {38.336f, 38.336f, -42.557f, -42.557f}, {-34.058f, 34.060f, -34.058f, 34.060f}, {11.660f, 11.660f, 11.660f, 11.660f}, 11.660f, 59.473f, 0},
		{TEXT("faisca"), TEXT("Faisca"), {38.537f, 38.537f, -38.206f, -38.206f}, {-32.153f, 32.153f, -31.756f, 31.756f}, {10.254f, 10.254f, 10.254f, 10.254f}, 10.254f, 49.382f, 0},
		{TEXT("itatiaia"), TEXT("Itatiaia"), {39.091f, 39.091f, -36.061f, -36.061f}, {-29.455f, 29.455f, -29.091f, 29.091f}, {10.152f, 10.152f, 10.152f, 10.152f}, 10.152f, 56.482f, 0},
		{TEXT("vibora"), TEXT("Vibora"), {40.187f, 40.187f, -40.929f, -40.929f}, {-30.072f, 30.072f, -29.677f, 29.677f}, {10.222f, 10.222f, 10.222f, 10.222f}, 10.222f, 39.755f, 0},
		{TEXT("kompakt"), TEXT("Kompakt GT"), {37.806f, 37.811f, -46.205f, -46.222f}, {-28.973f, 29.197f, -29.044f, 28.983f}, {9.910f, 9.915f, 9.748f, 9.663f}, 9.618f, 59.927f, 0},
		{TEXT("transporter"), TEXT("Transporter"), {47.494f, 47.494f, -32.239f, -32.239f}, {-22.938f, 22.938f, -22.938f, 22.938f}, {10.009f, 10.009f, 10.009f, 10.009f}, 10.009f, 61.767f, 0},
		{TEXT("keiler"), TEXT("Keiler"), {37.374f, 37.374f, -47.626f, -47.626f}, {-36.760f, 36.760f, -34.760f, 34.760f}, {12.500f, 12.500f, 15.000f, 15.000f}, 13.750f, 57.068f, 0},
		{TEXT("mammut"), TEXT("Mammut"), {39.874f, 39.874f, -45.126f, -45.126f}, {-33.605f, 33.605f, -32.105f, 32.105f}, {15.000f, 15.000f, 15.000f, 15.000f}, 15.000f, 60.894f, 5},
		{TEXT("bueffel"), TEXT("B\u00FCffel"), {41.300f, 41.300f, -43.750f, -43.750f}, {-36.880f, 36.880f, -35.385f, 35.385f}, {12.000f, 12.000f, 13.500f, 13.500f}, 12.750f, 48.321f, 1},
		{TEXT("elch"), TEXT("Elch"), {37.374f, 37.374f, -47.876f, -47.876f}, {-36.377f, 36.377f, -34.894f, 34.894f}, {12.500f, 12.500f, 15.000f, 15.000f}, 13.750f, 55.421f, 4},
		{TEXT("skorpion"), TEXT("Skorpion"), {37.374f, 37.374f, -47.626f, -47.626f}, {-37.383f, 37.383f, -35.899f, 35.899f}, {12.500f, 12.500f, 15.000f, 15.000f}, 13.750f, 55.003f, 0},
	};
	return (Index >= 1 && Index < BFCarModelCount) ? &Models[Index - 1] : nullptr;
}
// Sichtmodell inkl. Standard-Auto (Index 0, /Game/Cars/Pack/standard).
inline const FBFCarModel* BFGetVisualCarModel(int32 Index)
{
	static const FBFCarModel Standard = {TEXT("standard"), TEXT("Standard"), {38.305f, 38.305f, -38.488f, -38.488f}, {-27.810f, 27.810f, -27.444f, 27.444f}, {9.599f, 9.599f, 9.599f, 9.599f}, 9.599f, 44.062f, 0};
	const FBFCarModel* M = BFGetCarModel(Index);
	return M ? M : &Standard;
}
inline int32 BFClampCarModel(int32 Index) { return (Index >= 0 && Index < BFCarModelCount) ? Index : 0; }
inline FString BFCarModelTitle(int32 Index)
{
	const FBFCarModel* M = BFGetCarModel(Index);
	return M ? FString(M->Title) : FString(TEXT("Standard"));
}
