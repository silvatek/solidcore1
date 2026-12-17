#pragma once

/**
 * Bump SQUAD_PROXY_BUILD_ID when the squad proxy changes.
 * A test-only change does not bump it.
 * Format: SQ1-NNNN (increment the number).
 * SQUAD_PROXY_BUILD_NOTE is a short one-line summary of what this build changed.
 */
#ifndef SQUAD_PROXY_BUILD_ID
#define SQUAD_PROXY_BUILD_ID "SQ1-0011"
#endif

#ifndef SQUAD_PROXY_BUILD_NOTE
#define SQUAD_PROXY_BUILD_NOTE "Strongholds have their own records, and a company stores that id."
#endif
