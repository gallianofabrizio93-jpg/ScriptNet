#include "ScriptNetSignal.h"
#include "ScriptNetNetwork.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

AScriptNetSignal::AScriptNetSignal(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(-15.f, 0.f, 10.f));

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("SignalLight"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 196.f));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetAttenuationRadius(900.f);
	Light->SetCastShadows(false);
}

void AScriptNetSignal::BeginPlay()
{
	Super::BeginPlay();
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
	if (Light) Light->SetRelativeLocation(LampLocation);

	// Leuchten-Material des Modells (Platz "SN_Lamp") einfaerbbar machen
	TInlineComponentArray<UStaticMeshComponent*> Meshes(this);
	for (UStaticMeshComponent* M : Meshes)
	{
		if (!M || !M->GetStaticMesh()) continue;
		const TArray<FName> Slots = M->GetMaterialSlotNames();
		for (const FName& Slot : Slots)
		{
			if (Slot.ToString().Contains(TEXT("Lamp")))
			{
				LampMID = M->CreateDynamicMaterialInstance(M->GetMaterialIndex(Slot));
				break;
			}
		}
		if (LampMID) break;
	}
	if (!LampMID)
	{
		// Modell ohne eigenen Leuchten-Platz (Tripo): farbige Leuchte ueber die Glaskuppel setzen
		if (UStaticMesh* LampMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/ScriptNet/Meshes/SM_SN_SignalLamp.SM_SN_SignalLamp")))
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, TEXT("SignalLampMesh"));
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(LampMesh);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->SetupAttachment(RootComponent);
			C->RegisterComponent();
			C->SetRelativeLocation(LampLocation - FVector(0.f, 0.f, 9.f));
			LampMID = C->CreateDynamicMaterialInstance(0);
		}
	}
	SetActorTickEnabled(bBlink);
	Refresh();
}

void AScriptNetSignal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bBlink) return;
	BlinkAccum += DeltaSeconds;
	if (BlinkAccum >= 0.5f)
	{
		BlinkAccum = 0.f;
		bBlinkOn = !bBlinkOn;
		Refresh();
	}
}

void AScriptNetSignal::SetSignalColor(const FLinearColor& InColor)
{
	Color = FLinearColor(FMath::Clamp(InColor.R, 0.f, 1.f), FMath::Clamp(InColor.G, 0.f, 1.f), FMath::Clamp(InColor.B, 0.f, 1.f));
	Refresh();
}

void AScriptNetSignal::SetBlink(bool bInBlink)
{
	bBlink = bInBlink;
	bBlinkOn = true;
	BlinkAccum = 0.f;
	SetActorTickEnabled(bBlink);
	Refresh();
}

void AScriptNetSignal::Refresh()
{
	const bool bLit = Color.GetMax() > 0.03f && (!bBlink || bBlinkOn);
	if (LampMID)
	{
		// Leucht-Material ist unbeleuchtet: zeigt genau diese Farbe (hell = leuchtet, dunkel = aus)
		const FLinearColor Glow(Color.R * 4.f + 0.05f, Color.G * 4.f + 0.05f, Color.B * 4.f + 0.05f);
		LampMID->SetVectorParameterValue(TEXT("Color"), bLit ? Glow : FLinearColor(0.07f, 0.07f, 0.08f));
		LampMID->SetScalarParameterValue(TEXT("Emissive"), bLit ? 6.f : 0.f);
	}
	if (Light)
	{
		Light->SetLightColor(Color);
		Light->SetIntensity(bLit ? 12.f : 0.f);
	}
}

void AScriptNetSignal::OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	// von Hand durchschalten: aus -> gruen -> gelb -> rot -> rot blinkend -> aus
	static const FLinearColor Steps[] = { FLinearColor(0.1f, 1.f, 0.2f), FLinearColor(1.f, 0.75f, 0.05f), FLinearColor(1.f, 0.05f, 0.03f) };
	if (Color.GetMax() <= 0.03f) { SetBlink(false); SetSignalColor(Steps[0]); return; }
	if (Color.G > 0.9f && Color.R < 0.5f) { SetSignalColor(Steps[1]); return; }
	if (Color.G > 0.5f) { SetSignalColor(Steps[2]); return; }
	if (!bBlink) { SetBlink(true); return; }
	SetBlink(false);
	SetSignalColor(FLinearColor(0.f, 0.f, 0.f));
}

FText AScriptNetSignal::GetLookAtDecription_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) const
{
	return FText::FromString(FString::Printf(TEXT("Signalmast%s\nE: Farbe von Hand wechseln"), bBlink ? TEXT(" (blinkt)") : TEXT("")));
}
