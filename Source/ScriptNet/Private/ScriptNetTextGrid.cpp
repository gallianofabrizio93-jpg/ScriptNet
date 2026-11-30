#include "ScriptNetTextGrid.h"

#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Styling/CoreStyle.h"

// =========================================================== Puffer

void FScriptNetTextBuffer::Resize(int32 W, int32 H)
{
	Width = FMath::Clamp(W, 1, 1024);
	Height = FMath::Clamp(H, 1, 256);
	Chars.Init(TEXT(' '), Width * Height);
	Fore.Init(ClearFore, Width * Height);
	Back.Init(ClearBack, Width * Height);
	++Version;
}

void FScriptNetTextBuffer::Clear()
{
	Clear(ClearBack);
}

void FScriptNetTextBuffer::Clear(const FLinearColor& InBack)
{
	for (int32 i = 0; i < Chars.Num(); ++i)
	{
		Chars[i] = TEXT(' ');
		Fore[i] = ClearFore;
		Back[i] = InBack;
	}
	Shapes.Reset();
	++Version;
}

void FScriptNetTextBuffer::AddShape(uint8 Type, float X0, float Y0, float X1, float Y1, const FLinearColor& Color, float Thickness)
{
	if (Shapes.Num() >= 4000) return;
	FShape S;
	S.Type = Type; S.A = FVector2f(X0, Y0); S.B = FVector2f(X1, Y1); S.Color = Color; S.Thickness = FMath::Clamp(Thickness, 0.5f, 12.f);
	S.Color.A = 1.f;
	Shapes.Add(S);
	++Version;
}

void FScriptNetTextBuffer::ClearShapes()
{
	Shapes.Reset();
	++Version;
}

void FScriptNetTextBuffer::Print(int32 X, int32 Y, const FString& Text, const FLinearColor& InFore, const FLinearColor& InBack)
{
	if (Y < 0 || Y >= Height) return;
	for (int32 i = 0; i < Text.Len(); ++i)
	{
		const int32 PX = X + i;
		if (PX < 0) continue;
		if (PX >= Width) break;
		const int32 Idx = Index(PX, Y);
		TCHAR C = Text[i];
		if (C == TEXT('\t') || C == TEXT('\r')) C = TEXT(' ');
		Chars[Idx] = C;
		Fore[Idx] = InFore;
		if (InBack.A > 0.f) Back[Idx] = InBack;
	}
	++Version;
}

void FScriptNetTextBuffer::Fill(int32 X, int32 Y, int32 W, int32 H, TCHAR Ch, const FLinearColor& InFore, const FLinearColor& InBack)
{
	for (int32 YY = FMath::Max(0, Y); YY < FMath::Min(Height, Y + H); ++YY)
	{
		for (int32 XX = FMath::Max(0, X); XX < FMath::Min(Width, X + W); ++XX)
		{
			const int32 Idx = Index(XX, YY);
			Chars[Idx] = Ch;
			Fore[Idx] = InFore;
			if (InBack.A > 0.f) Back[Idx] = InBack;
		}
	}
	++Version;
}

void FScriptNetTextBuffer::SetTerminal(const FString& Text, const FLinearColor& InFore)
{
	TArray<FString> Raw;
	Text.ParseIntoArray(Raw, TEXT("\n"), false);
	TArray<FString> Lines;
	for (const FString& L : Raw)
	{
		if (L.IsEmpty()) { Lines.Add(FString()); continue; }
		for (int32 i = 0; i < L.Len(); i += Width) Lines.Add(L.Mid(i, Width));
	}
	while (Lines.Num() > 0 && Lines.Last().IsEmpty()) Lines.Pop();
	const int32 Start = FMath::Max(0, Lines.Num() - Height);
	for (int32 i = 0; i < Chars.Num(); ++i)
	{
		Chars[i] = TEXT(' ');
		Back[i] = ClearBack;
	}
	for (int32 Y = 0; Y < Height && Start + Y < Lines.Num(); ++Y)
	{
		Print(0, Y, Lines[Start + Y], InFore);
	}
	++Version;
}

// =========================================================== Slate-Widget

class SScriptNetTextGridWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SScriptNetTextGridWidget) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs) {}

	TSharedPtr<FScriptNetTextBuffer> Buffer;
	int32 Offset = 0;
	int32 Cols = 1;
	int32 Rows = 1;
	FVector2D Cell = FVector2D(12.f, 22.f);

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(Cols * Cell.X, Rows * Cell.Y);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Culling,
		FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override
	{
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
		const FScriptNetTextBuffer* B = Buffer.Get();
		const FVector2D Size = Geo.GetLocalSize();
		const FLinearColor Clear = B ? B->ClearBack : FLinearColor::Black;
		FSlateDrawElement::MakeBox(Out, LayerId, Geo.ToPaintGeometry(Size, FSlateLayoutTransform()), White, ESlateDrawEffect::None, Clear);
		if (!B || B->Width <= 0) return LayerId + 2;

		const FVector2D C(Size.X / FMath::Max(1, Cols), Size.Y / FMath::Max(1, Rows));
		const FSlateFontInfo Font = GetFont(C);

		for (int32 Y = 0; Y < Rows && Y < B->Height; ++Y)
		{
			// Hintergrund: gleiche Farben zu einem Balken zusammenfassen
			int32 RunStart = -1;
			FLinearColor RunCol;
			for (int32 X = 0; X <= Cols; ++X)
			{
				const int32 BX = Offset + X;
				const bool bIn = X < Cols && BX < B->Width;
				const FLinearColor Col = bIn ? B->Back[B->Index(BX, Y)] : Clear;
				const bool bDiff = bIn && !Col.Equals(Clear, 0.002f);
				if (RunStart >= 0 && (!bDiff || !Col.Equals(RunCol, 0.002f)))
				{
					FSlateDrawElement::MakeBox(Out, LayerId + 1,
						Geo.ToPaintGeometry(FVector2D((X - RunStart) * C.X, C.Y), FSlateLayoutTransform(FVector2D(RunStart * C.X, Y * C.Y))),
						White, ESlateDrawEffect::None, RunCol);
					RunStart = -1;
				}
				if (bDiff && RunStart < 0) { RunStart = X; RunCol = Col; }
			}
			// Zeichen einzeln ins Raster setzen (bleibt exakt spaltengenau)
			for (int32 X = 0; X < Cols; ++X)
			{
				const int32 BX = Offset + X;
				if (BX >= B->Width) break;
				const int32 Idx = B->Index(BX, Y);
				const TCHAR Ch = B->Chars[Idx];
				if (Ch == TEXT(' ') || Ch == 0) continue;
				const TCHAR Str[2] = { Ch, 0 };
				FSlateDrawElement::MakeText(Out, LayerId + 2,
					Geo.ToOffsetPaintGeometry(FVector2D(X * C.X + CharPad.X, Y * C.Y + CharPad.Y)),
					FString(Str), Font, ESlateDrawEffect::None, B->Fore[Idx]);
			}
		}
		// Grafik (Linien, Rechtecke) ueber dem Text
		for (const FScriptNetTextBuffer::FShape& S : B->Shapes)
		{
			const FVector2D P0((S.A.X - Offset) * C.X, S.A.Y * C.Y);
			const FVector2D P1((S.B.X - Offset) * C.X, S.B.Y * C.Y);
			if (FMath::Max(P0.X, P1.X) < 0.0 || FMath::Min(P0.X, P1.X) > Size.X) continue;
			if (S.Type == 1)
			{
				const FVector2D Mn(FMath::Clamp(FMath::Min(P0.X, P1.X), 0.0, Size.X), FMath::Clamp(FMath::Min(P0.Y, P1.Y), 0.0, Size.Y));
				const FVector2D Mx(FMath::Clamp(FMath::Max(P0.X, P1.X), 0.0, Size.X), FMath::Clamp(FMath::Max(P0.Y, P1.Y), 0.0, Size.Y));
				if (Mx.X - Mn.X < 0.5 || Mx.Y - Mn.Y < 0.5) continue;
				FSlateDrawElement::MakeBox(Out, LayerId + 3, Geo.ToPaintGeometry(Mx - Mn, FSlateLayoutTransform(Mn)), White, ESlateDrawEffect::None, S.Color);
			}
			else
			{
				TArray<FVector2D> Pts;
				if (S.Type == 0) { Pts.Add(P0); Pts.Add(P1); }
				else { Pts.Add(P0); Pts.Add(FVector2D(P1.X, P0.Y)); Pts.Add(P1); Pts.Add(FVector2D(P0.X, P1.Y)); Pts.Add(P0); }
				FSlateDrawElement::MakeLines(Out, LayerId + 3, Geo.ToPaintGeometry(), Pts, ESlateDrawEffect::None, S.Color, true, S.Thickness);
			}
		}
		return LayerId + 3;
	}

private:
	mutable int32 FontSize = 0;
	mutable FVector2D FontForCell = FVector2D::ZeroVector;
	mutable FVector2D CharPad = FVector2D::ZeroVector;

	FSlateFontInfo GetFont(const FVector2D& C) const
	{
		if (FontSize == 0 || !FontForCell.Equals(C, 0.01f))
		{
			FontForCell = C;
			// Schriftgroesse so waehlen, dass ein Zeichen genau in ein Feld passt
			const int32 Probe = 40;
			FVector2D M(Probe * 0.6f, Probe * 1.33f);
			if (FSlateApplication::IsInitialized())
			{
				const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
				M = Measure->Measure(TEXT("M"), FCoreStyle::GetDefaultFontStyle("Mono", Probe));
			}
			const float S = FMath::Min(C.X / FMath::Max(1.f, (float)M.X), C.Y / FMath::Max(1.f, (float)M.Y));
			FontSize = FMath::Max(4, FMath::FloorToInt(Probe * S * 0.98f));
			const float F = (float)FontSize / Probe;
			CharPad = FVector2D((C.X - M.X * F) * 0.5f, (C.Y - M.Y * F) * 0.5f);
		}
		return FCoreStyle::GetDefaultFontStyle("Mono", FontSize);
	}
};

// =========================================================== Komponente

UScriptNetTextGrid::UScriptNetTextGrid(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	Space = EWidgetSpace::World;
	BlendMode = EWidgetBlendMode::Opaque;
	bIsTwoSided = false;
	Pivot = FVector2D(0.5f, 0.5f);
	bDrawAtDesiredSize = false;
	bWindowFocusable = false;
	TickWhenOffscreen = false;
	bManuallyRedraw = true;
	bReceiveHardwareInput = false;
	BackgroundColor = FLinearColor::Black;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CastShadow = false;
	SetGenerateOverlapEvents(false);
	Buffer = MakeShared<FScriptNetTextBuffer>();
	Buffer->Resize(10, 4);
}

void UScriptNetTextGrid::Setup(int32 InCols, int32 InRows, float InWidthCm, float InHeightCm)
{
	if (!Buffer.IsValid() || Buffer->Width != InCols || Buffer->Height != InRows)
	{
		Buffer = MakeShared<FScriptNetTextBuffer>();
		Buffer->Resize(InCols, InRows);
	}
	Offset = 0;
	Cols = Buffer->Width;
	RowsN = Buffer->Height;
	WidthCm = InWidthCm;
	HeightCm = InHeightCm;
	Apply();
}

void UScriptNetTextGrid::ShowBuffer(TSharedPtr<FScriptNetTextBuffer> InBuffer, int32 ColOffset, int32 VisibleCols)
{
	if (!InBuffer.IsValid()) return;
	Buffer = InBuffer;
	Offset = FMath::Max(0, ColOffset);
	Cols = FMath::Max(1, VisibleCols);
	RowsN = Buffer->Height;
	Apply();
}

void UScriptNetTextGrid::Apply()
{
	const FVector2D Draw(FMath::Clamp(Cols * CellPixels.X, 16.f, 4096.f), FMath::Clamp(RowsN * CellPixels.Y, 16.f, 4096.f));
	SetDrawSize(Draw);
	// 1 Bildpunkt = 1 cm bei Massstab 1 -> auf die echte Bildflaeche skalieren
	SetRelativeScale3D(FVector(1.f, WidthCm / Draw.X, HeightCm / Draw.Y));

	if (!GridWidget.IsValid())
	{
		GridWidget = SNew(SScriptNetTextGridWidget);
		SetSlateWidget(GridWidget);
	}
	GridWidget->Buffer = Buffer;
	GridWidget->Offset = Offset;
	GridWidget->Cols = Cols;
	GridWidget->Rows = RowsN;
	GridWidget->Cell = CellPixels;
	DrawnVersion = 0;
	RequestRedraw();
}

void UScriptNetTextGrid::MarkChanged()
{
	if (Buffer.IsValid()) ++Buffer->Version;
}

void UScriptNetTextGrid::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// Hoechstens 10x pro Sekunde neu zeichnen, und nur wenn sich etwas geaendert hat
	Accum += DeltaTime;
	// hold(): nichts zeichnen, bis das Skript flush() ruft (spaetestens nach 3 Sekunden, falls es abstuerzt)
	if (Buffer.IsValid() && Buffer->bHold)
	{
		HoldTime += DeltaTime;
		if (HoldTime < 3.f)
		{
			Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
			return;
		}
	}
	else
	{
		HoldTime = 0.f;
	}
	if (Buffer.IsValid() && Buffer->Version != DrawnVersion && Accum >= 0.1f)
	{
		Accum = 0.f;
		DrawnVersion = Buffer->Version;
		RequestRedraw();
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}
