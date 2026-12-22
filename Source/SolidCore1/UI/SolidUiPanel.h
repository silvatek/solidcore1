#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Widgets/SWidget.h"

class SVerticalBox;
class UWorld;

/** The mouse point and the world ray a world click uses. */
struct FSolidMouseInfo
{
	float X = 0.f;
	float Y = 0.f;
	bool bHasMouse = false;
	bool bRightDown = false;
	FVector2D Absolute = FVector2D::ZeroVector;
	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	/** True when right-mouse look is panning the camera. */
	bool IsCameraPanning() const;
};

/** A follow-up the UI Manager can perform after a panel confirms. */
enum class ESolidUiAction : uint8;

/** What the manager does after a panel confirms. */
struct FSolidPanelResult
{
	/** True when the manager should take this panel down. */
	bool bHideSelf = false;
	/** The follow-up the manager performs after this confirm. */
	ESolidUiAction Action{};
};

/**
 * The common UI panel. It owns whether the panel is open, the widget the host shows,
 * and the Close button that asks the host to take the panel down.
 * A subclass adds the state and the answers that belong to that panel.
 *
 * A numbered list of lines is the same on the main menu and on portal destination
 * selection: a title, one line per row, the selected row swaps its colours, Up and
 * Down wrap, a number key clamps, and a point selects the line under it.
 */
class FSolidUiPanel
{
public:
	virtual ~FSolidUiPanel() = default;

	bool IsOpen() const;
	virtual void Open();
	virtual void Close();
	/** The host put this panel on screen. The default does nothing. */
	virtual void AfterShow(UWorld* LiveWorld);

	/** True when this panel covers play. A panel is an overlay unless it says otherwise. */
	virtual bool IsOverlay() const;
	/** True when this panel is drawing its own pointer. The manager then leaves the bronze arrow off. */
	virtual bool HidesPointer() const;
	/** True when this panel hides the HUD chips and the battle board. */
	virtual bool HidesHud() const;
	/** True when this panel freezes camera movement. */
	virtual bool FreezesCamera() const;

	/** The widget the host puts on screen. Builds it the first time it is asked for. */
	TSharedPtr<SWidget> GetWidget();

	int32 GetIndex() const;
	virtual void Move(int32 Delta);
	/** Moves between groups on this panel. A list panel stays on its rows. */
	virtual void MoveGroup(int32 Delta);
	void SetIndex(int32 Index);
	/** True once after a row is chosen. The next ask clears it. */
	bool TakeChosenRow();
	/** Selects the row under this absolute point. */
	virtual bool SelectAt(float X, float Y);
	/** Absolute centre of that row. False until the row has been laid out. */
	bool RowAbsoluteCenter(int32 Row, FVector2D& OutCenter) const;
	/** Chooses the current row when that row can open. */
	bool ChooseCurrent();

	/** True when the point is on the Close button. */
	bool CloseContains(float X, float Y) const;

	/** Presses the button whose label is Text. True when that button is on this panel. */
	bool ClickButton(const FString& Text);

	/** Selects the option whose label is Text. True when that option is on this panel. */
	virtual bool SelectOptionWithText(const FString& Text);
	/** Selects the numbered option. The default leaves the panel unchanged. */
	virtual void SelectNumberedOption(int32 Index);
	/** Confirms this panel. The default does nothing and leaves the panel up. */
	virtual FSolidPanelResult Confirm(UWorld* LiveWorld);
	/** True when this panel handles its own overlay click. */
	virtual bool HandlesOverlayClick() const;
	/** True once after a click chose Confirm. The next ask clears it. */
	virtual bool TakePendingConfirmClick();
	/** True when the click that just selected should Confirm. */
	virtual bool ConfirmAfterSelect();
	/** True when this panel handled the key. The default handles none. */
	virtual bool HandleKey(FKey Key, UWorld* LiveWorld);
	/** Reloads the open page. True when the page changed. The default leaves the page unchanged. */
	virtual bool Refresh(UWorld* LiveWorld);
	/** Keeps the open panel current. True when the page changed. The default leaves the page unchanged. */
	virtual bool Poll(UWorld* LiveWorld, bool bDown);
	/** Follows the pointer when this panel selects on hover. True when the selection changed. */
	bool Hover(UWorld* LiveWorld);
	/**
	 * True when this world click launches this panel.
	 * Mouse holds the pointer and the pointer ray.
	 * The default is no.
	 */
	virtual bool IsLaunchClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld);
	/**
	 * True when this panel handled a world click that did not launch a panel.
	 * The default is no.
	 */
	virtual bool HandleWorldClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld);

	/** The Close button asks the host to take this panel down. */
	void SetCloseHandler(TFunction<void()> Handler);
	/** A numbered choice asks the host to confirm this panel. */
	void SetNumberHandler(TFunction<void()> Handler);

protected:
	/** A subclass builds its own widget and Close button. */
	virtual void BuildWidget();

	/** How many numbered lines this panel lists. Zero when the panel is not a list. */
	virtual int32 GetRowCount() const;
	/** The label for one row, without its number. */
	virtual FString GetRowLabel(int32 Row) const;
	/** False when that row draws the hint colour and cannot be chosen. */
	virtual bool CanOpenRow(int32 Row) const;

	/** Title, then the numbered lines, on the oak menu frame. */
	void BuildTitledList(const FString& Title);
	/** Numbered lines with no title. The furnishings panel uses this list. */
	void BuildList();
	void RefreshRows();

	void RequestClose();
	void RequestNumber();

	TSharedPtr<SWidget> Widget;
	TSharedPtr<SWidget> CloseButton;
	TSharedPtr<SVerticalBox> Rows;
	TArray<TSharedPtr<SWidget>> RowWidgets;
	bool bKeepsTitle = false;

private:
	bool bOpen = false;
	int32 RowIndex = 0;
	bool bRowChosen = false;
	/** Last hover sample. A still pointer does not fight the keys. */
	bool bHoverSampled = false;
	FVector2D HoverSample = FVector2D::ZeroVector;
	TFunction<void()> CloseHandler;
	TFunction<void()> NumberHandler;
};
