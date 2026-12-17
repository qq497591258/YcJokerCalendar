#ifndef SOLARTERMS_H
#define SOLARTERMS_H

#include <string>
#include <vector>

struct SolarTerm {
    std::wstring name;
    int year;
    int month;
    int day;
    int index; // 0-23
};

class SolarTerms
{
public:
    static std::vector<SolarTerm> solarTermsForYear(int year);
    static int firstTermDay(int year, int month);
    static SolarTerm solarTermForDate(int year, int month, int day);
    static std::wstring solarTermName(int year, int month, int day);

private:
    static const wchar_t* termNames[];
    static void calculateTermDate(int year, int termIndex, int& outMonth, int& outDay);
};

#endif // SOLARTERMS_H
