#pragma once

#include "CoreMinimal.h"
#include "FGCircuit.h"
#include "FGCircuitConnectionComponent.h"
#include "ScriptNetNetwork.generated.h"

class AFGCircuitSubsystem;

/**
 * ScriptNet-Netzwerk ueber das Kabelsystem des Spiels.
 *
 * Netzwerkkabel sind normale Kabel (AFGBuildableWire), die aber nur an Anschluesse
 * vom Typ UScriptNetConnector passen. Das Spiel trennt Kabel nach "Circuit-Typ":
 * unsere Anschluesse haben den Typ UScriptNetCircuit und lassen sich deshalb nie
 * mit Stromleitungen verbinden.
 */
UCLASS()
class SCRIPTNET_API UScriptNetCircuitGroup : public UFGCircuitGroup
{
	GENERATED_BODY()
};

UCLASS()
class SCRIPTNET_API UScriptNetCircuit : public UFGCircuit
{
	GENERATED_BODY()

protected:
	virtual UFGCircuit* SplitCircuit(AFGCircuitSubsystem* subsystem) const override;

private:
	virtual UFGCircuitGroup* CreateCircuitGroup(AFGCircuitSubsystem* subsystem) const override;
};

/** Netzwerkanschluss (Buchse) an einem ScriptNet-Geraet */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class SCRIPTNET_API UScriptNetConnector : public UFGCircuitConnectionComponent
{
	GENERATED_BODY()

public:
	UScriptNetConnector();

	void SetMaxLinks(int32 Links) { mMaxNumConnectionLinks = Links; }

	/** Sichtbare Buchse am Geraet anzeigen (Kabel steckt dann vorne in der Buchse) */
	UPROPERTY(EditDefaultsOnly, Category = "ScriptNet")
	bool bShowSocket = true;

protected:
	virtual void BeginPlay() override;

private:
	void PlaceSocket();

	UPROPERTY(Transient)
	TObjectPtr<class UStaticMeshComponent> SocketMesh;
};

/** Momentaufnahme eines Netzwerks: welche Geraete und Maschinen sind verbunden? */
struct SCRIPTNET_API FScriptNetNetworkView
{
	/** Computer, Gehaeuse, Pulte, Adapter, Verteiler */
	TArray<TWeakObjectPtr<AActor>> Devices;
	/** Maschinen/Gebaeude, an denen ein verbundener Adapter sitzt */
	TArray<TWeakObjectPtr<AActor>> Targets;
	/** Geraete + Ziele (nur zum Vergleichen, nie dereferenzieren) */
	TSet<const AActor*> Reachable;
	double BuiltAt = -1000.0;

	void Build(const AActor* Start, double Now);
	bool Contains(const UObject* Obj) const;
	bool HasComputer() const;

	template <typename T>
	void GetDevices(TArray<T*>& Out) const
	{
		for (const TWeakObjectPtr<AActor>& D : Devices)
		{
			if (T* Typed = Cast<T>(D.Get())) Out.Add(Typed);
		}
	}
};

namespace ScriptNetNetwork
{
	SCRIPTNET_API UScriptNetConnector* FindConnector(const AActor* Actor);

	/** Ereignis an alle Computer schicken, in deren Netzwerk "From" haengt (ausser Skip) */
	SCRIPTNET_API void PostEvent(const AActor* From, const FString& Name, UObject* Sender, bool bNumber, double Number, const FString& Text, const FString& Extra = FString(), const AActor* Skip = nullptr);

	/**
	 * Sucht die echte Oberflaeche eines Gebaeudes entlang Start->End.
	 * Gebaeude haben ihre Kollision meist im Instanz-Verwalter des Spiels, darum wird in der Welt gesucht
	 * und nur ein Treffer akzeptiert, der zum Gebaeude gehoert (oder in seinem Kasten liegt).
	 */
	SCRIPTNET_API bool TraceOwnerSurface(const AActor* Owner, const FBox& LocalBox, const FVector& Start, const FVector& End, FHitResult& OutHit, const AActor* Ignore = nullptr);
	/** Alle Geraete, die ueber Netzwerkkabel mit Start verbunden sind (Start eingeschlossen) */
	SCRIPTNET_API void GatherDevices(const AActor* Start, TArray<AActor*>& Out);
}
