#pragma once
#include <QDate>
#include <QString>
#include <QStringList>
#include <QVector>

enum class ColType { Text, Number, Date };

struct DataTable {
    QString name;
    QStringList headers;
    QVector<QStringList> rows;

    int colCount() const { return headers.size(); }
    int rowCount() const { return rows.size(); }
    bool isEmpty() const { return headers.isEmpty(); }

    ColType columnType(int c) const;
    QVector<double> numericColumn(int c) const;   // सिर्फ valid numbers
    QStringList textColumn(int c) const;
    int uniqueCount(int c) const;
    int missingCount(int c) const;

    static bool isMissing(const QString &s);
    static bool parseNumber(const QString &s, double &out);
    static bool parseDate(const QString &s, QDate &out);
    static bool looksIdLike(const QString &header);
    static bool looksMoney(const QString &header);
    static int monthIndex(const QString &s);      // Jan/January -> 1 ... 0 अगर month नहीं
};
