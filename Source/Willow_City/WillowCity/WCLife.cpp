#include "WCLife.h"
#include "WCWorld.h"
#include "WCOrte.h"
#include "WCGreyford.h"

// In der Greyford-Karte ein eigenes Netz: Haeuser an ihrem neuen Platz, dazu Greyfords Gehwege
const FWCLife& FWCLife::Get() { if (WCOrte::Aktiv()) { static FWCLife GG(true); return GG; } static FWCLife G(false); return G; }
int32 FWCLife::Add(FName N, const FVector& P, uint8 Area) { const int32 I = Nodes.Add({ P, Area, {}, false }); Names.Add(N, I); return I; }
void FWCLife::Link(std::initializer_list<FName> Chain)
{
	int32 Prev = INDEX_NONE;
	for (const FName& N : Chain)
	{
		const int32* I = Names.Find(N);
		if (!I) { UE_LOG(LogTemp, Error, TEXT("WC_LIFE Punkt fehlt: %s"), *N.ToString()); Prev = INDEX_NONE; continue; }
		if (Prev != INDEX_NONE) { Nodes[Prev].L.AddUnique(*I); Nodes[*I].L.AddUnique(Prev); }
		Prev = *I;
	}
}

FWCLife::FWCLife(bool bGreyford)
{
	const FWCHouse& W = AWCWorld::House(1); const FWCHouse& C = AWCWorld::House(0); const FWCHouse& M = AWCWorld::House(2);
	const float U = 4.6f;
	struct FP { const TCHAR* N; float X, Y, Z; };
	// ---------- W.C.P.D. (Blender-Meter)
	static const FP WP[] = { { TEXT("w_plaza"), 0, -14.5f, -.36f }, { TEXT("w_fuss"), 0, -12.2f, -.36f }, { TEXT("w_terr"), 0, -9, 0 }, { TEXT("w_tuer"), 0, -6, 0 }, { TEXT("w_halle"), 0, -3, 0 },
		{ TEXT("w_tl"), -2.2f, -.1f, 0 }, { TEXT("w_tr"), 2.2f, -.1f, 0 }, { TEXT("w_vorb"), -2.4f, 2.65f, 0 }, { TEXT("w_brief"), -4.5f, 2.65f, 0 }, { TEXT("w_bhint"), -4.4f, 6.4f, 0 }, { TEXT("w_chef"), -5.9f, 6.5f, 0 },
		{ TEXT("w_chef2"), -8.f, 6.5f, 0 }, { TEXT("w_pass"), -4.f, 2.1f, 0 }, { TEXT("w_emp"), -4.f, .4f, 0 }, { TEXT("w_emp1"), -5.8f, .2f, 0 }, { TEXT("w_emp2"), -7.6f, .2f, 0 }, { TEXT("w_hl"), -3.9f, -1.3f, 0 }, { TEXT("w_hl2"), -1.6f, -2.2f, 0 },
		{ TEXT("w_wart"), 5.f, -3.2f, 0 }, { TEXT("w_wart0"), 2.2f, -2.4f, 0 }, { TEXT("w_dvor"), 5.6f, -1.6f, 0 }, { TEXT("w_dl"), 5.9f, .4f, 0 }, { TEXT("w_d0"), 9.45f, -1.6f, 0 }, { TEXT("w_d1"), 9.5f, -.3f, 0 }, { TEXT("w_d2"), 9.5f, 1.5f, 0 },
		{ TEXT("w_vars"), 4.93f, 2.4f, 0 }, { TEXT("w_ars"), 4.93f, 4.4f, 0 }, { TEXT("w_arsb"), 6.95f, 4.45f, 0 }, { TEXT("w_arsd"), 7.65f, 5.33f, 0 }, { TEXT("w_ars2"), 8.8f, 5.4f, 0 }, { TEXT("w_tf"), 0, -.4f, 0 }, { TEXT("w_tf1"), 0, .5f, 0 }, { TEXT("w_pod0"), 0, 4.75f, 2.3f }, { TEXT("w_pod"), 0, 5.6f, 2.3f },
		{ TEXT("w_podr"), 2.3f, 5.6f, 2.3f }, { TEXT("w_podr1"), 2.3f, 4.75f, 2.3f }, { TEXT("w_upr1"), 2.3f, 1.2f, U }, { TEXT("w_upr"), 2.f, .7f, U }, { TEXT("w_podl"), -2.3f, 5.6f, 2.3f }, { TEXT("w_podl1"), -2.3f, 4.75f, 2.3f }, { TEXT("w_upl1"), -2.3f, 1.2f, U }, { TEXT("w_upl"), -2.f, .7f, U },
		{ TEXT("w_f0"), 0, 0, U }, { TEXT("w_fl"), -3.7f, 0, U }, { TEXT("w_o1t"), -3.7f, -1.12f, U }, { TEXT("w_o1"), -3.7f, -2.2f, U }, { TEXT("w_o1b"), -4.9f, -2.4f, U }, { TEXT("w_fl2"), -4.1f, .05f, U }, { TEXT("w_o3t"), -4.1f, 1.12f, U }, { TEXT("w_o3"), -4.1f, 2.4f, U },
		{ TEXT("w_o3b"), -5.6f, 3.f, U }, { TEXT("w_o3c"), -5.6f, 6.3f, U }, { TEXT("w_s3"), -7.2f, 6.4f, U }, { TEXT("w_akt3"), -9.2f, 6.1f, U }, { TEXT("w_fr"), 3.7f, 0, U }, { TEXT("w_o2t"), 3.7f, -1.12f, U }, { TEXT("w_o2"), 3.7f, -2.2f, U }, { TEXT("w_o2b"), 3.9f, -2.9f, U },
		{ TEXT("w_o2c"), 6.2f, -2.4f, U }, { TEXT("w_o2d"), 9.3f, -3.f, U }, { TEXT("w_s2"), 9.4f, -5.2f, U }, { TEXT("w_fr2"), 4.1f, .05f, U }, { TEXT("w_o4t"), 4.1f, 1.12f, U }, { TEXT("w_o4"), 4.1f, 2.4f, U }, { TEXT("w_o4b"), 5.6f, 3.f, U }, { TEXT("w_o4c"), 5.6f, 6.3f, U },
		{ TEXT("w_s4"), 7.2f, 6.4f, U }, { TEXT("w_akt4"), 9.2f, 6.1f, U }, { TEXT("w_fel"), -9.f, 0, U }, { TEXT("w_fer"), 9.f, 0, U }, { TEXT("w_b1"), -8.f, 2.25f, 0 }, { TEXT("w_b2"), -6.9f, 2.25f, 0 }, { TEXT("w_b3"), -5.8f, 2.25f, 0 } };
	for (const FP& P : WP) { Add(P.N, W.At(P.X, P.Y, P.Z), WCA_Wcpd); }
	Link({ TEXT("w_plaza"), TEXT("w_fuss"), TEXT("w_terr"), TEXT("w_tuer"), TEXT("w_halle"), TEXT("w_tf"), TEXT("w_tf1"), TEXT("w_pod0"), TEXT("w_pod"), TEXT("w_podr"), TEXT("w_podr1"), TEXT("w_upr1"), TEXT("w_upr"), TEXT("w_f0") });
	Link({ TEXT("w_pod"), TEXT("w_podl"), TEXT("w_podl1"), TEXT("w_upl1"), TEXT("w_upl"), TEXT("w_f0") });
	Link({ TEXT("w_halle"), TEXT("w_tl"), TEXT("w_vorb"), TEXT("w_brief"), TEXT("w_bhint"), TEXT("w_chef"), TEXT("w_chef2") });
	Link({ TEXT("w_tl"), TEXT("w_tf"), TEXT("w_tr") }); Link({ TEXT("w_halle"), TEXT("w_tr") });
	Link({ TEXT("w_brief"), TEXT("w_b3"), TEXT("w_b2"), TEXT("w_b1") });
	Link({ TEXT("w_pass"), TEXT("w_emp"), TEXT("w_emp1"), TEXT("w_emp2") }); Link({ TEXT("w_emp"), TEXT("w_hl"), TEXT("w_hl2"), TEXT("w_halle") }); Link({ TEXT("w_hl2"), TEXT("w_tl") });
	Link({ TEXT("w_halle"), TEXT("w_wart0"), TEXT("w_wart"), TEXT("w_dvor"), TEXT("w_dl"), TEXT("w_vars"), TEXT("w_ars"), TEXT("w_arsb"), TEXT("w_arsd"), TEXT("w_ars2") }); Link({ TEXT("w_wart0"), TEXT("w_dvor"), TEXT("w_d0"), TEXT("w_d1"), TEXT("w_d2") });
	Link({ TEXT("w_tr"), TEXT("w_wart0") });
	Link({ TEXT("w_f0"), TEXT("w_fl"), TEXT("w_o1t"), TEXT("w_o1"), TEXT("w_o1b") }); Link({ TEXT("w_fl"), TEXT("w_fl2"), TEXT("w_o3t"), TEXT("w_o3"), TEXT("w_o3b"), TEXT("w_o3c"), TEXT("w_s3"), TEXT("w_akt3") }); Link({ TEXT("w_fl2"), TEXT("w_fel") });
	Link({ TEXT("w_f0"), TEXT("w_fr"), TEXT("w_o2t"), TEXT("w_o2"), TEXT("w_o2b") }); Link({ TEXT("w_o2"), TEXT("w_o2c"), TEXT("w_o2d"), TEXT("w_s2") });
	Link({ TEXT("w_fr"), TEXT("w_fr2"), TEXT("w_o4t"), TEXT("w_o4"), TEXT("w_o4b"), TEXT("w_o4c"), TEXT("w_s4"), TEXT("w_akt4") }); Link({ TEXT("w_fr2"), TEXT("w_fer") });
	// ---------- Cafe, Markt
	static const FP CP[] = { { TEXT("c_vor"), -.8f, -5.6f, 0 }, { TEXT("c_tuer"), -.8f, -2.7f, 0 }, { TEXT("c_gang"), -.15f, -2.2f, 0 }, { TEXT("c_theke"), -.15f, -.2f, 0 }, { TEXT("c_wc0"), 1.32f, .8f, 0 }, { TEXT("c_wc"), 1.32f, 2.5f, 0 } };
	for (const FP& P : CP) { Add(P.N, C.At(P.X, P.Y, P.Z), WCA_Cafe); }
	Link({ TEXT("c_vor"), TEXT("c_tuer"), TEXT("c_gang"), TEXT("c_theke"), TEXT("c_wc0"), TEXT("c_wc") });
	static const FP MP[] = { { TEXT("m_vor"), 0, -6.3f, 0 }, { TEXT("m_tuer"), 0, -3.2f, 0 }, { TEXT("m_0"), -.4f, -2.f, 0 }, { TEXT("m_g2"), -.4f, 2.45f, 0 }, { TEXT("m_th"), -2.7f, 2.43f, 0 }, { TEXT("m_g1"), -2.7f, -1.8f, 0 }, { TEXT("m_ob"), -1.9f, -2.f, 0 }, { TEXT("m_g3v"), 1.85f, -1.45f, 0 }, { TEXT("m_g3h"), 1.85f, 2.9f, 0 }, { TEXT("m_kue"), 4.4f, 2.8f, 0 }, { TEXT("m_kv"), 4.4f, -.9f, 0 } };
	for (const FP& P : MP) { Add(P.N, M.At(P.X, P.Y, P.Z), WCA_Markt); }
	Link({ TEXT("m_vor"), TEXT("m_tuer"), TEXT("m_0"), TEXT("m_g2"), TEXT("m_th"), TEXT("m_g1"), TEXT("m_ob"), TEXT("m_0"), TEXT("m_g3v"), TEXT("m_g3h"), TEXT("m_kue"), TEXT("m_kv") });
	// ---------- Gehwege von Enes' Stadt: Raster aus Blockecken, Zebrastreifen mit Bordsteinstufe
	{
		auto Ci = [](float X, float Y, float Z) { return AWCWorld::City(X, Y, Z); };
		const float XS[] = { -64.4f, -47.6f, -8.4f, 8.4f, 47.6f, 64.4f }, YS[] = { -56.4f, -39.6f, -8.4f, 8.4f, 39.6f, 56.4f };
		auto Nm = [](int32 X, int32 Y) { return FName(*FString::Printf(TEXT("g_%d_%d"), X, Y)); };
		auto Corner = [](int32 X, int32 Y) { return (X == 0 || X == 5) && (Y == 0 || Y == 5); };   // dort ist kein Gehweg
		for (int32 X = 0; X < 6; ++X) { for (int32 Y = 0; Y < 6; ++Y) { if (!Corner(X, Y)) { Add(Nm(X, Y), Ci(XS[X], YS[Y], 0.17f), WCA_Street); } } }
		int32 Nz = 0;
		auto Edge = [&](int32 X0, int32 Y0, int32 X1, int32 Y1, bool bRoad)
		{
			if (Corner(X0, Y0) || Corner(X1, Y1)) { return; }
			if (!bRoad) { Link({ Nm(X0, Y0), Nm(X1, Y1) }); return; }
			// Zebrastreifen: Bordstein runter, hinueber, Bordstein hoch
			const FVector A(XS[X0], YS[Y0], 0.f), B(XS[X1], YS[Y1], 0.f), D = (B - A).GetSafeNormal(), M = (A + B) * 0.5f;
			const FName N[4] = { FName(*FString::Printf(TEXT("z%d_a"), Nz)), FName(*FString::Printf(TEXT("z%d_b"), Nz)), FName(*FString::Printf(TEXT("z%d_c"), Nz)), FName(*FString::Printf(TEXT("z%d_d"), Nz)) };
			const float Q[4] = { -6.25f, -5.75f, 5.75f, 6.25f }, Z[4] = { 0.17f, 0.015f, 0.015f, 0.17f };
			for (int32 k = 0; k < 4; ++k) { const FVector P = M + D * Q[k]; Nodes[Add(N[k], Ci(P.X, P.Y, Z[k]), WCA_Street)].bPass = true; }
			Link({ Nm(X0, Y0), N[0], N[1], N[2], N[3], Nm(X1, Y1) }); ++Nz;
		};
		for (int32 Y = 0; Y < 6; ++Y) { for (int32 X = 0; X < 5; ++X) { const bool bStation = X == 1 && Y == 2; if (!bStation) { Edge(X, Y, X + 1, Y, X % 2 == 0); } } }
		for (int32 X = 0; X < 6; ++X) { for (int32 Y = 0; Y < 5; ++Y) { Edge(X, Y, X, Y + 1, Y % 2 == 0); } }
		auto S = [&](const TCHAR* N, float X, float Y, float Z) { Add(N, Ci(X, Y, Z), WCA_Street); };
		// vor der Wache am Schild vorbei, Cafe, Markt, Park
		S(TEXT("s_w1"), -46.4f, -6.6f, 0.17f); S(TEXT("s_w2"), -36.f, -6.6f, 0.17f); S(TEXT("s_w3"), -24.f, -6.6f, 0.17f); Link({ Nm(1, 2), TEXT("s_w1"), TEXT("s_w2"), TEXT("s_w3"), Nm(2, 2) }); Link({ TEXT("s_w2"), TEXT("w_plaza") });
		S(TEXT("s_c"), 41.96f, -8.4f, 0.17f); Link({ Nm(3, 2), TEXT("s_c"), Nm(4, 2) }); Link({ TEXT("s_c"), TEXT("c_vor") });
		S(TEXT("s_m"), -28.f, 56.4f, 0.17f); Link({ Nm(1, 5), TEXT("s_m"), Nm(2, 5) }); Link({ TEXT("s_m"), TEXT("m_vor") });
		S(TEXT("p_n"), 20.f, -8.4f, 0.17f); S(TEXT("p_1"), 20.f, -12.f, 0.22f); S(TEXT("p_2"), 20.f, -19.4f, 0.22f); S(TEXT("p_3"), 15.6f, -19.2f, 0.2f); S(TEXT("p_4"), 15.6f, -24.f, 0.22f); S(TEXT("p_5"), 15.6f, -28.8f, 0.2f); S(TEXT("p_6"), 20.f, -28.8f, 0.22f); S(TEXT("p_7"), 24.4f, -28.8f, 0.2f); S(TEXT("p_8"), 24.4f, -24.f, 0.22f); S(TEXT("p_9"), 24.4f, -19.2f, 0.2f); S(TEXT("p_s"), 20.f, -37.f, 0.22f); S(TEXT("p_ss"), 20.f, -39.6f, 0.17f);
		Link({ Nm(3, 2), TEXT("p_n"), TEXT("p_1"), TEXT("p_2"), TEXT("p_3"), TEXT("p_4"), TEXT("p_5"), TEXT("p_6"), TEXT("p_7"), TEXT("p_8"), TEXT("p_9"), TEXT("p_2") }); Link({ TEXT("p_6"), TEXT("p_s"), TEXT("p_ss") }); Link({ Nm(3, 1), TEXT("p_ss"), Nm(4, 1) }); Link({ TEXT("p_n"), TEXT("s_c") });
		// Rathaus, Krankenhaus, Schule: hinein durch die Tuer (Bank und Tankstelle haben in der Datei eine Bruestung hinter der Tuer)
		S(TEXT("r_0"), -28.f, 8.4f, 0.17f); S(TEXT("r_1"), -28.f, 12.f, 0.17f); S(TEXT("r_1b"), -28.f, 12.9f, 0.4f); S(TEXT("r_2"), -28.f, 13.9f, 0.62f); S(TEXT("r_t"), -28.f, 14.6f, 0.77f); S(TEXT("r_i"), -28.f, 17.6f, 0.77f); S(TEXT("r_j"), -33.f, 18.2f, 0.77f); Link({ Nm(1, 3), TEXT("r_0"), Nm(2, 3) }); Link({ TEXT("r_0"), TEXT("r_1"), TEXT("r_1b"), TEXT("r_2"), TEXT("r_t"), TEXT("r_i"), TEXT("r_j") });
		S(TEXT("k_0"), 32.6f, 8.4f, 0.17f); S(TEXT("k_1"), 32.4f, 12.3f, 0.17f); S(TEXT("k_2"), 28.f, 13.3f, 0.17f); S(TEXT("k_t"), 28.f, 14.6f, 0.33f); S(TEXT("k_i"), 28.f, 17.4f, 0.33f); S(TEXT("k_j"), 34.f, 18.f, 0.33f); Link({ Nm(3, 3), TEXT("k_0"), Nm(4, 3) }); Link({ TEXT("k_0"), TEXT("k_1"), TEXT("k_2"), TEXT("k_t"), TEXT("k_i"), TEXT("k_j") });
		S(TEXT("sc_0"), 28.f, 56.4f, 0.17f); S(TEXT("sc_t"), 28.f, 58.6f, 0.33f); S(TEXT("sc_i"), 28.f, 61.f, 0.33f); Link({ Nm(3, 5), TEXT("sc_0"), Nm(4, 5) }); Link({ TEXT("sc_0"), TEXT("sc_t"), TEXT("sc_i") });
		for (const TCHAR* N : { TEXT("r_1"), TEXT("r_1b"), TEXT("r_2"), TEXT("r_t"), TEXT("k_1"), TEXT("k_2"), TEXT("k_t"), TEXT("sc_t"), TEXT("s_w2") }) { Nodes[Names.FindChecked(N)].bPass = true; }

		// ---------- Downtown: Gehwege um jeden Block, Zebrastreifen an den Kreuzungen, Anschluss an die alte Innenstadt
		const float DX[] = { -260.f, -130.f, 0.f, 130.f, 260.f }, DY[] = { 100.f, 210.f, 320.f, 430.f, 525.f }; const float Q = 8.5f;
		auto Dn = [](int32 I, int32 J, int32 Sx, int32 Sy) { return FName(*FString::Printf(TEXT("d_%d_%d_%d%d"), I, J, Sx > 0, Sy > 0)); };
		for (int32 I = 0; I < 5; ++I) { for (int32 J = 0; J < 5; ++J) { for (int32 Sx : { -1, 1 }) { for (int32 Sy : { -1, 1 }) { Add(Dn(I, J, Sx, Sy), Ci(DX[I] + Sx * Q, DY[J] + Sy * Q, 0.17f), WCA_Street); } } } }
		int32 Dz = 0;
		auto Zebra = [&](FName A, FName B)
		{
			const FVector PA = Nodes[Names.FindChecked(A)].P, PB = Nodes[Names.FindChecked(B)].P, D = (PB - PA).GetSafeNormal(), M = (PA + PB) * 0.5f;
			const FName N[4] = { FName(*FString::Printf(TEXT("dz%d_a"), Dz)), FName(*FString::Printf(TEXT("dz%d_b"), Dz)), FName(*FString::Printf(TEXT("dz%d_c"), Dz)), FName(*FString::Printf(TEXT("dz%d_d"), Dz)) };
			const float QQ[4] = { -6.9f, -6.3f, 6.3f, 6.9f }, Z[4] = { 17.f, 4.f, 4.f, 17.f };
			for (int32 k = 0; k < 4; ++k) { const FVector P = M + D * QQ[k] * 100.f; Nodes[Add(N[k], FVector(P.X, P.Y, M.Z - 17.f + Z[k]), WCA_Street)].bPass = true; }
			Link({ A, N[0], N[1], N[2], N[3], B }); ++Dz;
		};
		for (int32 I = 0; I < 5; ++I)
		{
			for (int32 J = 0; J < 5; ++J)
			{
				for (int32 Sy : { -1, 1 }) { if (I < 4) { Link({ Dn(I, J, 1, Sy), Dn(I + 1, J, -1, Sy) }); } }          // Gehweg entlang der Querstrasse
				for (int32 Sx : { -1, 1 }) { if (J < 4) { Link({ Dn(I, J, Sx, 1), Dn(I, J + 1, Sx, -1) }); } }          // Gehweg entlang der Laengsstrasse
				for (int32 Sy : { -1, 1 }) { Zebra(Dn(I, J, -1, Sy), Dn(I, J, 1, Sy)); }                                  // ueber die Laengsstrasse
				for (int32 Sx : { -1, 1 }) { Zebra(Dn(I, J, Sx, -1), Dn(I, J, Sx, 1)); }                                  // ueber die Querstrasse
			}
		}
		Link({ Nm(2, 5), Dn(2, 0, -1, -1) }); Link({ Nm(3, 5), Dn(2, 0, 1, -1) });
	}

	for (const TCHAR* N : { TEXT("w_tuer"), TEXT("w_terr"), TEXT("w_fuss"), TEXT("w_vorb"), TEXT("w_brief"), TEXT("w_pass"), TEXT("w_emp"), TEXT("w_vars"), TEXT("w_arsb"), TEXT("w_arsd"), TEXT("w_tl"), TEXT("w_tr"), TEXT("w_tf"), TEXT("w_tf1"), TEXT("w_pod0"), TEXT("w_pod"), TEXT("w_podr"), TEXT("w_podr1"), TEXT("w_podl"), TEXT("w_podl1"),
		TEXT("w_upr1"), TEXT("w_upr"), TEXT("w_upl1"), TEXT("w_upl"), TEXT("w_f0"), TEXT("w_fl"), TEXT("w_fr"), TEXT("w_fl2"), TEXT("w_fr2"), TEXT("w_o1t"), TEXT("w_o2t"), TEXT("w_o3t"), TEXT("w_o4t"), TEXT("w_d0"), TEXT("w_dvor"), TEXT("c_tuer"), TEXT("c_gang"), TEXT("c_vor"), TEXT("m_tuer"), TEXT("m_vor"), TEXT("m_tuer") })
	{ if (const int32* I = Names.Find(N)) { Nodes[*I].bPass = true; } }

	// ---------- Plaetze
	struct FS { const TCHAR* N; float X, Y, F, Top, Deg; bool bDesk; };
	static const FS SS[] = { { TEXT("w_emp2"), -7.6f, -1.05f, 0, .5f, -90, true }, { TEXT("w_emp1"), -5.8f, -1.05f, 0, .5f, -90, true }, { TEXT("w_d1"), 8.55f, -.3f, 0, .5f, 180, true }, { TEXT("w_d2"), 8.55f, 1.5f, 0, .5f, 180, true },
		{ TEXT("w_b1"), -8.f, 3.05f, 0, .49f, 90, false }, { TEXT("w_b2"), -6.9f, 3.05f, 0, .49f, 90, false }, { TEXT("w_b3"), -5.8f, 3.05f, 0, .49f, 90, false }, { TEXT("w_chef2"), -8.f, 5.55f, 0, .49f, -90, false },
		{ TEXT("w_s2"), 8.65f, -5.2f, U, 5.1f, 180, true }, { TEXT("w_o2b"), 3.9f, -3.9f, U, 5.09f, -90, false }, { TEXT("w_s3"), -7.2f, 5.65f, U, 5.1f, -90, true }, { TEXT("w_s4"), 7.2f, 5.65f, U, 5.1f, -90, true } };
	for (const FS& X : SS) { Seats.Add({ W.At(X.X, X.Y, X.F) + FVector(0.f, 0.f, 96.f + (X.Top - X.F) * 100.f * W.S - 48.f), (float)FRotator::NormalizeAxis(180.f - X.Deg), Names.FindChecked(X.N), X.bDesk }); }
	Files = { Names.FindChecked(TEXT("w_akt3")), Names.FindChecked(TEXT("w_akt4")) }; FilesYaw = { 0.f, 180.f };   // Aktenschraenke Buero 3 und 4
	Coffee = { Names.FindChecked(TEXT("c_theke")) }; Toilet = { Names.FindChecked(TEXT("c_wc")) };
	CoffeeYaw = (C.At(-2.f, 1.4f, 0.f) - C.At(-.15f, -.2f, 0.f)).Rotation().Yaw;
	Shop = { Names.FindChecked(TEXT("m_g2")), Names.FindChecked(TEXT("m_th")), Names.FindChecked(TEXT("m_g3h")), Names.FindChecked(TEXT("m_kue")), Names.FindChecked(TEXT("m_ob")), Names.FindChecked(TEXT("r_j")), Names.FindChecked(TEXT("k_j")), Names.FindChecked(TEXT("sc_i")) };
	if (bGreyford) { Greyford(); }
	UE_LOG(LogTemp, Log, TEXT("WC_LIFE %d Wegpunkte, %d Sitzplaetze%s"), Nodes.Num(), Seats.Num(), bGreyford ? TEXT(" (Greyford)") : TEXT(""));
}

// Greyford: Wache, Cafe und Markt samt Eingaengen an ihren neuen Platz; die alten Gehwege fallen weg, dafuer Greyfords (greyford.txt)
void FWCLife::Greyford()
{
	TSet<int32> Keep;
	for (const TPair<FName, int32>& KV : Names)
	{
		const FString N = KV.Key.ToString();
		if ((Nodes[KV.Value].Area & (WCA_Wcpd | WCA_Cafe | WCA_Markt)) || N.StartsWith(TEXT("s_w")) || N == TEXT("s_c") || N == TEXT("s_m")) { Keep.Add(KV.Value); }
	}
	for (FWCLifeSeat& S : Seats) { S.Yaw = WCOrte::MapYaw(S.Sit, S.Yaw); S.Sit = WCOrte::Map(S.Sit); }
	for (int32 i = 0; i < FilesYaw.Num() && i < Files.Num(); ++i) { FilesYaw[i] = WCOrte::MapYaw(Nodes[Files[i]].P, FilesYaw[i]); }
	if (Coffee.Num()) { CoffeeYaw = WCOrte::MapYaw(Nodes[Coffee[0]].P, CoffeeYaw); }
	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		if (!Keep.Contains(i)) { Nodes[i].Area = 0; Nodes[i].L.Reset(); continue; }
		Nodes[i].L.RemoveAll([&Keep](int32 j) { return !Keep.Contains(j); });
		Nodes[i].P = WCOrte::Map(Nodes[i].P);
	}
	Shop.RemoveAll([this](int32 i) { return Nodes[i].Area == 0; });
	const int32 Base = Nodes.Num();
	for (const FString& Ln : AWCGreyford::Daten())
	{
		TArray<FString> A; Ln.ParseIntoArrayWS(A);
		if (A.Num() >= 4 && A[0] == TEXT("N")) { Nodes.Add({ WCOrte::G(FCString::Atof(*A[1]), FCString::Atof(*A[2]), FCString::Atof(*A[3])), WCA_Street, {}, false }); }
		else if (A.Num() >= 3 && A[0] == TEXT("K"))
		{
			const int32 X = Base + FCString::Atoi(*A[1]), Y = Base + FCString::Atoi(*A[2]);
			if (Nodes.IsValidIndex(X) && Nodes.IsValidIndex(Y)) { Nodes[X].L.AddUnique(Y); Nodes[Y].L.AddUnique(X); }
		}
	}
	// Eingaenge der Haeuser an den naechsten Greyford-Gehweg haengen
	for (const TCHAR* N : { TEXT("s_w1"), TEXT("s_w3"), TEXT("s_c"), TEXT("s_m") })
	{
		const int32* I = Names.Find(N); if (!I) { continue; }
		int32 Best = INDEX_NONE; float BD = FMath::Square(3000.f);
		for (int32 j = Base; j < Nodes.Num(); ++j) { const float D = FVector::DistSquared2D(Nodes[j].P, Nodes[*I].P); if (D < BD) { BD = D; Best = j; } }
		if (Best != INDEX_NONE) { Nodes[*I].L.AddUnique(Best); Nodes[Best].L.AddUnique(*I); }
		else { UE_LOG(LogTemp, Warning, TEXT("WC_LIFE %s: kein Greyford-Gehweg in der Naehe"), N); }
	}
	UE_LOG(LogTemp, Log, TEXT("WC_LIFE Greyford: %d Haus-Punkte, %d Gehweg-Punkte"), Keep.Num(), Nodes.Num() - Base);
}

int32 FWCLife::Nearest(const FVector& P, uint8 Areas) const
{
	int32 Best = 0; float BD = MAX_flt;
	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		if (!(Nodes[i].Area & Areas)) { continue; }
		const float D = FVector::DistSquared(Nodes[i].P, P);
		if (D < BD) { BD = D; Best = i; }
	}
	return Best;
}
int32 FWCLife::RandomNode(uint8 Areas) const
{
	for (int32 k = 0; k < 200; ++k) { const int32 i = FMath::RandRange(0, Nodes.Num() - 1); if ((Nodes[i].Area & Areas) && !Nodes[i].bPass) { return i; } }
	return 0;
}
bool FWCLife::Path(int32 A, int32 B, TArray<FVector>& Out) const
{
	Out.Reset();
	if (!Nodes.IsValidIndex(A) || !Nodes.IsValidIndex(B)) { return false; }
	// Dijkstra mit Heap (Greyfords Gehwege haben einige tausend Punkte)
	TArray<float> Dist; Dist.Init(MAX_flt, Nodes.Num()); TArray<int32> Prev; Prev.Init(INDEX_NONE, Nodes.Num());
	struct FQ { float D; int32 N; bool operator<(const FQ& O) const { return D < O.D; } };
	TArray<FQ> Heap; Heap.HeapPush({ 0.f, A }); Dist[A] = 0.f;
	while (Heap.Num())
	{
		FQ Q; Heap.HeapPop(Q, EAllowShrinking::No);
		if (Q.D > Dist[Q.N]) { continue; }
		if (Q.N == B) { break; }
		for (int32 L : Nodes[Q.N].L) { const float D = Q.D + FVector::Dist(Nodes[Q.N].P, Nodes[L].P); if (D < Dist[L]) { Dist[L] = D; Prev[L] = Q.N; Heap.HeapPush({ D, L }); } }
	}
	if (A != B && Prev[B] == INDEX_NONE) { return false; }
	for (int32 N = B; N != INDEX_NONE; N = Prev[N]) { Out.Insert(Nodes[N].P, 0); }
	return true;
}
