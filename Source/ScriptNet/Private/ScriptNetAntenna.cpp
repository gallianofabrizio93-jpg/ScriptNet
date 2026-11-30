#include "ScriptNetAntenna.h"
#include "ScriptNetNetwork.h"

#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"

AScriptNetAntenna::AScriptNetAntenna(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetMaxLinks(6);

	ChannelText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ChannelText"));
	ChannelText->SetupAttachment(RootComponent);
	ChannelText->SetHorizontalAlignment(EHTA_Center);
	ChannelText->SetVerticalAlignment(EVRTA_TextCenter);
	ChannelText->SetWorldSize(14.f);
	ChannelText->SetTextRenderColor(FColor(60, 200, 255));
	ChannelText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AScriptNetAntenna::BeginPlay()
{
	Super::BeginPlay();
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
	if (ChannelText)
	{
		ChannelText->SetRelativeLocation(LabelLocation);
		// Schrift sitzt auf der +X-Seite und muss von dort lesbar sein
		ChannelText->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));
	}
	UpdateLabel();
}

void AScriptNetAntenna::SetChannel(int32 InChannel)
{
	Channel = ((FMath::Max(1, InChannel) - 1) % 8) + 1;
	UpdateLabel();
}

void AScriptNetAntenna::OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	SetChannel(Channel + 1);
}

FText AScriptNetAntenna::GetLookAtDecription_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) const
{
	TArray<AScriptNetAntenna*> Linked;
	GetLinkedAntennas(Linked);
	return FText::FromString(FString::Printf(TEXT("WLAN-Antenne  Kanal %d  (%d verbunden)\nE: Kanal wechseln"), Channel, Linked.Num()));
}

void AScriptNetAntenna::UpdateLabel()
{
	if (ChannelText) ChannelText->SetText(FText::FromString(FString::Printf(TEXT("K%d"), Channel)));
}

void AScriptNetAntenna::GetLinkedAntennas(TArray<AScriptNetAntenna*>& Out) const
{
	Out.Reset();
	UWorld* World = GetWorld();
	if (!World) return;
	for (TActorIterator<AScriptNetAntenna> It(World); It; ++It)
	{
		AScriptNetAntenna* O = *It;
		if (!O || O == this || O->Channel != Channel) continue;
		const float Range = FMath::Min(RangeMeters, O->RangeMeters) * 100.f;
		if (FVector::DistSquared(O->GetActorLocation(), GetActorLocation()) <= Range * Range) Out.Add(O);
	}
}
