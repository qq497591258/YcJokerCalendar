#ifndef ICSPARSER_H
#define ICSPARSER_H

#include <string>
#include <vector>
#include "models/Event.h"

struct IcsEvent {
    std::wstring summary;
    std::wstring description;
    std::wstring dtStart;
    std::wstring dtEnd;
    std::wstring rrule;
    std::wstring uid;
};

class IcsParser
{
public:
    IcsParser();

    std::vector<IcsEvent> parseFile(const std::wstring& filePath);
    std::vector<IcsEvent> parseData(const std::string& data);

private:
    std::wstring decodeIcsValue(const std::wstring& key, const std::wstring& value);
};

#endif // ICSPARSER_H
