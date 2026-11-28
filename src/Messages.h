/*
/  Translation of Result codes into human-readable console messages.
/  Core operations return only a Result; the interface (console now, maybe GUI later) picks the text.
*/

#pragma once
#include "DeskState.h"

const char* resultMessage(Result r);   // Message text for a result code
