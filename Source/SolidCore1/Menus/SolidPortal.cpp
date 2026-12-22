#include "SolidPortal.h"

#include "Engine/World.h"
#include "SolidGameMode.h"

void FSolidPortal::Open()
{
	FSolidUiPanel::Open();
	SetIndex(0);
}

bool FSolidPortal::HandlesOverlayClick() const
{
	return true;
}

bool FSolidPortal::ConfirmAfterSelect()
{
	return ChooseCurrent() && TakeChosenRow();
}

FSolidPanelResult FSolidPortal::Confirm(UWorld* LiveWorld)
{
	FSolidPanelResult Result;
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !IsOpen())
	{
		return Result;
	}

	SolidPortal::FChoice Choice;
	if (!SolidPortal::FindChoice(GetIndex(), Choice))
	{
		return Result;
	}

	const bool bTown = Choice.Place == SolidPortal::EPlace::Town;
	const bool bArrived = bTown
		? GameMode->TeleportSquadToTown(Choice.TownId)
		: GameMode->TeleportSquadToTunnelMouth(Choice.TunnelEnd);
	Result.bHideSelf = bArrived;
	return Result;
}

void FSolidPortal::SelectNumberedOption(const int32 Index)
{
	if (Index < 0 || Index >= GetRowCount())
	{
		return;
	}
	SetIndex(Index);
	RequestNumber();
}

void FSolidPortal::BuildWidget()
{
	BuildTitledList(TEXT("Portal"));
}

int32 FSolidPortal::GetRowCount() const
{
	return SolidPortal::TownCount();
}

FString FSolidPortal::GetRowLabel(const int32 Row) const
{
	SolidPortal::FChoice Choice;
	if (!SolidPortal::FindChoice(Row, Choice))
	{
		return FString();
	}
	return Choice.Name;
}
