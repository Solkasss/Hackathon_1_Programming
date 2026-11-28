/*
/  Safe input for the console menu: reading a line with getline,
/  trimming whitespace, parsing an integer without exceptions or overflow.
/  Invalid input never crashes the program; EOF is reported separately.
*/

#pragma once
#include <istream>
#include <string>

bool readLine(std::istream& in, std::string& line);        // Read one line (trailing '\r' removed); false if input has ended (EOF, Ctrl+D / Ctrl+Z)
std::string trimSpaces(const std::string& text);            // Return a copy without leading/trailing spaces, tabs, '\r' and '\n'
bool isAllDigits(const std::string& text);                  // True if the string is non-empty and consists only of digits 0-9
bool parseInt(const std::string& text, int& out);           // Parse an int (optional +/- sign, surrounding whitespace allowed); false for "5.5", "abc", "", overflow. `out` is untouched on failure
