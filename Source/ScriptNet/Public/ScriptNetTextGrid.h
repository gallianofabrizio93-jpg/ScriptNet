#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "ScriptNetTextGrid.generated.h"

/**
 * Zeichenpuffer eines Bildschirms: jedes Feld hat ein Zeichen, eine Schrift- und eine Hintergrundfarbe.
 * Mehrere Bildschirme (Bildschirmwand) koennen sich einen Puffer teilen.
 */
struct SCRIPTNET_API FScriptNetTextBuffer
{
	int32 Width = 0;
	int32 Height = 0;
	TArray<TCHAR> Chars;
	TArray<FLinearColor> Fore;
	TArray<FLinearColor> Back;
	FLinearColor ClearFore = FLinearColor(0.85f, 0.88f, 0.9f);
	FLinearColor ClearBack = FLinearColor(0.004f, 0.008f, 0.012f);
	uint32 Version = 1;
	/** Skript zeichnet gerade unsichtbar (hold) - erst flush zeigt das Bild */
	bool bHold = false;

	/** Grafik ueber dem Text: Linien und Rechtecke. Koordinaten in Zeichenfeldern (ab 0, Kommazahlen erlaubt). */
	struct FShape
	{
		uint8 Type = 0; // 0 Linie, 1 gefuelltes Rechteck, 2 Rahmen
		FVector2f A = FVector2f::ZeroVector;
		FVector2f B = FVector2f::ZeroVector;
		FLinearColor Color = FLinearColor::White;
		float Thickness = 1.f;
	};
	TArray<FShape> Shapes;
	void AddShape(uint8 Type, float X0, float Y0, float X1, float Y1, const FLinearColor& Color, float Thickness);
	void ClearShapes();

	void Resize(int32 W, int32 H);
	void Clear();
	void Clear(const FLinearColor& InBack);
	bool IsValidPos(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < Width && Y < Height; }
	int32 Index(int32 X, int32 Y) const { return Y * Width + X; }
	/** X/Y ab 0. Back mit Alpha 0 = Hintergrund unveraendert lassen */
	void Print(int32 X, int32 Y, const FString& Text, const FLinearColor& InFore, const FLinearColor& InBack = FLinearColor::Transparent);
	void Fill(int32 X, int32 Y, int32 W, int32 H, TCHAR Ch, const FLinearColor& InFore, const FLinearColor& InBack);
	/** Mehrzeiligen Text ab Zeile 0 schreiben, zu lange Zeilen werden umgebrochen, oben wird abgeschnitten (Terminal) */
	void SetTerminal(const FString& Text, const FLinearColor& InFore);
};

/**
 * Bildschirmflaeche: zeichnet einen Zeichenpuffer als scharfes, flaches Bild (Widget) auf die Bildflaeche.
 * Lage: Komponente sitzt in der Mitte der Bildflaeche, Bild zeigt nach lokal +X.
 */
UCLASS(ClassGroup = (ScriptNet), meta = (BlueprintSpawnableComponent))
class SCRIPTNET_API UScriptNetTextGrid : public UWidgetComponent
{
	GENERATED_BODY()

public:
	UScriptNetTextGrid(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** Eigenen Puffer anlegen. Groesse in cm (Breite, Hoehe). */
	void Setup(int32 Cols, int32 Rows, float WidthCm, float HeightCm);

	/** Fremden (geteilten) Puffer anzeigen, ab Spalte ColOffset, VisibleCols Spalten breit */
	void ShowBuffer(TSharedPtr<FScriptNetTextBuffer> InBuffer, int32 ColOffset, int32 VisibleCols);

	TSharedPtr<FScriptNetTextBuffer> GetBuffer() const { return Buffer; }
	FScriptNetTextBuffer& Buf() { return *Buffer; }

	/** Nach Aenderungen am Puffer aufrufen */
	void MarkChanged();

	/** Groesse eines Zeichenfelds in Bildpunkten */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	FVector2D CellPixels = FVector2D(12.f, 22.f);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	TSharedPtr<FScriptNetTextBuffer> Buffer;
	TSharedPtr<class SScriptNetTextGridWidget> GridWidget;
	int32 Offset = 0;
	int32 Cols = 1;
	int32 RowsN = 1;
	float WidthCm = 10.f;
	float HeightCm = 10.f;
	uint32 DrawnVersion = 0;
	float HoldTime = 0.f;
	float Accum = 0.f;

	void Apply();
};
