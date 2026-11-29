/*
/  Extra task X1 (idea from the analogues research, as in QLess):
/  estimated waiting time of a ticket in minutes.
/  Formula: people ahead (recursive F04) x overall average duration (F08).
/  Extends the output of menu item 4.
*/

#pragma once
#include "DeskState.h"

// OK              - ahead and minutes are filled;
// NotWaiting      - the ticket is not in any queue (nothing is filled);
// NoDurationData  - ahead is filled, but there is no average yet, so minutes = 0.
Result estimateWait(const DeskState& d, int id, int& ahead, double& minutes);
