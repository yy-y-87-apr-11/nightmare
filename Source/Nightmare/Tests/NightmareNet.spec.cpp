#if WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NightmareGameState.h"
#include "NightmareOnlineSessionSubsystem.h"
#include "NightmareFlowGameMode.h"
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
