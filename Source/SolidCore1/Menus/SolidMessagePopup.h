#pragma once

#include "CoreMinimal.h"

/** An event message. A click, Enter, Esc, or F10 closes it. The page owns the id and the line. */
class FSolidMessagePopup
{
public:
	inline static constexpr const TCHAR* CloseLabel = TEXT("Close");
	/** The message is drawn a quarter larger than the other centered popups. */
	inline static constexpr float TextScale = 1.25f;

	bool IsOpen() const;
	const FString& GetText() const;
	const FString& GetId() const;

	void Show(const TCHAR* MessageId, const TCHAR* Text);
	void Close();

private:
	bool bOpen = false;
	FString MessageId;
	FString MessageText;
};
