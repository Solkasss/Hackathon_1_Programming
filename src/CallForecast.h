/*
/  Extra task X2 (idea from the analogues research, cf. exact appointment time in MVS e-booking):
/  forecast of the call order: "Next calls: 2, 4, 5, 1, ...".
/  Recursive simulation of the "3:1" rule over the nodes of both queues WITHOUT changing
/  the queues or the counter. Extends the output of menu item 2.
*/

#pragma once
#include "DeskState.h"

// Prints the ticket numbers of at most `limit` upcoming calls, comma-separated.
// Returns how many numbers were printed (0 if both queues are empty or limit <= 0).
int forecastCalls(const DeskState& d, int limit, std::ostream& os);
