// Willow City: Tabelle aller Waffen und Gegenstaende (fuer Arsenal, Kofferraum und Inventar).

#pragma once

#include "CoreMinimal.h"

// Zombie-Wellen-Modus: vorerst aus (1 = Knopf am Ring und Menuepunkt wieder an)
// Story (Kapitel 1) vorerst abgeschaltet, Code bleibt im Projekt: auf 1 setzen, dann ist sie wieder da
#ifndef WC_STORY_MODE
#define WC_STORY_MODE 1
#endif

#ifndef WC_ZOMBIE_MODE
#define WC_ZOMBIE_MODE 0
#endif

struct FWCItemDef
{
	const TCHAR* Id;
	const TCHAR* Name;
	const TCHAR* Mesh;      // Modell (leer = Kiste / Baustein)
	int32 Slot;             // 0 Schrotflinte, 1 Pistole, 2 Gewehr, -1 Gegenstand
	int32 Mag;
	int32 Reserve;
	float Damage;
	float Interval;
	bool bAuto;
	const TCHAR* Desc;
	float Grip = 0.f;  // Modellmitte liegt so viele cm vor der rechten Hand
	float Fore = 0.f;  // linke Hand so viele cm vor der rechten Hand
};

inline const FWCItemDef* WCFindItem(FName Id)
{
	static const FWCItemDef Items[] = {
		{ TEXT("Shotgun"),      TEXT("Schrotflinte"),        TEXT("/Game/WillowCity/Weapons/SM_Shotgun.SM_Shotgun"),             0, 6,  24,  12.f, 0.95f,  false, TEXT("Pump-Action, 6 Patronen, 8 Schrotkugeln pro Schuss. Stark auf kurze Distanz."), 18.f, 30.f },
		{ TEXT("Makarov"),      TEXT("Makarov"),             TEXT(""),                                                          1, 8,  32,  34.f, 0.22f,  false, TEXT("Sowjetische Dienstpistole, 8 Schuss. Klein, zuverlässig."), 0.f, 0.f },
		{ TEXT("M1911"),        TEXT("M1911"),               TEXT("/Game/WillowCity/Weapons/SM_M1911.SM_M1911"),                 1, 7,  28,  40.f, 0.26f,  false, TEXT("Alte .45er Armeepistole, 7 Schuss, viel Wumms."), 3.f, 0.f },
		{ TEXT("PolicePistol"), TEXT("Dienstpistole"),       TEXT("/Game/WillowCity/Weapons/SM_PolicePistol.SM_PolicePistol"),   1, 15, 45,  28.f, 0.2f,   false, TEXT("Standardwaffe der W.C.P.D.-Streife, 15 Schuss."), 3.f, 0.f },
		{ TEXT("MakarovPM"),    TEXT("Makarov PM"),          TEXT("/Game/WillowCity/Weapons/SM_MakarovPM.SM_MakarovPM"),         1, 8,  32,  34.f, 0.22f,  false, TEXT("Makarov aus der Asservatenkammer, 8 Schuss."), 3.f, 0.f },
		{ TEXT("M4"),           TEXT("M4"),                  TEXT("/Game/WillowCity/Weapons/SM_M4.SM_M4"),                       2, 30, 90,  22.f, 0.095f, true,  TEXT("Sturmgewehr der W.C.P.D., Dauerfeuer, 30 Schuss."), 20.f, 30.f },
		{ TEXT("AK47"),         TEXT("AK-47"),               TEXT("/Game/WillowCity/Weapons/SM_AK47.SM_AK47"),                   2, 30, 90,  26.f, 0.1f,   true,  TEXT("Beschlagnahmtes Sturmgewehr, 30 Schuss, kraeftiger Rueckstoss."), 22.f, 32.f },
		{ TEXT("AR70"),         TEXT("AR70"),                TEXT("/Game/WillowCity/Weapons/SM_AR70.SM_AR70"),                   2, 30, 90,  23.f, 0.09f,  true,  TEXT("Italienisches Sturmgewehr, 30 Schuss, ruhig im Anschlag."), 24.f, 34.f },
		{ TEXT("Tommy"),        TEXT("Thompson M1928"),      TEXT("/Game/WillowCity/Weapons/SM_Tommy.SM_Tommy"),                 2, 50, 100, 18.f, 0.075f, true,  TEXT("Maschinenpistole mit Trommelmagazin aus den 1920ern, 50 Schuss."), 16.f, 28.f },
		{ TEXT("ZombieStart"),  TEXT("Zombie-Modus starten"), TEXT(""),                                                         -3, 0, 0,   0.f, 0.f,    false, TEXT("Großer roter Knopf am Ring: startet die Zombie-Wellen."), 0.f, 0.f },
		{ TEXT("ShellBox"),     TEXT("Schrotpatronen"),      TEXT("/Game/WillowCity/Ammo/SM_Ammo_BulletBox.SM_Ammo_BulletBox"),  -1, 0, 0,   0.f, 0.f,    false, TEXT("Schachtel Schrotpatronen: fuellt die Reserve der Schrotflinte auf."), 0.f, 0.f },
		{ TEXT("Bandage"),      TEXT("Verband"),            TEXT(""),  -1, 0, 0,   0.f, 0.f,    false, TEXT("H gedrückt halten: stillt Blutungen und gibt etwas Leben zurück."), 0.f, 0.f },
		{ TEXT("AmmoBox"),      TEXT("Munitionskiste"),      TEXT("/Game/WillowCity/Ammo/SM_Ammo_OldBox.SM_Ammo_OldBox"),        -1, 0, 0,   0.f, 0.f,    false, TEXT("Fuellt die Reservemunition aller Waffen auf."), 0.f, 0.f },
	};
	for (const FWCItemDef& I : Items)
	{
		if (Id == FName(I.Id)) { return &I; }
	}
	return nullptr;
}
