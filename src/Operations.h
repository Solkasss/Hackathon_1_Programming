#pragma once
#include "DeskState.h"

Result registerVisitor(DeskState&, const std::string& name, VisitorType, Visitor& out); // F01: register a visitor (name is validated and trimmed)
void showQueues(const DeskState&, std::ostream&);                                      // F02: print both queues
Result cancelTicket(DeskState&, int id);                                               // F05: cancel a waiting ticket by id
int findVisitors(const DeskState&, const std::string& part, std::ostream&);            // F06: find visitors by part of the name (case-insensitive)
Result recordDuration(DeskState&, int minutes);                                        // F07: record the current visitor's service duration and move them to the served stack
Result getStats(const DeskState&, int& served, int& waiting, double& avg);             // F08: get statistics (served, waiting, average duration)
Result callNext(DeskState&, Visitor& out);                                             // F03: call the next visitor according to the 3:1 rule
Result peopleAhead(const DeskState&, int id, int& ahead);                              // F04: count people who will be called before ticket `id`, store it in `ahead`
Result postponeCurrent(DeskState&, Visitor& out);                                      // F09: move the current visitor to the end of their queue
Result returnLastServed(DeskState&, Visitor& out);                                     // F10: return the last served visitor to the front of their queue