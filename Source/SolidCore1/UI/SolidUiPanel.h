#pragma once

#include "CoreMinimal.h"

/**
 * The common UI panel. It owns whether the panel is open.
 * A subclass adds the state and the answers that belong to that panel.
 */
class FSolidUiPanel
{
public:
	virtual ~FSolidUiPanel() = default;

	bool IsOpen() const;
	void Open();
	void Close();

private:
	bool bOpen = false;
};
