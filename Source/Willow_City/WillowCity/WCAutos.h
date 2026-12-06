// Willow City: Enes' Autos (Modelle, Masse, Fahrwerte). Nummer 0 ist der Streifenwagen.

#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

struct FWCAuto
{
	const TCHAR* Key; const TCHAR* Name;
	float Xf, Xr, Rf, Rr, Yf, Yr, L, W, H;          // Meter: Achsen, Radien, Spur, Laenge, Breite, Hoehe
	float Top, T100, Brake, Grip, City;             // km/h, s, m/s2, g, km/h im Stadtverkehr
	/** Anzug in m/s2, damit 0-100 und Hoechsttempo zum echten Wagen passen: a = A0 * (1 - (v/vmax)^2) */
	float A0() const { const float V = Top / 3.6f, X = FMath::Min(0.98f, 27.78f / V); return Top < 100.f ? V / T100 * 1.6f : V / T100 * 0.5f * FMath::Loge((1.f + X) / (1.f - X)); }
};

inline const TArray<FWCAuto>& WCAutos()
{
	static const TArray<FWCAuto> A = {
#include "WCAutos.inl"
	};
	return A;
}

inline UStaticMesh* WCAutoMesh(int32 Model, const TCHAR* Part)
{
	if (!WCAutos().IsValidIndex(Model)) { return nullptr; }
	const FString N = FString::Printf(TEXT("SM_Auto_%s%s"), WCAutos()[Model].Key, Part);
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/WillowCity/Autos/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

/** Vier Raeder an Parent haengen (Ursprung von Parent = Boden, Mitte des Wagens) */
inline void WCAutoWheels(AActor* Owner, USceneComponent* Parent, int32 Model, TArray<UStaticMeshComponent*>& Out)
{
	const FWCAuto& A = WCAutos()[Model];
	for (int32 w = 0; w < 4; ++w)
	{
		UStaticMesh* M = WCAutoMesh(Model, *FString::Printf(TEXT("_W%d"), w));
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
		C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetupAttachment(Parent);
		C->SetRelativeLocation(FVector(w < 2 ? A.Xf : A.Xr, (w % 2 == 0 ? -1.f : 1.f) * (w < 2 ? A.Yf : A.Yr), w < 2 ? A.Rf : A.Rr) * 100.f);
		C->SetCachedMaxDrawDistance(9000.f); C->RegisterComponent(); Out.Add(C);
	}
}

/** Raeder drehen (Weg in cm) und vorn einschlagen */
inline void WCAutoSpin(const TArray<UStaticMeshComponent*>& Wh, int32 Model, float Dist, float& Angle, float SteerDeg)
{
	const FWCAuto& A = WCAutos()[Model];
	Angle = FMath::Fmod(Angle + FMath::RadiansToDegrees(Dist / (A.Rf * 100.f)), 360.f);
	for (int32 w = 0; w < Wh.Num(); ++w) { if (Wh[w]) { Wh[w]->SetRelativeRotation(FQuat(FVector::UpVector, w < 2 ? FMath::DegreesToRadians(SteerDeg) : 0.f) * FQuat(FVector::RightVector, FMath::DegreesToRadians(Angle))); } }
}
