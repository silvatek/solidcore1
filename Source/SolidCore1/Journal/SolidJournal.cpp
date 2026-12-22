#include "SolidJournal.h"
#include "SolidGameInstance.h"
#include "SolidGameMode.h"
#include "SolidGameState.h"
#include "Events/SolidEvents.h"
#include "Events/SolidMessages.h"
#include "UI/SolidUiTheme.h"
#include "Lairs/SolidLair.h"
#include "SolidSight.h"
#include "SolidStronghold.h"
#include "SolidWorldTime.h"
#include "UI/SolidUiLook.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void USolidJournal::Remember(
	const FSolidWorldTime::FStamp& When,
	const EJournalType Type,
	const FString& Text,
	const int32 EventIndex)
{
	if (Entries.Num() >= MaxEntries)
	{
		Entries.RemoveAt(0);
	}

	FJournalEntry Entry;
	Entry.Type = Type;
	Entry.Year = When.Year;
	Entry.Day = When.Day;
	Entry.MinuteOfSession = When.MinuteOfSession;
	Entry.EventIndex = EventIndex;
	FString Shown = Text;
	if (Type == EJournalType::Event
		&& EventIndex >= 0
		&& EventIndex < SolidEvents::DefinitionCount)
	{
		const SolidEvents::FEvent& Event = SolidEvents::StoryEvents[EventIndex];
		Shown = Event.Name;
		const FString Detail = Describe(Event);
		if (!Detail.IsEmpty())
		{
			Shown += TEXT("\n");
			Shown += Detail;
		}
	}
	Entry.Text = Shown;
	Entries.Add(Entry);

	USolidGameState* State = Cast<USolidGameState>(GetOuter());
	USolidGameInstance* Game = State ? Cast<USolidGameInstance>(State->GetOuter()) : nullptr;
	if (!Game)
	{
		return;
	}

	FString Escaped;
	Escaped.Reserve(Shown.Len());
	for (const TCHAR Character : Shown)
	{
		switch (Character)
		{
		case TEXT('\\'):
		case TEXT('"'):
			Escaped.AppendChar(TEXT('\\'));
			Escaped.AppendChar(Character);
			break;
		case TEXT('\n'):
			Escaped.Append(TEXT("\\n"));
			break;
		case TEXT('\r'):
			Escaped.Append(TEXT("\\r"));
			break;
		default:
			Escaped.AppendChar(Character);
			break;
		}
	}
	Game->PostJournalEntry(FString::Printf(
		TEXT("{\"type\":\"%s\",\"year\":%d,\"day\":%d,\"minuteOfSession\":%d,\"eventIndex\":%d,\"text\":\"%s\"}"),
		JournalTypeName(Type),
		Entry.Year,
		Entry.Day,
		Entry.MinuteOfSession,
		Entry.EventIndex,
		*Escaped));
}

void USolidJournal::RememberStronghold(const FSolidWorldTime::FStamp& When, const bool bEnter)
{
	Remember(
		When,
		EJournalType::Stronghold,
		bEnter ? FString(SolidStronghold::EnterLabel) : FString(SolidStronghold::ExitLabel));
}

void USolidJournal::RememberLair(const FSolidWorldTime::FStamp& When, const bool bEnter)
{
	Remember(When, EJournalType::Lair, SolidLair::VisitJournalText(bEnter));
}

FString USolidJournal::Describe(const SolidEvents::FEvent& Event)
{
	FString Text;
	const int32 ChangeCount = FMath::Min(Event.ChangeCount, SolidEvents::MaxChangesPerEvent);
	for (int32 Index = 0; Index < ChangeCount; ++Index)
	{
		const SolidEvents::FChange& Change = Event.Changes[Index];
		FString Part;
		switch (Change.Kind)
		{
		case SolidEvents::EChange::EnableSight:
			Part = FString::Printf(TEXT("%s enabled"), SolidSight::Label(Change.Sight));
			break;
		case SolidEvents::EChange::CaptainTitle:
			Part = FString::Printf(TEXT("Title %s"), CaptainTitleName(Change.Title));
			break;
		case SolidEvents::EChange::RepairBridge:
			Part = TEXT("Iglin bridge repaired");
			break;
		case SolidEvents::EChange::EnableCave:
			Part = TEXT("Cave enabled");
			break;
		case SolidEvents::EChange::ClearInventory:
			Part = TEXT("Inventory cleared");
			break;
		case SolidEvents::EChange::ClearAllFog:
			Part = TEXT("Fog cleared");
			break;
		case SolidEvents::EChange::EnableStrongholdSize:
			Part = FString::Printf(TEXT("%s size unlocked"), SolidStronghold::SizeName(Change.StrongholdSize));
			break;
		case SolidEvents::EChange::EnableLair:
			if (const TCHAR* LairName = SolidLair::NameFor(Change.LairId))
			{
				Part = FString::Printf(TEXT("%s enabled"), LairName);
			}
			break;
		case SolidEvents::EChange::EnableBattlePlan:
			if (Change.BattlePlanName && Change.BattlePlanName[0])
			{
				Part = FString::Printf(TEXT("%s enabled"), Change.BattlePlanName);
			}
			break;
		case SolidEvents::EChange::DisableBattlePlan:
			if (Change.BattlePlanName && Change.BattlePlanName[0])
			{
				Part = FString::Printf(TEXT("%s disabled"), Change.BattlePlanName);
			}
			break;
		case SolidEvents::EChange::ShowMessage:
			if (const TCHAR* MessageText = SolidMessages::TextFor(Change.MessageId))
			{
				Part = MessageText;
			}
			break;
		case SolidEvents::EChange::AddCompanion:
			if (Change.CompanionName && Change.CompanionName[0])
			{
				Part = FString::Printf(TEXT("%s joins"), Change.CompanionName);
			}
			break;
		case SolidEvents::EChange::MaxSquadSize:
		{
			const int32 Count = FMath::Clamp(Change.SquadSize, 0, SolidEvents::RosterCount);
			FString Names;
			for (int32 Slot = 0; Slot < Count; ++Slot)
			{
				if (Slot > 0)
				{
					Names += TEXT(", ");
				}
				Names += SolidEvents::RosterName(Slot);
			}
			if (Names.IsEmpty())
			{
				Part = FString::Printf(TEXT("Squad %d"), Count);
			}
			else
			{
				Part = FString::Printf(TEXT("Squad %d: %s"), Count, *Names);
			}
			break;
		}
		default:
			break;
		}

		if (Part.IsEmpty())
		{
			continue;
		}
		if (!Text.IsEmpty())
		{
			Text += TEXT(". ");
		}
		Text += Part;
	}
	return Text;
}

void USolidJournal::WrapText(
	const FString& Text,
	const float MaxWidth,
	TFunctionRef<float(const FString&)> Measure,
	TArray<FString>& OutLines)
{
	OutLines.Reset();
	if (Text.IsEmpty())
	{
		return;
	}
	if (MaxWidth <= 0.f)
	{
		OutLines.Add(Text);
		return;
	}

	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "), true);

	FString Line;
	auto Commit = [&OutLines, &Line]()
	{
		if (!Line.IsEmpty())
		{
			OutLines.Add(Line);
			Line.Reset();
		}
	};

	for (const FString& Word : Words)
	{
		if (Word.IsEmpty())
		{
			continue;
		}

		if (!Line.IsEmpty() && Measure(Line + TEXT(" ") + Word) <= MaxWidth)
		{
			Line += TEXT(" ");
			Line += Word;
			continue;
		}

		Commit();
		if (Measure(Word) <= MaxWidth)
		{
			Line = Word;
			continue;
		}

		FString Piece;
		for (int32 CharIndex = 0; CharIndex < Word.Len(); ++CharIndex)
		{
			FString Trial = Piece;
			Trial.AppendChar(Word[CharIndex]);
			if (!Piece.IsEmpty() && Measure(Trial) > MaxWidth)
			{
				OutLines.Add(Piece);
				Piece.Reset();
				Piece.AppendChar(Word[CharIndex]);
			}
			else
			{
				Piece = MoveTemp(Trial);
			}
		}
		Line = MoveTemp(Piece);
	}

	Commit();
}

void USolidJournal::CollectRows(TArray<FRow>& OutRows) const
{
	CollectRows(Entries, OutRows);
}

void USolidJournal::CollectRows(const TArray<FJournalEntry>& Lines, TArray<FRow>& OutRows) const
{
	OutRows.Reset();
	OutRows.Add({ ERowKind::Title, FString(), FString(Title) });
	OutRows.Add({ ERowKind::Heading, FString(TimeHeading), FString(SummaryHeading) });

	if (Lines.Num() <= 0)
	{
		OutRows.Add({ ERowKind::Empty, FString(), FString(EmptyText) });
	}
	else
	{
		const FSolidWorldTime Clock;
		for (const FJournalEntry& Entry : Lines)
		{
			FString Text;
			FString Detail;
			if (!Entry.Text.Split(TEXT("\n"), &Text, &Detail))
			{
				Text = Entry.Text;
			}
			if (Text.IsEmpty())
			{
				continue;
			}

			FSolidWorldTime::FStamp Stamp;
			Stamp.Year = Entry.Year;
			Stamp.Day = Entry.Day;
			Stamp.MinuteOfSession = Entry.MinuteOfSession;
			OutRows.Add({ ERowKind::Entry, Clock.Format(Stamp), Text });
			if (!Detail.IsEmpty())
			{
				OutRows.Add({ ERowKind::Detail, FString(), Detail });
			}
		}
	}

}

void FSolidJournal::SetRows(const TArray<USolidJournal::FRow>& InRows)
{
	Rows = InRows;
	Widget.Reset();
	if (IsOpen())
	{
		BuildWidget();
	}
}

void FSolidJournal::CollectRows(UWorld* LiveWorld, TArray<USolidJournal::FRow>& Rows)
{
	USolidGameState* State = nullptr;
	if (LiveWorld)
	{
		if (const ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
		{
			State = GameMode->GetConfiguration();
		}
	}
	if (!State)
	{
		State = NewObject<USolidGameState>();
	}
	if (State->bJournalFromProxy)
	{
		State->GetJournal()->CollectRows(State->JournalEntries, Rows);
	}
	else
	{
		State->GetJournal()->CollectRows(Rows);
	}
}

void FSolidJournal::LoadRows(UWorld* LiveWorld)
{
	if (LiveWorld)
	{
		if (USolidGameInstance* Game = LiveWorld->GetGameInstance<USolidGameInstance>())
		{
			Game->RequestJournal();
		}
	}

	TArray<USolidJournal::FRow> Collected;
	CollectRows(LiveWorld, Collected);
	SetRows(Collected);
}

bool FSolidJournal::Refresh(UWorld* LiveWorld)
{
	return RefreshRows(LiveWorld);
}

bool FSolidJournal::RefreshRows(UWorld* LiveWorld)
{
	if (!IsOpen())
	{
		return false;
	}

	TArray<USolidJournal::FRow> Collected;
	CollectRows(LiveWorld, Collected);
	if (Collected.Num() == Rows.Num())
	{
		bool bSame = true;
		for (int32 Index = 0; Index < Collected.Num(); ++Index)
		{
			if (Collected[Index].Kind != Rows[Index].Kind
				|| Collected[Index].Stamp != Rows[Index].Stamp
				|| Collected[Index].Text != Rows[Index].Text)
			{
				bSame = false;
				break;
			}
		}
		if (bSame)
		{
			return false;
		}
	}

	SetRows(Collected);
	return true;
}

void FSolidJournal::BuildWidget()
{
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	const FSlateFontInfo Font = SolidUiLook::Font();
	float StampWidth = 0.f;
	const bool bMeasure = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer() != nullptr;
	TSharedPtr<FSlateFontMeasure> Measure;
	if (bMeasure)
	{
		Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	}
	for (const USolidJournal::FRow& Row : Rows)
	{
		if (Row.Stamp.IsEmpty())
		{
			continue;
		}
		const float Width = Measure.IsValid()
			? Measure->Measure(Row.Stamp, Font).X
			: static_cast<float>(Row.Stamp.Len() * 8);
		StampWidth = FMath::Max(StampWidth, Width);
	}

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	FString Hint;
	for (const USolidJournal::FRow& Row : Rows)
	{
		if (Row.Kind == USolidJournal::ERowKind::Title)
		{
			Body->AddSlot()
				.AutoHeight()
				.Padding(FMargin(0.f, 0.f, 0.f, 12.f))
				[
					SolidUiLook::Line(Row.Text.IsEmpty() ? FString(USolidJournal::Title) : Row.Text, Palette.Title, SolidUiLook::TitleFont())
				];
			continue;
		}
		if (Row.Kind == USolidJournal::ERowKind::Hint)
		{
			Hint = Row.Text;
			continue;
		}

		const FLinearColor Color = Row.Kind == USolidJournal::ERowKind::Heading ? Palette.Title : Palette.Ink;
		TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
		if (StampWidth > 0.f)
		{
			Line->AddSlot()
				.AutoWidth()
				.Padding(FMargin(0.f, 0.f, USolidJournal::ColumnGap, 0.f))
				[
					SNew(SBox)
					.WidthOverride(StampWidth)
					[
						SolidUiLook::Line(Row.Stamp, Color, Font)
					]
				];
		}
		Line->AddSlot()
			.FillWidth(1.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Row.Text.IsEmpty() ? TEXT(" ") : Row.Text))
				.Font(Font)
				.ColorAndOpacity(Color)
				.AutoWrapText(true)
			];
		Body->AddSlot()
			.AutoHeight()
			.Padding(FMargin(0.f, 0.f, 0.f, USolidJournal::LineGap))
			[
				Line
			];
	}
	if (!Hint.IsEmpty())
	{
		Body->AddSlot()
			.AutoHeight()
			.Padding(FMargin(0.f, 12.f, 0.f, 0.f))
			[
				SolidUiLook::Line(Hint, Palette.Hint, Font)
			];
	}

	TSharedRef<SButton> Close = SolidUiLook::SelectedButton(
		CloseLabel,
		FOnClicked::CreateLambda([this]()
		{
			RequestClose();
			return FReply::Handled();
		}));
	CloseButton = Close;
	Body->AddSlot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		.Padding(FMargin(0.f, 16.f, 0.f, 0.f))
		[
			SNew(SBox)
			.MinDesiredWidth(96.f)
			.HeightOverride(36.f)
			[
				Close
			]
		];
	Widget = SolidUiLook::MenuPanel(Body);
}
