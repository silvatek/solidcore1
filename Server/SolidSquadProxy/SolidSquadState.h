#pragma once

#include <vector>

// The companions chosen from the company, and the active plan key.
struct SolidSquadState
{
	std::vector<int> SelectedCompanionIndices;
	int ActiveAssignedSlot = 0;
};
