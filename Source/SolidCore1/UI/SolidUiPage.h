#pragma once

#include "CoreMinimal.h"

/**
 * The common UI page. It owns whether the page is open.
 * A subclass adds the state and the answers that belong to that page.
 */
class FSolidUiPage
{
public:
	virtual ~FSolidUiPage() = default;

	bool IsOpen() const;
	void Open();
	void Close();

private:
	bool bOpen = false;
};
