/*
/  Extra task X4 (idea from the analogues research: a visitor is identified by the ticket number):
/  search by ticket number. Recursive, same scope as F06:
/  both queues, the visitor at the window, the served stack.
/  In menu item 6: if the input consists only of digits we search by number, otherwise by name.
*/

#pragma once
#include "DeskState.h"

// Prints the found visitor with their status (waiting / at the window / served),
// or "No visitor with ticket #N." if not found.
// Returns the number of matches (0 or 1, since ticket numbers are unique).
int findVisitorById(const DeskState& d, int id, std::ostream& os);
