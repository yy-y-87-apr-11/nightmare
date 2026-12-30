#if WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareGameState.h"
#include "NightmareOnlineSessionSubsystem.h"
#include "NightmareFlowGameMode.h"
#include "NightmareAmmoComponent.h"
#include "NightmareInventoryComponent.h"
#include "NightmareItemInstance.h"
#include "NightmarePlayerEffectComponent.h"
#include "NightmareStaminaComponent.h"
BEGIN_DEFINE_SPEC(FNightmareNetSpec, "Nightmare.Net", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FNightmareNetSpec)
void FNightmareNetSpec::Define()
{
	Describe("All eliminated evaluation (M1/M2)", [this]()
	{
		It("empty party is not all eliminated", [this]()
		{ TestFalse(TEXT("empty"), ANightmareGameState::EvaluateAllEliminated({})); });
		It("one alive one dead is not all eliminated", [this]()
		{ TestFalse(TEXT("mixed"), ANightmareGameState::EvaluateAllEliminated({true,false})); });
		It("all dead is all eliminated", [this]()
		{ TestTrue(TEXT("all"), ANightmareGameState::EvaluateAllEliminated({true,true,true})); });
		It("single player dead is all eliminated (M3)", [this]()
		{ TestTrue(TEXT("single"), ANightmareGameState::EvaluateAllEliminated({true})); });
	});
	Describe("Team cap 4 (players + NPC)", [this]()
	{
		It("single player can take 3 NPC", [this]()
		{ TestEqual(TEXT("1+3"), ANightmareFlowGameMode::EffectiveCompanionCount(3, 1), 3); });
		It("two humans cap NPC at 2", [this]()
		{ TestEqual(TEXT("2+2"), ANightmareFlowGameMode::EffectiveCompanionCount(3, 2), 2); });
		It("four humans leave no NPC slot", [this]()
		{ TestEqual(TEXT("4+0"), ANightmareFlowGameMode::EffectiveCompanionCount(3, 4), 0); });
		It("requested 0 stays 0", [this]()
		{ TestEqual(TEXT("0"), ANightmareFlowGameMode::EffectiveCompanionCount(0, 1), 0); });
	});
	Describe("NPC refill on logout (alive leave only, 2026-12-28)", [this]()
	{
		It("alive leave mid-round refills", [this]()
		{ TestTrue(TEXT("alive"), ANightmareFlowGameMode::ShouldRefillCompanionOnLogout(true, false, 1, 2)); });
		It("dead spectator leave does not refill", [this]()
		{ TestFalse(TEXT("dead"), ANightmareFlowGameMode::ShouldRefillCompanionOnLogout(true, true, 1, 2)); });
		It("last human leaving does not refill", [this]()
		{ TestFalse(TEXT("last"), ANightmareFlowGameMode::ShouldRefillCompanionOnLogout(true, false, 0, 3)); });
		It("full team does not refill", [this]()
		{ TestFalse(TEXT("full"), ANightmareFlowGameMode::ShouldRefillCompanionOnLogout(true, false, 2, 2)); });
		It("menu phase does not refill", [this]()
		{ TestFalse(TEXT("menu"), ANightmareFlowGameMode::ShouldRefillCompanionOnLogout(false, false, 1, 2)); });
	});
	Describe("Room keyword filter (widened search, local filter)", [this]()
	{
		It("empty filter matches all Nightmare rooms", [this]()
		{ TestTrue(TEXT("empty"), UNightmareOnlineSessionSubsystem::RoomMatchesKeyword(TEXT("房間A"), TEXT("Nightmare"), TEXT(""))); });
		It("keyword matches case-insensitively", [this]()
		{ TestTrue(TEXT("kw"), UNightmareOnlineSessionSubsystem::RoomMatchesKeyword(TEXT("房間A"), TEXT("Takumi"), TEXT("takumi"))); });
		It("room name matches", [this]()
		{ TestTrue(TEXT("name"), UNightmareOnlineSessionSubsystem::RoomMatchesKeyword(TEXT("Takumi房"), TEXT("Nightmare"), TEXT("Takumi"))); });
		It("non-matching keyword is filtered out", [this]()
		{ TestFalse(TEXT("no"), UNightmareOnlineSessionSubsystem::RoomMatchesKeyword(TEXT("房間A"), TEXT("Nightmare"), TEXT("xyz"))); });
	});
	Describe("Inventory slot-state replication mirror", [this]()
	{
		It("add/use mirror into slot states and rebuild on the client copy", [this]()
		{
			UNightmareInventoryComponent* Host = NewObject<UNightmareInventoryComponent>();
			FNightmareItemDef Def;
			Def.ItemId = TEXT("NetMed");
			Def.MaxUses = 2;
			Def.EffectType = ENightmareItemEffectType::Stamina;
			Def.StaminaDeltaOnUse = 30.0f;
			UNightmareItemInstance* Item = NewObject<UNightmareItemInstance>(Host);
			Item->InitializeFromDef(Def);
			TestEqual(TEXT("slot"), Host->TryAddItem(Item), 0);
			TestTrue(TEXT("state occupied"), Host->GetSlotStates()[0].bOccupied);
			TestEqual(TEXT("state uses"), Host->GetSlotStates()[0].RemainingUses, 2);

			UNightmareStaminaComponent* Stamina = NewObject<UNightmareStaminaComponent>();
			Stamina->ResetStamina();
			Stamina->ApplyDelta(-100.0f);
			const float Before = Stamina->GetCurrentStamina();
			TestTrue(TEXT("use"), Host->TryUseSlot(0, Stamina, nullptr));
			TestTrue(TEXT("stamina healed"), Stamina->GetCurrentStamina() > Before);
			TestEqual(TEXT("state uses after use"), Host->GetSlotStates()[0].RemainingUses, 1);

			UNightmareInventoryComponent* Client = NewObject<UNightmareInventoryComponent>();
			Client->AdoptSlotStates(Host->GetSlotStates());
			TestEqual(TEXT("client occupied"), Client->CountOccupied(), 1);
			TestTrue(TEXT("client item"), Client->GetSlotItem(0) != nullptr);
			if (Client->GetSlotItem(0))
			{
				TestEqual(TEXT("client item id"), Client->GetSlotItem(0)->GetItemId(), FName(TEXT("NetMed")));
				TestEqual(TEXT("client uses"), Client->GetSlotItem(0)->GetRemainingUses(), 1);
			}
			Host->ClearAll();
			TestFalse(TEXT("cleared state"), Host->GetSlotStates()[0].bOccupied);
		});
	});
	Describe("Ammo and effect state (replicated fields)", [this]()
	{
		It("magazine consume/reload cycle", [this]()
		{
			UNightmareAmmoComponent* Ammo = NewObject<UNightmareAmmoComponent>();
			Ammo->ResetAmmo();
			TestTrue(TEXT("consume"), Ammo->TryConsumeRound());
			TestEqual(TEXT("ammo 7"), Ammo->GetAmmoInMagazine(), 7);
			TestTrue(TEXT("reload start"), Ammo->TryStartReload());
			TestFalse(TEXT("no fire while reloading"), Ammo->TryConsumeRound());
			Ammo->TickAmmo(10.0f);
			TestEqual(TEXT("ammo full"), Ammo->GetAmmoInMagazine(), 8);
			TestFalse(TEXT("not reloading"), Ammo->IsReloading());
		});
		It("speed effect state for OnRep movement apply", [this]()
		{
			UNightmarePlayerEffectComponent* Effects = NewObject<UNightmarePlayerEffectComponent>();
			Effects->ApplySpeedEffect(1.5f, 6.0f);
			TestTrue(TEXT("speed active"), Effects->HasActiveSpeedEffect());
			TestTrue(TEXT("speed remaining"), Effects->GetSpeedTimeRemaining() > 5.9f);
		});
	});
	Describe("Room code + server keyword filter", [this]()
	{
		It("generated code is 6 chars from the unambiguous alphabet", [this]()
		{
			for (int32 i = 0; i < 50; ++i)
			{
				const FString Code = UNightmareOnlineSessionSubsystem::GenerateRoomCode();
				TestEqual(TEXT("len"), Code.Len(), 6);
				TestTrue(TEXT("valid"), UNightmareOnlineSessionSubsystem::IsValidRoomCode(Code));
			}
		});
		It("normalize strips spaces/dashes and uppercases", [this]()
		{
			TestEqual(TEXT("norm"), UNightmareOnlineSessionSubsystem::NormalizeRoomCode(TEXT(" ab-cd 23 ")), FString(TEXT("ABCD23")));
			TestTrue(TEXT("valid after norm"), UNightmareOnlineSessionSubsystem::IsValidRoomCode(TEXT("ab-cd23")));
		});
		It("rejects wrong length and ambiguous chars", [this]()
		{
			TestFalse(TEXT("short"), UNightmareOnlineSessionSubsystem::IsValidRoomCode(TEXT("ABC23")));
			TestFalse(TEXT("zero/O"), UNightmareOnlineSessionSubsystem::IsValidRoomCode(TEXT("ABC2O0")));
			TestFalse(TEXT("empty"), UNightmareOnlineSessionSubsystem::IsValidRoomCode(TEXT("")));
		});
		It("local code match is normalized (fallback stage)", [this]()
		{
			TestTrue(TEXT("match"), UNightmareOnlineSessionSubsystem::RoomCodeMatches(TEXT("K7QX2M"), TEXT(" k7-qx2m ")));
			TestFalse(TEXT("mismatch"), UNightmareOnlineSessionSubsystem::RoomCodeMatches(TEXT("K7QX2M"), TEXT("ABC234")));
			TestFalse(TEXT("empty wanted"), UNightmareOnlineSessionSubsystem::RoomCodeMatches(TEXT("K7QX2M"), TEXT("")));
		});
		It("server keyword filter defaults to Nightmare", [this]()
		{
			TestEqual(TEXT("empty->default"), UNightmareOnlineSessionSubsystem::ServerKeywordFilterValue(TEXT("  ")), FString(TEXT("Nightmare")));
			TestEqual(TEXT("trimmed"), UNightmareOnlineSessionSubsystem::ServerKeywordFilterValue(TEXT(" Takumi ")), FString(TEXT("Takumi")));
		});
	});
	Describe("Join failure reasons are shown to the player", [this]()
	{
		It("full room", [this]()
		{ TestTrue(TEXT("full"), UNightmareOnlineSessionSubsystem::JoinFailureText(1).Contains(TEXT("已滿"))); });
		It("missing room", [this]()
		{ TestTrue(TEXT("gone"), UNightmareOnlineSessionSubsystem::JoinFailureText(2).Contains(TEXT("不存在"))); });
		It("address/NAT failure", [this]()
		{ TestTrue(TEXT("nat"), UNightmareOnlineSessionSubsystem::JoinFailureText(3).Contains(TEXT("位址"))); });
	});
}
#endif
