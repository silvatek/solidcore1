#pragma once

#include "CoreMinimal.h"
#include "UI/SolidUiPanel.h"

class SHorizontalBox;
class SVerticalBox;

/** The two buttons under a confirmation message. OK is first. */
enum class ESolidConfirmationButton : uint8
{
	Ok,
	Cancel,
};

/** A message with OK and Cancel below it. The dialog owns the message and which button is highlighted. */
class FSolidConfirmation : public FSolidUiPanel
{
public:
	static constexpr int32 ButtonCount = 2;

	static const TCHAR* Label(ESolidConfirmationButton Button);

	const FString& GetMessage() const;
	ESolidConfirmationButton GetButton() const;

	void Open(const FString& Message);
	void Select(ESolidConfirmationButton Button);
	virtual void SelectNumberedOption(int32 Index) override;
	virtual void Move(int32 Delta) override;
	/** Selects the button under this absolute point. */
	virtual bool SelectAt(float X, float Y) override;
	virtual bool SelectOptionWithText(const FString& Text) override;
	/** Absolute centre of that button. False until the button has been laid out. */
	bool ButtonAbsoluteCenter(ESolidConfirmationButton Choice, FVector2D& OutCenter) const;
	/** True once after a button is clicked. The next ask clears it. */
	bool TakeChosen();
	/** OK asks the manager to quit. Cancel asks the manager to hide the page. */
	virtual FSolidPanelResult Confirm(UWorld* LiveWorld) override;
	virtual bool HandlesOverlayClick() const override;
	virtual bool TakePendingConfirmClick() override;
	virtual bool ConfirmAfterSelect() override;

protected:
	virtual void BuildWidget() override;

private:
	void RefreshButtons();

	ESolidConfirmationButton Button = ESolidConfirmationButton::Ok;
	bool bChosen = false;
	FString MessageText;
	TSharedPtr<SVerticalBox> Body;
	TSharedPtr<SHorizontalBox> Buttons;
	TArray<TSharedPtr<SWidget>> ButtonWidgets;
};
