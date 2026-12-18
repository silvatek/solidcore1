#pragma once

#include "CoreMinimal.h"

/** The two buttons under a confirmation message. OK is first. */
enum class ESolidConfirmationButton : uint8
{
	Ok,
	Cancel,
};

/** A message with OK and Cancel below it. The dialog owns whether it is open and which button is highlighted. */
class FSolidConfirmation
{
public:
	static constexpr int32 ButtonCount = 2;

	static const TCHAR* Label(ESolidConfirmationButton Button);

	bool IsOpen() const;
	const FString& GetMessage() const;
	ESolidConfirmationButton GetButton() const;

	void Open(const FString& Message);
	void Close();
	void Select(ESolidConfirmationButton Button);
	void Move(int32 Delta);

private:
	bool bOpen = false;
	ESolidConfirmationButton Button = ESolidConfirmationButton::Ok;
	FString MessageText;
};
