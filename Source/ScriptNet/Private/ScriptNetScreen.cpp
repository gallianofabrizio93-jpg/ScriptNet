#include "ScriptNetScreen.h"
#include "ScriptNetLoc.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetAdapter.h"

#include "ScriptNetTextGrid.h"
#include "ScriptNetComputer.h"
#include "FGCharacterPlayer.h"
#include "GameFramework/Controller.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"

namespace
{
	const FLinearColor ScrWhite(0.85f, 0.88f, 0.9f);
	const FLinearColor ScrGreen(0.1f, 1.f, 0.25f);
	const FLinearColor ScrYellow(1.f, 0.85f, 0.1f);
	const FLinearColor ScrRed(1.f, 0.15f, 0.1f);
	const FLinearColor ScrBlue(0.25f, 0.6f, 1.f);
	const FLinearColor ScrGrey(0.45f, 0.48f, 0.5f);

	FString Cut(const FString& S, int32 Max)
	{
		return S.Len() <= Max ? S : S.Left(FMath::Max(1, Max - 1)) + TEXT(".");
	}

	FString Pct(float V01) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(FMath::Clamp(V01, 0.f, 9.99f) * 100.f)); }

	FLinearColor StatusColor(const FScriptNetInfo& I)
	{
		if (I.Status == TEXT("LAEUFT") || I.Status == TEXT("OK") || I.Status == TEXT("FUELLT") || I.Status == TEXT("STABIL")
			|| I.Status == TEXT("BELADEN") || I.Status == TEXT("ENTLADEN")) return ScrGreen;
		if (I.Status == TEXT("PAUSE") || I.Status == TEXT("VOLL") || I.Status == TEXT("LEERT")) return ScrYellow;
		return ScrRed;
	}

	FLinearColor FillColor(float F, bool bHighIsGood)
	{
		if (bHighIsGood) return F >= 0.5f ? ScrGreen : (F >= 0.15f ? ScrYellow : ScrRed);
		return F >= 0.95f ? ScrRed : (F >= 0.75f ? ScrYellow : ScrGreen);
	}
}

AScriptNetScreen::AScriptNetScreen(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(-6.f, 0.f, 40.f));
	Connector->SetMaxLinks(8);

	Grid = CreateDefaultSubobject<UScriptNetTextGrid>(TEXT("ScreenGrid"));
	Grid->SetupAttachment(RootComponent);
}

void AScriptNetScreen::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(true);
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
	if (Grid)
	{
		Grid->SetRelativeLocation(FVector(GlassX + 0.3f, 0.f, ScreenBottomZ + ScreenHeight * 0.5f));
		Grid->Setup(ColsPerScreen(), Rows, ScreenWidth, ScreenHeight);
	}
	LinkNeighbours();
}

void AScriptNetScreen::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Connector)
	{
		TArray<UFGCircuitConnectionComponent*> Hidden;
		Connector->GetHiddenConnections(Hidden);
		for (UFGCircuitConnectionComponent* H : Hidden)
		{
			if (H) H->RemoveHiddenConnection(Connector);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AScriptNetScreen::OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	// Antippen: meldet Spalte und Zeile als Ereignis "klick" an alle Computer im Netzwerk
	AController* PC = byCharacter ? byCharacter->GetController() : nullptr;
	if (!PC || !GetWorld()) return;
	FVector ViewLoc;
	FRotator ViewRot;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);
	const FTransform T = GetActorTransform();
	const FVector LO = T.InverseTransformPosition(ViewLoc);
	const FVector LD = T.InverseTransformVectorNoScale(ViewRot.Vector());
	if (FMath::Abs(LD.X) < 1e-4f) return;
	const float Dist = (GlassX - LO.X) / LD.X;
	if (Dist < 0.f) return;
	const FVector H = LO + LD * Dist;
	const float U = (ScreenWidth * 0.5f - H.Y) / FMath::Max(1.f, ScreenWidth);
	const float V = (ScreenBottomZ + ScreenHeight - H.Z) / FMath::Max(1.f, ScreenHeight);
	if (U < 0.f || U > 1.f || V < 0.f || V > 1.f) return;

	AScriptNetScreen* M = GetMaster();
	const int32 Per = M->ColsPerScreen();
	int32 Index = 0;
	for (int32 i = 0; i < M->Chain.Num(); ++i)
	{
		if (M->Chain[i].Get() == this) { Index = i; break; }
	}
	AScriptNetComputer::FEvent E;
	E.Name = TEXT("klick");
	E.Sender = M;
	E.bNumber = true;
	E.Number = Index * Per + FMath::Clamp(FMath::FloorToInt(U * Per), 0, Per - 1) + 1;
	E.bNumber2 = true;
	E.Number2 = FMath::Clamp(FMath::FloorToInt(V * M->Rows), 0, M->Rows - 1) + 1;
	for (TActorIterator<AScriptNetComputer> It(GetWorld()); It; ++It)
	{
		AScriptNetComputer* C = *It;
		if (C && (C->GetNetwork().Contains(this) || C->GetNetwork().Contains(M))) C->PushEvent(E);
	}
}

FText AScriptNetScreen::GetLookAtDecription_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) const
{
	AScriptNetScreen* M = const_cast<AScriptNetScreen*>(this)->GetMaster();
	return FText::FromString(M && M->bAuto
		? SN_T("Grosser Bildschirm (kein Skript aktiv)", "Large Screen (no script active)")
		: SN_T("Grosser Bildschirm: antippen", "Large Screen: tap"));
}

// =========================================================== Bildschirm-Wand

void AScriptNetScreen::LinkNeighbours()
{
	if (!Connector || !GetWorld()) return;
	const FTransform T = GetActorTransform();
	for (TActorIterator<AScriptNetScreen> It(GetWorld()); It; ++It)
	{
		AScriptNetScreen* Other = *It;
		if (Other == this || !Other->Connector) continue;
		if (FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) > FMath::Square(ChainWidth + Other->ChainWidth)) continue;
		const FVector Rel = T.InverseTransformPosition(Other->GetActorLocation());
		const float Expected = 0.5f * (ChainWidth + Other->ChainWidth);
		const bool bSameDir = FVector::DotProduct(GetActorForwardVector(), Other->GetActorForwardVector()) > 0.98f;
		const bool bSide = FMath::Abs(FMath::Abs(Rel.Y) - Expected) < 8.f && FMath::Abs(Rel.X) < 8.f && FMath::Abs(Rel.Z) < 8.f;
		if (bSameDir && bSide && !Connector->HasHiddenConnection(Other->Connector))
		{
			Connector->AddHiddenConnection(Other->Connector);
			if (!Other->Connector->HasHiddenConnection(Connector)) Other->Connector->AddHiddenConnection(Connector);
		}
	}
}

void AScriptNetScreen::UpdateChain()
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now - ChainBuiltAt < 2.0 && Master.IsValid()) return;
	ChainBuiltAt = Now;

	TArray<AScriptNetScreen*> Found;
	TArray<AScriptNetScreen*> Queue;
	Queue.Add(this);
	while (Queue.Num() > 0 && Found.Num() < 64)
	{
		AScriptNetScreen* S = Queue.Pop(EAllowShrinking::No);
		if (!S || Found.Contains(S)) continue;
		Found.Add(S);
		if (!S->Connector) continue;
		TArray<UFGCircuitConnectionComponent*> Hidden;
		S->Connector->GetHiddenConnections(Hidden);
		for (UFGCircuitConnectionComponent* H : Hidden)
		{
			if (AScriptNetScreen* N = H ? Cast<AScriptNetScreen>(H->GetOwner()) : nullptr) Queue.Add(N);
		}
	}
	// Links (aus Sicht des Betrachters) = groesstes lokales +Y
	const FTransform T = GetActorTransform();
	Found.Sort([&](const AScriptNetScreen& A, const AScriptNetScreen& B)
	{
		return T.InverseTransformPosition(A.GetActorLocation()).Y > T.InverseTransformPosition(B.GetActorLocation()).Y;
	});
	Chain.Reset();
	for (AScriptNetScreen* S : Found) Chain.Add(S);
	AScriptNetScreen* NewMaster = Found.Num() > 0 ? Found[0] : this;
	Master = NewMaster;
	if (NewMaster == this)
	{
		FString Sig;
		for (AScriptNetScreen* S : Found) Sig += FString::Printf(TEXT("%p;"), S);
		if (Sig != ChainSig || !WallBuffer.IsValid())
		{
			ChainSig = Sig;
			EnsureWall();
			const int32 Per = ColsPerScreen();
			for (int32 i = 0; i < Found.Num(); ++i)
			{
				if (Found[i] && Found[i]->Grid) Found[i]->Grid->ShowBuffer(WallBuffer, i * Per, Per);
			}
			AutoAccum = 10.f;
		}
	}
}

int32 AScriptNetScreen::ColsPerScreen() const
{
	return FMath::Clamp(FMath::FloorToInt(ScreenWidth / FMath::Max(0.5f, CharWidth)), 10, 300);
}

void AScriptNetScreen::EnsureWall()
{
	const int32 W = ColsPerScreen() * FMath::Max(1, Chain.Num());
	if (!WallBuffer.IsValid()) WallBuffer = MakeShared<FScriptNetTextBuffer>();
	if (WallBuffer->Width != W || WallBuffer->Height != Rows) WallBuffer->Resize(W, Rows);
}

AScriptNetScreen* AScriptNetScreen::GetMaster()
{
	UpdateChain();
	return Master.IsValid() ? Master.Get() : this;
}

int32 AScriptNetScreen::GetChainCount()
{
	UpdateChain();
	return FMath::Max(1, Chain.Num());
}

const FScriptNetNetworkView& AScriptNetScreen::GetNetwork(bool bForce)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (bForce || Now - Net.BuiltAt > 2.0) Net.Build(this, Now);
	return Net;
}

// =========================================================== Inhalt

void AScriptNetScreen::SetTextScale(float InScale)
{
	const float F = FMath::Clamp(InScale, 1.f, 8.f);
	AScriptNetScreen* M = GetMaster();
	TArray<AScriptNetScreen*> All;
	for (const TWeakObjectPtr<AScriptNetScreen>& W : M->Chain) if (W.IsValid()) All.Add(W.Get());
	All.AddUnique(M);
	for (AScriptNetScreen* S : All)
	{
		if (S->BaseRows <= 0) { S->BaseRows = S->Rows; S->BaseCharWidth = S->CharWidth; }
		S->Rows = FMath::Max(2, FMath::RoundToInt(S->BaseRows / F));
		S->CharWidth = S->BaseCharWidth * F;
		if (S->Grid) S->Grid->Setup(S->ColsPerScreen(), S->Rows, S->ScreenWidth, S->ScreenHeight);
	}
	// Wand neu aufbauen
	M->ChainSig.Reset();
	M->ChainBuiltAt = -1000.0;
	M->UpdateChain();
}

void AScriptNetScreen::GetSize(int32& OutCols, int32& OutRows)
{
	AScriptNetScreen* M = GetMaster();
	OutCols = M->ColsPerScreen() * M->GetChainCount();
	OutRows = M->Rows;
}

void AScriptNetScreen::SetAuto(bool bInAuto)
{
	AScriptNetScreen* M = GetMaster();
	if (M->bAuto == bInAuto) return;
	M->bAuto = bInAuto;
	M->AutoAccum = 10.f;
	M->EnsureWall();
	M->WallBuffer->Clear();
	M->WallBuffer->bHold = false;
}

bool AScriptNetScreen::IsAuto()
{
	return GetMaster()->bAuto;
}

void AScriptNetScreen::ScriptClear()
{
	AScriptNetScreen* M = GetMaster();
	M->bAuto = false;
	M->EnsureWall();
	M->WallBuffer->Clear();
}

FScriptNetTextBuffer* AScriptNetScreen::GetScriptBuffer()
{
	AScriptNetScreen* M = GetMaster();
	if (M->bAuto) M->ScriptClear();
	M->EnsureWall();
	return M->WallBuffer.Get();
}

void AScriptNetScreen::ScriptFill(int32 Col, int32 Row, int32 W, int32 H, const FLinearColor& Back)
{
	AScriptNetScreen* M = GetMaster();
	if (M->bAuto) ScriptClear();
	M->EnsureWall();
	M->WallBuffer->Fill(Col - 1, Row - 1, W, H, TEXT(' '), ScrWhite, FLinearColor(Back.R, Back.G, Back.B, 1.f));
}

void AScriptNetScreen::ScriptSetBackground(const FLinearColor& Back)
{
	AScriptNetScreen* M = GetMaster();
	M->EnsureWall();
	M->WallBuffer->ClearBack = FLinearColor(Back.R, Back.G, Back.B, 1.f);
	M->WallBuffer->Clear();
}

void AScriptNetScreen::ScriptPrint(int32 Col, int32 Row, const FString& Text, const FLinearColor& Color, EAlign Align, const FLinearColor& Back)
{
	AScriptNetScreen* M = GetMaster();
	// Erstes Schreiben eines Skripts schaltet auf Skript-Anzeige
	if (M->bAuto) ScriptClear();
	TArray<FString> Lines;
	Text.ParseIntoArray(Lines, TEXT("\n"), false);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		M->Put(Col, Row + i, Lines[i], Color, Align, Back);
	}
}

void AScriptNetScreen::Put(int32 Col, int32 Row, const FString& Text, const FLinearColor& Color, EAlign Align, const FLinearColor& Back)
{
	EnsureWall();
	if (Row < 1 || Row > Rows || Text.IsEmpty()) return;
	int32 X = Col - 1;
	if (Align == EAlign::Right) X = Col - Text.Len();
	else if (Align == EAlign::Center) X = Col - 1 - Text.Len() / 2;
	WallBuffer->Print(X, Row - 1, Text, Color, Back);
}

void AScriptNetScreen::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetMaster() != this) return;

	// Die fruehere automatische Produktionsuebersicht ist abgeschaltet: Bildschirme zeigen nur noch,
	// was ein Skript zeichnet (Vorlage "Produktionsuebersicht"). BuildAuto() bleibt als Reserve im Quelltext.
	static const bool bEnableAutoOverview = false;
	if (bAuto)
	{
		if (bEnableAutoOverview)
		{
			AutoAccum += DeltaSeconds;
			if (AutoAccum >= 1.f)
			{
				AutoAccum = 0.f;
				BuildAuto();
			}
		}
		else if (AutoAccum >= 5.f)
		{
			// Hinweis nur neu zeichnen, wenn sich die Wand geaendert hat
			AutoAccum = 0.f;
			ShowIdle();
		}
	}
}

void AScriptNetScreen::ShowIdle()
{
	EnsureWall();
	WallBuffer->bHold = false;
	WallBuffer->Clear();
	WallBuffer->ClearShapes();
	Put(2, 2, SN_T("SCRIPTNET BILDSCHIRM", "SCRIPTNET SCREEN"), ScrYellow);
	Put(2, 4, SN_T("Kein Skript schreibt auf diesen Bildschirm.", "No script is drawing on this screen."), ScrGrey);
	Put(2, 5, SN_T("Am Computer z. B. die Vorlage", "At the computer, load a template such as"), ScrGrey);
	Put(2, 6, SN_T("\"Produktionsuebersicht\" laden und starten.", "\"Produktionsuebersicht\" (production overview) and start it."), ScrGrey);
}

// =========================================================== Auto-Uebersicht

void AScriptNetScreen::BuildAuto()
{
	EnsureWall();
	WallBuffer->Clear();
	int32 Cols = 0, RowsN = 0;
	GetSize(Cols, RowsN);

	const FScriptNetNetworkView& N = GetNetwork();
	// Kopfzeile als farbiger Balken
	WallBuffer->Fill(0, 0, WallBuffer->Width, 1, TEXT(' '), ScrWhite, FLinearColor(0.02f, 0.12f, 0.25f, 1.f));
	Put(2, 1, TEXT("SCRIPTNET  PRODUKTIONSUEBERSICHT"), ScrWhite);
	if (!N.HasComputer())
	{
		Put(2, 3, TEXT("KEIN COMPUTER IM NETZWERK"), ScrRed);
		Put(2, 4, TEXT("Netzwerkkabel zu einem ScriptNet-Computer verlegen."), ScrGrey);
		return;
	}

	TArray<AScriptNetAdapter*> Adapters;
	N.GetDevices(Adapters);
	Adapters.Sort([](const AScriptNetAdapter& A, const AScriptNetAdapter& B) { return A.GetNumber() < B.GetNumber(); });

	struct FEntry { int32 Num; FScriptNetInfo Info; };
	TArray<FEntry> Machines, Stores;
	for (AScriptNetAdapter* A : Adapters)
	{
		if (!A || !A->GetTarget() || A->IsSignTarget()) continue; // Schilder sind Monitore, keine Lager
		FEntry E;
		E.Num = A->GetNumber();
		ScriptNetStats::GetInfo(A->GetTarget(), E.Info, A->GetProduced());
		if (E.Info.bFactory) Machines.Add(E); else Stores.Add(E);
	}

	int32 Running = 0;
	for (const FEntry& E : Machines) if (E.Info.bProducing) ++Running;
	Put(Cols - 1, 1, FString::Printf(TEXT("%d/%d LAUFEN  %d LAGER"), Running, Machines.Num(), Stores.Num()), Running == Machines.Num() ? ScrGreen : ScrYellow, EAlign::Right);

	// Ein Block = eine Bildschirmbreite. Die Liste laeuft Block fuer Block weiter:
	// erst ueber die Bildschirme dieser Reihe, dann ueber die Reihe darunter (naechste "Seite").
	const int32 BlockW = FMath::Max(40, ColsPerScreen());
	const int32 Blocks = FMath::Max(1, Cols / BlockW);

	// Welche Seite bin ich? Alle Bildschirmreihen mit automatischer Anzeige in der Naehe (30 m),
	// von oben nach unten; bei gleicher Hoehe nach Name.
	int32 Off = 0, Pages = 1, Page = 1;
	{
		TArray<AScriptNetScreen*> All;
		N.GetDevices(All);
		TArray<AScriptNetScreen*> Masters;
		Masters.Add(this);
		for (AScriptNetScreen* S : All)
		{
			AScriptNetScreen* M = S ? S->GetMaster() : nullptr;
			if (!M || !M->bAuto || Masters.Contains(M)) continue;
			if (FVector::DistSquared(M->GetActorLocation(), GetActorLocation()) > FMath::Square(3000.f)) continue;
			Masters.Add(M);
		}
		Masters.Sort([](const AScriptNetScreen& A, const AScriptNetScreen& B)
		{
			const int32 ZA = FMath::RoundToInt(A.GetActorLocation().Z / 50.f), ZB = FMath::RoundToInt(B.GetActorLocation().Z / 50.f);
			if (ZA != ZB) return ZA > ZB;
			return A.GetName() < B.GetName();
		});
		Pages = Masters.Num();
		for (int32 i = 0; i < Masters.Num(); ++i)
		{
			if (Masters[i] == this) { Page = i + 1; break; }
			Off += FMath::Max(1, Masters[i]->GetChainCount());
		}
	}
	if (Pages > 1) Put(37, 1, FString::Printf(TEXT("SEITE %d/%d"), Page, Pages), ScrGrey);

	int32 Block = 0;   // laeuft ueber alle Seiten
	int32 Row = 3;
	auto Mine = [&]() { return Block >= Off && Block < Off + Blocks; };
	auto Past = [&]() { return Block >= Off + Blocks; };
	auto BX = [&]() { return 2 + (Block - Off) * BlockW; };
	auto P = [&](int32 XRel, int32 R, const FString& Text, const FLinearColor& Color, EAlign Align = EAlign::Left)
	{
		if (Mine()) Put(BX() + XRel, R, Text, Color, Align);
	};
	const FString Line = FString::ChrN(FMath::Min(78, BlockW - 3), TEXT('-'));

	auto MachineHeader = [&](int32 R)
	{
		P(0, R, TEXT("MASCHINEN"), ScrGreen);
		P(0, R + 1, Line, ScrGreen);
		P(0, R + 2, TEXT("A"), ScrYellow);
		P(4, R + 2, TEXT("NAME"), ScrYellow);
		P(21, R + 2, TEXT("STATUS"), ScrYellow);
		P(37, R + 2, TEXT("PROD"), ScrYellow, EAlign::Right);
		P(46, R + 2, TEXT("IST/MIN"), ScrYellow, EAlign::Right);
		P(55, R + 2, TEXT("SOLL"), ScrYellow, EAlign::Right);
		P(64, R + 2, TEXT("GESAMT"), ScrYellow, EAlign::Right);
		P(71, R + 2, TEXT("EIN"), ScrYellow, EAlign::Right);
		P(77, R + 2, TEXT("AUS"), ScrYellow, EAlign::Right);
	};
	auto StoreHeader = [&](int32 R)
	{
		P(0, R, TEXT("LAGER / TANKS / BAHNHOEFE"), ScrGreen);
		P(0, R + 1, Line, ScrGreen);
		P(0, R + 2, TEXT("A"), ScrYellow);
		P(4, R + 2, TEXT("NAME"), ScrYellow);
		P(21, R + 2, TEXT("INHALT"), ScrYellow);
		P(48, R + 2, TEXT("MENGE"), ScrYellow, EAlign::Right);
		P(57, R + 2, TEXT("MAX"), ScrYellow, EAlign::Right);
		P(64, R + 2, TEXT("FUELL"), ScrYellow, EAlign::Right);
		P(73, R + 2, TEXT("NETTO"), ScrYellow, EAlign::Right);
	};

	int32 Hidden = 0; // Eintraege, die auf keine Seite mehr passen
	if (Machines.Num() > 0)
	{
		MachineHeader(Row);
		Row += 3;
		for (const FEntry& E : Machines)
		{
			if (Row > RowsN) { ++Block; Row = 3; MachineHeader(Row); Row += 3; }
			if (Past()) { ++Hidden; continue; }
			const FScriptNetInfo& I = E.Info;
			P(0, Row, FString::Printf(TEXT("A%d"), E.Num), ScrGrey);
			// Generatoren liefern als "Produkt" nur MW - dort ist der Gebaeudename aussagekraeftiger
			P(4, Row, Cut((I.Product.IsEmpty() || I.Product == TEXT("MW")) ? I.Name : I.Product, 16), ScrWhite);
			FString St = I.Status;
			if (St == TEXT("FEHLT") && I.Missing.Num() > 0) St = TEXT("FEHLT ") + Cut(I.Missing[0], 8);
			P(21, Row, Cut(St, 15), StatusColor(I));
			P(37, Row, FString::Printf(TEXT("%.0f%%"), I.Productivity), I.Productivity >= 90.f ? ScrGreen : (I.Productivity >= 50.f ? ScrYellow : ScrRed), EAlign::Right);
			P(46, Row, ScriptNetStats::Num(I.ActualPerMin), ScrWhite, EAlign::Right);
			P(55, Row, ScriptNetStats::Num(I.TargetPerMin), ScrGrey, EAlign::Right);
			P(64, Row, ScriptNetStats::Num(I.Produced, 7), ScrBlue, EAlign::Right);
			P(71, Row, I.Inputs.Num() ? Pct(I.InFill) : FString(TEXT("-")), FillColor(I.InFill, true), EAlign::Right);
			P(77, Row, I.Outputs.Num() ? Pct(I.OutFill) : FString(TEXT("-")), FillColor(I.OutFill, false), EAlign::Right);
			++Row;
		}
		++Row;
	}

	if (Stores.Num() > 0)
	{
		// Kopf + mindestens zwei Zeilen muessen noch in den Block passen
		if (Row + 4 > RowsN) { ++Block; Row = 3; }
		StoreHeader(Row);
		Row += 3;
		for (const FEntry& E : Stores)
		{
			if (Row > RowsN) { ++Block; Row = 3; StoreHeader(Row); Row += 3; }
			if (Past()) { ++Hidden; continue; }
			const FScriptNetInfo& I = E.Info;
			P(0, Row, FString::Printf(TEXT("A%d"), E.Num), ScrGrey);
			P(4, Row, Cut(I.Name, 16), ScrWhite);
			FString Content = I.Stock.Num() == 0 ? FString(TEXT("leer")) : Cut(I.Stock[0].Name, 18);
			if (I.Stock.Num() > 1) Content = Cut(I.Stock[0].Name, 14) + FString::Printf(TEXT(" +%d"), I.Stock.Num() - 1);
			P(21, Row, Content, I.Stock.Num() ? ScrWhite : ScrGrey);
			P(48, Row, ScriptNetStats::Num(I.StockTotal, 7), ScrWhite, EAlign::Right);
			P(57, Row, ScriptNetStats::Num(I.StockMax, 7), ScrGrey, EAlign::Right);
			P(64, Row, Pct(I.Fill), FillColor(I.Fill, true), EAlign::Right);
			if (I.Kind == TEXT("tank") || I.Kind == TEXT("station"))
			{
				P(73, Row, FString::Printf(TEXT("%+.1f"), I.NetPerMin), I.NetPerMin >= 0.f ? ScrGreen : ScrRed, EAlign::Right);
			}
			++Row;
		}
	}

	// Letzte Seite: sagen, wenn nicht alles Platz hat; freie Seiten kennzeichnen
	if (Hidden > 0 && Page == Pages)
	{
		Put(Cols - 1, RowsN, FString::Printf(TEXT("+%d weitere - mehr Bildschirme anbauen"), Hidden), ScrYellow, EAlign::Right);
	}
	if (Block < Off && (Machines.Num() > 0 || Stores.Num() > 0))
	{
		Put(2, 3, TEXT("Alles passt auf die Bildschirme darueber."), ScrGrey);
	}

	if (Machines.Num() == 0 && Stores.Num() == 0)
	{
		Put(2, 3, TEXT("Keine Netzwerk-Adapter im Netzwerk."), ScrYellow);
		Put(2, 4, TEXT("Adapter an Maschinen, Lager oder Tanks setzen und verkabeln."), ScrGrey);
	}
}
