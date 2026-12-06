// Willow City: kleine Helfer, um ein Standard-Skelett (Manny/Quinn) per Code zu bewegen.
// Modellraum: +Y vorn, -X rechts (aus Sicht der Figur), +Z oben.

#pragma once

#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"

struct FWCPose
{
	UPoseableMeshComponent* B;
	explicit FWCPose(UPoseableMeshComponent* In) : B(In) {}
	FTransform Get(const TCHAR* N) const { return B->GetBoneTransformByName(FName(N), EBoneSpaces::ComponentSpace); }
	bool Has(const TCHAR* N) const { return B->GetBoneIndex(FName(N)) != INDEX_NONE; }
	void Set(const TCHAR* N, const FTransform& T) { B->SetBoneTransformByName(FName(N), T, EBoneSpaces::ComponentSpace); }
	/** Drehen um eine Achse im Modellraum (Grad) */
	void Rot(const TCHAR* N, const FVector& Axis, float Deg) { if (!Has(N) || FMath::IsNearlyZero(Deg)) { return; } FTransform T = Get(N); T.SetRotation((FQuat(Axis, FMath::DegreesToRadians(Deg)) * T.GetRotation()).GetNormalized()); Set(N, T); }
	/** nach vorn beugen (+) oder zurueck (-) */
	void Bend(const TCHAR* N, float Deg) { Rot(N, FVector(1.f, 0.f, 0.f), -Deg); }
	void Twist(const TCHAR* N, float Deg) { Rot(N, FVector(0.f, 0.f, 1.f), Deg); }
	void Lean(const TCHAR* N, float Deg) { Rot(N, FVector(0.f, 1.f, 0.f), Deg); }
	void Move(const TCHAR* N, const FVector& D) { FTransform T = Get(N); T.AddToTranslation(D); Set(N, T); }
	/** Glied in eine Richtung zeigen lassen (A = 0..1) */
	void Aim(const TCHAR* N, const TCHAR* Child, const FVector& Want, float A) { if (A <= 0.01f || !Has(N) || !Has(Child)) { return; } FTransform T = Get(N); const FVector D = (Get(Child).GetLocation() - T.GetLocation()).GetSafeNormal(); const FQuat Q = FQuat::FindBetweenNormals(D, Want.GetSafeNormal()); T.SetRotation((FQuat::Slerp(FQuat::Identity, Q, FMath::Min(A, 1.f)) * T.GetRotation()).GetNormalized()); Set(N, T); }
	/** Arm: Oberarm und Unterarm; S = -1 rechts, +1 links */
	void Arm(float S, const FVector& Up, const FVector& Low, float A) { const bool R = S < 0.f; Aim(R ? TEXT("upperarm_r") : TEXT("upperarm_l"), R ? TEXT("lowerarm_r") : TEXT("lowerarm_l"), Up, A); Aim(R ? TEXT("lowerarm_r") : TEXT("lowerarm_l"), R ? TEXT("hand_r") : TEXT("hand_l"), Low, A); }
	void Leg(float S, const FVector& Up, const FVector& Low, float A) { const bool R = S < 0.f; Aim(R ? TEXT("thigh_r") : TEXT("thigh_l"), R ? TEXT("calf_r") : TEXT("calf_l"), Up, A); Aim(R ? TEXT("calf_r") : TEXT("calf_l"), R ? TEXT("foot_r") : TEXT("foot_l"), Low, A); }
	void Spine(float Deg) { Bend(TEXT("spine_01"), Deg * 0.3f); Bend(TEXT("spine_03"), Deg * 0.4f); Bend(TEXT("spine_05"), Deg * 0.3f); }
	void Head(float Nod, float Turn, float Tilt) { Bend(TEXT("neck_01"), Nod * 0.5f); Bend(TEXT("head"), Nod * 0.5f); Twist(TEXT("head"), Turn); Lean(TEXT("head"), Tilt); }
	static float Up(float T, float A, float B) { return FMath::SmoothStep(A, B, T); }
	/** Glocke: steigt von A nach B, haelt bis C, faellt bis D */
	static float Bump(float T, float A, float Bb, float C, float D) { return FMath::SmoothStep(A, Bb, T) * (1.f - FMath::SmoothStep(C, D, T)); }
};
