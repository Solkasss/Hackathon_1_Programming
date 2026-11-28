/*
/  Extra task X3 (idea from the analogues research, cf. QLess reports):
/  statistics separately for REGULAR and PRIORITY.
/  Recursive traversal of the served stack. Extends the output of menu item 8.
*/

#pragma once
#include "DeskState.h"

// served - number of served visitors of this type (with or without a duration);
// avg    - average duration over only those who have one recorded.
// Returns OK or NoDurationData (served is always filled; avg = 0 in the latter case).
Result getTypeStats(const DeskState& d, VisitorType type, int& served, double& avg);
