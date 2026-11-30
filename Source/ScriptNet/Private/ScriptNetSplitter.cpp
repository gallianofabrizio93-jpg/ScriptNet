#include "ScriptNetSplitter.h"
#include "ScriptNetNetwork.h"

#include "FGFactoryConnectionComponent.h"
#include "FGInventoryComponent.h"
#include "Resources/FGItemDescriptor.h"

AScriptNetSplitter::AScriptNetSplitter()
{
	Connector = CreateDefaultSubobject<UScriptNetConnector>(TEXT("NetConnector"));
	Connector->SetupAttachment(RootComponent);
	Connector->SetRelativeLocation(FVector(0.f, 0.f, 52.f));
}

void AScriptNetSplitter::BeginPlay()
{
	Super::BeginPlay();
	if (Connector) Connector->SetRelativeLocation(ConnectorLocation);
}

void AScriptNetSplitter::SetOutputItems(int32 Output, const TArray<TSubclassOf<UFGItemDescriptor>>& Items)
{
	TArray<FSplitterSortRule> Rules = GetSortRules();
	Rules.RemoveAll([Output](const FSplitterSortRule& R) { return R.OutputIndex == Output; });
	for (const TSubclassOf<UFGItemDescriptor>& Item : Items)
	{
		if (Item) Rules.Add(FSplitterSortRule(Item, Output));
	}
	SetSortRules(Rules);
}

void AScriptNetSplitter::GetOutputItems(int32 Output, TArray<TSubclassOf<UFGItemDescriptor>>& Out) const
{
	for (const FSplitterSortRule& R : GetSortRules())
	{
		if (R.OutputIndex == Output && R.ItemClass) Out.Add(R.ItemClass);
	}
}

bool AScriptNetSplitter::Factory_GrabOutput_Implementation(UFGFactoryConnectionComponent* connection, FInventoryItem& out_item, float& out_OffsetBeyond, TSubclassOf<UFGItemDescriptor> type)
{
	const bool bOk = Super::Factory_GrabOutput_Implementation(connection, out_item, out_OffsetBeyond, type);
	if (bOk)
	{
		if (TSubclassOf<UFGItemDescriptor> Item = out_item.GetItemClass())
		{
			FScopeLock Lock(&PassedLock);
			Passed.FindOrAdd(Item)++;
		}
	}
	return bOk;
}

int32 AScriptNetSplitter::GetPassed(TSubclassOf<UFGItemDescriptor> Item) const
{
	FScopeLock Lock(&PassedLock);
	if (Item)
	{
		const int32* N = Passed.Find(Item);
		return N ? *N : 0;
	}
	int32 Sum = 0;
	for (const TPair<TSubclassOf<UFGItemDescriptor>, int32>& P : Passed) Sum += P.Value;
	return Sum;
}

void AScriptNetSplitter::GetPassedAll(TMap<TSubclassOf<UFGItemDescriptor>, int32>& Out) const
{
	FScopeLock Lock(&PassedLock);
	Out = Passed;
}

void AScriptNetSplitter::ResetPassed()
{
	FScopeLock Lock(&PassedLock);
	Passed.Reset();
}
