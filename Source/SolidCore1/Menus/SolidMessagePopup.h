#pragma once

#include "CoreMinimal.h"
#include "UI/SolidUiPanel.h"

/** An event message. A click, Enter, or Esc closes it. The panel owns the id and the line. */
class FSolidMessagePopup : public FSolidUiPanel
{
public:
	inline static constexpr const TCHAR* CloseLabel = TEXT("Close");
	/** The message is drawn a quarter larger than the other centered popups. */
	inline static constexpr float TextScale = 1.25f;

	const FString& GetText() const;
	const FString& GetId() const;

	void Show(const TCHAR* MessageId, const TCHAR* Text, UWorld* LiveWorld = nullptr);
	virtual void Close() override;
	/** Enter closes this message. The manager takes the panel down. */
	virtual FSolidPanelResult Confirm(UWorld* LiveWorld) override;

protected:
	virtual void BuildWidget() override;

private:
	FString MessageId;
	FString MessageText;
	TWeakObjectPtr<UWorld> World;
};
