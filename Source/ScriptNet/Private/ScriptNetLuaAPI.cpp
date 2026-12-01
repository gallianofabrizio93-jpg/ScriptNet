#include "ScriptNetLuaAPI.h"
#include "ScriptNetConfig.h"
#include "ScriptNetComputer.h"
#include "ScriptNetLuaRuntime.h"
#include "ScriptNetRack.h"
#include "ScriptNetAdapter.h"
#include "ScriptNetScreen.h"
#include "ScriptNetTextGrid.h"
#include "ScriptNetConsole.h"
#include "ScriptNetNetwork.h"
#include "ScriptNetSignal.h"
#include "ScriptNetScanner.h"
#include "ScriptNetSplitter.h"
#include "ScriptNetDevices.h"
#include "ScriptNetLoc.h"
#include "Buildables/FGBuildablePipelinePump.h"
#include "Buildables/FGBuildablePowerStorage.h"
#include "Buildables/FGBuildableRailroadSignal.h"
#include "Buildables/FGBuildableRailroadSwitchControl.h"
#include "FGResourceSinkSubsystem.h"
#include "FGCentralStorageSubsystem.h"
#include "ItemAmount.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "LuaHeaders.h"

#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"

#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "FGInventoryComponent.h"
#include "Resources/FGItemDescriptor.h"
#include "FGRecipe.h"

#if SN_WITH_POWER_STATS
#include "FGPowerInfoComponent.h"
#include "FGPowerCircuit.h"
#endif
#if SN_WITH_SWITCH
#include "Buildables/FGBuildableCircuitSwitch.h"
#endif
#if SN_WITH_SPLITTER
#include "Buildables/FGBuildableSplitterSmart.h"
#include "Resources/FGNoneDescriptor.h"
#include "Resources/FGWildCardDescriptor.h"
#include "Resources/FGAnyUndefinedDescriptor.h"
#include "Resources/FGOverflowDescriptor.h"
#endif
#if SN_WITH_TRAINS
#include "FGTrain.h"
#include "FGTrainStationIdentifier.h"
#include "FGRailroadTimeTable.h"
#include "FGRailroadVehicle.h"
#include "FGRailroadVehicleMovementComponent.h"
#include "FGFreightWagon.h"
#include "FGRailroadSignalBlock.h"
#include "Buildables/FGBuildableRailroadTrack.h"
#include "Buildables/FGBuildableRailroadStation.h"
#include "Components/SplineComponent.h"
#endif
#if SN_WITH_CARGO
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#endif
#if SN_WITH_BUILDING_TAGS
#include "FGBuildingTagInterface.h"
#endif

namespace
{
	const char* const ObjMT = "ScriptNet.Object";

	struct FObjRef
	{
		TWeakObjectPtr<UObject> Obj;
	};

	// ------------------------------------------------------------------ Hilfsfunktionen

	FString ToFString(lua_State* L, int Idx)
	{
		size_t Len = 0;
		const char* S = luaL_checklstring(L, Idx, &Len);
		FUTF8ToTCHAR Conv(S, static_cast<int32>(Len));
		return FString(Conv.Length(), Conv.Get());
	}

	FString OptFString(lua_State* L, int Idx, const FString& Default)
	{
		return lua_isnoneornil(L, Idx) ? Default : ToFString(L, Idx);
	}

	void PushFString(lua_State* L, const FString& S)
	{
		FTCHARToUTF8 Conv(*S);
		lua_pushlstring(L, Conv.Get(), Conv.Length());
	}

	AScriptNetComputer* GetComputer(lua_State* L)
	{
		FScriptNetLuaRuntime* R = FScriptNetLuaRuntime::FromState(L);
		AScriptNetComputer* C = R ? R->GetOwner() : nullptr;
		if (!C)
		{
			luaL_error(L, "Computer nicht verfuegbar");
		}
		return C;
	}

	void PushObject(lua_State* L, UObject* Obj)
	{
		if (!Obj)
		{
			lua_pushnil(L);
			return;
		}
		void* Mem = lua_newuserdatauv(L, sizeof(FObjRef), 0);
		new (Mem) FObjRef{ Obj };
		luaL_setmetatable(L, ObjMT);
	}

	UObject* CheckObject(lua_State* L, int Idx)
	{
		FObjRef* Ref = static_cast<FObjRef*>(luaL_checkudata(L, Idx, ObjMT));
		UObject* Obj = Ref->Obj.Get();
		if (!Obj)
		{
			luaL_error(L, "Objekt existiert nicht mehr (abgerissen?)");
		}
		if (!GetComputer(L)->IsReachable(Obj))
		{
			luaL_error(L, "'%s' ist nicht im Netzwerk (Netzwerk-Adapter oder Kabel fehlt)", TCHAR_TO_UTF8(*Obj->GetName()));
		}
		return Obj;
	}

	template <typename T>
	T* CheckAs(lua_State* L, int Idx, const char* What)
	{
		T* Obj = Cast<T>(CheckObject(L, Idx));
		if (!Obj)
		{
			luaL_error(L, "Diese Funktion gibt es nur fuer: %s", What);
		}
		return Obj;
	}

	FString CleanItemName(UClass* Class)
	{
		if (!Class) return TEXT("");
		FString N = Class->GetName();
		N.RemoveFromStart(TEXT("Desc_"));
		N.RemoveFromStart(TEXT("BP_"));
		N.RemoveFromEnd(TEXT("_C"));
		return N;
	}

	FString ItemDisplayName(TSubclassOf<UFGItemDescriptor> Item)
	{
		return Item ? UFGItemDescriptor::GetItemName(Item).ToString() : FString();
	}

	bool ItemMatches(TSubclassOf<UFGItemDescriptor> Item, const FString& Query)
	{
		if (!Item) return false;
		return CleanItemName(Item).Equals(Query, ESearchCase::IgnoreCase)
			|| Item->GetName().Equals(Query, ESearchCase::IgnoreCase)
			|| ItemDisplayName(Item).Equals(Query, ESearchCase::IgnoreCase);
	}

	TSubclassOf<UFGItemDescriptor> FindItemClass(const FString& Query)
	{
#if SN_WITH_SPLITTER
		if (Query.Equals(TEXT("none"), ESearchCase::IgnoreCase))      return UFGNoneDescriptor::StaticClass();
		if (Query.Equals(TEXT("any"), ESearchCase::IgnoreCase))       return UFGWildCardDescriptor::StaticClass();
		if (Query.Equals(TEXT("overflow"), ESearchCase::IgnoreCase))  return UFGOverflowDescriptor::StaticClass();
		if (Query.Equals(TEXT("undefined"), ESearchCase::IgnoreCase)) return UFGAnyUndefinedDescriptor::StaticClass();
#endif
		for (TObjectIterator<UClass> It; It; ++It)
		{
			UClass* C = *It;
			if (C->IsChildOf(UFGItemDescriptor::StaticClass())
				&& !C->HasAnyClassFlags(CLASS_Abstract)
				&& ItemMatches(C, Query))
			{
				return C;
			}
		}
		return nullptr;
	}

	FString BuildingTagOf(AActor* Actor)
	{
#if SN_WITH_BUILDING_TAGS
		if (Actor && Actor->Implements<UFGBuildingTagInterface>())
		{
			return IFGBuildingTagInterface::Execute_GetBuildingTag(Actor);
		}
#endif
		return FString();
	}

	FString DisplayNameOf(UObject* Obj)
	{
#if SN_WITH_TRAINS
		if (AFGTrain* Train = Cast<AFGTrain>(Obj))                       return Train->GetTrainName().ToString();
		if (AFGTrainStationIdentifier* St = Cast<AFGTrainStationIdentifier>(Obj)) return St->GetStationName().ToString();
#endif
		if (AActor* Actor = Cast<AActor>(Obj))
		{
			const FString Tag = BuildingTagOf(Actor);
			if (!Tag.IsEmpty()) return Tag;
		}
		if (AFGBuildable* B = Cast<AFGBuildable>(Obj))
		{
			const FString N = ItemDisplayName(B->GetBuiltWithDescriptor());
			if (!N.IsEmpty()) return N;
		}
		return Obj ? Obj->GetClass()->GetName() : FString();
	}

	bool BuildableMatches(AFGBuildable* B, const FString& Pattern)
	{
		const FString Display = ItemDisplayName(B->GetBuiltWithDescriptor());
		// auch der Name in der anderen Sprache passt, damit Skripte auf Deutsch und Englisch gleich laufen
		return B->GetClass()->GetName().Contains(Pattern, ESearchCase::IgnoreCase)
			|| Display.Contains(Pattern, ESearchCase::IgnoreCase)
			|| ScriptNetLoc::OtherLanguage(Display).Contains(Pattern, ESearchCase::IgnoreCase)
			|| BuildingTagOf(B).Contains(Pattern, ESearchCase::IgnoreCase);
	}

	void CollectStacks(AActor* Actor, TMap<UClass*, int32>& Out)
	{
		TArray<UFGInventoryComponent*> Inventories;
		Actor->GetComponents<UFGInventoryComponent>(Inventories);
		for (UFGInventoryComponent* Inv : Inventories)
		{
			TArray<FInventoryStack> Stacks;
			Inv->GetInventoryStacks(Stacks);
			for (const FInventoryStack& S : Stacks)
			{
				if (UClass* C = S.Item.GetItemClass())
				{
					Out.FindOrAdd(C) += S.NumItems;
				}
			}
		}
	}

#if SN_WITH_TRAINS
	AFGTrainStationIdentifier* FindStationByName(UWorld* World, const FString& Name)
	{
		for (TActorIterator<AFGTrainStationIdentifier> It(World); It; ++It)
		{
			if (It->GetStationName().ToString().Equals(Name, ESearchCase::IgnoreCase)) return *It;
		}
		return nullptr;
	}

	AFGTrain* FindTrainByName(UWorld* World, const FString& Name)
	{
		for (TActorIterator<AFGTrain> It(World); It; ++It)
		{
			if (It->GetTrainName().ToString().Equals(Name, ESearchCase::IgnoreCase)) return *It;
		}
		return nullptr;
	}
#endif

	// ------------------------------------------------------------------ Metamethoden

	int Obj_GC(lua_State* L)
	{
		FObjRef* Ref = static_cast<FObjRef*>(luaL_checkudata(L, 1, ObjMT));
		Ref->~FObjRef();
		return 0;
	}

	int Obj_Eq(lua_State* L)
	{
		FObjRef* A = static_cast<FObjRef*>(luaL_testudata(L, 1, ObjMT));
		FObjRef* B = static_cast<FObjRef*>(luaL_testudata(L, 2, ObjMT));
		lua_pushboolean(L, A && B && A->Obj == B->Obj);
		return 1;
	}

	int Obj_ToString(lua_State* L)
	{
		FObjRef* Ref = static_cast<FObjRef*>(luaL_checkudata(L, 1, ObjMT));
		UObject* Obj = Ref->Obj.Get();
		if (!Obj)
		{
			lua_pushliteral(L, "<geloeschtes Objekt>");
			return 1;
		}
		FString S = DisplayNameOf(Obj);
		if (AActor* A = Cast<AActor>(Obj))
		{
			const FString Nick = GetComputer(L)->GetNickOf(A);
			if (!Nick.IsEmpty()) S += FString::Printf(TEXT(" [%s]"), *Nick);
		}
		PushFString(L, S);
		return 1;
	}

	// ------------------------------------------------------------------ Allgemeine Objekt-Methoden

	int Obj_Id(lua_State* L)    { PushFString(L, CheckObject(L, 1)->GetName()); return 1; }
	int Obj_Class(lua_State* L) { PushFString(L, CheckObject(L, 1)->GetClass()->GetName()); return 1; }
	int Obj_Name(lua_State* L)  { PushFString(L, DisplayNameOf(CheckObject(L, 1))); return 1; }

	int Obj_Pos(lua_State* L)
	{
		AActor* A = CheckAs<AActor>(L, 1, "Objekte in der Welt");
#if SN_WITH_TRAINS
		// Zug: Ort der Lok; Bahnhof: Ort des Bahnhofsgebaeudes
		if (AFGTrain* Train = Cast<AFGTrain>(A)) { if (AFGRailroadVehicle* V = Train->GetFirstVehicle()) A = V; }
		else if (AFGTrainStationIdentifier* St = Cast<AFGTrainStationIdentifier>(A)) { if (AActor* B = St->GetStation()) A = B; }
#endif
		const FVector P = A->GetActorLocation() / 100.0; // Meter
		lua_pushnumber(L, P.X);
		lua_pushnumber(L, P.Y);
		lua_pushnumber(L, P.Z);
		return 3;
	}

	int Obj_Distance(lua_State* L)
	{
		AActor* A = CheckAs<AActor>(L, 1, "Objekte in der Welt");
		AActor* B = lua_isnoneornil(L, 2) ? GetComputer(L) : CheckAs<AActor>(L, 2, "Objekte in der Welt");
		lua_pushnumber(L, FVector::Dist(A->GetActorLocation(), B->GetActorLocation()) / 100.0);
		return 1;
	}

	int Obj_Nick(lua_State* L)
	{
		AActor* A = CheckAs<AActor>(L, 1, "Objekte in der Welt");
		PushFString(L, GetComputer(L)->GetNickOf(A));
		return 1;
	}

	int Obj_SetNick(lua_State* L)
	{
		AActor* A = CheckAs<AActor>(L, 1, "Objekte in der Welt");
		GetComputer(L)->SetNick(A, OptFString(L, 2, FString()));
		return 0;
	}

	// ------------------------------------------------------------------ Inventar

	/** :items([anzeigeNamen]) -> { IronPlate = 1234, ... } ueber alle Inventare */
	int Obj_Items(lua_State* L)
	{
		AActor* A = CheckAs<AActor>(L, 1, "Gebaeude mit Inventar");
		const bool bDisplay = lua_toboolean(L, 2) != 0;
		TMap<UClass*, int32> Totals;
		CollectStacks(A, Totals);
		lua_createtable(L, 0, Totals.Num());
		for (const auto& Pair : Totals)
		{
			PushFString(L, bDisplay ? ItemDisplayName(Pair.Key) : CleanItemName(Pair.Key));
			lua_pushinteger(L, Pair.Value);
			lua_rawset(L, -3);
		}
		return 1;
	}

	/** :count("IronPlate" | "Eisenplatte") -> Anzahl */
	int Obj_Count(lua_State* L)
	{
		AActor* A = CheckAs<AActor>(L, 1, "Gebaeude mit Inventar");
		const FString Query = ToFString(L, 2);
		TMap<UClass*, int32> Totals;
		CollectStacks(A, Totals);
		lua_Integer Sum = 0;
		for (const auto& Pair : Totals)
		{
			if (ItemMatches(Pair.Key, Query)) Sum += Pair.Value;
		}
		lua_pushinteger(L, Sum);
		return 1;
	}

	/** :fill() -> belegte Slots / Slots gesamt (0..1), ueber alle Inventare */
	int Obj_Fill(lua_State* L)
	{
		AActor* A = CheckAs<AActor>(L, 1, "Gebaeude mit Inventar");
		TArray<UFGInventoryComponent*> Inventories;
		A->GetComponents<UFGInventoryComponent>(Inventories);
		int32 Used = 0, Total = 0;
		for (UFGInventoryComponent* Inv : Inventories)
		{
			TArray<FInventoryStack> Stacks;
			Inv->GetInventoryStacks(Stacks);
			Used += Stacks.Num();
			Total += Inv->GetSizeLinear();
		}
		lua_pushnumber(L, Total > 0 ? static_cast<double>(Used) / Total : 0.0);
		return 1;
	}

	// ------------------------------------------------------------------ Maschinen

	int Fac_IsProducing(lua_State* L) { lua_pushboolean(L, CheckAs<AFGBuildableFactory>(L, 1, "Maschinen")->IsProducing()); return 1; }
	int Fac_Productivity(lua_State* L) { lua_pushnumber(L, CheckAs<AFGBuildableFactory>(L, 1, "Maschinen")->GetProductivity()); return 1; }
	int Fac_HasPower(lua_State* L) { lua_pushboolean(L, CheckAs<AFGBuildableFactory>(L, 1, "Maschinen")->HasPower()); return 1; }
	int Fac_IsStandby(lua_State* L) { lua_pushboolean(L, CheckAs<AFGBuildableFactory>(L, 1, "Maschinen")->IsProductionPaused()); return 1; }

	int Fac_SetStandby(lua_State* L)
	{
		AFGBuildableFactory* F = CheckAs<AFGBuildableFactory>(L, 1, "Maschinen");
		F->SetIsProductionPaused(lua_toboolean(L, 2) != 0);
		return 0;
	}

	int Fac_Recipe(lua_State* L)
	{
		AFGBuildableManufacturer* M = CheckAs<AFGBuildableManufacturer>(L, 1, "Fertigungsmaschinen");
		TSubclassOf<UFGRecipe> R = M->GetCurrentRecipe();
		if (!R) { lua_pushnil(L); return 1; }
		PushFString(L, UFGRecipe::GetRecipeName(R).ToString());
		return 1;
	}

#if SN_WITH_POTENTIAL
	int Fac_Potential(lua_State* L) { lua_pushnumber(L, CheckAs<AFGBuildableFactory>(L, 1, "Maschinen")->GetCurrentPotential()); return 1; }

	int Fac_SetPotential(lua_State* L)
	{
		AFGBuildableFactory* F = CheckAs<AFGBuildableFactory>(L, 1, "Maschinen");
		const float P = static_cast<float>(luaL_checknumber(L, 2));
		// 1.0 = 100 %. Grenzen haengen von den eingesetzten Energie-Splittern ab.
		const float Min = F->GetCurrentMinPotential();
		const float Max = F->GetCurrentMaxPotential();
		F->SetPendingPotential(FMath::Clamp(P, Min, Max));
		lua_pushnumber(L, FMath::Clamp(P, Min, Max));
		return 1;
	}

	int Fac_PotentialRange(lua_State* L)
	{
		AFGBuildableFactory* F = CheckAs<AFGBuildableFactory>(L, 1, "Maschinen");
		lua_pushnumber(L, F->GetCurrentMinPotential());
		lua_pushnumber(L, F->GetCurrentMaxPotential());
		return 2;
	}

	int Fac_Boost(lua_State* L) { lua_pushnumber(L, CheckAs<AFGBuildableFactory>(L, 1, "Maschinen")->GetCurrentProductionBoost()); return 1; }

	int Fac_SetBoost(lua_State* L)
	{
		AFGBuildableFactory* F = CheckAs<AFGBuildableFactory>(L, 1, "Maschinen");
		if (!F->CanChangeProductionBoost()) return luaL_error(L, "Diese Maschine kann keine Produktionsverstaerkung (Somersloop)");
		const float B = FMath::Clamp(static_cast<float>(luaL_checknumber(L, 2)), 1.0f, F->GetCurrentMaxProductionBoost());
		F->SetPendingProductionBoost(B);
		lua_pushnumber(L, B);
		return 1;
	}
#endif

	/** :cycleTime() -> Sekunden pro Durchlauf (mit aktueller Uebertaktung) */
	int Fac_CycleTime(lua_State* L) { lua_pushnumber(L, CheckAs<AFGBuildableFactory>(L, 1, "Maschinen")->GetProductionCycleTime()); return 1; }
	/** :progress() -> 0..1 im aktuellen Durchlauf */
	int Fac_Progress(lua_State* L) { lua_pushnumber(L, CheckAs<AFGBuildableFactory>(L, 1, "Maschinen")->GetProductionProgress()); return 1; }
	/** :powerUse() -> MW beim Produzieren (mit Uebertaktung) */
	int Fac_PowerUse(lua_State* L) { lua_pushnumber(L, CheckAs<AFGBuildableFactory>(L, 1, "Maschinen")->GetProducingPowerConsumption()); return 1; }

	/** :recipes() -> Liste aller Rezeptnamen, die diese Maschine kann */
	int Fac_Recipes(lua_State* L)
	{
		AFGBuildableManufacturer* M = CheckAs<AFGBuildableManufacturer>(L, 1, "Fertigungsmaschinen");
		TArray<TSubclassOf<UFGRecipe>> Recipes;
		M->GetAvailableRecipes(Recipes);
		lua_createtable(L, Recipes.Num(), 0);
		for (int32 i = 0; i < Recipes.Num(); ++i)
		{
			PushFString(L, UFGRecipe::GetRecipeName(Recipes[i]).ToString());
			lua_rawseti(L, -2, i + 1);
		}
		return 1;
	}

	/** :setRecipe("Eisenplatte") – nur wenn die Maschine leer ist (sonst gingen Items verloren) */
	int Fac_SetRecipe(lua_State* L)
	{
		AFGBuildableManufacturer* M = CheckAs<AFGBuildableManufacturer>(L, 1, "Fertigungsmaschinen");
		const FString Wanted = ToFString(L, 2);
		TArray<TSubclassOf<UFGRecipe>> Recipes;
		M->GetAvailableRecipes(Recipes);
		TSubclassOf<UFGRecipe> Found = nullptr;
		for (const TSubclassOf<UFGRecipe>& R : Recipes)
		{
			if (UFGRecipe::GetRecipeName(R).ToString().Equals(Wanted, ESearchCase::IgnoreCase)
				|| R->GetName().Contains(Wanted, ESearchCase::IgnoreCase))
			{
				Found = R;
				break;
			}
		}
		if (!Found) return luaL_error(L, "Rezept nicht verfuegbar: %s", TCHAR_TO_UTF8(*Wanted));
		if ((M->GetInputInventory() && !M->GetInputInventory()->IsEmpty())
			|| (M->GetOutputInventory() && !M->GetOutputInventory()->IsEmpty()))
		{
			return luaL_error(L, "Maschine erst leeren (Ein- und Ausgabe), sonst gehen Items verloren");
		}
		M->SetRecipe(Found);
		return 0;
	}

	// ------------------------------------------------------------------ Strom

#if SN_WITH_POWER_STATS
	UFGPowerCircuit* CheckCircuit(lua_State* L, int Idx)
	{
		AActor* A = CheckAs<AActor>(L, Idx, "Gebaeude mit Strom");
		UFGPowerInfoComponent* Info = A->FindComponentByClass<UFGPowerInfoComponent>();
		UFGPowerCircuit* Circuit = Info ? Info->GetPowerCircuit() : nullptr;
		if (!Circuit) luaL_error(L, "Gebaeude haengt an keinem Stromnetz");
		return Circuit;
	}

	/** :power() -> { produced, consumed, capacity, maxConsumption } in MW fuer das ganze Netz */
	int Pow_Stats(lua_State* L)
	{
		UFGPowerCircuit* Circuit = CheckCircuit(L, 1);
		FPowerCircuitStats Stats;
		Circuit->GetStats(Stats);
		lua_createtable(L, 0, 4);
		lua_pushnumber(L, Stats.PowerProduced);           lua_setfield(L, -2, "produced");
		lua_pushnumber(L, Stats.PowerConsumed);           lua_setfield(L, -2, "consumed");
		lua_pushnumber(L, Stats.PowerProductionCapacity); lua_setfield(L, -2, "capacity");
		lua_pushnumber(L, Stats.MaximumPowerConsumption); lua_setfield(L, -2, "maxConsumption");
		return 1;
	}

	int Pow_FuseBlown(lua_State* L) { lua_pushboolean(L, CheckCircuit(L, 1)->IsFuseTriggered()); return 1; }
	int Pow_ResetFuse(lua_State* L) { CheckCircuit(L, 1)->ResetFuse(); return 0; }
#endif

#if SN_WITH_SWITCH
	int Panel_IsOn(lua_State* L);
	int Sw_IsOn(lua_State* L)
	{
		UObject* O = CheckObject(L, 1);
		if (Cast<AScriptNetPanel>(O) || Cast<AScriptNetModule>(O)) return Panel_IsOn(L);
		lua_pushboolean(L, CheckAs<AFGBuildableCircuitSwitch>(L, 1, "Stromschalter")->IsSwitchOn());
		return 1;
	}
	int Sw_SetOn(lua_State* L)
	{
		CheckAs<AFGBuildableCircuitSwitch>(L, 1, "Stromschalter")->SetSwitchOn(lua_toboolean(L, 2) != 0);
		return 0;
	}
#endif

	// ------------------------------------------------------------------ Splitter

#if SN_WITH_SPLITTER
	FString ItemKeyword(TSubclassOf<UFGItemDescriptor> Item)
	{
		if (!Item) return TEXT("none");
		if (Item->IsChildOf(UFGNoneDescriptor::StaticClass()))         return TEXT("none");
		if (Item->IsChildOf(UFGWildCardDescriptor::StaticClass()))     return TEXT("any");
		if (Item->IsChildOf(UFGOverflowDescriptor::StaticClass()))     return TEXT("overflow");
		if (Item->IsChildOf(UFGAnyUndefinedDescriptor::StaticClass())) return TEXT("undefined");
		return CleanItemName(Item);
	}

	/** :rules() -> { {item="IronPlate", out=0}, ... } */
	int Spl_Rules(lua_State* L)
	{
		AFGBuildableSplitterSmart* S = CheckAs<AFGBuildableSplitterSmart>(L, 1, "Smart-/Programmierbare Splitter");
		const int32 Num = S->GetNumSortRules();
		lua_createtable(L, Num, 0);
		for (int32 i = 0; i < Num; ++i)
		{
			const FSplitterSortRule Rule = S->GetSortRuleAt(i);
			lua_createtable(L, 0, 2);
			PushFString(L, ItemKeyword(Rule.ItemClass)); lua_setfield(L, -2, "item");
			lua_pushinteger(L, Rule.OutputIndex);        lua_setfield(L, -2, "out");
			lua_rawseti(L, -2, i + 1);
		}
		return 1;
	}

	/** :setRules({ {item="IronPlate", out=0}, {item="overflow", out=1} }) */
	int Spl_SetRules(lua_State* L)
	{
		AFGBuildableSplitterSmart* S = CheckAs<AFGBuildableSplitterSmart>(L, 1, "Smart-/Programmierbare Splitter");
		luaL_checktype(L, 2, LUA_TTABLE);

		TArray<FSplitterSortRule> NewRules;
		const lua_Integer Len = luaL_len(L, 2);
		for (lua_Integer i = 1; i <= Len; ++i)
		{
			lua_rawgeti(L, 2, i);
			luaL_checktype(L, -1, LUA_TTABLE);
			lua_getfield(L, -1, "item");
			const FString ItemName = ToFString(L, -1);
			lua_pop(L, 1);
			lua_getfield(L, -1, "out");
			const lua_Integer Out = luaL_checkinteger(L, -1);
			lua_pop(L, 2);

			TSubclassOf<UFGItemDescriptor> Item = FindItemClass(ItemName);
			if (!Item) return luaL_error(L, "Unbekanntes Item: %s", TCHAR_TO_UTF8(*ItemName));
			if (Out < 0 || Out > 2) return luaL_error(L, "Ausgang muss 0, 1 oder 2 sein");

			FSplitterSortRule Rule;
			Rule.ItemClass = Item;
			Rule.OutputIndex = static_cast<int32>(Out);
			NewRules.Add(Rule);
		}

		while (S->GetNumSortRules() > 0)
		{
			S->RemoveSortRuleAt(0);
		}
		for (const FSplitterSortRule& Rule : NewRules)
		{
			S->AddSortRule(Rule);
		}
		return 0;
	}

	// ---- ScriptNet-Weiche: Ausgaenge mit Namen, Warennamen auf Deutsch, Zaehler ----

	/** "links" / "mitte" / "rechts" (oder 0..2) -> Ausgangsnummer des Splitters (0 Mitte, 1 rechts, 2 links) */
	int32 SplitterOutput(lua_State* L, int Idx)
	{
		if (lua_isnumber(L, Idx))
		{
			const lua_Integer N = lua_tointeger(L, Idx);
			if (N < 0 || N > 2) luaL_error(L, "Ausgang muss 0, 1 oder 2 sein");
			return static_cast<int32>(N);
		}
		const FString W = ToFString(L, Idx).ToLower();
		if (W == TEXT("mitte") || W == TEXT("geradeaus") || W == TEXT("center") || W == TEXT("middle")) return 0;
		if (W == TEXT("rechts") || W == TEXT("right")) return 1;
		if (W == TEXT("links") || W == TEXT("left")) return 2;
		luaL_error(L, "Unbekannter Ausgang '%s' (erlaubt: links, mitte, rechts)", TCHAR_TO_UTF8(*W));
		return 0;
	}

	/** Warenname oder Schluesselwort -> Item-Klasse */
	TSubclassOf<UFGItemDescriptor> SplitterItem(lua_State* L, const FString& Word)
	{
		const FString W = Word.ToLower();
		if (W == TEXT("alles") || W == TEXT("any")) return UFGWildCardDescriptor::StaticClass();
		if (W == TEXT("nichts") || W == TEXT("none")) return UFGNoneDescriptor::StaticClass();
		if (W == TEXT("rest") || W == TEXT("undefined")) return UFGAnyUndefinedDescriptor::StaticClass();
		if (W == TEXT("ueberlauf") || W == TEXT("\u00FCberlauf") || W == TEXT("overflow")) return UFGOverflowDescriptor::StaticClass();
		TSubclassOf<UFGItemDescriptor> Item = FindItemClass(Word);
		if (!Item) luaL_error(L, "Unbekannte Ware: %s", TCHAR_TO_UTF8(*Word));
		return Item;
	}

	FString SplitterItemName(TSubclassOf<UFGItemDescriptor> Item)
	{
		if (!Item || Item->IsChildOf(UFGNoneDescriptor::StaticClass())) return TEXT("nichts");
		if (Item->IsChildOf(UFGWildCardDescriptor::StaticClass())) return TEXT("alles");
		if (Item->IsChildOf(UFGOverflowDescriptor::StaticClass())) return TEXT("ueberlauf");
		if (Item->IsChildOf(UFGAnyUndefinedDescriptor::StaticClass())) return TEXT("rest");
		const FString N = ItemDisplayName(Item);
		return N.IsEmpty() ? CleanItemName(Item) : N;
	}

	/** weiche:setOutput("links", "Eisenplatte")  |  weiche:setOutput("mitte", {"Schraube", "Kabel"})  |  weiche:setOutput("rechts", "rest") */
	int Spl_SetOutput(lua_State* L)
	{
		AScriptNetSplitter* S = CheckAs<AScriptNetSplitter>(L, 1, "ScriptNet Splitter");
		const int32 Out = SplitterOutput(L, 2);
		TArray<TSubclassOf<UFGItemDescriptor>> Items;
		if (lua_istable(L, 3))
		{
			const lua_Integer Len = luaL_len(L, 3);
			for (lua_Integer i = 1; i <= Len; ++i)
			{
				lua_rawgeti(L, 3, i);
				Items.Add(SplitterItem(L, ToFString(L, -1)));
				lua_pop(L, 1);
			}
		}
		else if (!lua_isnoneornil(L, 3))
		{
			Items.Add(SplitterItem(L, ToFString(L, 3)));
		}
		if (Items.Num() == 0) Items.Add(UFGNoneDescriptor::StaticClass());
		S->SetOutputItems(Out, Items);
		return 0;
	}

	/** weiche:outputs() -> { links = {"Eisenplatte"}, mitte = {...}, rechts = {...} } */
	int Spl_Outputs(lua_State* L)
	{
		AScriptNetSplitter* S = CheckAs<AScriptNetSplitter>(L, 1, "ScriptNet Splitter");
		static const TCHAR* Names[3] = { TEXT("mitte"), TEXT("rechts"), TEXT("links") };
		lua_createtable(L, 0, 3);
		for (int32 o = 0; o < 3; ++o)
		{
			TArray<TSubclassOf<UFGItemDescriptor>> Items;
			S->GetOutputItems(o, Items);
			lua_createtable(L, Items.Num(), 0);
			for (int32 i = 0; i < Items.Num(); ++i) { PushFString(L, SplitterItemName(Items[i])); lua_rawseti(L, -2, i + 1); }
			lua_setfield(L, -2, TCHAR_TO_UTF8(Names[o]));
		}
		return 1;
	}

	/** weiche:passed("Eisenplatte") -> Stueck  |  weiche:passed() -> { Eisenplatte = 120, ... } */
	int Spl_Passed(lua_State* L)
	{
		AScriptNetSplitter* S = CheckAs<AScriptNetSplitter>(L, 1, "ScriptNet Splitter");
		if (!lua_isnoneornil(L, 2))
		{
			lua_pushinteger(L, S->GetPassed(SplitterItem(L, ToFString(L, 2))));
			return 1;
		}
		TMap<TSubclassOf<UFGItemDescriptor>, int32> All;
		S->GetPassedAll(All);
		lua_createtable(L, 0, All.Num());
		for (const TPair<TSubclassOf<UFGItemDescriptor>, int32>& P : All)
		{
			lua_pushinteger(L, P.Value);
			lua_setfield(L, -2, TCHAR_TO_UTF8(*SplitterItemName(P.Key)));
		}
		return 1;
	}

	int Spl_ResetPassed(lua_State* L)
	{
		CheckAs<AScriptNetSplitter>(L, 1, "ScriptNet Splitter")->ResetPassed();
		return 0;
	}
#endif

	// ------------------------------------------------------------------ Sammler, Router, Lautsprecher

	int32 SideIndex(lua_State* L, int Idx)
	{
		const FString W = ToFString(L, Idx).ToLower();
		if (W == TEXT("mitte") || W == TEXT("geradeaus") || W == TEXT("center") || W == TEXT("middle")) return 0;
		if (W == TEXT("rechts") || W == TEXT("right")) return 1;
		if (W == TEXT("links") || W == TEXT("left")) return 2;
		luaL_error(L, "Unbekannte Seite '%s' (erlaubt: links, mitte, rechts)", TCHAR_TO_UTF8(*W));
		return 0;
	}

	/** sammler:setPriority("links", 1) – 1 = zuerst, groessere Zahl = spaeter */
	int Mrg_SetPriority(lua_State* L)
	{
		AScriptNetMerger* M = CheckAs<AScriptNetMerger>(L, 1, "ScriptNet Merger");
		const int32 Idx = M->FindInputIndex(SideIndex(L, 2));
		if (Idx == INDEX_NONE) return luaL_error(L, "Diesen Eingang gibt es am Merger nicht");
		const lua_Integer P = luaL_checkinteger(L, 3);
		if (P < 1 || P > 3) return luaL_error(L, "Prioritaet muss 1, 2 oder 3 sein");
		M->SetPriorityByInputIndex(Idx, static_cast<int32>(P));
		return 0;
	}

	/** sammler:priorities() -> { links = 1, mitte = 2, rechts = 2 } */
	int Mrg_Priorities(lua_State* L)
	{
		AScriptNetMerger* M = CheckAs<AScriptNetMerger>(L, 1, "ScriptNet Merger");
		static const char* Names[3] = { "mitte", "rechts", "links" };
		lua_createtable(L, 0, 3);
		for (int32 s = 0; s < 3; ++s)
		{
			const int32 Idx = M->FindInputIndex(s);
			if (Idx == INDEX_NONE) continue;
			lua_pushinteger(L, M->GetPriorityByInputIndex(Idx));
			lua_setfield(L, -2, Names[s]);
		}
		return 1;
	}

	/** router:setChannels({"alarm", "lager"})  |  router:setChannels() = alle durchlassen */
	int Rt_SetChannels(lua_State* L)
	{
		AScriptNetRouter* R = CheckAs<AScriptNetRouter>(L, 1, "Router");
		TArray<FString> Ch;
		if (lua_istable(L, 2))
		{
			const lua_Integer Len = luaL_len(L, 2);
			for (lua_Integer i = 1; i <= Len && i <= 32; ++i)
			{
				lua_rawgeti(L, 2, i);
				Ch.Add(ToFString(L, -1));
				lua_pop(L, 1);
			}
		}
		else if (!lua_isnoneornil(L, 2)) Ch.Add(ToFString(L, 2));
		R->SetChannels(Ch);
		return 0;
	}

	int Rt_Channels(lua_State* L)
	{
		AScriptNetRouter* R = CheckAs<AScriptNetRouter>(L, 1, "Router");
		const TArray<FString>& Ch = R->GetChannels();
		lua_createtable(L, Ch.Num(), 0);
		for (int32 i = 0; i < Ch.Num(); ++i) { PushFString(L, Ch[i]); lua_rawseti(L, -2, i + 1); }
		return 1;
	}

	/** lautsprecher:beep([hz], [sekunden], [lautstaerke 0..1]) */
	int Spk_Beep(lua_State* L)
	{
		AScriptNetSpeaker* S = CheckAs<AScriptNetSpeaker>(L, 1, "Lautsprecher");
		S->Beep((float)luaL_optnumber(L, 2, 880.0), (float)luaL_optnumber(L, 3, 0.3), (float)luaL_optnumber(L, 4, 0.8));
		return 0;
	}

	/** lautsprecher:alarm(true|false) – Daueralarm (zwei Toene im Wechsel) */
	int Spk_Alarm(lua_State* L)
	{
		CheckAs<AScriptNetSpeaker>(L, 1, "Lautsprecher")->SetAlarm(lua_toboolean(L, 2) != 0);
		return 0;
	}

	// ------------------------------------------------------------------ weitere Spiel-Gebaeude

	/** pumpe:flow() -> Durchfluss in m3/min, Grenze in m3/min, Foerderhoehe in m */
	int Pump_Flow(lua_State* L)
	{
		AFGBuildablePipelinePump* P = CheckAs<AFGBuildablePipelinePump>(L, 1, "Pumpen und Ventile");
		lua_pushnumber(L, P->GetIndicatorFlow() * 60.0);
		lua_pushnumber(L, P->GetFlowLimit() * 60.0);
		lua_pushnumber(L, P->GetIndicatorHeadLift());
		return 3;
	}

	/** pumpe:setFlowLimit(m3_pro_minute)  |  pumpe:setFlowLimit() = ganz offen */
	int Pump_SetFlowLimit(lua_State* L)
	{
		AFGBuildablePipelinePump* P = CheckAs<AFGBuildablePipelinePump>(L, 1, "Pumpen und Ventile");
		if (lua_isnoneornil(L, 2)) P->SetUserFlowLimit(-1.f);
		else P->SetUserFlowLimit(FMath::Max(0.f, (float)luaL_checknumber(L, 2) / 60.f));
		return 0;
	}

	/** speicher:battery() -> { stored (MWh), capacity (MWh), fill (0..1), input (MW), output (MW), status } */
	int Bat_Info(lua_State* L)
	{
		AFGBuildablePowerStorage* B = CheckAs<AFGBuildablePowerStorage>(L, 1, "Stromspeicher");
		static const char* Status[] = { "leerlauf", "leer", "voll", "laedt", "entlaedt" };
		const int32 St = static_cast<int32>(B->GetBatteryStatus());
		lua_createtable(L, 0, 6);
		lua_pushnumber(L, B->GetPowerStore());         lua_setfield(L, -2, "stored");
		lua_pushnumber(L, B->GetPowerStoreCapacity()); lua_setfield(L, -2, "capacity");
		lua_pushnumber(L, B->GetPowerStoreCapacity() > 0.f ? B->GetPowerStore() / B->GetPowerStoreCapacity() : 0.0); lua_setfield(L, -2, "fill");
		lua_pushnumber(L, B->GetPowerInput());         lua_setfield(L, -2, "input");
		lua_pushnumber(L, B->GetPowerOutput());        lua_setfield(L, -2, "output");
		lua_pushstring(L, St >= 0 && St < 5 ? Status[St] : "?"); lua_setfield(L, -2, "status");
		return 1;
	}

#if SN_WITH_TRAINS
	/** zugsignal:aspect() -> Text (z.B. "Clear", "Stop"), dazu true wenn die Strecke frei ist */
	int Rs_Aspect(lua_State* L)
	{
		AFGBuildableRailroadSignal* S = CheckAs<AFGBuildableRailroadSignal>(L, 1, "Zugsignale");
		FString Name = StaticEnum<ERailroadSignalAspect>()->GetNameStringByValue(static_cast<int64>(S->GetAspect()));
		Name.RemoveFromStart(TEXT("RSA_"));
		PushFString(L, Name);
		lua_pushboolean(L, Name.Equals(TEXT("Clear"), ESearchCase::IgnoreCase));
		return 2;
	}

	/** weiche:switchPosition() -> Stellung (ab 0), Anzahl Stellungen */
	int Rsw_Position(lua_State* L)
	{
		AFGBuildableRailroadSwitchControl* S = CheckAs<AFGBuildableRailroadSwitchControl>(L, 1, "Gleisweichen");
		lua_pushinteger(L, S->GetSwitchPosition());
		lua_pushinteger(L, S->GetNumSwitchPositions());
		return 2;
	}

	/** weiche:setSwitchPosition(nr)  |  ohne Zahl: weiterschalten */
	int Rsw_SetPosition(lua_State* L)
	{
		AFGBuildableRailroadSwitchControl* S = CheckAs<AFGBuildableRailroadSwitchControl>(L, 1, "Gleisweichen");
		if (lua_isnoneornil(L, 2)) { S->ToggleSwitchPosition(); return 0; }
		const lua_Integer N = luaL_checkinteger(L, 2);
		if (N < 0 || N >= S->GetNumSwitchPositions()) return luaL_error(L, "Diese Stellung gibt es nicht");
		S->SetSwitchPosition(static_cast<int32>(N));
		return 0;
	}
#endif

	/** net.sink() -> { points, coupons, toNext, progress } (AWESOME Sink, ganze Welt) */
	int Net_Sink(lua_State* L)
	{
		AFGResourceSinkSubsystem* Sub = AFGResourceSinkSubsystem::Get(GetComputer(L)->GetWorld());
		if (!Sub) { lua_pushnil(L); return 1; }
		lua_createtable(L, 0, 4);
		lua_pushnumber(L, static_cast<double>(Sub->GetNumTotalPoints(EResourceSinkTrack::RST_Default)));       lua_setfield(L, -2, "points");
		lua_pushinteger(L, Sub->GetNumCoupons());                                                               lua_setfield(L, -2, "coupons");
		lua_pushnumber(L, static_cast<double>(Sub->GetNumPointsToNextCoupon(EResourceSinkTrack::RST_Default))); lua_setfield(L, -2, "toNext");
		lua_pushnumber(L, Sub->GetProgressionTowardsNextCoupon(EResourceSinkTrack::RST_Default));               lua_setfield(L, -2, "progress");
		return 1;
	}

	/** net.depot("Eisenplatte") -> Stueck im Dimensionsdepot  |  net.depot() -> { Eisenplatte = 500, ... } */
	int Net_Depot(lua_State* L)
	{
		AFGCentralStorageSubsystem* Sub = AFGCentralStorageSubsystem::Get(GetComputer(L)->GetWorld());
		if (!Sub) { lua_pushnil(L); return 1; }
		if (!lua_isnoneornil(L, 1))
		{
			const FString Name = ToFString(L, 1);
			TSubclassOf<UFGItemDescriptor> Item = FindItemClass(Name);
			if (!Item) return luaL_error(L, "Unbekannte Ware: %s", TCHAR_TO_UTF8(*Name));
			lua_pushinteger(L, Sub->GetNumItemsFromCentralStorage(Item));
			return 1;
		}
		TArray<FItemAmount> All;
		Sub->GetAllItemsFromCentralStorage(All);
		lua_createtable(L, 0, All.Num());
		for (const FItemAmount& A : All)
		{
			if (!A.ItemClass) continue;
			lua_pushinteger(L, A.Amount);
			lua_setfield(L, -2, TCHAR_TO_UTF8(*ItemDisplayName(A.ItemClass)));
		}
		return 1;
	}

	// ------------------------------------------------------------------ Zuege

#if SN_WITH_TRAINS
	int Tr_SelfDriving(lua_State* L) { lua_pushboolean(L, CheckAs<AFGTrain>(L, 1, "Zuege")->IsSelfDrivingEnabled()); return 1; }
	int Tr_SetSelfDriving(lua_State* L)
	{
		CheckAs<AFGTrain>(L, 1, "Zuege")->SetSelfDrivingEnabled(lua_toboolean(L, 2) != 0);
		return 0;
	}

	/** :stops() -> { "Bahnhof A", "Bahnhof B", ... } */
	int Tr_Stops(lua_State* L)
	{
		AFGTrain* T = CheckAs<AFGTrain>(L, 1, "Zuege");
		AFGRailroadTimeTable* TT = T->GetTimeTable();
		lua_newtable(L);
		if (!TT) return 1;
		TArray<FTimeTableStop> Stops;
		TT->GetStops(Stops);
		for (int32 i = 0; i < Stops.Num(); ++i)
		{
			PushFString(L, Stops[i].Station ? Stops[i].Station->GetStationName().ToString() : FString());
			lua_rawseti(L, -2, i + 1);
		}
		return 1;
	}

	/** :setStops({ "Bahnhof A", "Bahnhof B" }) – Standard-Andockregeln */
	int Tr_SetStops(lua_State* L)
	{
		AFGTrain* T = CheckAs<AFGTrain>(L, 1, "Zuege");
		luaL_checktype(L, 2, LUA_TTABLE);
		UWorld* World = T->GetWorld();

		TArray<FTimeTableStop> Stops;
		const lua_Integer Len = luaL_len(L, 2);
		for (lua_Integer i = 1; i <= Len; ++i)
		{
			lua_rawgeti(L, 2, i);
			const FString Name = ToFString(L, -1);
			lua_pop(L, 1);
			AFGTrainStationIdentifier* Station = FindStationByName(World, Name);
			if (!Station) return luaL_error(L, "Bahnhof nicht gefunden: %s", TCHAR_TO_UTF8(*Name));
			FTimeTableStop Stop;
			Stop.Station = Station;
			Stops.Add(Stop);
		}

		AFGRailroadTimeTable* TT = T->GetTimeTable();
		if (!TT) TT = T->NewTimeTable();
		if (!TT) return luaL_error(L, "Fahrplan konnte nicht erstellt werden");
		lua_pushboolean(L, TT->SetStops(Stops));
		return 1;
	}

	int Tr_CurrentStop(lua_State* L)
	{
		AFGRailroadTimeTable* TT = CheckAs<AFGTrain>(L, 1, "Zuege")->GetTimeTable();
		lua_pushinteger(L, TT ? TT->GetCurrentStop() + 1 : 0); // 1-basiert wie in Lua
		return 1;
	}

	int Tr_SetCurrentStop(lua_State* L)
	{
		AFGRailroadTimeTable* TT = CheckAs<AFGTrain>(L, 1, "Zuege")->GetTimeTable();
		if (!TT) return luaL_error(L, "Zug hat keinen Fahrplan");
		TT->SetCurrentStop(static_cast<int32>(luaL_checkinteger(L, 2)) - 1);
		return 0;
	}
#endif

#if SN_WITH_CARGO
	int Cargo_IsLoad(lua_State* L) { lua_pushboolean(L, CheckAs<AFGBuildableTrainPlatformCargo>(L, 1, "Frachtplattformen")->GetIsInLoadMode()); return 1; }
	int Cargo_SetLoad(lua_State* L)
	{
		CheckAs<AFGBuildableTrainPlatformCargo>(L, 1, "Frachtplattformen")->SetIsInLoadMode(lua_toboolean(L, 2) != 0);
		return 0;
	}
#endif


	// ------------------------------------------------------------------ Temperatur / Statistik (simuliert)

	float SimulatedHeat(AFGBuildableFactory* F) { return ScriptNetStats::Heat(F); }

	/** :heat() -> simulierte Temperatur in Grad C (ab 90 = ueberhitzt) */
	int Fac_Heat(lua_State* L)
	{
		lua_pushnumber(L, SimulatedHeat(CheckAs<AFGBuildableFactory>(L, 1, "Maschinen")));
		return 1;
	}

	/** :stats() -> { producing, productivity, potential, boost, power, cycleTime, heat, overheated } */
	int Fac_Stats(lua_State* L)
	{
		AFGBuildableFactory* F = CheckAs<AFGBuildableFactory>(L, 1, "Maschinen");
		const float Heat = SimulatedHeat(F);
		lua_createtable(L, 0, 8);
		lua_pushboolean(L, F->IsProducing());                     lua_setfield(L, -2, "producing");
		lua_pushnumber(L, F->GetProductivity());                  lua_setfield(L, -2, "productivity");
		lua_pushnumber(L, F->GetCurrentPotential());              lua_setfield(L, -2, "potential");
		lua_pushnumber(L, F->GetCurrentProductionBoost());        lua_setfield(L, -2, "boost");
		lua_pushnumber(L, F->GetProducingPowerConsumption());     lua_setfield(L, -2, "power");
		lua_pushnumber(L, F->GetProductionCycleTime());           lua_setfield(L, -2, "cycleTime");
		lua_pushnumber(L, Heat);                                  lua_setfield(L, -2, "heat");
		lua_pushboolean(L, Heat >= 90.f);                         lua_setfield(L, -2, "overheated");
		return 1;
	}

	void PushLines(lua_State* L, const TArray<FScriptNetItemLine>& Lines)
	{
		lua_createtable(L, Lines.Num(), 0);
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			const FScriptNetItemLine& X = Lines[i];
			lua_createtable(L, 0, 5);
			PushFString(L, X.Name);        lua_setfield(L, -2, "name");
			lua_pushnumber(L, X.Count);    lua_setfield(L, -2, "count");
			lua_pushnumber(L, X.Max);      lua_setfield(L, -2, "max");
			lua_pushnumber(L, X.PerCycle); lua_setfield(L, -2, "perCycle");
			lua_pushboolean(L, X.bFluid);  lua_setfield(L, -2, "fluid");
			lua_rawseti(L, -2, i + 1);
		}
	}

	/** Adapter, der an dieses Gebaeude gekoppelt ist (fuer die Stueckzahl) */
	AScriptNetAdapter* AdapterOf(lua_State* L, AActor* Target)
	{
		TArray<AScriptNetAdapter*> Adapters;
		GetComputer(L)->GetNetwork().GetDevices(Adapters);
		for (AScriptNetAdapter* A : Adapters)
		{
			if (A->GetTarget() == Target) return A;
		}
		return nullptr;
	}

	/** :info() -> Tabelle mit allen Produktions- und Lagerdaten */
	int Obj_Info(lua_State* L)
	{
		AActor* A = CheckAs<AActor>(L, 1, "Gebaeude");
		if (AScriptNetAdapter* Ad = Cast<AScriptNetAdapter>(A)) A = Ad->GetTarget();
		AScriptNetAdapter* Ad = AdapterOf(L, A);
		FScriptNetInfo I;
		ScriptNetStats::GetInfo(A, I, Ad ? Ad->GetProduced() : 0.f);
		lua_createtable(L, 0, 24);
		PushFString(L, I.Name);          lua_setfield(L, -2, "name");
		PushFString(L, I.Kind);          lua_setfield(L, -2, "kind");
		PushFString(L, I.Status);        lua_setfield(L, -2, "status");
		lua_pushboolean(L, I.bProducing); lua_setfield(L, -2, "producing");
		lua_pushboolean(L, I.bPaused);   lua_setfield(L, -2, "paused");
		lua_pushboolean(L, I.bPower);    lua_setfield(L, -2, "power");
		lua_pushnumber(L, I.Productivity); lua_setfield(L, -2, "productivity");
		lua_pushnumber(L, I.Potential);  lua_setfield(L, -2, "potential");
		lua_pushnumber(L, I.Heat);       lua_setfield(L, -2, "heat");
		lua_pushnumber(L, I.PowerMW);    lua_setfield(L, -2, "mw");
		PushFString(L, I.Product);       lua_setfield(L, -2, "product");
		lua_pushnumber(L, I.TargetPerMin); lua_setfield(L, -2, "target");
		lua_pushnumber(L, I.ActualPerMin); lua_setfield(L, -2, "rate");
		lua_pushnumber(L, I.Produced);   lua_setfield(L, -2, "produced");
		lua_pushnumber(L, I.InFill);     lua_setfield(L, -2, "inFill");
		lua_pushnumber(L, I.OutFill);    lua_setfield(L, -2, "outFill");
		lua_pushnumber(L, I.StockTotal); lua_setfield(L, -2, "stock");
		lua_pushnumber(L, I.StockMax);   lua_setfield(L, -2, "stockMax");
		lua_pushnumber(L, I.Fill);       lua_setfield(L, -2, "fill");
		lua_pushnumber(L, I.NetPerMin);  lua_setfield(L, -2, "net");
		PushLines(L, I.Inputs);          lua_setfield(L, -2, "inputs");
		PushLines(L, I.Outputs);         lua_setfield(L, -2, "outputs");
		PushLines(L, I.Stock);           lua_setfield(L, -2, "items");
		lua_createtable(L, I.Missing.Num(), 0);
		for (int32 i = 0; i < I.Missing.Num(); ++i) { PushFString(L, I.Missing[i]); lua_rawseti(L, -2, i + 1); }
		lua_setfield(L, -2, "missing");
		return 1;
	}

	/** :resetProduced() -> Zaehler "gesamt produziert" auf 0 */
	int Obj_ResetProduced(lua_State* L)
	{
		AActor* A = CheckAs<AActor>(L, 1, "Gebaeude");
		AScriptNetAdapter* Ad = Cast<AScriptNetAdapter>(A);
		if (!Ad) Ad = AdapterOf(L, A);
		if (!Ad) return luaL_error(L, "Kein Netzwerk-Adapter an diesem Gebaeude");
		Ad->ResetProduced();
		return 0;
	}

	// ------------------------------------------------------------------ Steckplatz-Gebaeude (Rack / Schaltpult)

	FLinearColor ParseColor(lua_State* L, int Idx)
	{
		if (lua_istable(L, Idx))
		{
			lua_rawgeti(L, Idx, 1); const float R = (float)luaL_optnumber(L, -1, 0); lua_pop(L, 1);
			lua_rawgeti(L, Idx, 2); const float G = (float)luaL_optnumber(L, -1, 0); lua_pop(L, 1);
			lua_rawgeti(L, Idx, 3); const float B = (float)luaL_optnumber(L, -1, 0); lua_pop(L, 1);
			return FLinearColor(R, G, B);
		}
		const FString Name = ToFString(L, Idx).ToLower();
		if (Name.StartsWith(TEXT("#")) && Name.Len() == 7)
		{
			return FLinearColor(FColor::FromHex(Name));
		}
		if (Name == TEXT("gruen") || Name == TEXT("green"))  return FLinearColor(0.1f, 1.f, 0.2f);
		if (Name == TEXT("gelb")  || Name == TEXT("yellow")) return FLinearColor(1.f, 0.8f, 0.05f);
		if (Name == TEXT("orange"))                          return FLinearColor(1.f, 0.45f, 0.02f);
		if (Name == TEXT("rot")   || Name == TEXT("red"))    return FLinearColor(1.f, 0.08f, 0.05f);
		if (Name == TEXT("blau")  || Name == TEXT("blue"))   return FLinearColor(0.1f, 0.4f, 1.f);
		if (Name == TEXT("weiss") || Name == TEXT("white"))  return FLinearColor(1.f, 1.f, 1.f);
		if (Name == TEXT("aus")   || Name == TEXT("off"))    return FLinearColor(0.f, 0.f, 0.f);
		if (Name == TEXT("grau")  || Name == TEXT("grey") || Name == TEXT("gray")) return FLinearColor(0.45f, 0.48f, 0.5f);
		if (Name == TEXT("cyan")  || Name == TEXT("tuerkis")) return FLinearColor(0.1f, 0.9f, 1.f);
		luaL_error(L, "Unbekannte Farbe: %s (gruen, gelb, orange, rot, blau, weiss, aus, #rrggbb oder {r,g,b})", TCHAR_TO_UTF8(*Name));
		return FLinearColor::White;
	}

	/** Schaltpult holen + Grafikkarten-Limit pruefen; Slot (1-basiert) -> 0-basiert */
	AScriptNetPanel* CheckPanel(lua_State* L, int& OutSlot, bool bNeedSlot = true)
	{
		AScriptNetPanel* P = CheckAs<AScriptNetPanel>(L, 1, "Schaltpulte");
		FString Err;
		if (!GetComputer(L)->UsePanel(P, Err))
		{
			luaL_error(L, "%s", TCHAR_TO_UTF8(*Err));
		}
		OutSlot = -1;
		if (bNeedSlot)
		{
			OutSlot = (int)luaL_checkinteger(L, 2) - 1;
			if (OutSlot < 0 || OutSlot >= P->GetNumSlots())
			{
				luaL_error(L, "Platz muss zwischen 1 und %d liegen", P->GetNumSlots());
			}
		}
		return P;
	}

	/** Freies Pult-Bauteil? Dann Grafikkarten-Limit ueber sein Pult pruefen */
	AScriptNetModule* AsModule(lua_State* L)
	{
		AScriptNetModule* M = Cast<AScriptNetModule>(CheckObject(L, 1));
		if (!M) return nullptr;
		AScriptNetConsole* C = M->GetConsole();
		FString Err;
		if (C && !GetComputer(L)->UsePanel(C, Err))
		{
			luaL_error(L, "%s", TCHAR_TO_UTF8(*Err));
		}
		return M;
	}

	/** :modules() -> Rack/altes Pult: { [1]="button", ... }; Pult-Segment: Liste der Bauteile (ganzes Pult) */
	int Slot_Modules(lua_State* L)
	{
		if (AScriptNetConsole* C = Cast<AScriptNetConsole>(CheckObject(L, 1)))
		{
			TArray<AScriptNetModule*> Mods;
			C->GetChainModules(Mods);
			lua_createtable(L, Mods.Num(), 0);
			for (int32 i = 0; i < Mods.Num(); ++i) { PushObject(L, Mods[i]); lua_rawseti(L, -2, i + 1); }
			return 1;
		}
		AScriptNetSlotBuilding* B = CheckAs<AScriptNetSlotBuilding>(L, 1, "Rack und Schaltpult");
		lua_newtable(L);
		for (int32 i = 0; i < B->GetNumSlots(); ++i)
		{
			const int32 T = B->GetSlotType(i);
			if (T >= 0)
			{
				PushFString(L, B->GetTypeKey(T));
				lua_rawseti(L, -2, i + 1);
			}
		}
		return 1;
	}

	/** :type(platz) -> "button" | "switch" | "knob" | "screen" | "lamp" | nil */
	int Panel_Type(lua_State* L)
	{
		if (AScriptNetModule* M = AsModule(L)) { PushFString(L, M->GetTypeKey()); return 1; }
		int Slot; AScriptNetPanel* P = CheckPanel(L, Slot);
		const int32 T = P->GetSlotType(Slot);
		if (T < 0) { lua_pushnil(L); return 1; }
		PushFString(L, P->GetTypeKey(T));
		return 1;
	}

	/** :pressed(platz) -> Anzahl Druecke seit dem letzten Aufruf */
	int Panel_Pressed(lua_State* L)
	{
		if (AScriptNetModule* M = AsModule(L)) { lua_pushinteger(L, M->ConsumePresses()); return 1; }
		int Slot; AScriptNetPanel* P = CheckPanel(L, Slot);
		lua_pushinteger(L, P->ConsumePresses(Slot));
		return 1;
	}

	int Panel_IsOn(lua_State* L)
	{
		if (AScriptNetModule* M = AsModule(L)) { lua_pushboolean(L, M->GetValue() > 0.5f); return 1; }
		int Slot; AScriptNetPanel* P = CheckPanel(L, Slot);
		lua_pushboolean(L, P->GetSlotValue(Slot) > 0.5f);
		return 1;
	}

	/** :value(platz [, min, max]) -> Reglerwert (Standard 0..1) */
	int Panel_Value(lua_State* L)
	{
		if (AScriptNetModule* M = AsModule(L))
		{
			const double Min = luaL_optnumber(L, 2, 0.0);
			const double Max = luaL_optnumber(L, 3, 1.0);
			lua_pushnumber(L, Min + (Max - Min) * M->GetValue());
			return 1;
		}
		int Slot; AScriptNetPanel* P = CheckPanel(L, Slot);
		const double Min = luaL_optnumber(L, 3, 0.0);
		const double Max = luaL_optnumber(L, 4, 1.0);
		lua_pushnumber(L, Min + (Max - Min) * P->GetSlotValue(Slot));
		return 1;
	}

	int Panel_SetValue(lua_State* L)
	{
		if (AScriptNetModule* M = AsModule(L))
		{
			M->SetValue(lua_isboolean(L, 2) ? (lua_toboolean(L, 2) ? 1.f : 0.f) : (float)luaL_checknumber(L, 2));
			return 0;
		}
		int Slot; AScriptNetPanel* P = CheckPanel(L, Slot);
		float V = lua_isboolean(L, 3) ? (lua_toboolean(L, 3) ? 1.f : 0.f) : (float)luaL_checknumber(L, 3);
		P->SetSlotValue(Slot, V);
		return 0;
	}

	/** :setText(platz, text) – Bildschirminhalt oder Beschriftung */
	int Panel_SetText(lua_State* L)
	{
		if (AScriptNetModule* M = AsModule(L))
		{
			size_t Len = 0;
			const char* S = luaL_tolstring(L, 2, &Len);
			FUTF8ToTCHAR Conv(S, (int32)Len);
			M->SetText(FString(Conv.Length(), Conv.Get()));
			lua_pop(L, 1);
			return 0;
		}
		int Slot; AScriptNetPanel* P = CheckPanel(L, Slot);
		size_t Len = 0;
		const char* S = luaL_tolstring(L, 3, &Len);
		FUTF8ToTCHAR Conv(S, (int32)Len);
		P->SetSlotText(Slot, FString(Conv.Length(), Conv.Get()));
		lua_pop(L, 1);
		return 0;
	}

	/** :setColor(platz, farbe) – Bildschirmtextfarbe bzw. Lampenfarbe */
	int Panel_SetColor(lua_State* L)
	{
		// Signalmast: signal:setColor("rot") / signal:setColor({1,0,0})
		if (AScriptNetSignal* Sig = Cast<AScriptNetSignal>(CheckObject(L, 1))) { Sig->SetSignalColor(ParseColor(L, 2)); return 0; }
		if (AScriptNetModule* M = AsModule(L)) { M->SetColor(ParseColor(L, 2)); return 0; }
		int Slot; AScriptNetPanel* P = CheckPanel(L, Slot);
		P->SetSlotColor(Slot, ParseColor(L, 3));
		return 0;
	}

	/** signal:setBlink(true|false) */
	int Signal_SetBlink(lua_State* L)
	{
		AScriptNetSignal* Sig = Cast<AScriptNetSignal>(CheckObject(L, 1));
		if (!Sig) return luaL_error(L, "setBlink gibt es nur am Signalmast");
		Sig->SetBlink(lua_toboolean(L, 2) != 0);
		return 0;
	}

	// ------------------------------------------------------------------ event.* / Nachrichten

	FString LuaText(lua_State* L, int Idx);

	/** event._poll() -> name, absender, wert, zusatz  (oder nichts) */
	int Event_Poll(lua_State* L)
	{
		FScriptNetLuaRuntime* R = FScriptNetLuaRuntime::FromState(L);
		if (!R || R->Events.Num() == 0) return 0;
		const AScriptNetComputer::FEvent E = R->Events[0];
		R->Events.RemoveAt(0, 1, EAllowShrinking::No);
		PushFString(L, E.Name);
		if (UObject* S = E.Sender.Get()) PushObject(L, S); else lua_pushnil(L);
		if (E.bNumber) lua_pushnumber(L, E.Number); else PushFString(L, E.Text);
		if (E.bNumber2) lua_pushnumber(L, E.Number2); else PushFString(L, E.bNumber ? E.Text : E.Extra);
		return 4;
	}

	int Event_Clear(lua_State* L)
	{
		if (FScriptNetLuaRuntime* R = FScriptNetLuaRuntime::FromState(L)) R->Events.Reset();
		return 0;
	}

	/** net.send(wert, [kanal]) -> schickt eine Nachricht an alle anderen Computer im Netzwerk */
	int Net_Send(lua_State* L)
	{
		AScriptNetComputer* C = GetComputer(L);
		const FString Channel = OptFString(L, 2, FString());
		if (lua_type(L, 1) == LUA_TNUMBER)
		{
			ScriptNetNetwork::PostEvent(C, TEXT("nachricht"), C, true, lua_tonumber(L, 1), Channel, FString(), C);
		}
		else
		{
			ScriptNetNetwork::PostEvent(C, TEXT("nachricht"), C, false, 0.0, LuaText(L, 1).Left(4096), Channel, C);
		}

		// Router im eigenen Netzwerk reichen die Nachricht an die Computer auf ihrer anderen Seite weiter
		TArray<AScriptNetRouter*> Routers;
		C->GetNetwork().GetDevices(Routers);
		if (Routers.Num() > 0)
		{
			AScriptNetComputer::FEvent E;
			E.Name = TEXT("nachricht"); E.Sender = C; E.Extra = Channel;
			if (lua_type(L, 1) == LUA_TNUMBER) { E.bNumber = true; E.Number = lua_tonumber(L, 1); E.Text = Channel; E.Extra.Reset(); }
			else { E.Text = LuaText(L, 1).Left(4096); }
			TSet<AScriptNetComputer*> Done;
			for (AScriptNetRouter* R : Routers)
			{
				if (!R || !R->Allows(Channel)) continue;
				TArray<AActor*> Found;
				ScriptNetNetwork::GatherDevices(R, Found);
				for (AActor* A : Found)
				{
					AScriptNetComputer* O = Cast<AScriptNetComputer>(A);
					if (!O || O == C || Done.Contains(O) || C->GetNetwork().Contains(O)) continue;
					Done.Add(O);
					O->PushEvent(E);
				}
			}
		}
		return 0;
	}

	int Comp_Hardware(lua_State* L)
	{
		const FScriptNetHardware Hw = GetComputer(L)->ScanHardware();
		lua_createtable(L, 0, 7);
		lua_pushinteger(L, Hw.CPU); lua_setfield(L, -2, "cpu");
		lua_pushinteger(L, Hw.RAM); lua_setfield(L, -2, "ram");
		lua_pushinteger(L, Hw.GPU); lua_setfield(L, -2, "gpu");
		lua_pushinteger(L, Hw.SSD); lua_setfield(L, -2, "ssd");
		lua_pushinteger(L, Hw.InstructionsPerTick()); lua_setfield(L, -2, "instructions");
		lua_pushinteger(L, Hw.MemoryMB()); lua_setfield(L, -2, "memoryMB");
		lua_pushinteger(L, Hw.MaxPanels()); lua_setfield(L, -2, "panels");
		return 1;
	}

	// ------------------------------------------------------------------ storage.* (SSD)

	int Store_Set(lua_State* L)
	{
		const FString Key = ToFString(L, 1);
		AScriptNetComputer* C = GetComputer(L);
		if (lua_isnoneornil(L, 2)) { C->StorageRemove(Key); return 0; }
		size_t Len = 0;
		const char* S = luaL_tolstring(L, 2, &Len);
		FUTF8ToTCHAR Conv(S, (int32)Len);
		const FString Value(Conv.Length(), Conv.Get());
		lua_pop(L, 1);
		FString Err;
		if (!C->StorageSet(Key, Value, Err)) return luaL_error(L, "%s", TCHAR_TO_UTF8(*Err));
		return 0;
	}

	/** storage.get(key) -> Zahl, wenn es eine ist, sonst Text; nil wenn nicht vorhanden */
	int Store_Get(lua_State* L)
	{
		FString V;
		if (!GetComputer(L)->StorageGet(ToFString(L, 1), V)) { lua_pushnil(L); return 1; }
		if (V.IsNumeric()) { lua_pushnumber(L, FCString::Atod(*V)); return 1; }
		if (V == TEXT("true")) { lua_pushboolean(L, 1); return 1; }
		if (V == TEXT("false")) { lua_pushboolean(L, 0); return 1; }
		PushFString(L, V);
		return 1;
	}

	int Store_Keys(lua_State* L)
	{
		const TArray<FString> Keys = GetComputer(L)->StorageKeys();
		lua_createtable(L, Keys.Num(), 0);
		for (int32 i = 0; i < Keys.Num(); ++i) { PushFString(L, Keys[i]); lua_rawseti(L, -2, i + 1); }
		return 1;
	}

	int Net_Methods(lua_State* L)
	{
		luaL_getmetatable(L, ObjMT);
		lua_getfield(L, -1, "__index");
		return 1;
	}

	// ------------------------------------------------------------------ net.*

	/** Alle Gebaeude im Netzwerk des Computers: verbundene Geraete + Maschinen an Adaptern */
	void NetworkBuildables(AScriptNetComputer* C, TArray<AFGBuildable*>& Out)
	{
		const FScriptNetNetworkView& Net = C->GetNetwork();
		TSet<AFGBuildable*> Seen;
		auto Add = [&](AActor* A)
		{
			AFGBuildable* B = Cast<AFGBuildable>(A);
			if (!B || B == C || Seen.Contains(B)) return;
			// Adapter und Verteiler selbst sind nur Netzwerktechnik
			if (B->IsA<AScriptNetAdapter>() || B->IsA<AScriptNetPole>()) return;
			Seen.Add(B);
			Out.Add(B);
		};
		for (const TWeakObjectPtr<AActor>& T : Net.Targets) Add(T.Get());
		for (const TWeakObjectPtr<AActor>& D : Net.Devices) Add(D.Get());
	}

	/** net.find([muster], [radiusMeter]) -> Liste von Gebaeuden im Netzwerk */
	int Net_Find(lua_State* L)
	{
		const FString Pattern = OptFString(L, 1, FString());
		const double Radius = luaL_optnumber(L, 2, 0.0) * 100.0;
		AScriptNetComputer* C = GetComputer(L);
		const FVector Origin = C->GetActorLocation();

		TArray<AFGBuildable*> All;
		NetworkBuildables(C, All);
		lua_newtable(L);
		lua_Integer i = 1;
		for (AFGBuildable* B : All)
		{
			if (Radius > 0.0 && FVector::Dist(Origin, B->GetActorLocation()) > Radius) continue;
			if (!Pattern.IsEmpty() && !BuildableMatches(B, Pattern)) continue;
			PushObject(L, B);
			lua_rawseti(L, -2, i++);
		}
		return 1;
	}

	/** net.nearest(muster) -> naechstes passendes Gebaeude im Netzwerk */
	int Net_Nearest(lua_State* L)
	{
		const FString Pattern = ToFString(L, 1);
		AScriptNetComputer* C = GetComputer(L);
		const FVector Origin = C->GetActorLocation();

		TArray<AFGBuildable*> All;
		NetworkBuildables(C, All);
		AFGBuildable* Best = nullptr;
		double BestDist = TNumericLimits<double>::Max();
		for (AFGBuildable* B : All)
		{
			if (!BuildableMatches(B, Pattern)) continue;
			const double D = FVector::DistSquared(Origin, B->GetActorLocation());
			if (D < BestDist) { BestDist = D; Best = B; }
		}
		PushObject(L, Best);
		return 1;
	}

	/** net.adapters() -> Liste { nummer, name, ziel } aller Adapter im Netzwerk */
	int Net_Adapters(lua_State* L)
	{
		AScriptNetComputer* C = GetComputer(L);
		TArray<AScriptNetAdapter*> Adapters;
		C->GetNetwork().GetDevices(Adapters);
		Adapters.Sort([](const AScriptNetAdapter& A, const AScriptNetAdapter& B) { return A.GetNumber() < B.GetNumber(); });
		lua_createtable(L, Adapters.Num(), 0);
		for (int32 i = 0; i < Adapters.Num(); ++i)
		{
			lua_createtable(L, 0, 3);
			lua_pushinteger(L, Adapters[i]->GetNumber()); lua_setfield(L, -2, "nummer");
			PushFString(L, Adapters[i]->GetLabel());     lua_setfield(L, -2, "name");
			PushObject(L, Adapters[i]->GetTarget());     lua_setfield(L, -2, "ziel");
			lua_rawseti(L, -2, i + 1);
		}
		return 1;
	}

	/** net.adapter(nummer) -> Gebaeude am Adapter "A<nummer>" */
	int Net_Adapter(lua_State* L)
	{
		const lua_Integer N = luaL_checkinteger(L, 1);
		TArray<AScriptNetAdapter*> Adapters;
		GetComputer(L)->GetNetwork().GetDevices(Adapters);
		for (AScriptNetAdapter* A : Adapters)
		{
			if (A->GetNumber() == N) { PushObject(L, A->GetTarget()); return 1; }
		}
		lua_pushnil(L);
		return 1;
	}

	/** net.nick(name): eigener Nick -> Vanilla-Gebaeudename -> Bahnhof -> Zug (nur im Netzwerk) */
	int Net_Nick(lua_State* L)
	{
		const FString Name = ToFString(L, 1);
		AScriptNetComputer* C = GetComputer(L);
		if (AActor* A = C->FindByNick(Name))
		{
			if (C->IsReachable(A)) { PushObject(L, A); return 1; }
		}

#if SN_WITH_BUILDING_TAGS
		TArray<AFGBuildable*> All;
		NetworkBuildables(C, All);
		for (AFGBuildable* B : All)
		{
			if (BuildingTagOf(B).Equals(Name, ESearchCase::IgnoreCase)) { PushObject(L, B); return 1; }
		}
#endif
#if SN_WITH_TRAINS
		if (AFGTrainStationIdentifier* S = FindStationByName(C->GetWorld(), Name))
		{
			if (C->IsReachable(S)) { PushObject(L, S); return 1; }
		}
		if (AFGTrain* T = FindTrainByName(C->GetWorld(), Name))
		{
			if (C->IsReachable(T)) { PushObject(L, T); return 1; }
		}
#endif
		lua_pushnil(L);
		return 1;
	}

#if SN_WITH_TRAINS
	int Net_Trains(lua_State* L)
	{
		AScriptNetComputer* C = GetComputer(L);
		lua_newtable(L);
		lua_Integer i = 1;
		for (TActorIterator<AFGTrain> It(C->GetWorld()); It; ++It)
		{
			if (!C->IsReachable(*It)) continue;
			PushObject(L, *It);
			lua_rawseti(L, -2, i++);
		}
		return 1;
	}

	int Net_Stations(lua_State* L)
	{
		AScriptNetComputer* C = GetComputer(L);
		lua_newtable(L);
		lua_Integer i = 1;
		for (TActorIterator<AFGTrainStationIdentifier> It(C->GetWorld()); It; ++It)
		{
			if (!C->IsReachable(*It)) continue;
			PushObject(L, *It);
			lua_rawseti(L, -2, i++);
		}
		return 1;
	}
#endif

	/** net.itemName("IronPlate") -> "Eisenplatte" */
	int Net_ItemName(lua_State* L)
	{
		TSubclassOf<UFGItemDescriptor> Item = FindItemClass(ToFString(L, 1));
		if (!Item) { lua_pushnil(L); return 1; }
		PushFString(L, ItemDisplayName(Item));
		return 1;
	}

	// ------------------------------------------------------------------ computer.* / global

	int Comp_Print(lua_State* L)
	{
		const int N = lua_gettop(L);
		FString Line;
		for (int i = 1; i <= N; ++i)
		{
			size_t Len = 0;
			const char* S = luaL_tolstring(L, i, &Len);
			if (i > 1) Line += TEXT("\t");
			FUTF8ToTCHAR Conv(S, static_cast<int32>(Len));
			Line += FString(Conv.Length(), Conv.Get());
			lua_pop(L, 1);
		}
		GetComputer(L)->AppendLog(Line);
		return 0;
	}

	int Comp_Sleep(lua_State* L)
	{
		FScriptNetLuaRuntime* R = FScriptNetLuaRuntime::FromState(L);
		if (L != R->GetScriptThread())
		{
			return luaL_error(L, "sleep() geht nur im Hauptskript, nicht in eigenen Coroutinen");
		}
		const double Seconds = FMath::Max(0.0, luaL_optnumber(L, 1, 0.0));
		R->SleepUntil(R->GetNow() + Seconds);
		return lua_yield(L, 0);
	}

	int Comp_Time(lua_State* L)
	{
		lua_pushnumber(L, FScriptNetLuaRuntime::FromState(L)->GetNow());
		return 1;
	}

	int Comp_Memory(lua_State* L)
	{
		lua_pushnumber(L, FScriptNetLuaRuntime::FromState(L)->GetMemoryUsed() / 1024.0);
		return 1;
	}

	int Comp_Stop(lua_State* L)
	{
		FScriptNetLuaRuntime::FromState(L)->bStopRequested = true;
		if (L == FScriptNetLuaRuntime::FromState(L)->GetScriptThread() && lua_isyieldable(L)) return lua_yield(L, 0);
		return 0;
	}

	int Comp_ClearLog(lua_State* L)
	{
		GetComputer(L)->ClearLog();
		return 0;
	}

	int Comp_ReadFile(lua_State* L)
	{
		FString Content, Error;
		if (!GetComputer(L)->ReadScriptFile(ToFString(L, 1), Content, Error))
		{
			lua_pushnil(L);
			PushFString(L, Error);
			return 2;
		}
		PushFString(L, Content);
		return 1;
	}

	int Comp_Self(lua_State* L)
	{
		PushObject(L, GetComputer(L));
		return 1;
	}

	// ------------------------------------------------------------------ Tabellen

	// ------------------------------------------------------------------ Grosser Bildschirm

	// Alle Bildschirme (grosser Bildschirm, Pult-Bildschirme, PC-Monitore) teilen dieselben Befehle:
	//   :clear()  :print(spalte, zeile, text, [farbe], [ausrichtung], [hintergrund])
	//   :fillRect(spalte, zeile, breite, hoehe, farbe)  :setBackground(farbe)  :size()  :setAuto(bool)  :isAuto()

	FString LuaText(lua_State* L, int Idx)
	{
		size_t Len = 0;
		const char* Str = luaL_tolstring(L, Idx, &Len);
		FUTF8ToTCHAR Conv(Str, (int32)Len);
		const FString Text(Conv.Length(), Conv.Get());
		lua_pop(L, 1);
		return Text;
	}

	/** Puffer des Bildschirms an Stelle 1 (Objekt) holen; schaltet auf Skript-Anzeige */
	FScriptNetTextBuffer* ScreenBuffer(lua_State* L)
	{
		if (lua_istable(L, 1))
		{
			// PC-Monitor: computer.monitor("links")
			lua_getfield(L, 1, "_side");
			const int32 Side = (int32)luaL_optinteger(L, -1, 0);
			lua_pop(L, 1);
			return GetComputer(L)->GetMonitorScriptBuffer(Side);
		}
		UObject* Obj = CheckObject(L, 1);
		if (AScriptNetScreen* S = Cast<AScriptNetScreen>(Obj)) return S->GetScriptBuffer();
		if (AScriptNetModule* M = AsModule(L))
		{
			if (!M->HasDisplay()) luaL_error(L, "Dieses Bauteil hat keinen Bildschirm");
			return M->GetScriptBuffer();
		}
		// Schild des Spiels mit Netzwerk-Adapter (oder der Adapter selbst)
		{
			AScriptNetAdapter* Ad = Cast<AScriptNetAdapter>(Obj);
			if (!Ad) if (AActor* Act = Cast<AActor>(Obj)) Ad = AdapterOf(L, Act);
			if (Ad && Ad->IsSignTarget())
			{
				if (FScriptNetTextBuffer* B = Ad->GetSignScriptBuffer()) return B;
				luaL_error(L, "Schild-Monitor konnte nicht angelegt werden");
			}
		}
		luaL_error(L, "Diese Funktion gibt es nur fuer Bildschirme");
		return nullptr;
	}

	int Scr_Clear(lua_State* L)
	{
		if (FScriptNetTextBuffer* B = ScreenBuffer(L)) B->Clear();
		return 0;
	}

	int Scr_Print(lua_State* L)
	{
		FScriptNetTextBuffer* B = ScreenBuffer(L);
		const int32 Col = (int32)luaL_checkinteger(L, 2);
		const int32 Row = (int32)luaL_checkinteger(L, 3);
		const FString Text = LuaText(L, 4);
		const FLinearColor Color = lua_isnoneornil(L, 5) ? FLinearColor(0.85f, 0.88f, 0.9f) : ParseColor(L, 5);
		const FString A = OptFString(L, 6, TEXT("left")).ToLower();
		FLinearColor Back = FLinearColor::Transparent;
		if (!lua_isnoneornil(L, 7)) { Back = ParseColor(L, 7); Back.A = 1.f; }
		if (!B) return 0;
		TArray<FString> Lines;
		Text.ParseIntoArray(Lines, TEXT("\n"), false);
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			int32 X = Col - 1;
			if (A == TEXT("right") || A == TEXT("rechts")) X = Col - Lines[i].Len();
			else if (A == TEXT("center") || A == TEXT("mitte")) X = Col - 1 - Lines[i].Len() / 2;
			B->Print(X, Row - 1 + i, Lines[i], Color, Back);
		}
		return 0;
	}

	/** bildschirm:line(x1, y1, x2, y2, [farbe], [dicke]) - Koordinaten wie beim Text (Spalte, Zeile), Kommazahlen erlaubt */
	int Scr_Line(lua_State* L)
	{
		FScriptNetTextBuffer* B = ScreenBuffer(L);
		const float X0 = (float)luaL_checknumber(L, 2) - 1.f, Y0 = (float)luaL_checknumber(L, 3) - 1.f;
		const float X1 = (float)luaL_checknumber(L, 4) - 1.f, Y1 = (float)luaL_checknumber(L, 5) - 1.f;
		const FLinearColor Col = lua_isnoneornil(L, 6) ? FLinearColor(0.85f, 0.88f, 0.9f) : ParseColor(L, 6);
		if (B) B->AddShape(0, X0, Y0, X1, Y1, Col, (float)luaL_optnumber(L, 7, 1.5));
		return 0;
	}

	/** bildschirm:box(x, y, breite, hoehe, [farbe], [gefuellt], [dicke]) */
	int Scr_Box(lua_State* L)
	{
		FScriptNetTextBuffer* B = ScreenBuffer(L);
		const float X = (float)luaL_checknumber(L, 2) - 1.f, Y = (float)luaL_checknumber(L, 3) - 1.f;
		const float W = (float)luaL_checknumber(L, 4), H = (float)luaL_checknumber(L, 5);
		const FLinearColor Col = lua_isnoneornil(L, 6) ? FLinearColor(0.85f, 0.88f, 0.9f) : ParseColor(L, 6);
		const bool bFilled = lua_toboolean(L, 7) != 0;
		if (B) B->AddShape(bFilled ? 1 : 2, X, Y, X + W, Y + H, Col, (float)luaL_optnumber(L, 8, 1.5));
		return 0;
	}

	/** bildschirm:plot(x, y, breite, hoehe, {werte}, [farbe], [min], [max]) - Kurve aus einer Zahlenliste */
	int Scr_Plot(lua_State* L)
	{
		FScriptNetTextBuffer* B = ScreenBuffer(L);
		const float X = (float)luaL_checknumber(L, 2) - 1.f, Y = (float)luaL_checknumber(L, 3) - 1.f;
		const float W = (float)luaL_checknumber(L, 4), H = (float)luaL_checknumber(L, 5);
		luaL_checktype(L, 6, LUA_TTABLE);
		const FLinearColor Col = lua_isnoneornil(L, 7) ? FLinearColor(0.1f, 1.f, 0.2f) : ParseColor(L, 7);
		TArray<double> V;
		const int32 N = FMath::Min<int32>((int32)lua_rawlen(L, 6), 500);
		for (int32 i = 1; i <= N; ++i) { lua_rawgeti(L, 6, i); V.Add(lua_tonumber(L, -1)); lua_pop(L, 1); }
		if (!B || V.Num() < 2) return 0;
		double Mn = V[0], Mx = V[0];
		for (double D : V) { Mn = FMath::Min(Mn, D); Mx = FMath::Max(Mx, D); }
		if (!lua_isnoneornil(L, 8)) Mn = lua_tonumber(L, 8);
		if (!lua_isnoneornil(L, 9)) Mx = lua_tonumber(L, 9);
		if (Mx - Mn < 1e-9) Mx = Mn + 1.0;
		auto Pt = [&](int32 i) { return FVector2f(X + W * i / (V.Num() - 1), Y + H * (1.f - (float)FMath::Clamp((V[i] - Mn) / (Mx - Mn), 0.0, 1.0))); };
		for (int32 i = 1; i < V.Num(); ++i)
		{
			const FVector2f A = Pt(i - 1), C = Pt(i);
			B->AddShape(0, A.X, A.Y, C.X, C.Y, Col, 1.5f);
		}
		return 0;
	}

	/** schild:setScale(faktor) - groessere Schrift auf Schild-Monitoren (1 bis 12) */
	int Scr_SetScale(lua_State* L)
	{
		UObject* Obj = CheckObject(L, 1);
		if (AScriptNetScreen* S = Cast<AScriptNetScreen>(Obj))
		{
			S->SetAuto(false);
			S->SetTextScale((float)luaL_checknumber(L, 2));
			return 0;
		}
		AScriptNetAdapter* Ad = Cast<AScriptNetAdapter>(Obj);
		if (!Ad) if (AActor* Act = Cast<AActor>(Obj)) Ad = AdapterOf(L, Act);
		if (!Ad || !Ad->IsSignTarget()) return luaL_error(L, "setScale gibt es fuer grosse Bildschirme und Schilder des Spiels");
		Ad->GetSignScriptBuffer();
		Ad->SetSignScale((float)luaL_checknumber(L, 2));
		return 0;
	}

	/** computer.clock() -> { stunde, minute, sekunde, tag, monat, jahr, wochentag, text = "13:45:10" } (echte Uhrzeit des PCs) */
	int Comp_Clock(lua_State* L)
	{
		const FDateTime T = FDateTime::Now();
		lua_createtable(L, 0, 8);
		lua_pushinteger(L, T.GetHour());   lua_setfield(L, -2, "stunde");
		lua_pushinteger(L, T.GetMinute()); lua_setfield(L, -2, "minute");
		lua_pushinteger(L, T.GetSecond()); lua_setfield(L, -2, "sekunde");
		lua_pushinteger(L, T.GetDay());    lua_setfield(L, -2, "tag");
		lua_pushinteger(L, T.GetMonth());  lua_setfield(L, -2, "monat");
		lua_pushinteger(L, T.GetYear());   lua_setfield(L, -2, "jahr");
		static const TCHAR* Days[] = { TEXT("Montag"), TEXT("Dienstag"), TEXT("Mittwoch"), TEXT("Donnerstag"), TEXT("Freitag"), TEXT("Samstag"), TEXT("Sonntag") };
		PushFString(L, Days[FMath::Clamp((int32)T.GetDayOfWeek(), 0, 6)]); lua_setfield(L, -2, "wochentag");
		PushFString(L, FString::Printf(TEXT("%02d:%02d:%02d"), T.GetHour(), T.GetMinute(), T.GetSecond())); lua_setfield(L, -2, "text");
		PushFString(L, FString::Printf(TEXT("%02d.%02d.%04d"), T.GetDay(), T.GetMonth(), T.GetYear())); lua_setfield(L, -2, "datum");
		return 1;
	}

	int Scr_ClearGraphics(lua_State* L)
	{
		if (FScriptNetTextBuffer* B = ScreenBuffer(L)) B->ClearShapes();
		return 0;
	}

	// ------------------------------------------------------------------ internet.*

	bool IsPrivateHost(const FString& Host)
	{
		const FString H = Host.ToLower();
		if (H.IsEmpty() || H == TEXT("localhost") || H.StartsWith(TEXT("127.")) || H.StartsWith(TEXT("10.")) || H.StartsWith(TEXT("192.168."))
			|| H.StartsWith(TEXT("169.254.")) || H.StartsWith(TEXT("0.")) || H.Contains(TEXT("::")) || H.StartsWith(TEXT("[")) || H.EndsWith(TEXT(".local"))) return true;
		if (H.StartsWith(TEXT("172.")))
		{
			TArray<FString> P; H.ParseIntoArray(P, TEXT("."));
			if (P.Num() > 1) { const int32 B = FCString::Atoi(*P[1]); if (B >= 16 && B <= 31) return true; }
		}
		return false;
	}

	/** internet.get(url) / internet.post(url, text, [typ]) -> nummer; Antwort kommt als Ereignis "internet" */
	int Internet_Request(lua_State* L, bool bPost)
	{
		AScriptNetComputer* C = GetComputer(L);
		const FString Url = ToFString(L, 1);
		if (!Url.StartsWith(TEXT("https://")) && !Url.StartsWith(TEXT("http://"))) return luaL_error(L, "Adresse muss mit http:// oder https:// anfangen");
		if (IsPrivateHost(FGenericPlatformHttp::GetUrlDomain(Url))) return luaL_error(L, "Adressen im eigenen Heimnetz sind gesperrt");
		const double Now = FScriptNetLuaRuntime::FromState(L)->GetNow();
		if (Now < C->NextHttpTime) return luaL_error(L, "Zu viele Internet-Anfragen (hoechstens 2 pro Sekunde)");
		C->NextHttpTime = Now + 0.5;
		const int32 Id = ++C->HttpCounter;

		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
		Req->SetURL(Url);
		Req->SetVerb(bPost ? TEXT("POST") : TEXT("GET"));
		Req->SetTimeout(15.f);
		Req->SetHeader(TEXT("User-Agent"), TEXT("ScriptNet-Satisfactory-Mod"));
		if (bPost)
		{
			Req->SetHeader(TEXT("Content-Type"), OptFString(L, 3, TEXT("application/json")));
			Req->SetContentAsString(OptFString(L, 2, FString()).Left(65536));
		}
		TWeakObjectPtr<AScriptNetComputer> Weak(C);
		Req->OnProcessRequestComplete().BindLambda([Weak, Id](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
		{
			AScriptNetComputer* Comp = Weak.Get();
			if (!Comp) return;
			AScriptNetComputer::FEvent E;
			E.Name = TEXT("internet");
			E.Text = (bOk && Resp.IsValid()) ? Resp->GetContentAsString().Left(65536) : FString();
			E.Extra = FString::Printf(TEXT("%d %d"), Id, (bOk && Resp.IsValid()) ? Resp->GetResponseCode() : 0);
			Comp->PushEvent(E);
		});
		Req->ProcessRequest();
		lua_pushinteger(L, Id);
		return 1;
	}
	int Internet_Get(lua_State* L)  { return Internet_Request(L, false); }
	int Internet_Post(lua_State* L) { return Internet_Request(L, true); }

	/** scanner:vehicles() -> Liste der Fahrzeugnamen im Bereich */
	int Scanner_Vehicles(lua_State* L)
	{
		AScriptNetScanner* S = Cast<AScriptNetScanner>(CheckObject(L, 1));
		if (!S) return luaL_error(L, "vehicles() gibt es nur am Fahrzeug-Scanner");
		const TArray<FString> Names = S->GetVehicleNames();
		lua_createtable(L, Names.Num(), 0);
		for (int32 i = 0; i < Names.Num(); ++i) { PushFString(L, Names[i]); lua_rawseti(L, -2, i + 1); }
		return 1;
	}

	int Scr_FillRect(lua_State* L)
	{
		FScriptNetTextBuffer* B = ScreenBuffer(L);
		const int32 Col = (int32)luaL_checkinteger(L, 2);
		const int32 Row = (int32)luaL_checkinteger(L, 3);
		const int32 W = (int32)luaL_checkinteger(L, 4);
		const int32 H = (int32)luaL_checkinteger(L, 5);
		FLinearColor Back = ParseColor(L, 6);
		Back.A = 1.f;
		if (B) B->Fill(Col - 1, Row - 1, W, H, TEXT(' '), B->ClearFore, Back);
		return 0;
	}

	int Scr_SetBackground(lua_State* L)
	{
		FScriptNetTextBuffer* B = ScreenBuffer(L);
		FLinearColor Back = ParseColor(L, 2);
		Back.A = 1.f;
		if (B) { B->ClearBack = Back; B->Clear(); }
		return 0;
	}

	int Scr_Size(lua_State* L)
	{
		int32 C = 0, R = 0;
		if (!lua_istable(L, 1) && Cast<AScriptNetScreen>(CheckObject(L, 1)))
		{
			Cast<AScriptNetScreen>(CheckObject(L, 1))->GetSize(C, R);
		}
		else if (FScriptNetTextBuffer* B = ScreenBuffer(L))
		{
			C = B->Width; R = B->Height;
		}
		lua_pushinteger(L, C);
		lua_pushinteger(L, R);
		return 2;
	}

	int Scr_SetAuto(lua_State* L)
	{
		const bool bAuto = lua_toboolean(L, 2) != 0;
		if (lua_istable(L, 1))
		{
			lua_getfield(L, 1, "_side");
			const int32 Side = (int32)luaL_optinteger(L, -1, 0);
			lua_pop(L, 1);
			GetComputer(L)->SetMonitorAuto(Side, bAuto);
			return 0;
		}
		UObject* Obj = CheckObject(L, 1);
		if (AScriptNetScreen* S = Cast<AScriptNetScreen>(Obj)) { S->SetAuto(bAuto); return 0; }
		{
			// Schild: setAuto(true) = normales Schild, setAuto(false) = Monitor-Betrieb
			AScriptNetAdapter* Ad = Cast<AScriptNetAdapter>(Obj);
			if (!Ad) if (AActor* Act = Cast<AActor>(Obj)) Ad = AdapterOf(L, Act);
			if (Ad && Ad->IsSignTarget()) { Ad->SetSignMonitor(!bAuto); return 0; }
		}
		if (AScriptNetModule* M = AsModule(L))
		{
			if (bAuto) M->SetText(M->GetText()); else M->GetScriptBuffer();
		}
		return 0;
	}

	int Scr_IsAuto(lua_State* L)
	{
		if (lua_istable(L, 1))
		{
			lua_getfield(L, 1, "_side");
			const int32 Side = (int32)luaL_optinteger(L, -1, 0);
			lua_pop(L, 1);
			lua_pushboolean(L, GetComputer(L)->IsMonitorAuto(Side));
			return 1;
		}
		UObject* Obj = CheckObject(L, 1);
		if (AScriptNetScreen* S = Cast<AScriptNetScreen>(Obj)) { lua_pushboolean(L, S->IsAuto()); return 1; }
		{
			AScriptNetAdapter* Ad = Cast<AScriptNetAdapter>(Obj);
			if (!Ad) if (AActor* Act = Cast<AActor>(Obj)) Ad = AdapterOf(L, Act);
			if (Ad && Ad->IsSignTarget()) { lua_pushboolean(L, !Ad->IsSignMonitor()); return 1; }
		}
		AScriptNetModule* M = AsModule(L);
		lua_pushboolean(L, M && !M->IsScriptDisplay());
		return 1;
	}

	int Scr_Hold(lua_State* L);
	int Scr_Flush(lua_State* L);

	/** computer.monitor("links" | "mitte" | "rechts") -> Bildschirm-Objekt des PCs */
	int Comp_Monitor(lua_State* L)
	{
		const FString S = OptFString(L, 1, TEXT("links")).ToLower();
		int32 Side = 0;
		if (S == TEXT("mitte") || S == TEXT("center") || S == TEXT("middle")) Side = 1;
		else if (S == TEXT("rechts") || S == TEXT("right")) Side = 2;
		static const luaL_Reg MonMethods[] = {
			{ "clear", Scr_Clear }, { "print", Scr_Print }, { "fillRect", Scr_FillRect },
			{ "setBackground", Scr_SetBackground }, { "size", Scr_Size },
			{ "line", Scr_Line }, { "box", Scr_Box }, { "plot", Scr_Plot }, { "clearGraphics", Scr_ClearGraphics },
			{ "setAuto", Scr_SetAuto }, { "isAuto", Scr_IsAuto },
			{ "hold", Scr_Hold }, { "flush", Scr_Flush }, { nullptr, nullptr } };
		luaL_newlib(L, MonMethods);
		lua_pushinteger(L, Side);
		lua_setfield(L, -2, "_side");
		return 1;
	}

	// ------------------------------------------------------------------ Ergaenzungen: Ereignisse, Gruppen, Zeichenpuffer, Lager, Zuege

	/** event.listen(objekt, ...) oder event.listen({liste}) - meldet Zustandswechsel als Ereignis "status" */
	int Event_Listen(lua_State* L)
	{
		AScriptNetComputer* C = GetComputer(L);
		const int N = lua_gettop(L);
		for (int i = 1; i <= N; ++i)
		{
			if (lua_istable(L, i))
			{
				const lua_Integer Len = luaL_len(L, i);
				for (lua_Integer k = 1; k <= Len; ++k)
				{
					lua_rawgeti(L, i, k);
					if (FObjRef* Ref = static_cast<FObjRef*>(luaL_testudata(L, -1, ObjMT))) C->Watch(Ref->Obj.Get());
					lua_pop(L, 1);
				}
			}
			else
			{
				C->Watch(CheckObject(L, i));
			}
		}
		return 0;
	}

	/** event.ignore(objekt) bzw. event.ignore() fuer alle */
	int Event_Ignore(lua_State* L)
	{
		AScriptNetComputer* C = GetComputer(L);
		if (lua_isnoneornil(L, 1)) C->Unwatch(nullptr);
		else C->Unwatch(CheckObject(L, 1));
		return 0;
	}

	/** net.group("kraftwerk nord") -> alle Geraete, deren Name alle diese Stichwoerter enthaelt */
	int Net_Group(lua_State* L)
	{
		AScriptNetComputer* C = GetComputer(L);
		TArray<FString> Want;
		ToFString(L, 1).ToLower().ParseIntoArrayWS(Want);
		lua_newtable(L);
		lua_Integer n = 1;
		for (const FScriptNetNick& E : C->GetNicks())
		{
			AActor* Target = E.Target.Get();
			if (!IsValid(Target) || !C->IsReachable(Target)) continue;
			TArray<FString> Have;
			E.Nick.ToLower().ParseIntoArrayWS(Have);
			bool bAll = Want.Num() > 0;
			for (const FString& W : Want)
			{
				if (!Have.Contains(W)) { bAll = false; break; }
			}
			if (!bAll) continue;
			PushObject(L, Target);
			lua_rawseti(L, -2, n++);
		}
		return 1;
	}

	/** bildschirm:hold() - ab jetzt unsichtbar zeichnen, bis flush() kommt */
	int Scr_Hold(lua_State* L)
	{
		if (FScriptNetTextBuffer* B = ScreenBuffer(L)) B->bHold = true;
		return 0;
	}

	/** bildschirm:flush() - alles seit hold() Gezeichnete auf einmal anzeigen */
	int Scr_Flush(lua_State* L)
	{
		if (FScriptNetTextBuffer* B = ScreenBuffer(L)) { B->bHold = false; ++B->Version; }
		return 0;
	}

	/** :slots([anzeigeNamen]) -> { {item=, count=}, ... } jedes belegte Fach einzeln */
	int Obj_Slots(lua_State* L)
	{
		AActor* A = CheckAs<AActor>(L, 1, "Gebaeude mit Inventar");
		const bool bDisplay = lua_toboolean(L, 2) != 0;
		TArray<UFGInventoryComponent*> Inventories;
		A->GetComponents<UFGInventoryComponent>(Inventories);
		lua_newtable(L);
		lua_Integer n = 1;
		for (UFGInventoryComponent* Inv : Inventories)
		{
			if (!Inv) continue;
			TArray<FInventoryStack> Stacks;
			Inv->GetInventoryStacks(Stacks);
			for (const FInventoryStack& S : Stacks)
			{
				UClass* Cl = S.Item.GetItemClass();
				if (!Cl || S.NumItems <= 0) continue;
				lua_createtable(L, 0, 2);
				PushFString(L, bDisplay ? ItemDisplayName(Cl) : CleanItemName(Cl));
				lua_setfield(L, -2, "item");
				lua_pushinteger(L, S.NumItems);
				lua_setfield(L, -2, "count");
				lua_rawseti(L, -2, n++);
			}
		}
		return 1;
	}

#if SN_WITH_TRAINS
	/** Alle Fahrzeuge eines Zugs, von der Spitze aus der Kupplung nach */
	void TrainVehicles(AFGTrain* T, TArray<AFGRailroadVehicle*>& Out)
	{
		AFGRailroadVehicle* V = T ? T->GetFirstVehicle() : nullptr;
		while (V && Out.Num() < 64)
		{
			Out.Add(V);
			AFGRailroadVehicle* A = V->GetCoupledVehicleAt(ERailroadVehicleCoupler::RVC_FRONT);
			AFGRailroadVehicle* B = V->GetCoupledVehicleAt(ERailroadVehicleCoupler::RVC_BACK);
			AFGRailroadVehicle* Next = nullptr;
			if (A && !Out.Contains(A)) Next = A;
			else if (B && !Out.Contains(B)) Next = B;
			V = Next;
		}
	}

	double VehicleSpeedKmh(AFGRailroadVehicle* V)
	{
		UFGRailroadVehicleMovementComponent* M = V ? V->GetRailroadVehicleMovementComponent() : nullptr;
		return M ? FMath::Abs((double)M->GetForwardSpeed()) * 0.036 : 0.0;
	}

	void PushCargo(lua_State* L, const TArray<AFGRailroadVehicle*>& Vehicles, bool bDisplay)
	{
		TMap<UClass*, int32> Totals;
		for (AFGRailroadVehicle* V : Vehicles)
		{
			AFGFreightWagon* W = Cast<AFGFreightWagon>(V);
			UFGInventoryComponent* Inv = W ? W->GetFreightInventory() : nullptr;
			if (!Inv) continue;
			TArray<FInventoryStack> Stacks;
			Inv->GetInventoryStacks(Stacks);
			for (const FInventoryStack& S : Stacks)
			{
				if (UClass* Cl = S.Item.GetItemClass()) Totals.FindOrAdd(Cl) += S.NumItems;
			}
		}
		lua_createtable(L, 0, Totals.Num());
		for (const auto& Pair : Totals)
		{
			PushFString(L, bDisplay ? ItemDisplayName(Pair.Key) : CleanItemName(Pair.Key));
			lua_pushinteger(L, Pair.Value);
			lua_rawset(L, -3);
		}
	}

	/** zug:speed() -> km/h */
	int Tr_Speed(lua_State* L)
	{
		AFGTrain* T = CheckAs<AFGTrain>(L, 1, "Zuege");
		lua_pushnumber(L, VehicleSpeedKmh(T->GetFirstVehicle()));
		return 1;
	}

	/** zug:docked() -> steht er gerade an einem Bahnhof? */
	int Tr_Docked(lua_State* L)
	{
		lua_pushboolean(L, CheckAs<AFGTrain>(L, 1, "Zuege")->IsDocked());
		return 1;
	}

	/** zug:status() -> "FAEHRT", "ANGEDOCKT", "GEPARKT", "ENTGLEIST" */
	int Tr_Status(lua_State* L)
	{
		AFGTrain* T = CheckAs<AFGTrain>(L, 1, "Zuege");
		const char* S = "GEPARKT";
		if (T->IsDerailed()) S = "ENTGLEIST";
		else if (T->IsDocked()) S = "ANGEDOCKT";
		else if (T->IsSelfDrivingEnabled()) S = "FAEHRT";
		lua_pushstring(L, S);
		return 1;
	}

	/** zug:cargo([anzeigeNamen]) -> { Ware = Anzahl } ueber alle Waggons */
	int Tr_Cargo(lua_State* L)
	{
		AFGTrain* T = CheckAs<AFGTrain>(L, 1, "Zuege");
		TArray<AFGRailroadVehicle*> Vehicles;
		TrainVehicles(T, Vehicles);
		PushCargo(L, Vehicles, lua_toboolean(L, 2) != 0);
		return 1;
	}

	/** zug:wagons([anzeigeNamen]) -> { {lok=, x=, y=, z=, speed=, masse=, ladung=, fracht={}}, ... } */
	int Tr_Wagons(lua_State* L)
	{
		AFGTrain* T = CheckAs<AFGTrain>(L, 1, "Zuege");
		const bool bDisplay = lua_toboolean(L, 2) != 0;
		TArray<AFGRailroadVehicle*> Vehicles;
		TrainVehicles(T, Vehicles);
		lua_createtable(L, Vehicles.Num(), 0);
		for (int32 i = 0; i < Vehicles.Num(); ++i)
		{
			AFGRailroadVehicle* V = Vehicles[i];
			UFGRailroadVehicleMovementComponent* M = V->GetRailroadVehicleMovementComponent();
			const FVector P = V->GetActorLocation() / 100.0;
			lua_createtable(L, 0, 8);
			lua_pushboolean(L, Cast<AFGFreightWagon>(V) == nullptr); lua_setfield(L, -2, "lok");
			lua_pushnumber(L, P.X); lua_setfield(L, -2, "x");
			lua_pushnumber(L, P.Y); lua_setfield(L, -2, "y");
			lua_pushnumber(L, P.Z); lua_setfield(L, -2, "z");
			lua_pushnumber(L, VehicleSpeedKmh(V)); lua_setfield(L, -2, "speed");
			lua_pushnumber(L, M ? M->GetMass() / 1000.0 : 0.0); lua_setfield(L, -2, "masse");
			lua_pushnumber(L, M ? M->GetPayloadMass() / 1000.0 : 0.0); lua_setfield(L, -2, "ladung");
			TArray<AFGRailroadVehicle*> One;
			One.Add(V);
			PushCargo(L, One, bDisplay);
			lua_setfield(L, -2, "fracht");
			lua_rawseti(L, -2, i + 1);
		}
		return 1;
	}

	/** zugsignal:occupied() -> steht ein Zug im Abschnitt hinter dem Signal? */
	int Rs_Occupied(lua_State* L)
	{
		AFGBuildableRailroadSignal* S = CheckAs<AFGBuildableRailroadSignal>(L, 1, "Zugsignale");
		TSharedPtr<FFGRailroadSignalBlock> Block = S->GetObservedBlock().Pin();
		lua_pushboolean(L, Block.IsValid() && Block->IsOccupied());
		return 1;
	}

	/** net.tracks([abstandMeter]) -> { {x1, y1, x2, y2, ...}, ... } alle Gleise der erreichbaren Bahnhoefe (Meter) */
	int Net_Tracks(lua_State* L)
	{
		AScriptNetComputer* C = GetComputer(L);
		const double Step = FMath::Clamp((double)luaL_optnumber(L, 1, 30.0), 5.0, 500.0) * 100.0;
		TSet<int32> Graphs;
		for (TActorIterator<AFGTrainStationIdentifier> It(C->GetWorld()); It; ++It)
		{
			if (C->IsReachable(*It)) Graphs.Add(It->GetTrackGraphID());
		}
		lua_newtable(L);
		lua_Integer n = 1;
		if (Graphs.Num() == 0) return 1;
		for (TActorIterator<AFGBuildableRailroadTrack> It(C->GetWorld()); It && n <= 6000; ++It)
		{
			if (!Graphs.Contains(It->GetTrackGraphID())) continue;
			USplineComponent* Sp = It->GetSplineComponent();
			if (!Sp) continue;
			const float Len = Sp->GetSplineLength();
			const int32 Parts = FMath::Clamp(FMath::CeilToInt(Len / (float)Step), 1, 12);
			lua_createtable(L, (Parts + 1) * 2, 0);
			for (int32 k = 0; k <= Parts; ++k)
			{
				const FVector P = Sp->GetLocationAtDistanceAlongSpline(Len * k / Parts, ESplineCoordinateSpace::World) / 100.0;
				lua_pushnumber(L, P.X); lua_rawseti(L, -2, k * 2 + 1);
				lua_pushnumber(L, P.Y); lua_rawseti(L, -2, k * 2 + 2);
			}
			lua_rawseti(L, -2, n++);
		}
		return 1;
	}
#endif

	const luaL_Reg ObjectMethods[] = {
		{ "hold", Scr_Hold },
		{ "flush", Scr_Flush },
		{ "slots", Obj_Slots },
#if SN_WITH_TRAINS
		{ "speed", Tr_Speed },
		{ "docked", Tr_Docked },
		{ "status", Tr_Status },
		{ "cargo", Tr_Cargo },
		{ "wagons", Tr_Wagons },
		{ "occupied", Rs_Occupied },
#endif
		{ "id", Obj_Id },
		{ "class", Obj_Class },
		{ "name", Obj_Name },
		{ "pos", Obj_Pos },
		{ "distance", Obj_Distance },
		{ "nick", Obj_Nick },
		{ "setNick", Obj_SetNick },
		{ "items", Obj_Items },
		{ "count", Obj_Count },
		{ "fill", Obj_Fill },
		{ "isProducing", Fac_IsProducing },
		{ "productivity", Fac_Productivity },
		{ "hasPower", Fac_HasPower },
		{ "isStandby", Fac_IsStandby },
		{ "setStandby", Fac_SetStandby },
		{ "recipe", Fac_Recipe },
		{ "heat", Fac_Heat },
		{ "stats", Fac_Stats },
		{ "info", Obj_Info },
		{ "clear", Scr_Clear },
		{ "print", Scr_Print },
		{ "size", Scr_Size },
		{ "setAuto", Scr_SetAuto },
		{ "isAuto", Scr_IsAuto },
		{ "fillRect", Scr_FillRect },
		{ "setBackground", Scr_SetBackground },
		{ "line", Scr_Line },
		{ "box", Scr_Box },
		{ "plot", Scr_Plot },
		{ "clearGraphics", Scr_ClearGraphics },
		{ "setScale", Scr_SetScale },
		{ "vehicles", Scanner_Vehicles },
		{ "resetProduced", Obj_ResetProduced },
		{ "modules", Slot_Modules },
		{ "type", Panel_Type },
		{ "pressed", Panel_Pressed },
		{ "isOn", Panel_IsOn },
		{ "value", Panel_Value },
		{ "setValue", Panel_SetValue },
		{ "setText", Panel_SetText },
		{ "setColor", Panel_SetColor },
		{ "setBlink", Signal_SetBlink },
		{ "setPriority", Mrg_SetPriority },
		{ "priorities", Mrg_Priorities },
		{ "setChannels", Rt_SetChannels },
		{ "channels", Rt_Channels },
		{ "beep", Spk_Beep },
		{ "alarm", Spk_Alarm },
		{ "flow", Pump_Flow },
		{ "setFlowLimit", Pump_SetFlowLimit },
		{ "battery", Bat_Info },
#if SN_WITH_TRAINS
		{ "aspect", Rs_Aspect },
		{ "switchPosition", Rsw_Position },
		{ "setSwitchPosition", Rsw_SetPosition },
#endif
		{ "cycleTime", Fac_CycleTime },
		{ "progress", Fac_Progress },
		{ "powerUse", Fac_PowerUse },
		{ "recipes", Fac_Recipes },
		{ "setRecipe", Fac_SetRecipe },
#if SN_WITH_POTENTIAL
		{ "potential", Fac_Potential },
		{ "setPotential", Fac_SetPotential },
		{ "potentialRange", Fac_PotentialRange },
		{ "boost", Fac_Boost },
		{ "setBoost", Fac_SetBoost },
#endif
#if SN_WITH_POWER_STATS
		{ "power", Pow_Stats },
		{ "fuseBlown", Pow_FuseBlown },
		{ "resetFuse", Pow_ResetFuse },
#endif
#if SN_WITH_SWITCH
		{ "isOn", Sw_IsOn },
		{ "setOn", Sw_SetOn },
#endif
#if SN_WITH_SPLITTER
		{ "rules", Spl_Rules },
		{ "setRules", Spl_SetRules },
		{ "setOutput", Spl_SetOutput },
		{ "outputs", Spl_Outputs },
		{ "passed", Spl_Passed },
		{ "resetPassed", Spl_ResetPassed },
#endif
#if SN_WITH_TRAINS
		{ "selfDriving", Tr_SelfDriving },
		{ "setSelfDriving", Tr_SetSelfDriving },
		{ "stops", Tr_Stops },
		{ "setStops", Tr_SetStops },
		{ "currentStop", Tr_CurrentStop },
		{ "setCurrentStop", Tr_SetCurrentStop },
#endif
#if SN_WITH_CARGO
		{ "isLoadMode", Cargo_IsLoad },
		{ "setLoadMode", Cargo_SetLoad },
#endif
		{ nullptr, nullptr }
	};

	const luaL_Reg NetFuncs[] = {
		{ "find", Net_Find },
		{ "nearest", Net_Nearest },
		{ "nick", Net_Nick },
		{ "adapters", Net_Adapters },
		{ "adapter", Net_Adapter },
		{ "send", Net_Send },
		{ "sink", Net_Sink },
		{ "depot", Net_Depot },
		{ "itemName", Net_ItemName },
		{ "_methods", Net_Methods },
		{ "group", Net_Group },
#if SN_WITH_TRAINS
		{ "trains", Net_Trains },
		{ "stations", Net_Stations },
		{ "tracks", Net_Tracks },
#endif
		{ nullptr, nullptr }
	};

	const luaL_Reg ComputerFuncs[] = {
		{ "print", Comp_Print },
		{ "sleep", Comp_Sleep },
		{ "time", Comp_Time },
		{ "clock", Comp_Clock },
		{ "memory", Comp_Memory },
		{ "stop", Comp_Stop },
		{ "clearLog", Comp_ClearLog },
		{ "readFile", Comp_ReadFile },
		{ "self", Comp_Self },
		{ "hardware", Comp_Hardware },
		{ "monitor", Comp_Monitor },
		{ nullptr, nullptr }
	};
}

void ScriptNetLua::RegisterAll(lua_State* L)
{
	// Objekt-Metatable
	luaL_newmetatable(L, ObjMT);
	luaL_newlib(L, ObjectMethods);
	lua_setfield(L, -2, "__index");
	lua_pushcfunction(L, Obj_GC);       lua_setfield(L, -2, "__gc");
	lua_pushcfunction(L, Obj_Eq);       lua_setfield(L, -2, "__eq");
	lua_pushcfunction(L, Obj_ToString); lua_setfield(L, -2, "__tostring");
	lua_pushliteral(L, "ScriptNet.Object"); lua_setfield(L, -2, "__name");
	lua_pop(L, 1);

	luaL_newlib(L, NetFuncs);
	lua_setglobal(L, "net");

	luaL_newlib(L, ComputerFuncs);
	lua_setglobal(L, "computer");

	static const luaL_Reg StorageFuncs[] = {
		{ "set", Store_Set },
		{ "get", Store_Get },
		{ "keys", Store_Keys },
		{ nullptr, nullptr }
	};
	luaL_newlib(L, StorageFuncs);
	lua_setglobal(L, "storage");

	static const luaL_Reg EventFuncs[] = {
		{ "_poll", Event_Poll },
		{ "clear", Event_Clear },
		{ "listen", Event_Listen },
		{ "ignore", Event_Ignore },
		{ nullptr, nullptr }
	};
	luaL_newlib(L, EventFuncs);
	lua_setglobal(L, "event");

	static const luaL_Reg InternetFuncs[] = {
		{ "get", Internet_Get },
		{ "post", Internet_Post },
		{ nullptr, nullptr }
	};
	luaL_newlib(L, InternetFuncs);
	lua_setglobal(L, "internet");
	// event.pull([sekunden]) wartet auf das naechste Ereignis: name, absender, wert, zusatz
	luaL_dostring(L,
		"function event.pull(timeout)\n"
		"  local t0 = computer.time()\n"
		"  while true do\n"
		"    local n, s, a, b = event._poll()\n"
		"    if n then return n, s, a, b end\n"
		"    if timeout and computer.time() - t0 >= timeout then return nil end\n"
		"    sleep(0.05)\n"
		"  end\n"
		"end\n");

	lua_pushcfunction(L, Comp_Print); lua_setglobal(L, "print");
	lua_pushcfunction(L, Comp_Sleep); lua_setglobal(L, "sleep");
}
