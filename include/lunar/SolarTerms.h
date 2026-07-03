#ifndef SOLARTERMS_H
#define SOLARTERMS_H

#include <QDate>
#include <QString>
#include <QList>

struct SolarTerm {
    QString name;
    QDate date;
    int index; // 0-23
};

class SolarTerms
{
public:
    static QList<SolarTerm> solarTermsForYear(int year);
    static SolarTerm solarTermForDate(const QDate &date);
    static QString solarTermName(const QDate &date);

private:
    static const QString termNames[];
    // 每个节气的近似计算（基于太阳黄经）
    static QDate calculateTermDate(int year, int termIndex);
};

#endif // SOLARTERMS_H
