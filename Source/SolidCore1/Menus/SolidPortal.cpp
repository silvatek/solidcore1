#include "SolidPortal.h"

void FSolidPortal::Open()
{
	FSolidUiPanel::Open();
	SetIndex(0);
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
