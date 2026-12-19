#pragma once

#include "CoreMinimal.h"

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
class FSolidCompanySelect
{
public:
	static constexpr int32 ButtonCount = 3;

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

	void SetCount(int32 Count);
	void Move(int32 Delta);
	void MoveGroup(int32 Delta);
	void SelectNumber(int32 Ordinal);
	void SelectCompany(int32 Index);
	void SelectButton(ESolidCompanySelectButton Button);

private:
	enum class EGroup : uint8
	{
		List,
		Button,
	};

	void EnterButtons();

	int32 Count = 0;
	int32 Index = INDEX_NONE;
	EGroup Group = EGroup::List;
	ESolidCompanySelectButton Button = ESolidCompanySelectButton::New;
};
