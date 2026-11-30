#pragma once

#include "CoreMinimal.h"

/**
 * Masse der ScriptNet-Modelle (in cm, Unreal-Achsen: X = vorne, Z = oben).
 * MUSS zu Tools/make_models.py passen – dort werden die Modelle mit denselben Zahlen erzeugt.
 */
namespace ScriptNetLayout
{
	// ---------- Computer (Schreibtisch mit Monitor) ----------
	// Bildschirmflaeche des Monitors: zeigt nach +X
	// (Modell "Computer2" aus Tripo: dunkle Bildflaeche X -13.9, Y -56..49, Z 118..165)
	constexpr float MonitorScreenX = -26.9f;  // Vorderseite der Bildflaeche
	constexpr float MonitorCenterY = -3.f;
	constexpr float MonitorScreenTopZ = 147.f;
	constexpr float MonitorScreenBottomZ = 100.f;
	constexpr float MonitorTextSize = 4.0f;
	constexpr int32 MonitorLines = 10;
	constexpr int32 MonitorChars = 34;

	// ---------- Rack ----------
	constexpr int32 RackBays = 8;
	// (Modell "Rack" aus Tripo: Front X 33.7, 7 Faecher + Lueftung, Mitte 158 .. 25)
	// Einschuebe sitzen IM Schrank: Vorderkante der Teile (lokal X 0..6) buendig mit der Front
	constexpr float RackFrontX = 36.f;
	constexpr float RackTopBayZ = 173.f;
	constexpr float RackBayStep = 22.3f;
	constexpr float RackLabelY = 33.f;

	inline FVector RackBayLocation(int32 Bay)
	{
		return FVector(RackFrontX, 0.f, RackTopBayZ - RackBayStep * Bay);
	}

	// ---------- Schaltpult ----------
	constexpr float PanelTiltDeg = 35.f;               // Neigung der Bedienflaeche
	inline FVector PanelFaceCenter() { return FVector(10.f, 0.f, 102.f); }
	inline FVector PanelNormal()
	{
		const float R = FMath::DegreesToRadians(PanelTiltDeg);
		return FVector(FMath::Sin(R), 0.f, FMath::Cos(R));
	}
	/** Richtung "nach oben" auf der schraegen Flaeche (nach hinten-oben) */
	inline FVector PanelUp()
	{
		const float R = FMath::DegreesToRadians(PanelTiltDeg);
		return FVector(-FMath::Cos(R), 0.f, FMath::Sin(R));
	}
	constexpr float PanelColStep = 37.5f;
	constexpr float PanelRowStep = 22.f;

	inline FVector PanelSlotCenter(int32 Col, int32 Row)
	{
		const float Y = 1.5f * PanelColStep - Col * PanelColStep; // Spalte 1 links (vom Spieler aus)
		const float Up = (1 - Row) * PanelRowStep;               // Reihe 1 oben
		return PanelFaceCenter() + FVector(0.f, Y, 0.f) + PanelUp() * Up;
	}
	/** Module liegen flach (lokal +Z = Flaechennormale) */
	inline FQuat PanelModuleRotation() { return FRotator(-PanelTiltDeg, 0.f, 0.f).Quaternion(); }
	/** Text schaut entlang der Flaechennormale */
	inline FQuat PanelTextRotation() { return FRotator(90.f - PanelTiltDeg, 0.f, 0.f).Quaternion(); }
}
