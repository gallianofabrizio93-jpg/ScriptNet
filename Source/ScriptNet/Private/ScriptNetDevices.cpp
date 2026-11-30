#include "ScriptNetDevices.h"
#include "ScriptNetNetwork.h"

#include "FGFactoryConnectionComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"

// =========================================================== Toene

void ScriptNetSound::Beep(AActor* Owner, TObjectPtr<UAudioComponent>& Comp, float Hz, float Seconds, float Volume)
{
	if (!Owner || !Owner->GetWorld() || Owner->GetNetMode() == NM_DedicatedServer) return;
	Hz = FMath::Clamp(Hz, 60.f, 6000.f);
	Seconds = FMath::Clamp(Seconds, 0.03f, 5.f);
	Volume = FMath::Clamp(Volume, 0.f, 1.f);

	if (!Comp)
	{
		Comp = NewObject<UAudioComponent>(Owner, TEXT("ScriptNetTone"));
		Comp->SetupAttachment(Owner->GetRootComponent());
		Comp->bAutoActivate = false;
		Comp->bAllowSpatialization = true;
		Comp->bOverrideAttenuation = true;
		Comp->AttenuationOverrides.bAttenuate = true;
		Comp->AttenuationOverrides.bSpatialize = true;
		Comp->AttenuationOverrides.AttenuationShapeExtents = FVector(400.f);
		Comp->AttenuationOverrides.FalloffDistance = 5000.f;
		Comp->RegisterComponent();
	}

	const int32 Rate = 22050;
	const int32 Num = FMath::Max(1, FMath::RoundToInt(Seconds * Rate));
	const int32 Fade = FMath::Min(Num / 2, Rate / 100); // 10 ms ein-/ausblenden, sonst knackt es
	TArray<int16> Samples;
	Samples.SetNumUninitialized(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		float Env = 1.f;
		if (i < Fade) Env = static_cast<float>(i) / Fade;
		else if (i > Num - Fade) Env = static_cast<float>(Num - i) / Fade;
		const float Phase = 2.f * PI * Hz * i / Rate;
		// Grundton + etwas Oberton, klingt weniger duenn als ein reiner Sinus
		const float S = 0.8f * FMath::Sin(Phase) + 0.2f * FMath::Sin(2.f * Phase);
		Samples[i] = static_cast<int16>(FMath::Clamp(S * Env * Volume, -1.f, 1.f) * 30000.f);
	}

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(Comp);
	Wave->SetSampleRate(Rate);
	Wave->NumChannels = 1;
	Wave->Duration = Seconds;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));

	Comp->Stop();
	Comp->SetSound(Wave);
	Comp->Play();
}

// =========================================================== Sammler

AScriptNetMerger::AScriptNetMerger()
{
	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(0.f, 0.f, 52.f));
}

void AScriptNetMerger::BeginPlay()
{
	Super::BeginPlay();
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
}

int32 AScriptNetMerger::FindInputIndex(int32 Side) const
{
	const TArray<UFGFactoryConnectionComponent*> Inputs = GetInputConnections();
	for (int32 i = 0; i < Inputs.Num(); ++i)
	{
		if (!Inputs[i]) continue;
		const FVector P = Inputs[i]->GetRelativeLocation();
		const int32 S = P.Y > 50.f ? 1 : (P.Y < -50.f ? 2 : 0);
		if (S == Side) return i;
	}
	return INDEX_NONE;
}

// =========================================================== Router

AScriptNetRouter::AScriptNetRouter()
{
	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(-14.f, -10.f, 10.f));

	ConnectorB = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnectorB"));
	ConnectorB->SetupAttachment(RootComponent);
	ConnectorB->SetRelativeLocation(FVector(-14.f, 10.f, 10.f));
}

void AScriptNetRouter::BeginPlay()
{
	Super::BeginPlay();
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
	if (ConnectorB) ConnectorB->SetRelativeLocation(ConnectorLocationB);
}

bool AScriptNetRouter::Allows(const FString& Channel) const
{
	if (Channels.Num() == 0) return true;
	for (const FString& C : Channels)
	{
		if (C.Equals(Channel, ESearchCase::IgnoreCase)) return true;
	}
	return false;
}

FText AScriptNetRouter::GetLookAtDecription_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) const
{
	const FString List = Channels.Num() == 0 ? FString(TEXT("alle Kanaele")) : FString::Join(Channels, TEXT(", "));
	return FText::FromString(FString::Printf(TEXT("Router: Nachrichten durchlassen: %s"), *List));
}

// =========================================================== Lautsprecher

AScriptNetSpeaker::AScriptNetSpeaker()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(-12.f, 0.f, 10.f));
}

void AScriptNetSpeaker::BeginPlay()
{
	Super::BeginPlay();
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
	SetActorTickEnabled(true);
}

void AScriptNetSpeaker::Beep(float Hz, float Seconds, float Volume)
{
	ScriptNetSound::Beep(this, Audio, Hz, Seconds, Volume);
}

void AScriptNetSpeaker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bAlarm) return;
	AlarmAccum += DeltaSeconds;
	if (AlarmAccum < 0.5f) return;
	AlarmAccum = 0.f;
	bAlarmHigh = !bAlarmHigh;
	Beep(bAlarmHigh ? 960.f : 720.f, 0.45f, 0.8f);
}

void AScriptNetSpeaker::OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	if (bAlarm) SetAlarm(false);
	else Beep(880.f, 0.4f, 0.8f);
}

FText AScriptNetSpeaker::GetLookAtDecription_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) const
{
	return FText::FromString(bAlarm ? TEXT("Lautsprecher: Alarm ausschalten") : TEXT("Lautsprecher: Testton"));
}
