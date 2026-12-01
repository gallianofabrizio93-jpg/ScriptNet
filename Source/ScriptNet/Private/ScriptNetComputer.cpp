#include "ScriptNetComputer.h"
#include "ScriptNetLoc.h"
#include "ScriptNetLuaRuntime.h"
#include "ScriptNetRack.h"
#include "ScriptNetLayout.h"

#include "ScriptNetTextGrid.h"
#include "ScriptNetAdapter.h"
#include "ScriptNetLuaRuntime.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"

#include "Misc/FileHelper.h"
#include "ScriptNetConfig.h"
#include "Buildables/FGBuildable.h"
#if SN_WITH_TRAINS
#include "FGTrain.h"
#include "Buildables/FGBuildableRailroadSignal.h"
#endif
#include "Misc/Paths.h"

AScriptNetComputer::AScriptNetComputer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.SetTickFunctionEnable(true);

	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(-31.2f, -73.f, 49.f));

	// Standard: Monitore des mitgelieferten PC-Modells (Tripo "sci-fi computer workstation")
	auto Def = [](FVector C, float Yaw, FVector2D Size, int32 Cols, int32 Rows)
	{
		FScriptNetMonitorDef D; D.Center = C; D.Yaw = Yaw; D.Size = Size; D.Cols = Cols; D.Rows = Rows; return D;
	};
	// Lage aus dem Modell gemessen (Ebene der Bildflaeche + 1,5 cm davor)
	Monitors.Add(Def(FVector(-3.0f, 60.6f, 118.f), -30.f, FVector2D(56.f, 39.5f), 40, 13));
	Monitors.Add(Def(FVector(-17.3f, 0.f, 118.f), 0.f, FVector2D(62.f, 39.5f), 44, 13));
	Monitors.Add(Def(FVector(-3.0f, -60.6f, 118.f), 30.f, FVector2D(56.f, 39.5f), 40, 13));
}

AScriptNetComputer::~AScriptNetComputer() = default;

void AScriptNetComputer::BeginPlay()
{
	Super::BeginPlay();
	if (Connector && !ConnectorLocationOverride.IsZero()) Connector->SetRelativeLocation(ConnectorLocationOverride);
	for (int32 i = 0; i < Monitors.Num() && i < 3; ++i)
	{
		const FScriptNetMonitorDef& D = Monitors[i];
		UScriptNetTextGrid* G = NewObject<UScriptNetTextGrid>(this, *FString::Printf(TEXT("Monitor%d"), i));
		G->SetupAttachment(RootComponent);
		G->SetRelativeLocation(D.Center);
		G->SetRelativeRotation(FRotator(0.f, D.Yaw, 0.f));
		G->RegisterComponent();
		G->Setup(D.Cols, D.Rows, D.Size.X, D.Size.Y);
		MonitorGrids.Add(G);
	}
	SetActorTickEnabled(true);
	UpdateMonitor();

	// Nach dem Laden eines Spielstands: Programme neu starten (beginnen wieder oben).
	EnsurePrograms();
	if (HasAuthority())
	{
		for (int32 i = 0; i < Programs.Num(); ++i)
		{
			if (Programs[i].bShouldRun && !Programs[i].Code.IsEmpty()) StartProgram(i);
		}
	}
}

void AScriptNetComputer::EnsurePrograms()
{
	if (Programs.Num() == 0)
	{
		// alter Spielstand: einzelnes Skript uebernehmen
		FScriptNetProgram P;
		P.Name = SN_T("Programm 1", "Program 1");
		P.Code = Code;
		P.bShouldRun = bShouldRun;
		Programs.Add(P);
		Code.Reset();
		bShouldRun = false;
	}
	if (Programs.Num() > MaxPrograms) Programs.SetNum(MaxPrograms);
	if (ProgStates.Num() != Programs.Num()) ProgStates.SetNum(Programs.Num());
}

void AScriptNetComputer::SetProgramName(int32 Index, const FString& Name)
{
	if (!Programs.IsValidIndex(Index)) return;
	FString N = Name.TrimStartAndEnd().Left(24);
	if (N.IsEmpty()) N = ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("Programm %d"), Index + 1) : FString::Printf(TEXT("Program %d"), Index + 1);
	Programs[Index].Name = N;
}

int32 AScriptNetComputer::AddProgram()
{
	EnsurePrograms();
	if (Programs.Num() >= MaxPrograms) return -1;
	FScriptNetProgram P;
	P.Name = ScriptNetLoc::IsGerman() ? FString::Printf(TEXT("Programm %d"), Programs.Num() + 1) : FString::Printf(TEXT("Program %d"), Programs.Num() + 1);
	Programs.Add(P);
	ProgStates.SetNum(Programs.Num());
	return Programs.Num() - 1;
}

void AScriptNetComputer::RemoveProgram(int32 Index)
{
	EnsurePrograms();
	if (!Programs.IsValidIndex(Index) || Programs.Num() <= 1) return;
	StopProgram(Index);
	Programs.RemoveAt(Index);
	ProgStates.RemoveAt(Index);
}

bool AScriptNetComputer::IsProgramRunning(int32 Index) const
{
	return ProgStates.IsValidIndex(Index) && ProgStates[Index].Runtime.IsValid();
}

int32 AScriptNetComputer::CountRunning() const
{
	int32 N = 0;
	for (const FProgState& S : ProgStates) if (S.Runtime.IsValid()) ++N;
	return N;
}

namespace
{
	/** "Name:12: Meldung" -> 12 */
	int32 ParseErrorLine(const FString& Error)
	{
		for (int32 i = 0; i < Error.Len() - 2; ++i)
		{
			if (Error[i] != TEXT(':') || !FChar::IsDigit(Error[i + 1])) continue;
			int32 j = i + 1;
			int32 Line = 0;
			while (j < Error.Len() && FChar::IsDigit(Error[j])) { Line = Line * 10 + (Error[j] - TEXT('0')); ++j; }
			if (j < Error.Len() && Error[j] == TEXT(':') && Line > 0) return Line;
		}
		return 0;
	}
}

void AScriptNetComputer::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (FProgState& S : ProgStates) S.Runtime.Reset();
	Super::EndPlay(EndPlayReason);
}

#if SN_WITH_CANPRODUCE
bool AScriptNetComputer::CanProduce_Implementation() const
{
	// "Produziert" = verbraucht Strom, solange ein Skript laeuft
	return CountRunning() > 0;
}
#endif

void AScriptNetComputer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	MonitorAccum += DeltaSeconds;
	if (MonitorAccum >= 1.f)
	{
		MonitorAccum = 0.f;
		UpdateSideMonitors();
	}

	const int32 Running = CountRunning();
	if (!HasAuthority() || Running == 0)
	{
		if (Watches.Num() > 0 && Running == 0) Watches.Reset();
		return;
	}
	// Ohne Strom oder im Standby: Skripte pausieren (laufen danach weiter)
	if (!HasPower() || IsProductionPaused())
	{
		return;
	}

	WatchAccum += DeltaSeconds;
	if (WatchAccum >= 0.5f)
	{
		WatchAccum = 0.f;
		PollWatches();
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const int32 Budget = FMath::Max(2000, ActiveHardware.InstructionsPerTick() / Running);
	for (int32 i = 0; i < ProgStates.Num() && i < Programs.Num(); ++i)
	{
		// Kopie des Zeigers: das Programm bleibt gueltig, auch wenn es sich selbst stoppt
		TSharedPtr<FScriptNetLuaRuntime> R = ProgStates[i].Runtime;
		if (!R.IsValid()) continue;
		FString Error;
		const FScriptNetLuaRuntime::EStep Result = R->Step(Now, Budget, Error);
		if (!ProgStates.IsValidIndex(i) || ProgStates[i].Runtime != R) continue;

		if (Result == FScriptNetLuaRuntime::EStep::Error)
		{
			ProgStates[i].LastError = Error;
			ProgStates[i].ErrorLine = ParseErrorLine(Error);
			LastError = Error;
			AppendLog(FString(SN_T("[Fehler] ", "[Error] ")) + Error);
			ProgStates[i].Runtime.Reset();
			Programs[i].bShouldRun = false;
			UpdateMonitor();
		}
		else if (Result == FScriptNetLuaRuntime::EStep::Finished || R->bStopRequested)
		{
			AppendLog(FString::Printf(TEXT("[%s %s]"), *Programs[i].Name, R->bStopRequested ? SN_T("gestoppt", "stopped") : SN_T("beendet", "finished")));
			ProgStates[i].Runtime.Reset();
			Programs[i].bShouldRun = false;
			UpdateMonitor();
		}
	}
}

void AScriptNetComputer::PushEvent(const FEvent& E)
{
	// jedes laufende Programm bekommt das Ereignis in seine eigene Warteschlange
	for (FProgState& S : ProgStates)
	{
		if (!S.Runtime.IsValid()) continue;
		TArray<FEvent>& Q = S.Runtime->Events;
		if (Q.Num() >= 256) Q.RemoveAt(0, 1, EAllowShrinking::No);
		Q.Add(E);
	}
}

void AScriptNetComputer::StartScript()
{
	StartProgram(0);
}

void AScriptNetComputer::StartProgram(int32 Index)
{
	EnsurePrograms();
	if (!Programs.IsValidIndex(Index)) return;
	if (!HasAuthority())
	{
		AppendLog(SN_T("[Hinweis] Skripte laufen nur auf dem Host.", "[Note] Scripts run on the host only."));
		return;
	}
	FScriptNetProgram& P = Programs[Index];
	FProgState& S = ProgStates[Index];
	S.Runtime.Reset();
	S.LastError.Reset();
	S.ErrorLine = 0;

	// Hardware pruefen
	ActiveHardware = ScanHardware();
	if (CountRunning() == 0) UsedPanels.Reset();
	if (!bBuiltInHardware && !ActiveHardware.Rack.IsValid())
	{
		AppendLog(SN_T("[Fehler] Kein Hardware-Gehaeuse im Netzwerk. Verbinde es per Netzwerkkabel mit dem Computer (Buchse hinten am PC-Tower).", "[Error] No hardware case in the network. Connect it to the computer with a network cable (socket at the back of the PC tower)."));
		P.bShouldRun = false;
		return;
	}
	if (ActiveHardware.CPU < 1 || ActiveHardware.RAM < 1)
	{
		AppendLog(SN_T("[Fehler] Im Hardware-Gehaeuse fehlt CPU oder RAM.", "[Error] The hardware case has no CPU or no RAM."));
		P.bShouldRun = false;
		return;
	}
	if (CountRunning() == 0)
	{
		AppendLog(FString::Printf(TEXT("[Hardware] CPU %d | RAM %d (%d MB) | GPU %d | SSD %d"),
			ActiveHardware.CPU, ActiveHardware.RAM, ActiveHardware.MemoryMB(), ActiveHardware.GPU, ActiveHardware.SSD));
	}

	TSharedPtr<FScriptNetLuaRuntime> NewRuntime = MakeShared<FScriptNetLuaRuntime>(this, static_cast<int64>(ActiveHardware.MemoryMB()) * 1024 * 1024);
	FString Error;
	FString Chunk = P.Name;
	Chunk.ReplaceInline(TEXT(":"), TEXT(" "));
	if (!NewRuntime->Start(P.Code, Error, Chunk))
	{
		S.LastError = Error;
		S.ErrorLine = ParseErrorLine(Error);
		LastError = Error;
		AppendLog(FString(SN_T("[Fehler] ", "[Error] ")) + Error);
		P.bShouldRun = false;
		return;
	}

	S.Runtime = MoveTemp(NewRuntime);
	S.StartedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	P.bShouldRun = true;
	LastError.Reset();
	StartedAt = S.StartedAt;
	AppendLog(FString::Printf(TEXT("[%s %s]"), *P.Name, SN_T("gestartet", "started")));
}

void AScriptNetComputer::StopProgram(int32 Index)
{
	if (!Programs.IsValidIndex(Index) || !ProgStates.IsValidIndex(Index)) return;
	if (ProgStates[Index].Runtime.IsValid())
	{
		ProgStates[Index].Runtime.Reset();
		AppendLog(FString::Printf(TEXT("[%s %s]"), *Programs[Index].Name, SN_T("gestoppt", "stopped")));
	}
	Programs[Index].bShouldRun = false;
	UpdateMonitor();
}

void AScriptNetComputer::StopScript()
{
	for (int32 i = 0; i < Programs.Num(); ++i) StopProgram(i);
}

void AScriptNetComputer::SetCode(const FString& NewCode)
{
	EnsurePrograms();
	Programs[0].Code = NewCode;
}

bool AScriptNetComputer::IsScriptRunning() const
{
	return CountRunning() > 0;
}

FString AScriptNetComputer::GetScriptFolder()
{
	// Im Spiel: %LOCALAPPDATA%\FactoryGame\Saved\ScriptNet
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("ScriptNet")));
}

bool AScriptNetComputer::ReadScriptFile(const FString& ScriptName, FString& OutContent, FString& OutError) const
{
	if (ScanHardware().SSD < 1)
	{
		OutError = TEXT("Dateien laden braucht eine SSD im Hardware-Gehaeuse");
		return false;
	}
	FString Name = ScriptName.TrimStartAndEnd();
	if (Name.IsEmpty() || Name.Contains(TEXT("..")) || Name.Contains(TEXT(":")) || Name.StartsWith(TEXT("/")) || Name.StartsWith(TEXT("\\")))
	{
		OutError = TEXT("Ungueltiger Dateiname");
		return false;
	}
	if (!Name.EndsWith(TEXT(".lua"), ESearchCase::IgnoreCase))
	{
		Name += TEXT(".lua");
	}

	const FString Path = FPaths::Combine(GetScriptFolder(), Name);
	if (!FFileHelper::LoadFileToString(OutContent, *Path))
	{
		OutError = FString::Printf(TEXT("Datei nicht gefunden: %s"), *Path);
		return false;
	}
	return true;
}

bool AScriptNetComputer::LoadCodeFromFile(const FString& ScriptName, int32 ProgramIndex)
{
	FString Content, Error;
	if (!ReadScriptFile(ScriptName, Content, Error))
	{
		AppendLog(TEXT("[Fehler] ") + Error);
		return false;
	}
	EnsurePrograms();
	Programs[Programs.IsValidIndex(ProgramIndex) ? ProgramIndex : 0].Code = Content;
	AppendLog(FString(SN_T("[Geladen] ", "[Loaded] ")) + ScriptName);
	return true;
}

void AScriptNetComputer::AppendLog(const FString& Line)
{
	TArray<FString> Lines;
	Line.ParseIntoArrayLines(Lines, false);
	if (Lines.Num() == 0)
	{
		Lines.Add(FString());
	}
	for (const FString& L : Lines)
	{
		Log.Add(L);
		UE_LOG(LogTemp, Log, TEXT("[ScriptNet] %s"), *L);
	}
	if (Log.Num() > MaxLogLines)
	{
		Log.RemoveAt(0, Log.Num() - MaxLogLines);
	}
	++LogVersion;
	OnLog.Broadcast(Line);
	UpdateMonitor();
}

namespace
{
	const FLinearColor MonWhite(0.85f, 0.88f, 0.9f);
	const FLinearColor MonGreen(0.15f, 1.f, 0.3f);
	const FLinearColor MonYellow(1.f, 0.85f, 0.1f);
	const FLinearColor MonRed(1.f, 0.2f, 0.12f);
	const FLinearColor MonGrey(0.45f, 0.48f, 0.5f);
	const FLinearColor MonBlue(0.3f, 0.65f, 1.f);
	const FLinearColor MonBar(0.02f, 0.12f, 0.25f, 1.f);

	void Header(FScriptNetTextBuffer& B, const FString& Title, const FString& Right, const FLinearColor& RightColor)
	{
		B.Fill(0, 0, B.Width, 1, TEXT(' '), MonWhite, MonBar);
		B.Print(1, 0, Title, MonWhite);
		B.Print(B.Width - 1 - Right.Len(), 0, Right, RightColor);
	}
}

void AScriptNetComputer::UpdateMonitor()
{
	if (MonitorGrids.Num() < 2 || !MonitorGrids[1] || bMonitorScript[1]) return;
	FScriptNetTextBuffer& B = MonitorGrids[1]->Buf();
	B.Clear();
	const bool bRun = IsScriptRunning();
	Header(B, TEXT("TERMINAL"), bRun ? TEXT("LAEUFT") : TEXT("BEREIT"), bRun ? MonGreen : MonYellow);
	// Log von unten nach oben fuellen, lange Zeilen umbrechen
	TArray<TPair<FString, FLinearColor>> Lines;
	for (int32 i = Log.Num() - 1; i >= 0 && Lines.Num() < B.Height - 1; --i)
	{
		const FString& L = Log[i];
		const FLinearColor C = (L.StartsWith(TEXT("[Fehler]")) || L.StartsWith(TEXT("[Error]"))) ? MonRed
			: (L.StartsWith(TEXT("[")) ? MonYellow : MonGreen);
		TArray<FString> Parts;
		for (int32 p = 0; p < FMath::Max(1, L.Len()); p += B.Width - 1) Parts.Add(L.Mid(p, B.Width - 1));
		for (int32 p = Parts.Num() - 1; p >= 0 && Lines.Num() < B.Height - 1; --p) Lines.Insert(TPair<FString, FLinearColor>(Parts[p], C), 0);
	}
	for (int32 i = 0; i < Lines.Num(); ++i) B.Print(1, 1 + i, Lines[i].Key, Lines[i].Value);
}

void AScriptNetComputer::UpdateSideMonitors()
{
	if (MonitorGrids.Num() < 3) return;
	const FScriptNetNetworkView& N = GetNetwork();

	// ---------- links: Netzwerk ----------
	if (MonitorGrids[0] && !bMonitorScript[0])
	{
		FScriptNetTextBuffer& B = MonitorGrids[0]->Buf();
		B.Clear();
		TArray<AScriptNetAdapter*> Adapters;
		N.GetDevices(Adapters);
		Adapters.Sort([](const AScriptNetAdapter& A, const AScriptNetAdapter& C) { return A.GetNumber() < C.GetNumber(); });
		Header(B, TEXT("NETZWERK"), FString::Printf(TEXT("%d GERAETE"), N.Devices.Num()), MonBlue);
		int32 Running = 0, Machines = 0;
		int32 Row = 2;
		for (AScriptNetAdapter* A : Adapters)
		{
			if (!A) continue;
			FScriptNetInfo I;
			AFGBuildable* T = A->GetTarget();
			if (T) ScriptNetStats::GetInfo(T, I, A->GetProduced());
			if (I.bFactory) { ++Machines; if (I.bProducing) ++Running; }
			if (Row >= B.Height) continue;
			const bool bOk = T && (!I.bFactory || I.bProducing);
			const bool bWarn = T && I.bFactory && !I.bProducing && I.Status == TEXT("PAUSE");
			B.Print(1, Row, bOk ? TEXT("#") : TEXT("o"), bOk ? MonGreen : (bWarn ? MonYellow : MonRed));
			B.Print(3, Row, FString::Printf(TEXT("A%d"), A->GetNumber()), MonGrey);
			const FString Name = T ? (I.Product.IsEmpty() ? I.Name : I.Product) : FString(TEXT("(nicht angeschlossen)"));
			B.Print(7, Row, Name.Left(B.Width - 17), MonWhite);
			const FString St = T ? I.Status.Left(9) : FString(TEXT("-"));
			B.Print(B.Width - 1 - St.Len(), Row, St, bOk ? MonGreen : (bWarn ? MonYellow : MonRed));
			++Row;
		}
		if (Adapters.Num() == 0) B.Print(1, 2, TEXT("Keine Adapter im Netzwerk"), MonGrey);
		B.Print(1, 1, FString::Printf(TEXT("Maschinen: %d/%d laufen"), Running, Machines), Running == Machines ? MonGreen : MonYellow);
	}

	// ---------- rechts: System ----------
	if (MonitorGrids[2] && !bMonitorScript[2])
	{
		FScriptNetTextBuffer& B = MonitorGrids[2]->Buf();
		B.Clear();
		const bool bRun = IsScriptRunning();
		const FScriptNetHardware HW = bRun ? ActiveHardware : ScanHardware();
		const bool bPower = HasPower();
		Header(B, TEXT("SYSTEM"), !bPower ? TEXT("KEIN STROM") : (bRun ? TEXT("LAEUFT") : TEXT("GESTOPPT")),
			!bPower ? MonRed : (bRun ? MonGreen : MonYellow));
		int32 R = 2;
		auto Line = [&](const FString& K, const FString& V, const FLinearColor& C)
		{
			if (R >= B.Height) return;
			// schmale Seitenmonitore: Bezeichnung kuerzen, damit sie den Wert nicht ueberdeckt
			B.Print(1, R, K.Left(FMath::Max(3, B.Width - 3 - V.Len())), MonGrey);
			B.Print(B.Width - 1 - V.Len(), R, V, C);
			++R;
		};
		Line(TEXT("Gehaeuse"), HW.Rack.IsValid() ? TEXT("verbunden") : TEXT("FEHLT"), HW.Rack.IsValid() ? MonGreen : MonRed);
		Line(TEXT("CPU"), FString::Printf(TEXT("%d  (%dk Bef./Tick)"), HW.CPU, HW.InstructionsPerTick() / 1000), HW.CPU > 0 ? MonWhite : MonRed);
		Line(TEXT("RAM"), FString::Printf(TEXT("%d  (%d MB)"), HW.RAM, HW.MemoryMB()), HW.RAM > 0 ? MonWhite : MonRed);
		Line(TEXT("GPU"), FString::Printf(TEXT("%d  (%d Pulte)"), HW.GPU, HW.MaxPanels()), MonWhite);
		Line(TEXT("SSD"), FString::Printf(TEXT("%d  (%d Eintraege)"), HW.SSD, HW.MaxStorageEntries()), MonWhite);
		++R;
		if (bRun)
		{
			int64 UsedBytes = 0;
			for (const FProgState& S : ProgStates) if (S.Runtime.IsValid()) UsedBytes += S.Runtime->GetMemoryUsed();
			const float Used = UsedBytes / (1024.f * 1024.f);
			const float Max = FMath::Max(1, HW.MemoryMB());
			Line(TEXT("Speicher"), FString::Printf(TEXT("%.1f / %.0f MB"), Used, Max), Used / Max > 0.85f ? MonRed : MonGreen);
			const int32 Sec = FMath::FloorToInt(GetWorld()->GetTimeSeconds() - StartedAt);
			Line(TEXT("Laufzeit"), FString::Printf(TEXT("%02d:%02d:%02d"), Sec / 3600, (Sec / 60) % 60, Sec % 60), MonWhite);
		}
		for (int32 i = 0; i < Programs.Num(); ++i)
		{
			const bool bOn = IsProgramRunning(i);
			const bool bErr = !bOn && ProgStates.IsValidIndex(i) && !ProgStates[i].LastError.IsEmpty();
			Line(Programs[i].Name, bOn ? TEXT("LAEUFT") : (bErr ? TEXT("FEHLER") : TEXT("aus")), bOn ? MonGreen : (bErr ? MonRed : MonGrey));
		}
		Line(TEXT("Datenspeicher"), FString::Printf(TEXT("%d Eintraege"), Storage.Num()), MonWhite);
		Line(TEXT("Netzwerk"), FString::Printf(TEXT("%d Geraete"), N.Devices.Num()), MonBlue);
		if (!LastError.IsEmpty() && R + 1 < B.Height)
		{
			++R;
			B.Print(1, R++, TEXT("Letzter Fehler:"), MonRed);
			for (int32 p = 0; p < LastError.Len() && R < B.Height; p += B.Width - 2) B.Print(1, R++, LastError.Mid(p, B.Width - 2), MonRed);
		}
	}
}

FScriptNetTextBuffer* AScriptNetComputer::GetMonitorScriptBuffer(int32 Side)
{
	if (!MonitorGrids.IsValidIndex(Side) || !MonitorGrids[Side]) return nullptr;
	if (!bMonitorScript[Side])
	{
		bMonitorScript[Side] = true;
		MonitorGrids[Side]->Buf().Clear();
	}
	return &MonitorGrids[Side]->Buf();
}

void AScriptNetComputer::SetMonitorAuto(int32 Side, bool bAuto)
{
	if (Side < 0 || Side > 2) return;
	bMonitorScript[Side] = !bAuto;
	if (MonitorGrids.IsValidIndex(Side) && MonitorGrids[Side]) MonitorGrids[Side]->Buf().Clear();
	UpdateMonitor();
	MonitorAccum = 10.f;
}

const FScriptNetNetworkView& AScriptNetComputer::GetNetwork(bool bForce)
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (bForce || Now - Network.BuiltAt > 1.0)
	{
		Network.Build(this, Now);
	}
	return Network;
}

bool AScriptNetComputer::IsReachable(const UObject* Obj)
{
	if (!Obj) return false;
	if (Obj == this) return true;
	return GetNetwork().Contains(Obj);
}

FScriptNetHardware AScriptNetComputer::ScanHardware() const
{
	FScriptNetHardware Hw;
	if (bBuiltInHardware)
	{
		Hw.CPU = 1; Hw.RAM = 1; Hw.GPU = 1; Hw.SSD = 0;
		return Hw;
	}
	// Alle verbundenen Gehaeuse zaehlen zusammen
	TArray<AActor*> Found;
	ScriptNetNetwork::GatherDevices(this, Found);
	for (AActor* A : Found)
	{
		AScriptNetRack* Rack = Cast<AScriptNetRack>(A);
		if (!Rack) continue;
		if (!Hw.Rack.IsValid()) Hw.Rack = Rack;
		Hw.CPU += Rack->CountType(TEXT("cpu"));
		Hw.RAM += Rack->CountType(TEXT("ram"));
		Hw.GPU += Rack->CountType(TEXT("gpu"));
		Hw.SSD += Rack->CountType(TEXT("ssd"));
	}
	return Hw;
}

bool AScriptNetComputer::UsePanel(AActor* Panel, FString& OutError)
{
	for (const TWeakObjectPtr<AActor>& P : UsedPanels)
	{
		if (P.Get() == Panel) return true;
	}
	if (UsedPanels.Num() >= ActiveHardware.MaxPanels())
	{
		OutError = ActiveHardware.GPU < 1
			? TEXT("Schaltpulte brauchen eine Grafikkarte im Hardware-Gehaeuse")
			: FString::Printf(TEXT("Zu viele Schaltpulte: %d Grafikkarte(n) schaffen %d Pulte"), ActiveHardware.GPU, ActiveHardware.MaxPanels());
		return false;
	}
	UsedPanels.Add(Panel);
	return true;
}

bool AScriptNetComputer::StorageSet(const FString& Key, const FString& Value, FString& OutError)
{
	const int32 Max = ActiveHardware.MaxStorageEntries();
	if (Max <= 0)
	{
		OutError = TEXT("Datenspeicher braucht eine SSD im Hardware-Gehaeuse");
		return false;
	}
	if (!Storage.Contains(Key) && Storage.Num() >= Max)
	{
		OutError = FString::Printf(TEXT("SSD voll (%d Eintraege). Mehr SSDs einbauen."), Max);
		return false;
	}
	Storage.Add(Key, Value);
	return true;
}

bool AScriptNetComputer::StorageGet(const FString& Key, FString& OutValue) const
{
	if (const FString* V = Storage.Find(Key))
	{
		OutValue = *V;
		return true;
	}
	return false;
}

void AScriptNetComputer::ClearLog()
{
	Log.Reset();
	++LogVersion;
}

void AScriptNetComputer::SetNick(AActor* Target, const FString& Nick)
{
	if (!Target)
	{
		return;
	}
	// Alte Eintraege fuer dieses Ziel bzw. diesen Namen entfernen (und tote Verweise aufraeumen)
	Nicks.RemoveAll([&](const FScriptNetNick& E)
	{
		// gleiche Namen sind erlaubt (Gruppen): net.nick liefert den ersten, net.group alle
		return !IsValid(E.Target) || E.Target == Target;
	});

	if (!Nick.IsEmpty())
	{
		FScriptNetNick Entry;
		Entry.Nick = Nick;
		Entry.Target = Target;
		Nicks.Add(Entry);
	}
}

AActor* AScriptNetComputer::FindByNick(const FString& Nick) const
{
	for (const FScriptNetNick& E : Nicks)
	{
		if (IsValid(E.Target) && E.Nick.Equals(Nick, ESearchCase::IgnoreCase))
		{
			return E.Target;
		}
	}
	return nullptr;
}

FString AScriptNetComputer::GetNickOf(const AActor* Target) const
{
	for (const FScriptNetNick& E : Nicks)
	{
		if (E.Target == Target)
		{
			return E.Nick;
		}
	}
	return FString();
}

// =========================================================== Geraete beobachten (event.listen)

namespace
{
	/** Kurzer Zustandstext eines beobachteten Objekts; aendert er sich, gibt es ein Ereignis "status" */
	FString WatchState(UObject* Obj)
	{
		if (!Obj) return FString();
		if (AScriptNetAdapter* Ad = Cast<AScriptNetAdapter>(Obj))
		{
			Obj = Ad->GetTarget();
			if (!Obj) return TEXT("NICHT ANGESCHLOSSEN");
		}
#if SN_WITH_TRAINS
		if (AFGTrain* Train = Cast<AFGTrain>(Obj))
		{
			if (Train->IsDerailed()) return TEXT("ENTGLEIST");
			if (Train->IsDocked()) return TEXT("ANGEDOCKT");
			if (Train->IsSelfDrivingEnabled()) return TEXT("FAEHRT");
			return TEXT("GEPARKT");
		}
		if (AFGBuildableRailroadSignal* Sig = Cast<AFGBuildableRailroadSignal>(Obj))
		{
			FString Name = StaticEnum<ERailroadSignalAspect>()->GetNameStringByValue(static_cast<int64>(Sig->GetAspect()));
			Name.RemoveFromStart(TEXT("RSA_"));
			return Name;
		}
#endif
		if (AFGBuildable* B = Cast<AFGBuildable>(Obj))
		{
			FScriptNetInfo I;
			ScriptNetStats::GetInfo(B, I, 0.f);
			return I.Status;
		}
		return FString();
	}
}

void AScriptNetComputer::Watch(UObject* Obj)
{
	if (!Obj) return;
	for (const FWatch& W : Watches) if (W.Obj.Get() == Obj) return;
	if (Watches.Num() >= 512) return;
	FWatch W;
	W.Obj = Obj;
	W.Last = WatchState(Obj);
	Watches.Add(W);
}

void AScriptNetComputer::Unwatch(UObject* Obj)
{
	if (!Obj) { Watches.Reset(); return; }
	Watches.RemoveAll([&](const FWatch& W) { return W.Obj.Get() == Obj; });
}

void AScriptNetComputer::PollWatches()
{
	for (int32 i = Watches.Num() - 1; i >= 0; --i)
	{
		UObject* Obj = Watches[i].Obj.Get();
		if (!Obj) { Watches.RemoveAt(i); continue; }
		const FString Now = WatchState(Obj);
		if (Now == Watches[i].Last) continue;
		FEvent E;
		E.Name = TEXT("status");
		E.Sender = Obj;
		E.Text = Now;
		E.Extra = Watches[i].Last;
		Watches[i].Last = Now;
		PushEvent(E);
	}
}
