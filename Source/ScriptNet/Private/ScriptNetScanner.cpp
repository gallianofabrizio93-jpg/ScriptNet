#include "ScriptNetScanner.h"
#include "ScriptNetNetwork.h"

#include "FGVehicle.h"
#include "EngineUtils.h"
#include "TimerManager.h"

AScriptNetScanner::AScriptNetScanner(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(-25.f, 0.f, 10.f));
}

void AScriptNetScanner::BeginPlay()
{
	Super::BeginPlay();
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(ScanTimer, this, &AScriptNetScanner::Scan, 0.5f, true, 1.f);
	}
}

FString AScriptNetScanner::VehicleName(const AActor* Vehicle)
{
	if (!Vehicle) return FString();
	FString N = Vehicle->GetClass()->GetName();
	N.RemoveFromEnd(TEXT("_C"));
	N.RemoveFromStart(TEXT("BP_"));
	N.RemoveFromStart(TEXT("Testa_BP_"));
	if (N.Contains(TEXT("Truck"))) return TEXT("Lkw");
	if (N.Contains(TEXT("Tractor"))) return TEXT("Traktor");
	if (N.Contains(TEXT("Explorer"))) return TEXT("Explorer");
	if (N.Contains(TEXT("Golfcart"))) return TEXT("Factory Cart");
	if (N.Contains(TEXT("Cyber"))) return TEXT("Cyber Wagon");
	if (N.Contains(TEXT("Drone"))) return TEXT("Drohne");
	if (N.Contains(TEXT("Locomotive"))) return TEXT("Lokomotive");
	if (N.Contains(TEXT("Freight"))) return TEXT("Gueterwagen");
	return N;
}

void AScriptNetScanner::Scan()
{
	const FVector Loc = GetActorLocation();
	const float R2 = Range * Range;
	TArray<TWeakObjectPtr<AActor>> Now;
	for (TActorIterator<AFGVehicle> It(GetWorld()); It; ++It)
	{
		AFGVehicle* V = *It;
		if (V && FVector::DistSquared(V->GetActorLocation(), Loc) <= R2) Now.Add(V);
	}
	for (const TWeakObjectPtr<AActor>& V : Now)
	{
		if (!Inside.Contains(V)) ScriptNetNetwork::PostEvent(this, TEXT("fahrzeug"), this, true, 1.0, VehicleName(V.Get()));
	}
	for (const TWeakObjectPtr<AActor>& V : Inside)
	{
		if (!Now.Contains(V)) ScriptNetNetwork::PostEvent(this, TEXT("fahrzeug"), this, true, 0.0, VehicleName(V.Get()));
	}
	Inside = MoveTemp(Now);
}

TArray<FString> AScriptNetScanner::GetVehicleNames() const
{
	TArray<FString> Out;
	for (const TWeakObjectPtr<AActor>& V : Inside)
	{
		if (V.IsValid()) Out.Add(VehicleName(V.Get()));
	}
	return Out;
}

FText AScriptNetScanner::GetLookAtDecription_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) const
{
	return FText::FromString(FString::Printf(TEXT("Fahrzeug-Scanner  Reichweite %d m  -  %d Fahrzeug(e) im Bereich"), FMath::RoundToInt(Range / 100.f), Inside.Num()));
}
