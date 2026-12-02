#include "Validation.h"

// Character helpers without <cctype>: we work with ASCII only,
// so Cyrillic bytes and other non-ASCII characters are rejected automatically.
namespace {

bool isLatinLetter(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

bool isAllowedNameChar(char c)
{
    return isLatinLetter(c) || c == ' ' || c == '-' || c == '\'';
}

const int kMaxNameMarks = 3;   // at most this many hyphens + apostrophes in one name

}  // namespace

// Trims spaces at both ends and capitalizes the first letter of each word (the name is
// modified in place), then checks: 1-30 characters, only A-Z, a-z, space, '-', '\'',
// at least one letter. 
// Single spaces only, '-' and '\'' only between two letters, at most kMaxNameMarks of them in one name.
Result validateName(std::string& name)
{
    std::string::size_type begin = 0;
    std::string::size_type end = name.size();
    while (begin < end && name[begin] == ' ')
    {
        ++begin;
    }
    while (end > begin && name[end - 1] == ' ')
    {
        --end;
    }
    name = name.substr(begin, end - begin);

    if (name.empty())
    {
        return Result::NameEmpty;
    }
    if (name.size() > 30)
    {
        return Result::NameTooLong;
    }

    bool hasLetter = false;
    int marks = 0;
    for (std::string::size_type i = 0; i < name.size(); ++i)
    {
        const char c = name[i];
        if (!isAllowedNameChar(c))
        {
            return Result::NameBadChars;
        }
        if (isLatinLetter(c))
        {
            hasLetter = true;
            continue;
        }
        if (c == ' ')
        {
            if (i + 1 < name.size() && name[i + 1] == ' ')   // two spaces in a row
            {
                return Result::NameBadChars;
            }
            continue;
        }

        const bool letterBefore = i > 0 && isLatinLetter(name[i - 1]);
        const bool letterAfter = i + 1 < name.size() && isLatinLetter(name[i + 1]);
        if (!letterBefore || !letterAfter || ++marks > kMaxNameMarks)
        {
            return Result::NameBadChars;
        }
    }
    if (!hasLetter)
    {
        return Result::NameBadChars;
    }

    bool wordStart = true;
    for (std::string::size_type i = 0; i < name.size(); ++i)
    {
        if (wordStart && name[i] >= 'a' && name[i] <= 'z')
        {
            name[i] = static_cast<char>(name[i] - 'a' + 'A');
        }
        wordStart = (name[i] == ' ' || name[i] == '-' || name[i] == '\'');
    }
    return Result::OK;
}

// Service duration is a whole number of minutes from 1 to 240.
Result validateDuration(int time)
{
    if (time < 1 || time > 240)
    {
        return Result::DurationOutOfRange;
    }
    return Result::OK;
}
