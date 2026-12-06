// Willow City: die grosse Map ausserhalb der Stadt. Alles kommt aus WillowCity/LandData/land.txt (Tools/blender/make_land.py):
// Gelaende-Kacheln, Landstrassen, Leitungen, 28 Orte, Bepflanzung als Instanzen, Lichter und der Weltrand.

#include "WCWorld.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static UStaticMesh* LandMesh(const FString& N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/WillowCity/Land/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet); }

void AWCWorld::BuildLand()
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("WillowCity/LandData/land.txt");
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *Path)) { UE_LOG(LogTemp, Error, TEXT("WC_LAND Datei fehlt: %s"), *Path); return; }
#if PLATFORM_IOS || PLATFORM_ANDROID
	const bool bMobile = true;
#else
	const bool bMobile = false;
#endif
	// Sichtweiten je Art (cm); Handy etwas kuerzer, der Nebel verdeckt den Rest
	auto Cull = [bMobile](const FString& K) -> float
	{
		float D = 22000.f;
		if (K == TEXT("Mais") || K.StartsWith(TEXT("Busch"))) { D = 9000.f; }
		else if (K.StartsWith(TEXT("Fels"))) { D = 16000.f; }
		else if (K == TEXT("Pylon") || K == TEXT("Tunnel")) { D = 80000.f; }
		else if (K == TEXT("Pole") || K.StartsWith(TEXT("Werb"))) { D = 30000.f; }
		else if (K.StartsWith(TEXT("Schild")) || K == TEXT("Leitplanke") || K == TEXT("Zaun") || K == TEXT("Wrack")) { D = 14000.f; }
		else if (K.StartsWith(TEXT("Turm"))) { D = 170000.f; }   // Hochhaeuser: Skyline von weit her sichtbar
		else if (K == TEXT("Verwaltung") || K == TEXT("Uhrturm") || K == TEXT("Parkhaus")) { D = 70000.f; }
		else if (K.StartsWith(TEXT("Haus"))) { D = 45000.f; }
		return bMobile ? D * 0.7f : D;
	};
	auto NoCol = [](const FString& K) { return K == TEXT("Mais") || K.StartsWith(TEXT("Busch")); };
	TMap<FString, UHierarchicalInstancedStaticMeshComponent*> Ism;
	int32 nT = 0, nP = 0, nI = 0, nL = 0;
	for (const FString& L : Lines)
	{
		if (L.IsEmpty() || L[0] == TCHAR('#')) { continue; }
		TArray<FString> A; L.ParseIntoArrayWS(A);
		if (A.Num() < 2) { continue; }
		const TCHAR C = A[0][0];
		if (C == TCHAR('T') || C == TCHAR('R') || C == TCHAR('W'))
		{
			// Gelaende, Strassen, Leitungen: liegen in Weltkoordinaten der Map
			if (UStaticMesh* M = LandMesh(A[1]))
			{
				UStaticMeshComponent* Mc = NewPart<UStaticMeshComponent>(); Mc->SetStaticMesh(M); Mc->SetRelativeLocation(City(0.f, 0.f));
				Mc->SetCollisionProfileName(C == TCHAR('W') ? TEXT("NoCollision") : TEXT("BlockAll")); Mc->SetCastShadow(C != TCHAR('T'));
				Mc->SetCachedMaxDrawDistance(C == TCHAR('T') || A[1].Contains(TEXT("_stadt")) ? 0.f : (C == TCHAR('W') ? 26000.f : 45000.f)); ++nT;
			}
		}
		else if (C == TCHAR('P') && A.Num() >= 6)
		{
			if (UStaticMesh* M = LandMesh(A[1]))
			{
				UStaticMeshComponent* Mc = NewPart<UStaticMeshComponent>(); Mc->SetStaticMesh(M);
				Mc->SetRelativeLocation(City(FCString::Atof(*A[2]), FCString::Atof(*A[3]), FCString::Atof(*A[4]))); Mc->SetRelativeRotation(FRotator(0.f, -FCString::Atof(*A[5]), 0.f));
				Mc->SetCollisionProfileName(TEXT("BlockAll")); Mc->SetCachedMaxDrawDistance(A[1].Contains(TEXT("kraftwerk")) ? 120000.f : 50000.f); ++nP;
			}
		}
		else if (C == TCHAR('I') && A.Num() >= 7)
		{
			UHierarchicalInstancedStaticMeshComponent*& H = Ism.FindOrAdd(A[1]);
			if (!H)
			{
				UStaticMesh* M = LandMesh(TEXT("SM_Land_K_") + A[1]);
				if (!M) { UE_LOG(LogTemp, Error, TEXT("WC_LAND Modell fehlt: %s"), *A[1]); continue; }
				H = NewPart<UHierarchicalInstancedStaticMeshComponent>(); H->SetStaticMesh(M); H->SetRelativeLocation(City(0.f, 0.f));
				const float D = Cull(A[1]); H->SetCullDistances((int32)(D * 0.8f), (int32)D);
				H->SetCollisionProfileName(NoCol(A[1]) ? TEXT("NoCollision") : TEXT("BlockAll")); H->SetCastShadow(!NoCol(A[1]) && A[1] != TEXT("Pole"));
				H->bDisableCollision = NoCol(A[1]);
			}
			const float S = FCString::Atof(*A[6]);
			H->AddInstance(FTransform(FRotator(0.f, -FCString::Atof(*A[5]), 0.f), FVector(FCString::Atof(*A[2]) * 100.f, -FCString::Atof(*A[3]) * 100.f, FCString::Atof(*A[4]) * 100.f), FVector(S)), false); ++nI;
		}
		else if (C == TCHAR('Z')) { AddZerst(A); }
		else if (C == TCHAR('L') && A.Num() >= 7)
		{
			Point(City(FCString::Atof(*A[1]), FCString::Atof(*A[2]), FCString::Atof(*A[3])), FCString::Atof(*A[4]), FCString::Atof(*A[5]), FCString::Atof(*A[6]), false); ++nL;
		}
	}
	// Weltrand: unsichtbare Waende kurz vor den Bergen am Rand (Tunnel und Baustellen stehen davor)
	const float E = 4950.f;
	for (int32 k = 0; k < 4; ++k)
	{
		UBoxComponent* B = NewPart<UBoxComponent>(); const bool bX = k < 2; const float Sg = (k % 2) ? 1.f : -1.f;
		B->SetRelativeLocation(City(bX ? Sg * (E + 8.f) : 0.f, bX ? 0.f : Sg * (E + 8.f), 60.f)); B->SetBoxExtent(bX ? FVector(500.f, E * 100.f + 2000.f, 12000.f) : FVector(E * 100.f + 2000.f, 500.f, 12000.f));
		B->SetCollisionProfileName(TEXT("BlockAll")); B->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); B->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore); B->SetHiddenInGame(true);
	}
	UE_LOG(LogTemp, Log, TEXT("WC_LAND %d Flaechenteile, %d Orte, %d Instanzen in %d Arten, %d Lichter"), nT, nP, nI, Ism.Num(), nL);
}
