#include "sync/IcsParser.h"
#include <fstream>
#include <sstream>
#include <algorithm>

IcsParser::IcsParser()
{
}

std::vector<IcsEvent> IcsParser::parseFile(const std::wstring& filePath)
{
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) return {};

    std::stringstream ss;
    ss << file.rdbuf();
    std::string data = ss.str();
    return parseData(data);
}

std::vector<IcsEvent> IcsParser::parseData(const std::string& data)
{
    std::vector<IcsEvent> events;

    IcsEvent currentEvent;
    bool inEvent = false;
    std::wstring pendingKey, pendingValue;

    // Split by lines
    std::istringstream stream(data);
    std::string line;
    std::string unfoldedLine;

    while (std::getline(stream, line)) {
        // Remove \r
        if (!line.empty() && line.back() == '\r') line.pop_back();

        // Line unfolding: lines starting with space/tab are continuations
        if (!line.empty() && (line[0] == ' ' || line[0] == '\t')) {
            unfoldedLine += line.substr(1);
            continue;
        }

        // Process the previous unfolded line
        if (!unfoldedLine.empty()) {
            // Parse key:value
            size_t colonPos = unfoldedLine.find(':');
            if (colonPos != std::string::npos) {
                std::string keyStr = unfoldedLine.substr(0, colonPos);
                std::string valueStr = unfoldedLine.substr(colonPos + 1);

                // Convert to wstring
                std::wstring key(keyStr.begin(), keyStr.end());
                std::wstring value(valueStr.begin(), valueStr.end());

                if (key.find(L"BEGIN") != std::wstring::npos && value == L"VEVENT") {
                    inEvent = true;
                    currentEvent = IcsEvent();
                } else if (key.find(L"END") != std::wstring::npos && value == L"VEVENT") {
                    inEvent = false;
                    events.push_back(currentEvent);
                } else if (inEvent) {
                    if (key.find(L"SUMMARY") != std::wstring::npos) {
                        currentEvent.summary = decodeIcsValue(key, value);
                    } else if (key.find(L"DESCRIPTION") != std::wstring::npos) {
                        currentEvent.description = decodeIcsValue(key, value);
                    } else if (key.find(L"DTSTART") != std::wstring::npos) {
                        currentEvent.dtStart = value;
                    } else if (key.find(L"DTEND") != std::wstring::npos) {
                        currentEvent.dtEnd = value;
                    } else if (key.find(L"RRULE") != std::wstring::npos) {
                        currentEvent.rrule = value;
                    } else if (key.find(L"UID") != std::wstring::npos) {
                        currentEvent.uid = value;
                    }
                }
            }
        }

        unfoldedLine = line;
    }

    // Process last line
    if (!unfoldedLine.empty()) {
        size_t colonPos = unfoldedLine.find(':');
        if (colonPos != std::string::npos) {
            std::string keyStr = unfoldedLine.substr(0, colonPos);
            std::string valueStr = unfoldedLine.substr(colonPos + 1);
            std::wstring key(keyStr.begin(), keyStr.end());
            std::wstring value(valueStr.begin(), valueStr.end());

            if (inEvent) {
                if (key.find(L"SUMMARY") != std::wstring::npos) {
                    currentEvent.summary = decodeIcsValue(key, value);
                } else if (key.find(L"DTSTART") != std::wstring::npos) {
                    currentEvent.dtStart = value;
                }
            }
        }
    }

    return events;
}

std::wstring IcsParser::decodeIcsValue(const std::wstring& key, const std::wstring& value)
{
    std::wstring result = value;

    // Handle QUOTED-PRINTABLE encoding
    if (key.find(L"ENCODING=QUOTED-PRINTABLE") != std::wstring::npos) {
        // Decode =XX hex sequences
        std::wstring decoded;
        for (size_t i = 0; i < result.size(); i++) {
            if (result[i] == L'=' && i + 2 < result.size()) {
                wchar_t hex[3] = {result[i + 1], result[i + 2], 0};
                decoded += static_cast<wchar_t>(wcstol(hex, nullptr, 16));
                i += 2;
            } else {
                decoded += result[i];
            }
        }
        result = decoded;
    }

    // Handle UTF-8 encoding indicator
    if (key.find(L"CHARSET=UTF-8") != std::wstring::npos) {
        // Already handled by wstring conversion
    }

    // Unescape ICS special characters
    std::wstring unescaped;
    for (size_t i = 0; i < result.size(); i++) {
        if (result[i] == L'\\' && i + 1 < result.size()) {
            switch (result[i + 1]) {
            case L'n': case L'N': unescaped += L'\n'; i++; break;
            case L';': unescaped += L';'; i++; break;
            case L',': unescaped += L','; i++; break;
            case L'\\': unescaped += L'\\'; i++; break;
            default: unescaped += result[i]; break;
            }
        } else {
            unescaped += result[i];
        }
    }

    return unescaped;
}
