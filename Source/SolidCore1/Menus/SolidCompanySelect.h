#pragma once

#include "CoreMinimal.h"
#include "Game/SolidGameInstance.h"
#include "UI/SolidUiPanel.h"

/** The three buttons under the company list. OK loads the selected company. */
enum class ESolidCompanySelectButton : uint8
{
	Ok,
	New,
	Quit,
};

/**
 * The select-company page. The list holds existing companies.
 * OK, New company, and Quit are buttons. The page owns the cursor and the pick.
 */
class FSolidCompanySelect : public FSolidUiPanel
{
public:
	static constexpr int32 ButtonCount = 3;

	inline static constexpr const TCHAR* Title = TEXT("Select company");
	inline static constexpr const TCHAR* OkLabel = TEXT("OK");
	inline static constexpr const TCHAR* NewLabel = TEXT("New company");
	inline static constexpr const TCHAR* QuitLabel = TEXT("Quit");

	static const TCHAR* Label(ESolidCompanySelectButton Button);

	int32 GetCount() const;
	int32 GetIndex() const;
	ESolidCompanySelectButton GetButton() const;
	bool IsListFocused() const;
	bool IsButtonFocused() const;
	bool HasCompany() const;
	bool IsOkLit() const;
	bool IsNewLit() const;
	bool IsQuitLit() const;

	void SetRows(const TArray<FSolidCompanyListRow>& Rows);
	const TArray<FSolidCompanyListRow>& GetRows() const { return Rows; }
	/** Collects the current company list from the world. */
	static void CollectRows(UWorld* LiveWorld, TArray<FSolidCompanyListRow>& Rows);
	/** Loads the current company list. */
	void LoadRows(UWorld* LiveWorld);
	/** Reloads the open page when the list has changed. True when the rows changed. */
	bool RefreshRows(UWorld* LiveWorld);
	virtual bool Refresh(UWorld* LiveWorld) override;
	void SetCount(int32 Count);
	virtual void Move(int32 Delta) override;
	virtual void MoveGroup(int32 Delta) override;
	void SelectNumber(int32 Ordinal);
	virtual void SelectNumberedOption(int32 Ordinal) override;
	void SelectCompany(int32 Index);
	void SelectButton(ESolidCompanySelectButton Button);
	/** True when the point hits a company row or a button. A button hit is a confirm. */
	virtual bool SelectAt(float X, float Y) override;
	virtual bool SelectOptionWithText(const FString& Text) override;
	/** True once after a button click. The next ask clears it. */
	bool TakeChosen();
	/** Confirms the focused button. True when that confirm ran. Quit leaves the page up. */
	bool ConfirmButton(UWorld* LiveWorld);
	/** OK and New company ask the manager to hide the page. Quit asks the manager to quit. */
	virtual FSolidPanelResult Confirm(UWorld* LiveWorld) override;
	virtual bool HandlesOverlayClick() const override;
	virtual bool TakePendingConfirmClick() override;
	virtual bool ConfirmAfterSelect() override;

protected:
	virtual void BuildWidget() override;

private:
	enum class EGroup : uint8
	{
		List,
		Button,
	};

	void EnterButtons();
	void RefreshPage();

	TArray<FSolidCompanyListRow> Rows;
	TArray<TSharedPtr<SWidget>> ButtonWidgets;
	int32 Count = 0;
	int32 Index = INDEX_NONE;
	EGroup Group = EGroup::List;
	ESolidCompanySelectButton Button = ESolidCompanySelectButton::New;
	bool bChosen = false;
};
