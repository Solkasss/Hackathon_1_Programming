#include "Messages.h"

const char* resultMessage(Result r) {
    switch (r) {
        case Result::OK:
            return "Done.";
        case Result::QueuesEmpty:
            return "Both queues are empty, nobody to call.";
        case Result::NoCurrent:
            return "Nobody is at the window right now.";
        case Result::NotWaiting:
            return "This ticket is not waiting in any queue.";
        case Result::NameEmpty:
            return "Name cannot be empty.";
        case Result::NameTooLong:
            return "Name is too long: maximum 30 characters.";
        case Result::NameBadChars:
            return "Name may contain only Latin letters, single spaces, hyphen (-) and apostrophe ('); a hyphen or apostrophe must stand between two letters (at most 3 per name).";
        case Result::DurationOutOfRange:
            return "Duration must be a whole number of minutes from 1 to 240.";
        case Result::NothingToReturn:
            return "No served visitors to return.";
        case Result::NoDurationData:
            return "No service durations recorded yet.";
    }
    return "Unknown result.";
}
