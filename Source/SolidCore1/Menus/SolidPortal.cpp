#include "SolidPortal.h"

bool FSolidPortal::IsOpen() const
{
	return bOpen;
}

int32 FSolidPortal::GetIndex() const
{
	return Index;
}

void FSolidPortal::Open()
{
	bOpen = true;
	Index = 0;
}

void FSolidPortal::Close()
{
	bOpen = false;
}

void FSolidPortal::Move(const int32 Delta)
{
	Index = SolidPortal::WrapIndex(Index, Delta);
}

void FSolidPortal::SetIndex(const int32 NewIndex)
{
	const int32 Count = SolidPortal::TownCount();
	if (Count <= 0)
	{
		Index = 0;
		return;
	}
	Index = FMath::Clamp(NewIndex, 0, Count - 1);
}
