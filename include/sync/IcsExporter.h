#ifndef ICSEXPORTER_H
#define ICSEXPORTER_H

#include <string>
#include <vector>
#include "models/Event.h"

class IcsExporter
{
public:
    IcsExporter();

    bool exportToFile(const std::wstring& filePath, const std::vector<Event>& events);
    std::string exportToData(const std::vector<Event>& events);
};

#endif // ICSEXPORTER_H
