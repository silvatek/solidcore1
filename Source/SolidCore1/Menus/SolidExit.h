#pragma once

#include "CoreMinimal.h"

class APlayerController;
class UWorld;

/** Quitting after the player confirms Exit Game. */
namespace SolidExit
{
	inline const TCHAR* Prompt()
	{
		return TEXT("Exit the game?");
	}

	struct FRequest
	{
		bool bQuitGame = false;
		bool bCloseEditor = false;
	};

	/** Yes. bInEditor is play in editor. bCanCloseEditor is whether that close can be requested. */
	inline FRequest RequestForYes(const bool bInEditor, const bool bCanCloseEditor)
	{
		FRequest Request;
		Request.bQuitGame = true;
		Request.bCloseEditor = bInEditor && bCanCloseEditor;
		return Request;
	}

	/** True when this world is play in editor. */
	bool IsEditorPlay(const UWorld* World);

	/** True when the editor close can be requested. False in a non-editor build. */
	bool CanCloseEditor();

	/**
	 * End play, then close the editor when the request asks and the editor can close.
	 * A non-editor build does not compile the editor close.
	 */
	void Perform(const UObject* WorldContext, APlayerController* Player);
}
