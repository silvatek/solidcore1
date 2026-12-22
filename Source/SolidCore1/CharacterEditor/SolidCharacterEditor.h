#pragma once

#include "CoreMinimal.h"
#include "Company/SolidCompany.h"
#include "UI/SolidUiPanel.h"

class ASolidCharacterStage;
class UWorld;

/** One slider track in the character-editor panel. */
struct FSolidSliderBar
{
	float X = 0.f;
	float Y = 0.f;
	float W = 0.f;
	float H = 0.f;

	bool Contains(const float PointX, const float PointY) const
	{
		return PointX >= X && PointX <= X + W && PointY >= Y && PointY <= Y + H;
	}
};

/** Label on the left, track on the right. A label click selects. A track click sets the value. */
struct FSolidSliderRow
{
	int32 Slider = 0;
	float X = 0.f;
	float Y = 0.f;
	float H = 0.f;
	FSolidSliderBar Bar;
};

enum class ESolidSliderHit : uint8
{
	None,
	Label,
	Bar,
};

struct FSolidSliderHit
{
	int32 Slider = INDEX_NONE;
	ESolidSliderHit Kind = ESolidSliderHit::None;
};

/** Text and slider geometry for the F10 character editor. The stage itself is a world actor. */
namespace SolidCharacterEditor
{
	inline constexpr float SliderBarWidth = 160.f;
	inline constexpr float SliderBarGap = 16.f;

	/** Move Index by Delta and wrap inside Count. Count of 0 stays at 0. */
	int32 WrapIndex(int32 Index, int32 Delta, int32 Count);

	/**
	 * Name, vocation, height, build, gender, the other body channels, and shirt, trouser, and skin numbers.
	 * The closing lines are the left/right, up/down, page up/page down, and F10 hints.
	 */
	void Describe(const FSolidCompanion& Companion, TArray<FString>& OutLines);

	/** Space in the character editor. Skeleton mode asks for the body, and the body asks for the skeleton. */
	FString SkeletonHint(bool bSkeleton);

	/** Degrees added to the preview yaw for one Home or End press. Home is clockwise on screen. */
	inline constexpr float TurnStepDegrees = 15.f;

	/** Negative yaw is clockwise as you look at the figure. */
	inline float TurnYawDelta(const bool bClockwise)
	{
		return bClockwise ? -TurnStepDegrees : TurnStepDegrees;
	}

	FString TurnClockwiseHint();
	FString TurnAnticlockwiseHint();

	/** Height, Build, and Gender lines are the three sliders. Anything else is INDEX_NONE. */
	int32 SliderForLine(const FString& Line);

	/** Place a track to the right of the text column, the full height of that line. */
	FSolidSliderRow MakeSliderRow(int32 Slider, float LabelX, float LineY, float LineH, float TextRight);

	/** Bar hits win over the label. A point left of the track on that line selects the slider. */
	FSolidSliderHit HitSliders(const FSolidSliderRow* Rows, int32 Count, float X, float Y);

	/** 0 at the left of the track, 1 at the right. */
	float BarFraction(const FSolidSliderBar& Bar, float X);
}

/** The character editor page. It owns whether it is open, the companion, the slider, and the skeleton. */
class FSolidCharacterEditor : public FSolidUiPanel
{
public:
	int32 GetCompanionIndex() const;
	void MoveCompanion(int32 Delta, int32 Count);
	int32 GetSlider() const;
	void MoveSlider(int32 Delta);
	void SetSlider(int32 Value);
	bool IsSkeleton() const;
	void SetSkeleton(bool bShow);
	/** Name of the bone under the pointer. Empty hides the tip. */
	void SetSkeletonBoneTip(const FString& Tip);
	const FString& GetSkeletonBoneTip() const { return SkeletonBoneTip; }
	/** Reads the shown companion, then rebuilds the page. */
	bool Refresh(UWorld* LiveWorld);
	/** Refreshes the page, levels the camera, and updates the pointer. True when the page changed. */
	virtual bool Poll(UWorld* LiveWorld, bool bDown) override;
	/** Keeps the view level while this editor is open. */
	void LevelCamera(UWorld* LiveWorld);
	/** Spawns the stage while this editor is open, and destroys it when the editor closes. */
	void SyncStage(UWorld* LiveWorld);
	ASolidCharacterStage* GetStage() const;
	/** Space. Switches the preview between the body and the skeleton. */
	void ToggleSkeleton(UWorld* LiveWorld);
	void TurnClockwise();
	void TurnAnticlockwise();
	/** Hover names a bone. A press selects or sets a slider. A drag changes that slider. */
	void UpdatePointer(UWorld* LiveWorld, bool bDown);
	void ApplySliderFraction(UWorld* LiveWorld, int32 Slider, float Fraction);
	bool Press(float X, float Y, int32& OutSlider, bool& bBar, float& OutFraction);
	bool Drag(float X, int32& OutSlider, float& OutFraction);
	void EndDrag();
	bool IsDragging() const;

	virtual void Open() override;
	virtual void Close() override;
	virtual void AfterShow(UWorld* LiveWorld) override;
	virtual void Move(int32 Delta) override;
	virtual bool HandleKey(FKey Key, UWorld* LiveWorld) override;
	virtual bool HidesHud() const override;
	virtual bool FreezesCamera() const override;

protected:
	virtual void BuildWidget() override;

private:
	void PointerAbsolute(float& X, float& Y) const;
	float BarFractionAt(int32 Slider, float X) const;
	void NudgeSlider(UWorld* LiveWorld, int32 Direction);
	void StepCompanion(UWorld* LiveWorld, int32 Delta);
	void PushBodyToSquad(UWorld* LiveWorld, const FString& Name, float Height, float Build, float Gender);

	int32 CompanionIndex = 0;
	int32 Slider = 0;
	bool bSkeleton = false;
	FString SkeletonBoneTip;
	bool bDragging = false;
	int32 DragSlider = INDEX_NONE;
	bool bPointerWasDown = false;
	TArray<FString> Lines;
	float SliderFraction[3] = { 0.f, 0.f, 0.f };
	TArray<TSharedPtr<SWidget>> LabelWidgets;
	TArray<TSharedPtr<SWidget>> BarWidgets;
	TWeakObjectPtr<ASolidCharacterStage> Stage;
	TWeakObjectPtr<UWorld> HostWorld;
};
