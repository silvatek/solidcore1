#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Strongholds/SolidStronghold.h"
#include "UI/SolidUiPanel.h"
#include "Widgets/SWidget.h"

/**
 * The company stronghold's name sign.
 * The board is one line, the stronghold's name. The pole and the board match a town sign.
 * Pure logic — no actor spawning (safe for automation).
 */
namespace SolidNameSigns
{
	inline constexpr int32 MaxCharacters = 24;
	/** Past the frame edge, before half the board. The board's near edge stays this far clear. */
	inline constexpr float StepCm = 80.f;

	/**
	 * The typed name, trimmed, at most MaxCharacters.
	 * Empty when nothing is left. That result is not kept.
	 */
	FString Keep(const FString& Typed);

	/**
	 * Letters, digits, space, and Backspace change the line.
	 * A letter past MaxCharacters is dropped. Enter and Esc are not edits.
	 * @return True when Line changed.
	 */
	bool ApplyKey(FString& Line, const FKey& Key, bool bUpper);

	/** Width of the one-line board. The same measure a town sign uses for a line. */
	float BoardWidthCm(const FString& Name);

	/** One line of glyphs, plus the padding a town board uses around its text. */
	float BoardHeightCm();

	/**
	 * Pole position in the exterior actor's centimetres.
	 * A step past the frame edge, then half the board, so the board clears the opening.
	 */
	FVector PoleLocalCm(const FSolidNameSignPlace& Place, const FString& Name);

	/** Where the pole stands in the world, and the yaw that turns the board toward the grass. */
	struct FWorldPlace
	{
		FVector2D XY = FVector2D::ZeroVector;
		float YawDeg = 0.f;
	};

	/**
	 * The name sign for this stronghold.
	 * The exterior yaw turns the type's place into world centimetres.
	 */
	FWorldPlace WorldPlace(
		const FSolidStronghold& Stronghold,
		const USolidWorldChart* Map,
		FVector2D WorldMinXY = FVector2D(-1.f, -1.f),
		FVector2D WorldMaxXY = FVector2D(1.f, 1.f));

	/** The sign stands at the company stronghold. One the company has left does not get one. */
	inline bool StandsFor(const FSolidStronghold* Active, const FSolidStronghold* Candidate)
	{
		return Active && Candidate && Active == Candidate;
	}

	inline constexpr const TCHAR* ConfirmLabel = TEXT("Confirm");
	inline constexpr const TCHAR* CancelLabel = TEXT("Cancel");
}

/** The stronghold name page. It owns the title, the draft, Confirm, and Cancel. */
class FSolidStrongholdName : public FSolidUiPanel
{
public:
	const FString& GetTitle() const;
	const FString& GetDraft() const;
	FString& GetDraft();

	void Open(const FString& Current);
	virtual void Close() override;
	/** One edit key. Shift and caps choose a letter's case. Digits ignore that. */
	void Type(const FKey& Key, bool bUpper);
	/**
	 * Trim the draft and close the page.
	 * OutKept is the name to write when this returns true. An empty trim is not a name.
	 */
	bool Accept(FString& OutKept);
	/** True once after Confirm. The next ask clears it. */
	bool TakeConfirm();
	/** Keeps the draft name on the stronghold. The manager takes the page down. */
	virtual FSolidPanelResult Confirm(UWorld* LiveWorld) override;
	virtual bool HandlesOverlayClick() const override;
	virtual bool TakePendingConfirmClick() override;
	virtual bool ConfirmAfterSelect() override;

	virtual bool SelectAt(float X, float Y) override;
	/** A letter, digit, space, or Backspace while this page is open. */
	virtual bool HandleKey(FKey Key, UWorld* LiveWorld) override;
	/** True when the pointer ray hits the stronghold name sign. The panel then opens on that name. */
	virtual bool IsLaunchClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld) override;

protected:
	virtual void BuildWidget() override;

private:
	FString Title;
	FString Draft;
	bool bConfirmChosen = false;
	/** This page hears a key once per frame. Shift and the plain chord can both match. */
	FKey KeySeen;
	uint64 KeyFrame = 0;
	TSharedPtr<SWidget> ConfirmButton;
	TSharedPtr<SWidget> CancelButton;
};
