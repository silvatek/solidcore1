#include "SolidAutoPlay.h"

#include "Events/SolidMessages.h"
#include "Inventory/SolidInventory.h"
#include "Inventory/SolidItemType.h"
#include "Lairs/SolidLair.h"
#include "Strongholds/Furnishings/SolidStrongholdGrid.h"

namespace
{
	const SolidStrongholdGrid::FCell StandCells[] = {
		{ -1, 0 }, { 0, 0 }, { 1, 0 }, { 1, 1 },
	};

	const SolidStrongholdGrid::FCell EntranceCells[] = {
		{ 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -2, 0 },
	};
}

using FStep = FSolidAutoPlay::FStep;
using EWalk = FSolidAutoPlay::EWalk;

const FStep FSolidAutoPlay::Script[FSolidAutoPlay::ScriptCount] = {
	FStep::WalkToMarker(TEXT("Walk to Iglin Bridge encounter"), ESolidWorldChartMarkKind::Encounter, TEXT("Iglin Bridge")),
	FStep::WakeInStronghold(TEXT("Wake in the cave")),
	FStep::DisableEncounter(TEXT("Disable the Iglin Bridge encounter"), TEXT("Iglin Bridge")),
	FStep::MoveTo(TEXT("Move to the stand"), StandCells, UE_ARRAY_COUNT(StandCells)),
	FStep::CraftItem(TEXT("Craft the torch"), SolidItemType::IdTorch),
	FStep::EquipItem(TEXT("Equip the torch"), SolidItemType::IdTorch, SolidInventory::ESlot::OffHand),
	FStep::EquipItem(TEXT("Equip the sword"), SolidItemType::IdRustySword, SolidInventory::ESlot::MainHand).ClosePage(),
	FStep::MoveTo(TEXT("Move to the entrance"), EntranceCells, UE_ARRAY_COUNT(EntranceCells)),
	FStep::ExitStronghold(TEXT("Leave the cave")),
	FStep::TakePlayshot(TEXT("Take playshot")),
	FStep::WalkToMarker(TEXT("Walk to Iglin"), ESolidWorldChartMarkKind::Town, TEXT("Iglin")),
	FStep::CloseMessage(TEXT("Close the driven-out message"), SolidMessages::IdDrivenFromVillage),
	FStep::WalkToMarker(TEXT("Walk to the Iglin tunnels"), ESolidWorldChartMarkKind::LairEntrance, TEXT("Iglin tunnels")),
	FStep::EnterLair(TEXT("Enter the Iglin tunnels"), SolidLair::IdIglinTunnels, SolidLair::Entrance),
	FStep::MoveTo(TEXT("Move to the Iglin tunnels exit"), EWalk::Lair, SolidLair::IdIglinTunnels, SolidLair::Exit),
	FStep::ExitLair(TEXT("Leave the Iglin tunnels"), SolidLair::IdIglinTunnels, SolidLair::Exit),
	FStep::WalkToMarker(TEXT("Walk to Relion"), ESolidWorldChartMarkKind::Town, TEXT("Relion")),
	FStep::WalkToMarker(TEXT("Walk to Kanfold"), ESolidWorldChartMarkKind::Town, TEXT("Kanfold")),
	FStep::AimRaven(TEXT("Aim raven high behind the squad"), HighTrailPitchDeg, HighTrailArmCm),
	FStep::SelectBattlePlan(TEXT("Form Line"), TEXT("Line")),
	FStep::SelectBattlePlan(TEXT("Form Column"), TEXT("Column")),
	FStep::SelectBattlePlan(TEXT("Form Loose mob"), TEXT("Loose mob")),
	FStep::SelectBattlePlan(TEXT("Form Tight mob"), TEXT("Tight mob")),
	FStep::WalkToMarker(TEXT("Walk to Dragongate"), ESolidWorldChartMarkKind::Town, TEXT("Dragongate")),
	FStep::WalkToMarker(TEXT("Walk to the Imperious site"), ESolidWorldChartMarkKind::StrongholdSite, TEXT("Imperious")),
	FStep::ChooseStronghold(TEXT("Choose Imperious Tower"), ESolidStrongholdSize::Imperious, ESolidStrongholdType::Tower),
	FStep::WakeInStronghold(TEXT("Wake in the tower")),
	FStep::ExitStronghold(TEXT("Leave the tower")),
	FStep::BuildSquad(TEXT("Build squad Max"), TEXT("Max")),
	FStep::BuildSquad(TEXT("Build squad Morgan"), TEXT("Morgan")),
	FStep::BuildSquad(TEXT("Build squad Quinn"), TEXT("Quinn")).ClosePage(),
};
