#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

/**
 * The common UI panel. It owns whether the panel is open, the widget the host shows,
 * and the Close button that asks the host to take the panel down.
 * A subclass adds the state and the answers that belong to that panel.
 */
class FSolidUiPanel
{
public:
	virtual ~FSolidUiPanel() = default;

	bool IsOpen() const;
	void Open();
	void Close();

	/** The widget the host puts on screen. Builds it the first time it is asked for. */
	TSharedPtr<SWidget> GetWidget();

	/** True when the point is on the Close button. */
	bool CloseContains(float X, float Y) const;

	/** Presses the button whose label is Text. True when that button is on this panel. */
	bool ClickButton(const FString& Text);

	/** The Close button asks the host to take this panel down. */
	void SetCloseHandler(TFunction<void()> Handler);

protected:
	/** A subclass builds its own widget and Close button. */
	virtual void BuildWidget();

	void RequestClose();

	TSharedPtr<SWidget> Widget;
	TSharedPtr<SWidget> CloseButton;

private:
	bool bOpen = false;
	TFunction<void()> CloseHandler;
};
